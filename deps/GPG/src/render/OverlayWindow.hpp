#pragma once

#include "RenderSurface.hpp"
#include "Tracker.hpp"

#include <string_view>
#include <windows.h>

namespace gpg::render
{

    class OverlayWindow
    {
    public:
        OverlayWindow() = default;
        ~OverlayWindow();

        OverlayWindow(const OverlayWindow&) = delete;
        OverlayWindow& operator=(const OverlayWindow&) = delete;
        OverlayWindow(OverlayWindow&&) = delete;
        OverlayWindow& operator=(OverlayWindow&&) = delete;

        bool init(RenderDevice& device, Tracker& tracker, std::string_view title);
        void shutdown();

        bool sync_viewport(Tracker& tracker);
        bool begin_frame();
        void end_frame(bool vsync);

        HWND hwnd() const noexcept
        {
            return m_hwnd;
        }
        bool is_visible() const noexcept;
        int width() const noexcept
        {
            return m_surface.width();
        }
        int height() const noexcept
        {
            return m_surface.height();
        }

    private:
        static LRESULT CALLBACK WndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);

        HWND m_hwnd{nullptr};
        RenderSurface m_surface;
        ViewportRect m_current_vp{};
        bool m_first_frame{true};
        bool m_initialized{false};
    };

} // namespace gpg::render
