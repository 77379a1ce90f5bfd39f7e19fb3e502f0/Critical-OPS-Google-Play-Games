#include "main/render/Menu.hpp"
#include "main/render/Theme.hpp"

#include <algorithm>
#include <cfloat>
#include <cmath>
#include <imgui.h>

namespace render
{

    void Menu::draw(model::Settings& settings, gpg::Context& context)
    {
        const ImGuiIO& io = ImGui::GetIO();
        const float dt = std::clamp(io.DeltaTime, 0.001f, 0.05f);
        const ImU32 accent = Theme::accent(settings.theme_accent);
        ImFont* bold_font = Theme::font(1);
        ImFont* icon_font = Theme::font(2);

        ImGui::SetNextWindowPos({0.0f, 0.0f}, ImGuiCond_Always);
        ImGui::SetNextWindowSize(io.DisplaySize, ImGuiCond_Always);

        ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 12.0f);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {0.0f, 0.0f});
        ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
        ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0.0f, 0.0f, 0.0f, 0.0f));
        ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(0.0f, 0.0f, 0.0f, 0.0f));

        constexpr ImGuiWindowFlags root_flags = ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse;
        if (ImGui::Begin("XingzheDesktop", nullptr, root_flags))
        {
            const ImVec2 wp = ImGui::GetWindowPos();
            const ImVec2 ws = ImGui::GetWindowSize();
            ImDrawList* dl = ImGui::GetWindowDrawList();

            constexpr float header_h = 48.0f;
            constexpr float status_h = 34.0f;
            constexpr float rail_w = 64.0f;
            constexpr float top_pad = 16.0f;
            constexpr float bottom_pad = 16.0f;
            constexpr float rounding = 12.0f;

            // Main rounded card shell
            dl->AddRectFilled(wp, {wp.x + ws.x, wp.y + ws.y}, Theme::kWindowBg, rounding);
            dl->AddRectFilled(wp, {wp.x + ws.x, wp.y + header_h}, Theme::kHeaderBg, rounding, ImDrawFlags_RoundCornersTop);
            dl->AddRectFilled({wp.x, wp.y + header_h}, {wp.x + rail_w, wp.y + ws.y - status_h}, Theme::kSidebarBg);
            dl->AddRectFilled({wp.x, wp.y + ws.y - status_h}, {wp.x + ws.x, wp.y + ws.y}, Theme::kStatusBg, rounding, ImDrawFlags_RoundCornersBottom);

            // Hairline structural lines + outer frame border
            dl->AddLine({wp.x, wp.y + header_h}, {wp.x + ws.x, wp.y + header_h}, Theme::kBorderLine, 1.0f);
            dl->AddLine({wp.x + rail_w, wp.y + header_h}, {wp.x + rail_w, wp.y + ws.y - status_h}, Theme::kBorderLine, 1.0f);
            dl->AddLine({wp.x, wp.y + ws.y - status_h}, {wp.x + ws.x, wp.y + ws.y - status_h}, Theme::kBorderLine, 1.0f);
            dl->AddRect(wp, {wp.x + ws.x, wp.y + ws.y}, Theme::kBorderOuter, rounding, 0, 1.0f);

            // Header Brand + Chinese Subtitle (centered on visual ink bounds)
            constexpr const char* kBrand = "XINGZHE";
            constexpr const char* kSubtitle = "\xE8\xAF\xBB\xE4\xBD\xA0\xE5\x86\x85\xE5\xAD\x98\xE6\x80\x8E\xE4\xB9\x88\xE4\xBA\x86\xEF\xBC\x9F\xE6\x88\x91\xE6\x98\xAF\xE7\x83\xAD\xE5\xBF\x83\xE4\xBB\xA3\xE7\xA0\x81\xE5\xAE\xA1\xE6\x9F\xA5\xE3\x80\x82";
            const float mid_y = wp.y + header_h * 0.5f;
            const float brand_sz = 25.0f;
            const ImVec2 bsz = bold_font->CalcTextSizeA(brand_sz, FLT_MAX, 0.0f, kBrand);
            const float bx = wp.x + 18.0f;
            const float by = Theme::ink_y(bold_font, brand_sz, 'X', mid_y);
            dl->AddText(bold_font, brand_sz, {bx, by}, Theme::kTextPrimary, kBrand);

            const float div_x = std::round(bx + bsz.x + 14.0f);
            dl->AddLine({div_x, std::round(mid_y - 9.0f)}, {div_x, std::round(mid_y + 9.0f)}, Theme::kBorderLine, 1.5f);

            const float sub_y = Theme::ink_y(ImGui::GetFont(), ImGui::GetFontSize(), 0x8BFB, mid_y);
            dl->AddText({div_x + 14.0f, sub_y}, Theme::kTextSecondary, kSubtitle);

            // Windows 10/11 Min + Close Icon Font Caption Buttons (no Maximize)
            constexpr float cap_w = 40.0f;
            constexpr float cap_h = 30.0f;
            const float cap_y = wp.y + (header_h - cap_h) * 0.5f;
            const float min_x = wp.x + ws.x - 10.0f - cap_w * 2.0f - 4.0f;
            const float close_x = wp.x + ws.x - 10.0f - cap_w;

            auto caption_btn = [&](const char* id, float x, const char* glyph, ImU32 hover_bg) -> bool
            {
                ImGui::SetCursorScreenPos({x, cap_y});
                const bool clicked = ImGui::InvisibleButton(id, {cap_w, cap_h});
                const bool hov = ImGui::IsItemHovered();
                if (hov)
                {
                    dl->AddRectFilled({x, cap_y}, {x + cap_w, cap_y + cap_h}, hover_bg, 6.0f);
                }
                const float gsz = 12.0f;
                const ImVec2 gs = icon_font->CalcTextSizeA(gsz, FLT_MAX, 0.0f, glyph);
                const ImU32 gc = hov ? IM_COL32(255, 255, 255, 255) : Theme::kTextSecondary;
                dl->AddText(icon_font, gsz, {x + (cap_w - gs.x) * 0.5f, cap_y + (cap_h - gs.y) * 0.5f}, gc, glyph);
                return clicked;
            };

            if (caption_btn("##CapMin", min_x, icons::minimize, IM_COL32(45, 48, 56, 220)))
            {
                context.minimize_app();
            }
            if (caption_btn("##CapClose", close_x, icons::close, IM_COL32(196, 43, 28, 235)))
            {
                context.request_exit();
            }

            // Left Icon Rail (Combat, ESP, Settings) — aligned to 40px right-panel vertical grid
            const char* nav_icons[3] = {icons::target, icons::eye, icons::gear};
            const float top_start_y = wp.y + header_h + top_pad;
            auto slot_y = [&](int idx) -> float { return top_start_y + static_cast<float>(idx) * Theme::kRailSlotPitch; };

            settings.category = std::clamp(settings.category, 0, 2);
            const float target_pill_y = slot_y(settings.category);
            if (animator_.cat_y < 0.0f)
            {
                animator_.cat_y = target_pill_y;
            }
            else
            {
                animator_.cat_y += (target_pill_y - animator_.cat_y) * std::min(1.0f, dt * 16.0f);
                if (std::abs(target_pill_y - animator_.cat_y) < 0.1f) animator_.cat_y = target_pill_y;
            }

            constexpr float pill_sz = Theme::kRailSlotSize;
            const float pill_pad = (rail_w - pill_sz) * 0.5f;
            dl->AddRectFilled({wp.x + pill_pad, animator_.cat_y}, {wp.x + pill_pad + pill_sz, animator_.cat_y + pill_sz}, Theme::alpha(accent, 0.85f), 10.0f);
            dl->AddRect({wp.x + pill_pad, animator_.cat_y}, {wp.x + pill_pad + pill_sz, animator_.cat_y + pill_sz}, Theme::alpha(accent, 0.45f), 10.0f, 0, 1.5f);

            for (int i = 0; i < 3; ++i)
            {
                const float iy = slot_y(i);
                ImGui::SetCursorScreenPos({wp.x + pill_pad, iy});
                ImGui::PushID(2000 + i);
                if (ImGui::InvisibleButton("##RailIcon", {pill_sz, pill_sz}))
                {
                    settings.category = i;
                }
                ImGui::PopID();

                const float proximity = std::clamp(1.0f - std::abs(animator_.cat_y - iy) / Theme::kRailSlotPitch, 0.0f, 1.0f);
                const ImU32 ic = Theme::blend(Theme::kTextMuted, Theme::kTextPrimary, proximity);
                const float icon_px = 19.0f;
                const ImVec2 isz = icon_font->CalcTextSizeA(icon_px, FLT_MAX, 0.0f, nav_icons[i]);
                dl->AddText(icon_font, icon_px, {wp.x + rail_w * 0.5f - isz.x * 0.5f, iy + (pill_sz - isz.y) * 0.5f}, ic, nav_icons[i]);
            }

            // Right Body Region (aligned with rail slots; max 7 uniform 40px rows visible before scroll)
            const float body_l = wp.x + rail_w + 16.0f;
            const float body_r = wp.x + ws.x - 16.0f;
            const float body_w = body_r - body_l;
            const float body_top = top_start_y;
            const float body_bot = wp.y + ws.y - status_h - bottom_pad;
            const float max_list_h = Theme::kMaxVisibleRows * Theme::kRowStep;

            if (settings.category == 0) // COMBAT -> MAIN | OPTIONS
            {
                const char* sub_names[2] = {"MAIN", "OPTIONS"};
                Widgets::subtabs(dl, animator_, 0, sub_names, 2, &settings.subtab_combat, body_l, body_top, body_w, Theme::kRailSlotSize, dt);
                const float content_y = body_top + Theme::kRailSlotPitch;
                const float avail_h = (std::min)(body_bot - content_y, max_list_h);

                if (settings.subtab_combat == 0)
                {
                    const float content_h = 4.0f * Theme::kRowStep;
                    Widgets::scroll("##CombatMain", animator_, 0, body_l, content_y, body_w, avail_h, content_h,
                                    [&](ImDrawList* cdl, float cl, float cr, float y, float clip_t, float clip_b)
                                    {
                                        auto vis = [&](float ry) { return (ry >= clip_t - 0.5f) && ((ry + Theme::kRowStep) <= clip_b + 0.5f); };
                                        if (vis(y)) Widgets::toggle(cdl, animator_, 10, "Aimbot", &settings.aim_enabled, accent, cl, cr, y, dt);
                                        y += Theme::kRowStep;
                                        if (vis(y)) Widgets::toggle(cdl, animator_, 11, "Draw FOV Circle", &settings.aim_fov_circle, accent, cl, cr, y, dt);
                                        y += Theme::kRowStep;
                                        if (vis(y)) Widgets::slider(cdl, 5, "FOV Radius", &settings.aim_fov_radius, 50.0f, 350.0f, 5.0f, "%.0f px", accent, cl, cr, y);
                                        y += Theme::kRowStep;
                                        if (vis(y)) Widgets::slider(cdl, 6, "Smoothness", &settings.aim_smooth, 1.0f, 25.0f, 0.5f, "%.1f", accent, cl, cr, y);
                                    });
                }
                else
                {
                    const float content_h = 3.0f * Theme::kRowStep;
                    Widgets::scroll("##CombatOptions", animator_, 1, body_l, content_y, body_w, avail_h, content_h,
                                    [&](ImDrawList* cdl, float cl, float cr, float y, float clip_t, float clip_b)
                                    {
                                        auto vis = [&](float ry) { return (ry >= clip_t - 0.5f) && ((ry + Theme::kRowStep) <= clip_b + 0.5f); };
                                        if (vis(y)) Widgets::keybind(cdl, animator_, 0, "Aim Key", &settings.aim_key, accent, cl, cr, y);
                                        y += Theme::kRowStep;
                                        const char* bones[4] = {"Head", "Chest", "Stomach", "Nearest"};
                                        if (vis(y)) Widgets::dropdown(cdl, animator_, 12, "Target Bone", &settings.aim_bone, bones, 4, Kind::Option, accent, cl, cr, y, dt);
                                        y += Theme::kRowStep;
                                        if (vis(y)) Widgets::dropdown(cdl, animator_, 11, "FOV Color", &settings.aim_fov_color, Theme::kColorNames, 8, Kind::Palette, accent, cl, cr, y, dt);
                                    });
                }
            }
            else if (settings.category == 1) // ESP -> MAIN | OPTIONS
            {
                const char* sub_names[2] = {"MAIN", "OPTIONS"};
                Widgets::subtabs(dl, animator_, 1, sub_names, 2, &settings.subtab_esp, body_l, body_top, body_w, Theme::kRailSlotSize, dt);
                const float content_y = body_top + Theme::kRailSlotPitch;
                const float avail_h = (std::min)(body_bot - content_y, max_list_h);

                if (settings.subtab_esp == 0)
                {
                    const float content_h = 7.0f * Theme::kRowStep;
                    Widgets::scroll("##EspMain", animator_, 2, body_l, content_y, body_w, avail_h, content_h,
                                    [&](ImDrawList* cdl, float cl, float cr, float y, float clip_t, float clip_b)
                                    {
                                        auto vis = [&](float ry) { return (ry >= clip_t - 0.5f) && ((ry + Theme::kRowStep) <= clip_b + 0.5f); };
                                        if (vis(y)) Widgets::toggle(cdl, animator_, 0, "Bounding Boxes", &settings.esp_boxes, accent, cl, cr, y, dt);
                                        y += Theme::kRowStep;
                                        if (vis(y)) Widgets::toggle(cdl, animator_, 1, "Player Name", &settings.esp_names, accent, cl, cr, y, dt);
                                        y += Theme::kRowStep;
                                        if (vis(y)) Widgets::toggle(cdl, animator_, 2, "Player Health", &settings.esp_health, accent, cl, cr, y, dt);
                                        y += Theme::kRowStep;
                                        if (vis(y)) Widgets::toggle(cdl, animator_, 3, "Player Armor", &settings.esp_armor, accent, cl, cr, y, dt);
                                        y += Theme::kRowStep;
                                        if (vis(y)) Widgets::toggle(cdl, animator_, 4, "Player Distance", &settings.esp_distance, accent, cl, cr, y, dt);
                                        y += Theme::kRowStep;
                                        if (vis(y)) Widgets::toggle(cdl, animator_, 5, "Offscreen Indicator", &settings.esp_offscreen, accent, cl, cr, y, dt);
                                        y += Theme::kRowStep;
                                        if (vis(y)) Widgets::toggle(cdl, animator_, 6, "Team Filter", &settings.esp_team_filter, accent, cl, cr, y, dt);
                                    });
                }
                else
                {
                    const float content_h = 11.0f * Theme::kRowStep;
                    Widgets::scroll("##EspOptions", animator_, 3, body_l, content_y, body_w, avail_h, content_h,
                                    [&](ImDrawList* cdl, float cl, float cr, float y, float clip_t, float clip_b)
                                    {
                                        auto vis = [&](float ry) { return (ry >= clip_t - 0.5f) && ((ry + Theme::kRowStep) <= clip_b + 0.5f); };
                                        const char* box_modes[2] = {"2D", "3D"};
                                        if (vis(y)) Widgets::dropdown(cdl, animator_, 0, "Box Rendering", &settings.esp_box_mode, box_modes, 2, Kind::Option, accent, cl, cr, y, dt);
                                        y += Theme::kRowStep;
                                        const char* box_styles[2] = {"Corner", "Full"};
                                        if (vis(y)) Widgets::dropdown(cdl, animator_, 1, "Box Style", &settings.esp_box_style, box_styles, 2, Kind::Option, accent, cl, cr, y, dt);
                                        y += Theme::kRowStep;
                                        if (vis(y)) Widgets::slider(cdl, 0, "Box Thickness", &settings.esp_box_thickness, 1.0f, 2.5f, 0.5f, "%.1f", accent, cl, cr, y);
                                        y += Theme::kRowStep;
                                        if (vis(y)) Widgets::dropdown(cdl, animator_, 2, "Enemy Box Color", &settings.esp_enemy_box_color, Theme::kColorNames, 8, Kind::Palette, accent, cl, cr, y, dt);
                                        y += Theme::kRowStep;
                                        if (vis(y)) Widgets::dropdown(cdl, animator_, 3, "Team Box Color", &settings.esp_team_box_color, Theme::kColorNames, 8, Kind::Palette, accent, cl, cr, y, dt);
                                        y += Theme::kRowStep;

                                        if (vis(y)) Widgets::slider(cdl, 1, "Bar Width", &settings.esp_bar_width, 2.0f, 5.0f, 0.5f, "%.1f px", accent, cl, cr, y);
                                        y += Theme::kRowStep;

                                        if (vis(y)) Widgets::dropdown(cdl, animator_, 4, "Name Color", &settings.esp_name_color, Theme::kColorNames, 8, Kind::Palette, accent, cl, cr, y, dt);
                                        y += Theme::kRowStep;
                                        if (vis(y)) Widgets::dropdown(cdl, animator_, 5, "Distance Color", &settings.esp_distance_color, Theme::kColorNames, 8, Kind::Palette, accent, cl, cr, y, dt);
                                        y += Theme::kRowStep;

                                        if (vis(y)) Widgets::slider(cdl, 3, "Indicator Size", &settings.esp_indicator_size, 5.0f, 10.0f, 1.0f, "%.0f px", accent, cl, cr, y);
                                        y += Theme::kRowStep;
                                        if (vis(y)) Widgets::dropdown(cdl, animator_, 8, "Enemy Indicator Color", &settings.esp_enemy_indicator_color, Theme::kColorNames, 8, Kind::Palette, accent, cl, cr, y, dt);
                                        y += Theme::kRowStep;
                                        if (vis(y)) Widgets::dropdown(cdl, animator_, 10, "Team Indicator Color", &settings.esp_team_indicator_color, Theme::kColorNames, 8, Kind::Palette, accent, cl, cr, y, dt);
                                    });
                }
            }
            else // SETTINGS (single view, top row aligned with first category icon)
            {
                const float avail_h = (std::min)(body_bot - body_top, max_list_h);
                const float content_h = 1.0f * Theme::kRowStep;
                Widgets::scroll("##SettingsBody", animator_, 4, body_l, body_top, body_w, avail_h, content_h,
                                [&](ImDrawList* cdl, float cl, float cr, float y, float clip_t, float clip_b)
                                {
                                    auto vis = [&](float ry) { return (ry >= clip_t - 0.5f) && ((ry + Theme::kRowStep) <= clip_b + 0.5f); };
                                    const char* themes[3] = {"Blue", "Red", "Pink"};
                                    if (vis(y)) Widgets::dropdown(cdl, animator_, 9, "Menu Theme", &settings.theme_accent, themes, 3, Kind::Accent, accent, cl, cr, y, dt);
                                });
            }

            Widgets::status(dl, context, wp.x, wp.y + ws.y - status_h, status_h);
        }
        ImGui::End();

        const bool can_start_drag = ImGui::IsMouseClicked(ImGuiMouseButton_Left) && !ImGui::IsAnyItemHovered() && !ImGui::IsAnyItemActive();
        context.drag_app_window(can_start_drag);

        ImGui::PopStyleColor(2);
        ImGui::PopStyleVar(3);
    }

} // namespace render
