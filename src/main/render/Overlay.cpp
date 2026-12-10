#include "main/render/Overlay.hpp"
#include "main/render/Theme.hpp"

#include <algorithm>
#include <cfloat>
#include <cmath>
#include <cstdio>

namespace render
{
    namespace
    {
        void draw_box_2d(ImDrawList* draw, const ImVec2& p_min, const ImVec2& p_max, ImU32 col, float thicc, int style) noexcept
        {
            if (style == 1)
            {
                draw->AddRect(p_min, p_max, col, 0.0f, 0, thicc);
                return;
            }

            const float lw = (p_max.x - p_min.x) * 0.25f;
            const float lh = (p_max.y - p_min.y) * 0.25f;
            auto corner = [&](const ImVec2& p0, const ImVec2& p1, const ImVec2& p2)
            {
                draw->AddLine(p0, p1, col, thicc);
                draw->AddLine(p0, p2, col, thicc);
            };
            corner(p_min, {p_min.x + lw, p_min.y}, {p_min.x, p_min.y + lh});
            corner({p_max.x, p_min.y}, {p_max.x - lw, p_min.y}, {p_max.x, p_min.y + lh});
            corner({p_min.x, p_max.y}, {p_min.x + lw, p_max.y}, {p_min.x, p_max.y - lh});
            corner(p_max, {p_max.x - lw, p_max.y}, {p_max.x, p_max.y - lh});
        }

        void draw_box_3d(ImDrawList* draw, const Vector3 s[8], ImU32 col, float thicc, int style) noexcept
        {
            static constexpr int kEdges[12][2] = {
                {0, 1}, {1, 2}, {2, 3}, {3, 0}, {4, 5}, {5, 6}, {6, 7}, {7, 4}, {0, 4}, {1, 5}, {2, 6}, {3, 7},
            };

            for (const auto& edge : kEdges)
            {
                const ImVec2 p0{s[edge[0]].x, s[edge[0]].y};
                const ImVec2 p1{s[edge[1]].x, s[edge[1]].y};
                if (style == 1)
                {
                    draw->AddLine(p0, p1, col, thicc);
                }
                else
                {
                    const ImVec2 seg1{p0.x + (p1.x - p0.x) * 0.25f, p0.y + (p1.y - p0.y) * 0.25f};
                    const ImVec2 seg2{p1.x - (p1.x - p0.x) * 0.25f, p1.y - (p1.y - p0.y) * 0.25f};
                    draw->AddLine(p0, seg1, col, thicc);
                    draw->AddLine(seg2, p1, col, thicc);
                }
            }
        }

        void draw_outlined_text(ImDrawList* draw, ImFont* font, float font_size, const ImVec2& pos, ImU32 col, const char* text) noexcept
        {
            if (!text || !text[0]) return;
            if (!font) font = ImGui::GetFont();
            const uint8_t alpha = static_cast<uint8_t>((col >> IM_COL32_A_SHIFT) & 0xFF);
            const ImU32 shadow_col = IM_COL32(0, 0, 0, static_cast<uint8_t>(alpha * 0.72f));
            draw->AddText(font, font_size, {pos.x + 1.0f, pos.y + 1.0f}, shadow_col, text);
            draw->AddText(font, font_size, pos, col, text);
        }

        void draw_name(ImDrawList* draw, const char* name, float center_x, float min_y, ImU32 col, float font_size) noexcept
        {
            if (!name || !name[0]) return;
            ImFont* font = ImGui::GetFont();
            const ImVec2 ts = font->CalcTextSizeA(font_size, FLT_MAX, 0.0f, name);
            const float pad = (std::max)(2.5f, font_size * 0.15f);
            const ImVec2 pos(std::round(center_x - ts.x * 0.5f), std::round(min_y - ts.y - pad));
            draw_outlined_text(draw, font, font_size, pos, col, name);
        }

        void draw_distance(ImDrawList* draw, float dist, float center_x, float max_y, ImU32 col, float font_size) noexcept
        {
            char str[32];
            std::snprintf(str, sizeof(str), "%.1fm", dist);
            ImFont* font = ImGui::GetFont();
            const ImVec2 ts = font->CalcTextSizeA(font_size, FLT_MAX, 0.0f, str);
            const float pad = (std::max)(2.5f, font_size * 0.15f);
            const ImVec2 pos(std::round(center_x - ts.x * 0.5f), std::round(max_y + pad));
            draw_outlined_text(draw, font, font_size, pos, col, str);
        }

