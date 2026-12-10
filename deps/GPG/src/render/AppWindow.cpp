#include "AppWindow.hpp"

#include <algorithm>
#include <dwmapi.h>
#include <string>

namespace gpg::render
{

    static std::wstring utf8_to_wide(std::string_view text)
    {
        if (text.empty()) return {};
        int needed = MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), nullptr, 0);
        if (needed <= 0) return std::wstring(text.begin(), text.end());
        std::wstring wide(static_cast<size_t>(needed), L'\0');
        MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), wide.data(), needed);
        return wide;
    }

    AppWindow::~AppWindow()
    {
        shutdown();
    }

    bool AppWindow::is_visible() const noexcept
    {
        return m_hwnd != nullptr && IsWindowVisible(m_hwnd) && !IsIconic(m_hwnd);
    }

    bool AppWindow::is_focused() const noexcept
    {
        return m_hwnd != nullptr && (m_focused || GetForegroundWindow() == m_hwnd);
    }

    void AppWindow::set_clear_color(const float clear_rgba[4]) noexcept
    {
        for (int i = 0; i < 4; ++i)
        {
            m_clear_color[i] = clear_rgba[i];
        }
    }

    void AppWindow::minimize() noexcept
    {
        if (m_hwnd)
        {
            ShowWindow(m_hwnd, SW_MINIMIZE);
        }
    }

    void AppWindow::drag_with_cursor(bool start_drag) noexcept
    {
        const bool lbutton_down = (GetAsyncKeyState(VK_LBUTTON) & 0x8000) != 0;
        if (!m_hwnd || !lbutton_down)
        {
            m_dragging = false;
            return;
        }

        POINT cur{};
        if (!GetCursorPos(&cur)) return;

        if (!m_dragging)
        {
            if (!start_drag) return;
            RECT wr{};
            if (!GetWindowRect(m_hwnd, &wr)) return;
            m_drag_cursor_start = cur;
            m_drag_win_start = {wr.left, wr.top};
            m_dragging = true;
            return;
        }

        const int nx = m_drag_win_start.x + (cur.x - m_drag_cursor_start.x);
        const int ny = m_drag_win_start.y + (cur.y - m_drag_cursor_start.y);
        SetWindowPos(m_hwnd, nullptr, nx, ny, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
    }

    bool AppWindow::init(RenderDevice& device, std::string_view title, int width, int height, const float clear_rgba[4], bool borderless)
    {
        if (m_initialized) return true;
        if (!device.is_initialized()) return false;

        m_borderless = borderless;
        if (borderless)
        {
            constexpr float transparent[4] = {0.0f, 0.0f, 0.0f, 0.0f};
            set_clear_color(transparent);
        }
        else
        {
            set_clear_color(clear_rgba);
        }

        const int client_w = (std::max)(width, 320);
        const int client_h = (std::max)(height, 240);

        WNDCLASSEXW wc{};
        wc.cbSize = sizeof(WNDCLASSEXW);
        wc.style = CS_HREDRAW | CS_VREDRAW;
        wc.lpfnWndProc = WndProc;
        wc.hInstance = GetModuleHandleW(nullptr);
        wc.hIcon = static_cast<HICON>(LoadImageW(wc.hInstance, MAKEINTRESOURCEW(1), IMAGE_ICON, GetSystemMetrics(SM_CXICON), GetSystemMetrics(SM_CYICON), LR_DEFAULTCOLOR));
        wc.hIconSm = static_cast<HICON>(LoadImageW(wc.hInstance, MAKEINTRESOURCEW(1), IMAGE_ICON, GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), LR_DEFAULTCOLOR));
        wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        wc.lpszClassName = L"GPG_AppWindow_Class";
        RegisterClassExW(&wc);

        const DWORD style = borderless ? WS_POPUP : WS_OVERLAPPEDWINDOW;
        const DWORD ex_style = borderless ? (WS_EX_APPWINDOW | WS_EX_LAYERED) : 0;
        RECT rect{0, 0, client_w, client_h};
        AdjustWindowRectEx(&rect, style, FALSE, ex_style);

        const int win_w = rect.right - rect.left;
        const int win_h = rect.bottom - rect.top;
        const int pos_x = (std::max)(0, (GetSystemMetrics(SM_CXSCREEN) - win_w) / 2);
        const int pos_y = (std::max)(0, (GetSystemMetrics(SM_CYSCREEN) - win_h) / 2);

        const std::wstring wtitle = utf8_to_wide(title.empty() ? "Xingzhe-PC" : title);
        m_hwnd = CreateWindowExW(ex_style, wc.lpszClassName, wtitle.c_str(), style, pos_x, pos_y, win_w, win_h, nullptr, nullptr, wc.hInstance, this);
        if (!m_hwnd) return false;

        if (borderless)
        {
            MARGINS margins = {-1, -1, -1, -1};
            DwmExtendFrameIntoClientArea(m_hwnd, &margins);
            SetLayeredWindowAttributes(m_hwnd, 0, 255, LWA_ALPHA);
        }

        if (!m_surface.init(device, m_hwnd, client_w, client_h))
        {
            shutdown();
            return false;
        }

        ShowWindow(m_hwnd, SW_SHOWDEFAULT);
        UpdateWindow(m_hwnd);
        m_focused = (GetForegroundWindow() == m_hwnd);
        m_initialized = true;
        return true;
    }

    bool AppWindow::begin_frame()
    {
        if (!m_initialized || !m_hwnd || m_close_requested || IsIconic(m_hwnd) || !IsWindowVisible(m_hwnd))
        {
            return false;
        }

        RECT cr{};
        if (GetClientRect(m_hwnd, &cr))
        {
            const int cw = cr.right - cr.left;
            const int ch = cr.bottom - cr.top;
            if (cw <= 0 || ch <= 0) return false;
            m_surface.resize(cw, ch);
        }

        return m_surface.begin_frame(m_clear_color);
    }

    void AppWindow::end_frame(bool vsync)
    {
        if (!m_initialized) return;
        m_surface.end_frame(vsync);
    }

    void AppWindow::shutdown()
    {
        m_initialized = false;
        m_surface.shutdown();

        if (m_hwnd)
        {
            SetWindowLongPtrW(m_hwnd, GWLP_USERDATA, 0);
            DestroyWindow(m_hwnd);
            UnregisterClassW(L"GPG_AppWindow_Class", GetModuleHandleW(nullptr));
            m_hwnd = nullptr;
        }
    }

    LRESULT CALLBACK AppWindow::WndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam)
    {
        if (msg == WM_NCCREATE)
        {
            auto* cs = reinterpret_cast<CREATESTRUCTW*>(lParam);
            SetWindowLongPtrW(hWnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(cs->lpCreateParams));
        }

        auto* self = reinterpret_cast<AppWindow*>(GetWindowLongPtrW(hWnd, GWLP_USERDATA));
        if (self)
        {
            return self->handle_message(hWnd, msg, wParam, lParam);
        }
        return DefWindowProcW(hWnd, msg, wParam, lParam);
    }

    LRESULT AppWindow::handle_message(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam)
    {
        LRESULT imgui_res = 0;
        if (m_surface.handle_wndproc(hWnd, msg, wParam, lParam, imgui_res))
        {
            return imgui_res;
        }

        switch (msg)
        {
        case WM_SIZE:
            if (wParam != SIZE_MINIMIZED)
            {
                m_surface.resize(static_cast<int>(LOWORD(lParam)), static_cast<int>(HIWORD(lParam)));
            }
            return 0;

        case WM_GETMINMAXINFO:
        {
            auto* mmi = reinterpret_cast<MINMAXINFO*>(lParam);
            mmi->ptMinTrackSize.x = 320;
            mmi->ptMinTrackSize.y = 240;
            return 0;
        }

        case WM_SETFOCUS:
            m_focused = true;
            return 0;

        case WM_KILLFOCUS:
            m_focused = false;
            return 0;

        case WM_CLOSE:
            m_close_requested = true;
            return 0;

        default:
            return DefWindowProcW(hWnd, msg, wParam, lParam);
        }
    }

} // namespace gpg::render
