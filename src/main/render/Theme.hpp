#pragma once

#include <algorithm>
#include <cmath>
#include <imgui.h>

namespace render
{

    namespace icons
    {
        inline constexpr const char* minimize = "\xEE\xA4\xA1"; // U+E921
        inline constexpr const char* close = "\xEE\xA2\xBB";    // U+E8BB
        inline constexpr const char* target = "\xEF\x89\xB2";   // U+F272
        inline constexpr const char* eye = "\xEE\x9E\xB3";      // U+E7B3
        inline constexpr const char* gear = "\xEE\x9C\x93";     // U+E713
    } // namespace icons

    struct Theme
    {
        static constexpr ImU32 kWindowBg = IM_COL32(10, 10, 10, 245);
        static constexpr ImU32 kSidebarBg = IM_COL32(15, 15, 15, 220);
        static constexpr ImU32 kHeaderBg = IM_COL32(20, 20, 20, 255);
        static constexpr ImU32 kStatusBg = IM_COL32(15, 15, 15, 255);
        static constexpr ImU32 kTrackBg = IM_COL32(25, 25, 25, 255);
        static constexpr ImU32 kButtonBg = IM_COL32(45, 45, 45, 255);
        static constexpr ImU32 kBorderLine = IM_COL32(255, 255, 255, 20);
        static constexpr ImU32 kBorderOuter = IM_COL32(255, 255, 255, 45);
        static constexpr ImU32 kTextPrimary = IM_COL32(255, 255, 255, 255);
        static constexpr ImU32 kTextSecondary = IM_COL32(180, 180, 180, 255);
        static constexpr ImU32 kTextMuted = IM_COL32(130, 130, 130, 255);

        static constexpr float kRowStep = 40.0f;
        static constexpr float kMaxVisibleRows = 7.0f;
        static constexpr float kRailSlotSize = 40.0f;
        static constexpr float kRailSlotPitch = 48.0f;

        static constexpr const char* kColorNames[8] = {
            "White", "Red", "Green", "Blue", "Yellow", "Cyan", "Orange", "Purple",
        };

        static ImU32 color(int idx, ImU32 fallback = IM_COL32(255, 60, 60, 255)) noexcept
        {
            static constexpr ImU32 kPalette[8] = {
                IM_COL32(255, 255, 255, 255), // White
                IM_COL32(255, 60, 60, 255),   // Red
                IM_COL32(60, 240, 90, 255),   // Green
                IM_COL32(70, 150, 255, 255),  // Blue
                IM_COL32(255, 220, 50, 255),  // Yellow
                IM_COL32(50, 230, 240, 255),  // Cyan
                IM_COL32(255, 140, 40, 255),  // Orange
                IM_COL32(210, 80, 255, 255),  // Purple
            };
            if (idx >= 0 && idx < 8)
            {
                return kPalette[idx];
            }
            return fallback;
        }

        static ImU32 accent(int index) noexcept
        {
            static constexpr ImU32 kPalette[3] = {
                IM_COL32(0, 150, 255, 255), // Blue
                IM_COL32(255, 68, 68, 255), // Red
                IM_COL32(255, 0, 180, 255), // Pink
            };
            return kPalette[std::clamp(index, 0, 2)];
        }

        static ImU32 alpha(ImU32 col, float a) noexcept
        {
            ImVec4 c = ImGui::ColorConvertU32ToFloat4(col);
            c.w *= std::clamp(a, 0.0f, 1.0f);
            return ImGui::ColorConvertFloat4ToU32(c);
        }

        static ImU32 blend(ImU32 a, ImU32 b, float t) noexcept
        {
            const float f = std::clamp(t, 0.0f, 1.0f);
            const ImVec4 ca = ImGui::ColorConvertU32ToFloat4(a);
            const ImVec4 cb = ImGui::ColorConvertU32ToFloat4(b);
            return ImGui::ColorConvertFloat4ToU32({
                ca.x + (cb.x - ca.x) * f,
                ca.y + (cb.y - ca.y) * f,
                ca.z + (cb.z - ca.z) * f,
                ca.w + (cb.w - ca.w) * f,
            });
        }

        static ImU32 health(float fraction) noexcept
        {
            const float f = std::clamp(fraction, 0.0f, 1.0f);
            int r = 0, g = 0, b = 45;
            if (f < 0.5f)
            {
                const float t = f * 2.0f;
                r = 245;
                g = static_cast<int>(65 + t * 165);
            }
            else
            {
                const float t = (f - 0.5f) * 2.0f;
                r = static_cast<int>(245 - t * 141);
                g = static_cast<int>(230 - t * 11);
                b = static_cast<int>(45 + t * 79);
            }
            return IM_COL32(r, g, b, 255);
        }

        static float font_scale(float distance, float screen_scale) noexcept
        {
            constexpr float max_sz = 20.0f;
            constexpr float min_sz = 11.5f;
            constexpr float near_dist = 5.0f;
            constexpr float far_dist = 75.0f;

            const float t = std::clamp((distance - near_dist) / (far_dist - near_dist), 0.0f, 1.0f);
            const float smooth_t = t * t * (3.0f - 2.0f * t);
            return (std::max)(10.5f, (max_sz - smooth_t * (max_sz - min_sz)) * screen_scale);
        }

        static ImFont* font(int slot) noexcept
        {
            const ImGuiIO& io = ImGui::GetIO();
            if (slot >= 0 && slot < io.Fonts->Fonts.Size)
            {
                return io.Fonts->Fonts[slot];
            }
            return ImGui::GetFont();
        }

        static float ink_y(ImFont* f, float size, ImWchar ch, float target_mid_y) noexcept
        {
            if (f)
            {
                if (ImFontBaked* baked = f->GetFontBaked(size))
                {
                    if (const ImFontGlyph* g = baked->FindGlyphNoFallback(ch))
                    {
                        return std::round(target_mid_y - 0.5f * (g->Y0 + g->Y1));
                    }
                }
            }
            return std::round(target_mid_y - size * 0.5f);
        }
    };

} // namespace render