        void draw_bar_2d(ImDrawList* draw, float left, float right, float top, float bottom, float fraction, ImU32 fill_color) noexcept
        {
            if ((bottom - top) < 4.0f) return;
            const float clamped = std::clamp(fraction, 0.0f, 1.0f);
            draw->AddRectFilled(ImVec2(left - 1.0f, top - 1.0f), ImVec2(right + 1.0f, bottom + 1.0f), IM_COL32(0, 0, 0, 180));
            const float fill_h = clamped * (bottom - top);
            if (fill_h >= 1.0f)
            {
                draw->AddRectFilled(ImVec2(left, bottom - fill_h), ImVec2(right, bottom), fill_color);
            }
            draw->AddRect(ImVec2(left - 1.0f, top - 1.0f), ImVec2(right + 1.0f, bottom + 1.0f), IM_COL32(0, 0, 0, 255));
        }

        void find_side_edges(const Vector3 s[8], ImVec2& bot_left, ImVec2& top_left, ImVec2& bot_right, ImVec2& top_right) noexcept
        {
            int lk = 0;
            int rk = 0;
            float min_mid = 0.5f * (s[0].x + s[4].x);
            float max_mid = min_mid;
            for (int k = 1; k < 4; ++k)
            {
                const float mid = 0.5f * (s[k].x + s[k + 4].x);
                if (mid < min_mid)
                {
                    min_mid = mid;
                    lk = k;
                }
                if (mid > max_mid)
                {
                    max_mid = mid;
                    rk = k;
                }
            }
            bot_left = ImVec2(s[lk].x, s[lk].y);
            top_left = ImVec2(s[lk + 4].x, s[lk + 4].y);
            bot_right = ImVec2(s[rk].x, s[rk].y);
            top_right = ImVec2(s[rk + 4].x, s[rk + 4].y);
        }

        void draw_bar_3d(ImDrawList* draw, const ImVec2& edge_bot, const ImVec2& edge_top, float x_lo_offset, float x_hi_offset, float fraction, ImU32 fill_color) noexcept
        {
            const float edge_len = std::hypot(edge_bot.x - edge_top.x, edge_bot.y - edge_top.y);
            if (edge_len < 4.0f) return;

            const float clamped = std::clamp(fraction, 0.0f, 1.0f);
            const ImVec2 tl(edge_top.x + x_lo_offset, edge_top.y);
            const ImVec2 tr(edge_top.x + x_hi_offset, edge_top.y);
            const ImVec2 br(edge_bot.x + x_hi_offset, edge_bot.y);
            const ImVec2 bl(edge_bot.x + x_lo_offset, edge_bot.y);

            const float pad_y = (edge_top.y <= edge_bot.y) ? 1.0f : -1.0f;
            const ImVec2 tl_b(tl.x - 1.0f, tl.y - pad_y);
            const ImVec2 tr_b(tr.x + 1.0f, tr.y - pad_y);
            const ImVec2 br_b(br.x + 1.0f, br.y + pad_y);
            const ImVec2 bl_b(bl.x - 1.0f, bl.y + pad_y);

            draw->AddQuadFilled(tl_b, tr_b, br_b, bl_b, IM_COL32(0, 0, 0, 180));
            if (edge_len * clamped >= 1.0f)
            {
                const ImVec2 fill_top(edge_bot.x + (edge_top.x - edge_bot.x) * clamped, edge_bot.y + (edge_top.y - edge_bot.y) * clamped);
                const ImVec2 ft_l(fill_top.x + x_lo_offset, fill_top.y);
                const ImVec2 ft_r(fill_top.x + x_hi_offset, fill_top.y);
                draw->AddQuadFilled(ft_l, ft_r, br, bl, fill_color);
            }
            draw->AddQuad(tl_b, tr_b, br_b, bl_b, IM_COL32(0, 0, 0, 255), 1.0f);
        }

        void draw_edge_indicator(ImDrawList* draw, const Vector3& enemy_pos, const model::Camera& camera, const Viewport& viewport, ImU32 col, float radius) noexcept
        {
            const Vector3 diff = enemy_pos - camera.position;
            const float angle = std::atan2(diff.x, diff.z) - camera.yaw;
            const float dir_x = std::sin(angle);
            const float dir_y = -std::cos(angle);

            const float pad = radius + 12.0f;
            const float half_w = (std::max)(1.0f, viewport.width * 0.5f - pad);
            const float half_h = (std::max)(1.0f, viewport.height * 0.5f - pad);

            const float tx = (std::abs(dir_x) > 1e-5f) ? (half_w / std::abs(dir_x)) : FLT_MAX;
            const float ty = (std::abs(dir_y) > 1e-5f) ? (half_h / std::abs(dir_y)) : FLT_MAX;
            const float t = (std::min)(tx, ty);

            const ImVec2 center(viewport.width * 0.5f, viewport.height * 0.5f);
            const ImVec2 pos(center.x + dir_x * t, center.y + dir_y * t);
            draw->AddCircleFilled(pos, radius, col, 24);
        }
    } // namespace

