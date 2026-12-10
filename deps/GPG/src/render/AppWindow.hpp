#pragma once

#include "RenderSurface.hpp"

#include <string_view>
#include <windows.h>

namespace gpg::render
{

    class AppWindow
    {
    public:
        AppWindow() = default;
        ~AppWindow();

        AppWindow(const AppWindow&) = delete;
        AppWindow& operator=(const AppWindow&) = delete;
        AppWindow(AppWindow&&) = delete;
        AppWindow& operator=(AppWindow&&) = delete;

        bool init(RenderDevice& device, std::string_view title, int width, int height, const float clear_rgba[4], bool borderless = true);
        void shutdown();

        void set_clear_color(const float clear_rgba[4]) noexcept;
        void minimize() noexcept;
        void drag_with_cursor(bool active) noexcept;

        bool begin_frame();
        void end_frame(bool vsync);

        HWND hwnd() const noexcept
        {
            return m_hwnd;
        }
        bool is_borderless() const noexcept
        {
            return m_borderless;
        }
        bool is_visible() const noexcept;
        bool is_focused() const noexcept;
        bool close_requested() const noexcept
        {
            return m_close_requested;
        }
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
        LRESULT handle_message(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);

        HWND m_hwnd{nullptr};
        RenderSurface m_surface;
        float m_clear_color[4]{0.08f, 0.09f, 0.11f, 1.0f};
        POINT m_drag_cursor_start{};
        POINT m_drag_win_start{};
        bool m_dragging{false};
        bool m_borderless{true};
        bool m_close_requested{false};
        bool m_focused{false};
        bool m_initialized{false};
    };

} // namespace gpg::render
