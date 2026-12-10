#pragma once

#include "gpg/GPG.hpp"
#include "main/render/Theme.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <imgui.h>
#include <windows.h>

namespace render
{

    enum class Kind : uint8_t
    {
        Option = 0,
        Palette = 1,
        Accent = 2,
    };

    struct Animator
    {
        float cat_y{-1.0f};
        float subtab[2]{};
        float toggle_anim[32]{};
        bool toggle_init[32]{};
        float drop_anim[24]{};
        bool drop_init[24]{};
        int scroll_slot[5]{};
        float wheel_acc[5]{};
        bool sb_dragging[5]{};
        int listening_key_id{-1};
        bool key_armed{false};
    };

    struct Widgets
    {
        static bool toggle(ImDrawList* dl, Animator& anim, int slot, const char* label, bool* value, ImU32 accent, float left, float right, float y, float dt) noexcept
        {
            ImGui::SetCursorScreenPos({left, y});
            ImGui::PushID(slot + 100);
            const bool clicked = ImGui::InvisibleButton("##RowToggle", {right - left, Theme::kRowStep});
            ImGui::PopID();
            if (clicked) *value = !(*value);

            const float target = *value ? 1.0f : 0.0f;
            if (!anim.toggle_init[slot])
            {
                anim.toggle_anim[slot] = target;
                anim.toggle_init[slot] = true;
            }
            else
            {
                anim.toggle_anim[slot] += (target - anim.toggle_anim[slot]) * std::min(1.0f, dt * 15.0f);
            }
            const float a = anim.toggle_anim[slot];

            const float label_y = y + (Theme::kRowStep - ImGui::GetFontSize()) * 0.5f;
            dl->AddText(ImVec2(left + 12.0f, label_y), Theme::kTextPrimary, label);

            constexpr float track_w = 46.0f;
            constexpr float track_h = 22.0f;
            const ImVec2 tp{right - track_w - 12.0f, y + (Theme::kRowStep - track_h) * 0.5f};
            const ImU32 track_col = Theme::blend(IM_COL32(30, 30, 30, 255), accent, a);
            dl->AddRectFilled(tp, {tp.x + track_w, tp.y + track_h}, track_col, track_h * 0.5f);
            dl->AddRect(tp, {tp.x + track_w, tp.y + track_h}, IM_COL32(255, 255, 255, 30), track_h * 0.5f, 0, 1.2f);

            const float knob_r = 8.5f;
            const float knob_x = tp.x + (track_h * 0.5f) + a * (track_w - track_h);
            dl->AddCircleFilled({knob_x, tp.y + track_h * 0.5f}, knob_r, IM_COL32(255, 255, 255, 255));
            return clicked;
        }

        static void slider(ImDrawList* dl, int id, const char* label, float* value, float min_v, float max_v, float step, const char* fmt, ImU32 accent, float left, float right, float y) noexcept
        {
            const float label_y = y + (Theme::kRowStep - ImGui::GetFontSize()) * 0.5f;
            dl->AddText(ImVec2(left + 12.0f, label_y), Theme::kTextPrimary, label);

            const float slider_w = std::clamp((right - left) * 0.44f, 120.0f, 220.0f);
            constexpr float track_h = 22.0f;
            const ImVec2 tp{right - slider_w - 12.0f, y + (Theme::kRowStep - track_h) * 0.5f};

            ImGui::SetCursorScreenPos({tp.x - 4.0f, y});
            ImGui::PushID(id + 400);
            ImGui::InvisibleButton("##RowSlider", {slider_w + 8.0f, Theme::kRowStep});
            if (ImGui::IsItemActive())
            {
                const float norm = std::clamp((ImGui::GetIO().MousePos.x - tp.x) / slider_w, 0.0f, 1.0f);
                float next_v = min_v + norm * (max_v - min_v);
                if (step > 0.0f)
                {
                    next_v = std::round((next_v - min_v) / step) * step + min_v;
                }
                *value = std::clamp(next_v, min_v, max_v);
            }
            ImGui::PopID();

            const ImVec2 max_pt{tp.x + slider_w, tp.y + track_h};
            dl->AddRectFilled(tp, max_pt, Theme::kTrackBg, track_h * 0.5f);
            dl->AddRect(tp, max_pt, IM_COL32(255, 255, 255, 20), track_h * 0.5f, 0, 1.2f);

            const float ratio = std::clamp((*value - min_v) / (max_v - min_v), 0.0f, 1.0f);
            const float fill_w = (std::max)(track_h, slider_w * ratio);
            dl->AddRectFilled(tp, {tp.x + fill_w, tp.y + track_h}, Theme::alpha(accent, 0.6f), track_h * 0.5f);

            char buf[32];
            std::snprintf(buf, sizeof(buf), fmt, *value);
            const ImVec2 ts = ImGui::CalcTextSize(buf);
            dl->AddText({tp.x + (slider_w - ts.x) * 0.5f, tp.y + (track_h - ts.y) * 0.5f}, Theme::kTextPrimary, buf);
        }