    void Overlay::watermark(ImDrawList* canvas, const model::Settings& settings, const Viewport& viewport) const noexcept
    {
        if (!canvas || viewport.width <= 0.0f || viewport.height <= 0.0f) return;

        constexpr const char* kPart1 = "XING";
        constexpr const char* kPart2 = "ZHE";
        constexpr float font_sz = 22.0f;
        constexpr float margin_x = 18.0f;
        constexpr float margin_y = 14.0f;

        ImFont* bold_font = Theme::font(1);
        const ImVec2 p1_sz = bold_font->CalcTextSizeA(font_sz, FLT_MAX, 0.0f, kPart1);

        const float x1 = margin_x;
        const float x2 = std::round(x1 + p1_sz.x);
        const float y = std::round(viewport.height - margin_y - p1_sz.y);

        const ImU32 shadow_col = IM_COL32(0, 0, 0, 170);
        const ImU32 primary_col = IM_COL32(255, 255, 255, 225);
        const ImU32 accent_col = Theme::alpha(Theme::accent(settings.theme_accent), 0.92f);

        canvas->AddText(bold_font, font_sz, {x1 + 1.0f, y + 1.0f}, shadow_col, kPart1);
        canvas->AddText(bold_font, font_sz, {x1, y}, primary_col, kPart1);
        canvas->AddText(bold_font, font_sz, {x2 + 1.0f, y + 1.0f}, shadow_col, kPart2);
        canvas->AddText(bold_font, font_sz, {x2, y}, accent_col, kPart2);
    }

    void Overlay::reticle(ImDrawList* canvas, const model::Settings& settings, const Viewport& viewport) const noexcept
    {
        if (!canvas || !settings.aim_enabled || !settings.aim_fov_circle) return;
        if (viewport.width <= 0.0f || viewport.height <= 0.0f) return;

        const ImVec2 center(viewport.width * 0.5f, viewport.height * 0.5f);
        const ImU32 col = Theme::color(settings.aim_fov_color, IM_COL32(255, 255, 255, 255));
        canvas->AddCircle(center, settings.aim_fov_radius, col, 64, 1.2f);
    }

