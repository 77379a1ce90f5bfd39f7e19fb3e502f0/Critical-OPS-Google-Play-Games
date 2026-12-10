#include "OverlayWindow.hpp"

#include <dwmapi.h>
#include <string>

namespace gpg::render
{

    OverlayWindow::~OverlayWindow()
    {
        shutdown();
    }

    bool OverlayWindow::is_visible() const noexcept
    {
        return m_hwnd != nullptr && IsWindowVisible(m_hwnd) && m_current_vp.is_visible;
    }

    bool OverlayWindow::init(RenderDevice& device, Tracker& tracker, std::string_view title)
    {
        if (m_initialized) return true;
        if (!device.is_initialized()) return false;

        m_current_vp = tracker.update_viewport();

        WNDCLASSEXW wc{};
        wc.cbSize = sizeof(WNDCLASSEXW);
        wc.style = CS_HREDRAW | CS_VREDRAW;
        wc.lpfnWndProc = WndProc;
        wc.hInstance = GetModuleHandleW(nullptr);
        wc.lpszClassName = L"GPG_OverlayWindow_Class";
        RegisterClassExW(&wc);

        const int initial_w = (m_current_vp.is_valid && m_current_vp.width > 0) ? m_current_vp.width : 800;
        const int initial_h = (m_current_vp.is_valid && m_current_vp.height > 0) ? m_current_vp.height : 600;
        const int initial_x = m_current_vp.is_valid ? m_current_vp.x : 0;
        const int initial_y = m_current_vp.is_valid ? m_current_vp.y : 0;

        const std::wstring wtitle(title.begin(), title.end());
        m_hwnd = CreateWindowExW(WS_EX_TRANSPARENT | WS_EX_LAYERED | WS_EX_TOOLWINDOW | WS_EX_TOPMOST, wc.lpszClassName, wtitle.c_str(), WS_POPUP, initial_x, initial_y, initial_w, initial_h, nullptr, nullptr, wc.hInstance, this);
        if (!m_hwnd) return false;

        MARGINS margins = {-1, -1, -1, -1};
        DwmExtendFrameIntoClientArea(m_hwnd, &margins);
        SetLayeredWindowAttributes(m_hwnd, 0, 255, LWA_ALPHA);

        if (!m_surface.init(device, m_hwnd, initial_w, initial_h))
        {
            shutdown();
            return false;
        }

        if (m_current_vp.is_visible && m_current_vp.width > 0 && m_current_vp.height > 0)
        {
            ShowWindow(m_hwnd, SW_SHOWNOACTIVATE);
            SetWindowPos(m_hwnd, HWND_TOPMOST, initial_x, initial_y, initial_w, initial_h, SWP_NOACTIVATE | SWP_SHOWWINDOW);
        }
        UpdateWindow(m_hwnd);

        m_initialized = true;
        return true;
    }