        static void dropdown(ImDrawList* dl, Animator& anim, int id, const char* label, int* index, const char* const* options, int count, Kind kind, ImU32 accent, float left, float right, float y, float dt) noexcept
        {
            if (count <= 0) return;

            constexpr float pill_w = 88.0f;
            constexpr float pill_h = 24.0f;
            constexpr float dot_r = 4.2f;
            constexpr float dot_gap = 6.5f;
            const float dot_step = (dot_r * 2.0f) + dot_gap;
            const float dots_w = (static_cast<float>(count) * (dot_r * 2.0f)) + (static_cast<float>(count - 1) * dot_gap);

            const float pill_x = right - pill_w - 12.0f;
            const float pill_y = y + (Theme::kRowStep - pill_h) * 0.5f;
            const float dots_x = pill_x - dots_w - 12.0f;
            const float mid_y = y + Theme::kRowStep * 0.5f;

            ImGui::SetCursorScreenPos({left, y});
            ImGui::PushID(id + 700);
            const bool clicked = ImGui::InvisibleButton("##RowDropdown", {right - left, Theme::kRowStep});
            const bool rclicked = ImGui::IsItemHovered() && ImGui::IsMouseClicked(ImGuiMouseButton_Right);
            ImGui::PopID();

            if (clicked)
            {
                const float mx = ImGui::GetIO().MousePos.x;
                if (mx >= (dots_x - 3.0f) && mx <= (dots_x + dots_w + 3.0f))
                {
                    *index = std::clamp(static_cast<int>((mx - dots_x) / dot_step), 0, count - 1);
                }
                else
                {
                    *index = (*index + 1) % count;
                }
            }
            else if (rclicked)
            {
                *index = (*index + count - 1) % count;
            }

            const int cur = std::clamp(*index, 0, count - 1);
            if (!anim.drop_init[id])
            {
                anim.drop_anim[id] = static_cast<float>(cur);
                anim.drop_init[id] = true;
            }
            else
            {
                anim.drop_anim[id] += (static_cast<float>(cur) - anim.drop_anim[id]) * std::min(1.0f, dt * 18.0f);
                if (std::abs(static_cast<float>(cur) - anim.drop_anim[id]) < 0.01f)
                {
                    anim.drop_anim[id] = static_cast<float>(cur);
                }
            }

            const float label_y = y + (Theme::kRowStep - ImGui::GetFontSize()) * 0.5f;
            dl->AddText(ImVec2(left + 12.0f, label_y), Theme::kTextPrimary, label);

            auto opt_color = [&](int j) -> ImU32
            {
                if (kind == Kind::Accent) return Theme::accent(j);
                if (kind == Kind::Palette) return Theme::color(j);
                return accent;
            };

            for (int j = 0; j < count; ++j)
            {
                const ImVec2 dpos{dots_x + static_cast<float>(j) * dot_step + dot_r, mid_y};
                const ImU32 dcol = (kind == Kind::Option) ? IM_COL32(80, 80, 80, 255) : opt_color(j);
                dl->AddCircleFilled(dpos, dot_r, dcol, 16);
                if (kind != Kind::Option)
                {
                    dl->AddCircle(dpos, dot_r, IM_COL32(0, 0, 0, 110), 16, 1.0f);
                }
            }

            const ImU32 active_outline = opt_color(cur);
            const float anim_x = dots_x + (anim.drop_anim[id] * dot_step) + dot_r;
            const ImVec2 anim_pos{anim_x, mid_y};
            dl->AddCircleFilled(anim_pos, dot_r + 2.0f, active_outline, 20);
            dl->AddCircle(anim_pos, dot_r + 3.2f, IM_COL32(255, 255, 255, 130), 20, 1.1f);

            const ImVec2 pmin{pill_x, pill_y};
            const ImVec2 pmax{pill_x + pill_w, pill_y + pill_h};
            dl->AddRectFilled(pmin, pmax, Theme::alpha(active_outline, 0.20f), pill_h * 0.5f);
            dl->AddRect(pmin, pmax, Theme::alpha(active_outline, 0.45f), pill_h * 0.5f, 0, 1.2f);

            const ImVec2 ts = ImGui::CalcTextSize(options[cur]);
            dl->AddText({pill_x + (pill_w - ts.x) * 0.5f, pill_y + (pill_h - ts.y) * 0.5f}, Theme::kTextPrimary, options[cur]);
        }

