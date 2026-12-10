#include "Tracker.hpp"

#include <tlhelp32.h>

namespace gpg::render
{

    static void ensure_desktop_access()
    {
        static bool s_done = false;
        if (s_done) return;

        HWINSTA hwinsta = OpenWindowStationW(L"WinSta0", FALSE, GENERIC_ALL);
        if (hwinsta)
        {
            SetProcessWindowStation(hwinsta);
            CloseWindowStation(hwinsta);
        }
        HDESK hdesk = OpenDesktopW(L"default", 0, FALSE, GENERIC_ALL);
        if (hdesk)
        {
            SetThreadDesktop(hdesk);
            CloseDesktop(hdesk);
        }
        s_done = true;
    }

    struct SearchContext
    {
        DWORD target_pid{0};
        HWND found_top{nullptr};
        HWND found_sub{nullptr};
    };

    static BOOL CALLBACK EnumWindowsCallback(HWND hwnd, LPARAM lParam)
    {
        auto* ctx = reinterpret_cast<SearchContext*>(lParam);

        DWORD pid = 0;
        GetWindowThreadProcessId(hwnd, &pid);

        if (ctx->target_pid != 0 && pid != ctx->target_pid)
        {
            return TRUE;
        }

        wchar_t class_name[256]{};
        GetClassNameW(hwnd, class_name, 256);

        // Look for top-level CROSVM window (e.g. "CROSVM_1")
        if (wcsncmp(class_name, L"CROSVM_", 7) == 0)
        {
            RECT wr{};
            GetWindowRect(hwnd, &wr);
            if ((wr.right - wr.left) > 200 && (wr.bottom - wr.top) > 200)
            {
                ctx->found_top = hwnd;

                // Enumerate children to find "subWin"
                EnumChildWindows(
                    hwnd,
                    [](HWND child, LPARAM l) -> BOOL
                    {
                        auto* inner_ctx = reinterpret_cast<SearchContext*>(l);
                        wchar_t child_class[256]{};
                        GetClassNameW(child, child_class, 256);

                        if (wcscmp(child_class, L"subWin") == 0)
                        {
                            inner_ctx->found_sub = child;
                            return FALSE; // Stop child search
                        }
                        return TRUE;
                    },
                    reinterpret_cast<LPARAM>(ctx));

                if (ctx->found_sub)
                {
                    return FALSE; // Stop top window search
                }
            }
        }

        return TRUE;
    }

    bool Tracker::find_target(DWORD pid)
    {
        ensure_desktop_access();

        m_last_search_time = std::chrono::steady_clock::now();
        m_target_pid = pid;
        m_top_hwnd = nullptr;
        m_sub_hwnd = nullptr;

        SearchContext ctx{pid, nullptr, nullptr};
        EnumWindows(EnumWindowsCallback, reinterpret_cast<LPARAM>(&ctx));

        // If not found by specific PID, scan any crosvm process
        if (!ctx.found_sub && pid != 0)
        {
            ctx.target_pid = 0;
            EnumWindows(EnumWindowsCallback, reinterpret_cast<LPARAM>(&ctx));
        }

        if (ctx.found_sub)
        {
            m_top_hwnd = ctx.found_top;
            m_sub_hwnd = ctx.found_sub;
            GetWindowThreadProcessId(m_top_hwnd, &m_target_pid);
            return true;
        }

        return false;
    }

    ViewportRect Tracker::update_viewport()
    {
        auto now = std::chrono::steady_clock::now();

        // 1. Check if window handles are still valid (rate-limit search when closed to avoid CPU spikes)
        if (!m_top_hwnd || !m_sub_hwnd || !IsWindow(m_top_hwnd) || !IsWindow(m_sub_hwnd))
        {
            if ((now - m_last_search_time) >= std::chrono::milliseconds(250))
            {
                m_last_search_time = now;
                find_target(m_target_pid);
            }

            if (!is_valid())
            {
                m_last_rect = {0, 0, 0, 0, false, false, WindowState::Closed};
                return m_last_rect;
            }
        }

        // 2. Check Minimized state via IsIconic and GetWindowPlacement
        WINDOWPLACEMENT wp{};
        wp.length = sizeof(WINDOWPLACEMENT);
        GetWindowPlacement(m_top_hwnd, &wp);

        bool is_min = IsIconic(m_top_hwnd) || (wp.showCmd == SW_SHOWMINIMIZED);
        if (is_min)
        {
            m_last_rect = {0, 0, 0, 0, false, false, WindowState::Minimized};
            return m_last_rect;
        }

        // 3. Check Visibility state (top-level crosvm window)
        if (!IsWindowVisible(m_top_hwnd))
        {
            m_last_rect = {0, 0, 0, 0, false, false, WindowState::Hidden};
            return m_last_rect;
        }

        // 4. Query client rectangle of subWin
        RECT cr{};
        if (!GetClientRect(m_sub_hwnd, &cr))
        {
            m_last_rect = {0, 0, 0, 0, false, false, WindowState::Closed};
            return m_last_rect;
        }

        POINT pt{0, 0};
        if (!ClientToScreen(m_sub_hwnd, &pt))
        {
            m_last_rect = {0, 0, 0, 0, false, false, WindowState::Closed};
            return m_last_rect;
        }

        int w = cr.right - cr.left;
        int h = cr.bottom - cr.top;

        // Off-screen check for minimized / virtual desktops
        if (pt.x <= -30000 || pt.y <= -30000 || w <= 0 || h <= 0)
        {
            m_last_rect = {0, 0, 0, 0, false, false, WindowState::Minimized};
            return m_last_rect;
        }

        // 5. Determine Normal vs Maximized/Fullscreen
        bool is_max = IsZoomed(m_top_hwnd) || (wp.showCmd == SW_SHOWMAXIMIZED);

        ViewportRect vp;
        vp.x = pt.x;
        vp.y = pt.y;
        vp.width = w;
        vp.height = h;
        vp.is_valid = true;
        vp.is_visible = true;
        vp.state = is_max ? WindowState::Maximized : WindowState::Normal;

        m_last_rect = vp;
        return vp;
    }

    bool Tracker::is_focused() const noexcept
    {
        if (!is_valid() || IsIconic(m_top_hwnd) || !IsWindowVisible(m_top_hwnd))
        {
            return false;
        }

        HWND fg = GetForegroundWindow();
        if (!fg) return false;
        if (fg == m_top_hwnd || fg == m_sub_hwnd || IsChild(m_top_hwnd, fg))
        {
            return true;
        }

        DWORD fg_pid = 0;
        GetWindowThreadProcessId(fg, &fg_pid);
        return (m_target_pid != 0 && fg_pid == m_target_pid);
    }

} // namespace gpg::render