    void Overlay::draw(ImDrawList* canvas, const model::Snapshot& snapshot, const model::Settings& settings, const Viewport& viewport) const noexcept
    {
        if (!canvas || !settings.any_esp_active()) return;

        const ImU32 enemy_box_col = Theme::color(settings.esp_enemy_box_color, IM_COL32(255, 60, 60, 255));
        const ImU32 team_box_col = Theme::color(settings.esp_team_box_color, IM_COL32(60, 240, 90, 255));
        const ImU32 name_col = Theme::color(settings.esp_name_color, IM_COL32(255, 255, 255, 255));
        const ImU32 dist_col = Theme::color(settings.esp_distance_color, IM_COL32(255, 255, 255, 255));
        const ImU32 enemy_ind_col = Theme::color(settings.esp_enemy_indicator_color, IM_COL32(255, 60, 60, 255));
        const ImU32 team_ind_col = Theme::color(settings.esp_team_indicator_color, IM_COL32(60, 240, 90, 255));

        for (const auto& actor : snapshot.actors)
        {
            if (settings.esp_team_filter && actor.friendly) continue;

            const float dist = actor.root.Distance(snapshot.origin);
            const ImU32 entity_box_col = actor.friendly ? team_box_col : enemy_box_col;
            const ImU32 ind_col = actor.friendly ? team_ind_col : enemy_ind_col;

            auto onscreen = [&](const Vector3& wpos) -> bool
            {
                Vector3 sp{};
                return projector_.project(snapshot.camera.view, wpos, viewport, sp) && sp.z > 0.05f && sp.x >= 0.0f && sp.x <= viewport.width && sp.y >= 0.0f && sp.y <= viewport.height;
            };

            const bool head_vis = onscreen(actor.head);
            const bool root_vis = !head_vis && onscreen(actor.root);
            if (!head_vis && !root_vis)
            {
                if (settings.esp_offscreen)
                {
                    draw_edge_indicator(canvas, actor.head, snapshot.camera, viewport, ind_col, settings.esp_indicator_size);
                }
                continue;
            }

            const Bounds box = projector_.bounds(actor.head, actor.root, actor.rotation, snapshot.camera.view, viewport);
            if (!box.visible)
            {
                if (settings.esp_offscreen)
                {
                    draw_edge_indicator(canvas, actor.head, snapshot.camera, viewport, ind_col, settings.esp_indicator_size);
                }
                continue;
            }

            const bool use_3d = (settings.esp_box_mode == 1) && box.volumetric;
            if (settings.esp_boxes)
            {
                if (use_3d)
                {
                    draw_box_3d(canvas, box.corners, entity_box_col, settings.esp_box_thickness, settings.esp_box_style);
                }
                else
                {
                    draw_box_2d(canvas, ImVec2(box.min_x, box.min_y), ImVec2(box.max_x, box.max_y), entity_box_col, settings.esp_box_thickness, settings.esp_box_style);
                }
            }

            const float font_sz = Theme::font_scale(dist, viewport.scale);

            if (actor.vitals)
            {
                const float bar_w = settings.esp_bar_width;
                const float h_frac = static_cast<float>(actor.health) / 100.0f;
                const ImU32 hp_col = Theme::health(h_frac);

                if (use_3d)
                {
                    ImVec2 bot_l{}, top_l{}, bot_r{}, top_r{};
                    find_side_edges(box.corners, bot_l, top_l, bot_r, top_r);

                    if (settings.esp_health)
                    {
                        draw_bar_3d(canvas, bot_l, top_l, -(3.0f + bar_w), -3.0f, h_frac, hp_col);
                    }

                    if (settings.esp_armor)
                    {
                        if (actor.kevlar > 0)
                        {
                            const float k_frac = static_cast<float>(actor.kevlar) / 100.0f;
                            draw_bar_3d(canvas, bot_r, top_r, 3.0f, 3.0f + bar_w, k_frac, IM_COL32(102, 177, 255, 255));
                        }

                        if (actor.helmet > 0)
                        {
                            const float hm_lo = (actor.kevlar > 0) ? (3.0f + bar_w + 3.0f) : 3.0f;
                            const ImVec2 hm_top(bot_r.x + (top_r.x - bot_r.x) * 0.5f, bot_r.y + (top_r.y - bot_r.y) * 0.5f);
                            const float hm_frac = static_cast<float>(actor.helmet) / 50.0f;
                            draw_bar_3d(canvas, bot_r, hm_top, hm_lo, hm_lo + bar_w, hm_frac, IM_COL32(255, 255, 255, 255));
                        }
                    }
                }
                else
                {
                    const float bar_top = std::round(box.min_y);
                    const float bar_bottom = std::round(box.max_y);
                    if (settings.esp_health)
                    {
                        const float h_right = std::round(box.min_x - 3.0f);
                        const float h_left = h_right - bar_w;
                        draw_bar_2d(canvas, h_left, h_right, bar_top, bar_bottom, h_frac, hp_col);
                    }

                    if (settings.esp_armor)
                    {
                        const float k_left = std::round(box.max_x + 3.0f);
                        const float k_right = k_left + bar_w;
                        if (actor.kevlar > 0)
                        {
                            const float k_frac = static_cast<float>(actor.kevlar) / 100.0f;
                            draw_bar_2d(canvas, k_left, k_right, bar_top, bar_bottom, k_frac, IM_COL32(102, 177, 255, 255));
                        }

                        if (actor.helmet > 0)
                        {
                            const float hm_left = (actor.kevlar > 0 ? k_right : std::round(box.max_x)) + 3.0f;
                            const float hm_right = hm_left + bar_w;
                            const float hm_top = std::round(bar_bottom - (bar_bottom - bar_top) * 0.5f);
                            const float hm_frac = static_cast<float>(actor.helmet) / 50.0f;
                            draw_bar_2d(canvas, hm_left, hm_right, hm_top, bar_bottom, hm_frac, IM_COL32(255, 255, 255, 255));
                        }
                    }
                }
            }

            if (settings.esp_names && !actor.name.empty())
            {
                const float nx = use_3d ? box.top.x : (box.min_x + box.max_x) * 0.5f;
                const float ny = use_3d ? box.top.y : box.min_y;
                draw_name(canvas, actor.name.c_str(), nx, ny, name_col, font_sz);
            }

            if (settings.esp_distance && dist > 0.0f)
            {
                const float dx = use_3d ? box.bottom.x : (box.min_x + box.max_x) * 0.5f;
                const float dy = use_3d ? box.bottom.y : box.max_y;
                draw_distance(canvas, dist, dx, dy, dist_col, font_sz);
            }
        }
    }

} // namespace render