        static void key_label(int vk, char* buf, size_t size) noexcept
        {
            if (vk <= 0) { std::snprintf(buf, size, "None"); return; }
            switch (vk)
            {
            case VK_LBUTTON: std::snprintf(buf, size, "LMB"); return;
            case VK_RBUTTON: std::snprintf(buf, size, "RMB"); return;
            case VK_MBUTTON: std::snprintf(buf, size, "MMB"); return;
            case VK_XBUTTON1: std::snprintf(buf, size, "MB4"); return;
            case VK_XBUTTON2: std::snprintf(buf, size, "MB5"); return;
            case VK_BACK: std::snprintf(buf, size, "Back"); return;
            case VK_TAB: std::snprintf(buf, size, "Tab"); return;
            case VK_RETURN: std::snprintf(buf, size, "Enter"); return;
            case VK_SHIFT:
            case VK_LSHIFT:
            case VK_RSHIFT: std::snprintf(buf, size, "Shift"); return;
            case VK_CONTROL:
            case VK_LCONTROL:
            case VK_RCONTROL: std::snprintf(buf, size, "Ctrl"); return;
            case VK_MENU:
            case VK_LMENU:
            case VK_RMENU: std::snprintf(buf, size, "Alt"); return;
            case VK_CAPITAL: std::snprintf(buf, size, "Caps"); return;
            case VK_SPACE: std::snprintf(buf, size, "Space"); return;
            default: break;
            }
            if ((vk >= '0' && vk <= '9') || (vk >= 'A' && vk <= 'Z'))
            {
                std::snprintf(buf, size, "%c", static_cast<char>(vk));
                return;
            }
            if (vk >= VK_F1 && vk <= VK_F12)
            {
                std::snprintf(buf, size, "F%d", (vk - VK_F1) + 1);
                return;
            }
            std::snprintf(buf, size, "0x%02X", vk);
        }

