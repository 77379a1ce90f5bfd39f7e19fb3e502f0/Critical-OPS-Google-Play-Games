#pragma once

#include "gpg/Types.hpp"

#include <chrono>
#include <windows.h>

namespace gpg::render
{

    class Tracker
    {
    public:
        Tracker() = default;
        ~Tracker() = default;

        bool find_target(DWORD pid = 0);
        ViewportRect update_viewport();

        bool is_valid() const noexcept
        {
            return m_top_hwnd != nullptr && m_sub_hwnd != nullptr && IsWindow(m_top_hwnd) && IsWindow(m_sub_hwnd);
        }
        bool is_focused() const noexcept;

        HWND top_hwnd() const noexcept
        {
            return m_top_hwnd;
        }
        HWND sub_hwnd() const noexcept
        {
            return m_sub_hwnd;
        }
        DWORD target_pid() const noexcept
        {
            return m_target_pid;
        }
        const ViewportRect& viewport() const noexcept
        {
            return m_last_rect;
        }

    private:
        HWND m_top_hwnd{nullptr};
        HWND m_sub_hwnd{nullptr};
        DWORD m_target_pid{0};
        ViewportRect m_last_rect{};
        std::chrono::steady_clock::time_point m_last_search_time{};
    };

} // namespace gpg::render