    bool OverlayWindow::sync_viewport(Tracker& tracker)
    {
        if (!m_initialized || !m_hwnd) return false;

        ViewportRect new_vp = tracker.update_viewport();
        if (!new_vp.is_visible || new_vp.width <= 0 || new_vp.height <= 0)
        {
            m_current_vp = new_vp;
            if (IsWindowVisible(m_hwnd))
            {
                ShowWindow(m_hwnd, SW_HIDE);
            }
            return false;
        }

        HWND fg = GetForegroundWindow();
        HWND crosvm_top = tracker.top_hwnd();

        DWORD fg_pid = 0;
        GetWindowThreadProcessId(fg, &fg_pid);
        DWORD top_pid = 0;
        if (crosvm_top)
        {
            GetWindowThreadProcessId(crosvm_top, &top_pid);
        }
        const DWORD target_pid = tracker.target_pid();

        const bool crosvm_is_fg = (fg == crosvm_top) || (fg == m_hwnd) || (crosvm_top && IsChild(crosvm_top, fg)) || (top_pid != 0 && fg_pid == top_pid) || (target_pid != 0 && fg_pid == target_pid);

        bool crosvm_is_topmost = false;
        if (crosvm_top)
        {
            LONG_PTR ex_style = GetWindowLongPtrW(crosvm_top, GWL_EXSTYLE);
            crosvm_is_topmost = (ex_style & WS_EX_TOPMOST) != 0;
        }

        HWND insert_after = HWND_TOPMOST;
        bool already_positioned_above_target = false;
        if (!crosvm_is_fg && !crosvm_is_topmost && crosvm_top)
        {
            const bool overlay_is_topmost = (GetWindowLongPtrW(m_hwnd, GWL_EXSTYLE) & WS_EX_TOPMOST) != 0;
            if (overlay_is_topmost)
            {
                SetWindowPos(m_hwnd, HWND_NOTOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
            }

            HWND immediate_prev = GetWindow(crosvm_top, GW_HWNDPREV);
            already_positioned_above_target = (immediate_prev == m_hwnd) && !overlay_is_topmost;

            // Walk upward past our own overlay (and any topmost windows) to find the nearest non-topmost window above crosvm_top
            HWND prev = immediate_prev;
            while (prev && (prev == m_hwnd || (GetWindowLongPtrW(prev, GWL_EXSTYLE) & WS_EX_TOPMOST) != 0))
            {
                prev = GetWindow(prev, GW_HWNDPREV);
            }
            insert_after = prev ? prev : HWND_TOP;
        }

        const bool size_changed = (new_vp.width != m_current_vp.width || new_vp.height != m_current_vp.height);
        const bool pos_changed = (new_vp.x != m_current_vp.x || new_vp.y != m_current_vp.y);
        const bool was_hidden = !IsWindowVisible(m_hwnd);

        m_current_vp = new_vp;

        if (m_first_frame || size_changed)
        {
            SetWindowPos(m_hwnd, insert_after, m_current_vp.x, m_current_vp.y, m_current_vp.width, m_current_vp.height, SWP_NOACTIVATE | SWP_SHOWWINDOW);
            m_surface.resize(m_current_vp.width, m_current_vp.height);
            m_first_frame = false;
        }
        else if (pos_changed || was_hidden)
        {
            SetWindowPos(m_hwnd, insert_after, m_current_vp.x, m_current_vp.y, m_current_vp.width, m_current_vp.height, SWP_NOACTIVATE | SWP_SHOWWINDOW);
        }
        else if (!already_positioned_above_target)
        {
            SetWindowPos(m_hwnd, insert_after, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
        }

        return true;
    }

    bool OverlayWindow::begin_frame()
    {
        if (!m_initialized || !m_current_vp.is_visible) return false;
        constexpr float clear_transparent[4] = {0.0f, 0.0f, 0.0f, 0.0f};
        return m_surface.begin_frame(clear_transparent);
    }

    void OverlayWindow::end_frame(bool vsync)
    {
        if (!m_initialized) return;
        m_surface.end_frame(vsync);
    }

    void OverlayWindow::shutdown()
    {
        m_initialized = false;
        m_surface.shutdown();

        if (m_hwnd)
        {
            SetWindowLongPtrW(m_hwnd, GWLP_USERDATA, 0);
            DestroyWindow(m_hwnd);
            UnregisterClassW(L"GPG_OverlayWindow_Class", GetModuleHandleW(nullptr));
            m_hwnd = nullptr;
        }
    }

    LRESULT CALLBACK OverlayWindow::WndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam)
    {
        if (msg == WM_NCCREATE)
        {
            auto* cs = reinterpret_cast<CREATESTRUCTW*>(lParam);
            SetWindowLongPtrW(hWnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(cs->lpCreateParams));
        }

        auto* self = reinterpret_cast<OverlayWindow*>(GetWindowLongPtrW(hWnd, GWLP_USERDATA));
        if (self)
        {
            LRESULT res = 0;
            if (self->m_surface.handle_wndproc(hWnd, msg, wParam, lParam, res))
            {
                return res;
            }
        }

        return DefWindowProcW(hWnd, msg, wParam, lParam);
    }

} // namespace gpg::render