        static void keybind(ImDrawList* dl, Animator& anim, int id, const char* label, int* vk, ImU32 accent, float left, float right, float y) noexcept
        {
            constexpr float pill_w = 88.0f;
            constexpr float pill_h = 24.0f;
            const float pill_x = right - pill_w - 12.0f;
            const float pill_y = y + (Theme::kRowStep - pill_h) * 0.5f;

            ImGui::SetCursorScreenPos({left, y});
            ImGui::PushID(id + 900);
            const bool clicked = ImGui::InvisibleButton("##RowKeybind", {right - left, Theme::kRowStep});
            const bool rclicked = ImGui::IsItemHovered() && ImGui::IsMouseClicked(ImGuiMouseButton_Right);
            ImGui::PopID();

            const bool listening = (anim.listening_key_id == id);
            if (!listening)
            {
                if (clicked)
                {
                    anim.listening_key_id = id;
                    anim.key_armed = false;
                }
                else if (rclicked)
                {
                    *vk = 0;
                }
            }
            else
            {
                if (!anim.key_armed)
                {
                    if ((GetAsyncKeyState(VK_LBUTTON) & 0x8000) == 0 && (GetAsyncKeyState(VK_RBUTTON) & 0x8000) == 0)
                    {
                        anim.key_armed = true;
                    }
                }
                else if ((GetAsyncKeyState(VK_ESCAPE) & 0x8000) != 0)
                {
                    anim.listening_key_id = -1;
                    anim.key_armed = false;
                }
                else
                {
                    static constexpr int kCandidates[] = {
                        VK_LBUTTON, VK_RBUTTON, VK_MBUTTON, VK_XBUTTON1, VK_XBUTTON2,
                        VK_SHIFT,   VK_CONTROL, VK_MENU,    VK_SPACE,    VK_TAB,
                        VK_CAPITAL, VK_RETURN,  VK_BACK,
                    };
                    int captured = -1;
                    for (int cand : kCandidates)
                    {
                        if ((GetAsyncKeyState(cand) & 0x8000) != 0)
                        {
                            captured = cand;
                            break;
                        }
                    }
                    if (captured < 0)
                    {
                        for (int k = 'A'; k <= 'Z'; ++k)
                        {
                            if ((GetAsyncKeyState(k) & 0x8000) != 0) { captured = k; break; }
                        }
                    }
                    if (captured < 0)
                    {
                        for (int k = '0'; k <= '9'; ++k)
                        {
                            if ((GetAsyncKeyState(k) & 0x8000) != 0) { captured = k; break; }
                        }
                    }
                    if (captured < 0)
                    {
                        for (int k = VK_F1; k <= VK_F12; ++k)
                        {
                            if ((GetAsyncKeyState(k) & 0x8000) != 0) { captured = k; break; }
                        }
                    }
                    if (captured > 0)
                    {
                        *vk = captured;
                        anim.listening_key_id = -1;
                        anim.key_armed = false;
                    }
                }
            }

            const float label_y = y + (Theme::kRowStep - ImGui::GetFontSize()) * 0.5f;
            dl->AddText(ImVec2(left + 12.0f, label_y), Theme::kTextPrimary, label);

            const bool active_listen = (anim.listening_key_id == id);
            char text_buf[24];
            if (active_listen)
            {
                std::snprintf(text_buf, sizeof(text_buf), "...");
            }
            else
            {
                key_label(*vk, text_buf, sizeof(text_buf));
            }

            const ImVec2 pmin{pill_x, pill_y};
            const ImVec2 pmax{pill_x + pill_w, pill_y + pill_h};
            dl->AddRectFilled(pmin, pmax, Theme::alpha(accent, active_listen ? 0.35f : 0.20f), pill_h * 0.5f);
            dl->AddRect(pmin, pmax, Theme::alpha(accent, active_listen ? 0.85f : 0.45f), pill_h * 0.5f, 0, 1.2f);

            const ImVec2 ts = ImGui::CalcTextSize(text_buf);
            dl->AddText({pill_x + (pill_w - ts.x) * 0.5f, pill_y + (pill_h - ts.y) * 0.5f}, Theme::kTextPrimary, text_buf);
        }

        static void subtabs(ImDrawList* dl, Animator& anim, int tab_slot, const char* const* names, int count, int* active, float x, float y, float w, float h, float dt) noexcept
        {
            if (count <= 1) return;
            const ImVec2 min_pt{x, y};
            const ImVec2 max_pt{x + w, y + h};
            dl->AddRectFilled(min_pt, max_pt, IM_COL32(18, 18, 18, 235), 9.0f);
            dl->AddRect(min_pt, max_pt, IM_COL32(255, 255, 255, 18), 9.0f, 0, 1.0f);

            const float tab_w = w / static_cast<float>(count);
            float& sub_anim = anim.subtab[tab_slot];
            sub_anim += (static_cast<float>(*active) - sub_anim) * std::min(1.0f, dt * 16.0f);
            if (std::abs(static_cast<float>(*active) - sub_anim) < 0.01f) sub_anim = static_cast<float>(*active);

            const float pill_x = x + sub_anim * tab_w;
            dl->AddRectFilled({pill_x + 3.0f, y + 3.0f}, {pill_x + tab_w - 3.0f, y + h - 3.0f}, Theme::kButtonBg, 7.0f);

            for (int i = 0; i < count; ++i)
            {
                const float cx = x + static_cast<float>(i) * tab_w;
                ImGui::SetCursorScreenPos({cx, y});
                ImGui::PushID(2100 + i);
                if (ImGui::InvisibleButton("##SubTab", {tab_w, h}))
                {
                    *active = i;
                }
                ImGui::PopID();

                const ImVec2 ts = ImGui::CalcTextSize(names[i]);
                const ImU32 tc = (*active == i) ? Theme::kTextPrimary : Theme::kTextMuted;
                dl->AddText({cx + (tab_w - ts.x) * 0.5f, y + (h - ts.y) * 0.5f}, tc, names[i]);
            }
        }

        template <typename Fn> static void scroll(const char* id, Animator& anim, int scroll_id, float x, float y, float w, float avail_h, float content_h, Fn&& fn)
        {
            const bool needs_scroll = content_h > (avail_h + 0.5f);
            const int visible_rows = (std::max)(1, static_cast<int>(std::floor((avail_h + 0.5f) / Theme::kRowStep)));
            const int total_rows = (std::max)(1, static_cast<int>(std::round(content_h / Theme::kRowStep)));
            const int max_slots = needs_scroll ? (std::max)(0, total_rows - visible_rows) : 0;

            int& slot = anim.scroll_slot[scroll_id];
            float& wheel_acc = anim.wheel_acc[scroll_id];
            bool& sb_drag = anim.sb_dragging[scroll_id];
            slot = std::clamp(slot, 0, max_slots);

            if (needs_scroll)
            {
                const ImGuiIO& io = ImGui::GetIO();
                if (ImGui::IsMouseHoveringRect({x, y}, {x + w, y + avail_h}, false) && std::abs(io.MouseWheel) > 0.001f)
                {
                    if (std::abs(io.MouseWheel) >= 0.99f)
                    {
                        wheel_acc = 0.0f;
                        slot = std::clamp(slot - static_cast<int>(std::round(io.MouseWheel)), 0, max_slots);
                    }
                    else
                    {
                        wheel_acc += io.MouseWheel;
                        if (wheel_acc >= 0.5f)
                        {
                            slot = std::clamp(slot - 1, 0, max_slots);
                            wheel_acc = 0.0f;
                        }
                        else if (wheel_acc <= -0.5f)
                        {
                            slot = std::clamp(slot + 1, 0, max_slots);
                            wheel_acc = 0.0f;
                        }
                    }
                }

                if (ImGui::IsMouseClicked(ImGuiMouseButton_Left) && ImGui::IsMouseHoveringRect({x + w - 10.0f, y}, {x + w + 2.0f, y + avail_h}, false))
                {
                    sb_drag = true;
                }
                if (sb_drag && !ImGui::IsMouseDown(ImGuiMouseButton_Left))
                {
                    sb_drag = false;
                }
                if (!sb_drag)
                {
                    ImGui::SetNextWindowScroll({0.0f, static_cast<float>(slot) * Theme::kRowStep});
                }
            }
            else
            {
                sb_drag = false;
                slot = 0;
                wheel_acc = 0.0f;
            }

            const ImGuiWindowFlags child_flags = needs_scroll ? ImGuiWindowFlags_NoScrollWithMouse : (ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);

            ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {0.0f, 0.0f});
            ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, {0.0f, 0.0f});
            ImGui::PushStyleVar(ImGuiStyleVar_ScrollbarSize, 5.0f);
            ImGui::PushStyleColor(ImGuiCol_ScrollbarBg, IM_COL32(0, 0, 0, 0));
            ImGui::PushStyleColor(ImGuiCol_ScrollbarGrab, IM_COL32(255, 255, 255, 45));
            ImGui::PushStyleColor(ImGuiCol_ScrollbarGrabHovered, IM_COL32(255, 255, 255, 80));
            ImGui::PushStyleColor(ImGuiCol_ScrollbarGrabActive, IM_COL32(255, 255, 255, 110));

            ImGui::SetCursorScreenPos({x, y});
            if (ImGui::BeginChild(id, {w, avail_h}, false, child_flags))
            {
                if (needs_scroll && sb_drag)
                {
                    slot = std::clamp(static_cast<int>(std::lround(ImGui::GetScrollY() / Theme::kRowStep)), 0, max_slots);
                }

                ImDrawList* cdl = ImGui::GetWindowDrawList();
                const ImVec2 win_pos = ImGui::GetWindowPos();
                const float cl = win_pos.x;
                const float cr = cl + ImGui::GetContentRegionAvail().x - (needs_scroll ? 8.0f : 0.0f);
                const float snapped_scroll_y = static_cast<float>(slot) * Theme::kRowStep;
                const float start_y = win_pos.y - snapped_scroll_y;

                fn(cdl, cl, cr, start_y, win_pos.y, win_pos.y + avail_h);

                ImGui::SetCursorPos({0.0f, 0.0f});
                ImGui::Dummy({1.0f, content_h});
            }
            ImGui::EndChild();

            ImGui::PopStyleColor(4);
            ImGui::PopStyleVar(3);
        }

        static void status(ImDrawList* dl, gpg::Context& context, float x, float y, float h) noexcept
        {
            const bool connected = context.is_attached() && context.module().is_valid();
            const char* text = connected ? "Status: Connected" : "Status: Idle";
            const float text_y = y + (h - ImGui::GetFontSize()) * 0.5f;
            dl->AddText({x + 18.0f, text_y}, Theme::kTextMuted, text);
        }
    };

} // namespace render
