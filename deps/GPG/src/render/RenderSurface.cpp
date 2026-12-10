#include "RenderSurface.hpp"

#include <filesystem>
#include <imgui.h>
#include <imgui_impl_dx11.h>
#include <imgui_impl_win32.h>

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);

namespace gpg::render
{

    static void configure_default_style_and_fonts(ImGuiIO& io)
    {
        io.IniFilename = nullptr;
        ImGui::StyleColorsDark();

        ImGuiStyle& style = ImGui::GetStyle();
        style.WindowRounding = 6.0f;
        style.FrameRounding = 4.0f;
        style.GrabRounding = 4.0f;
        style.ScrollbarRounding = 6.0f;
        style.WindowBorderSize = 1.0f;

        const char* font_candidates[] = {"C:\\Windows\\Fonts\\segoeui.ttf", "C:\\Windows\\Fonts\\arial.ttf"};
        ImFont* loaded = nullptr;
        for (const char* path : font_candidates)
        {
            if (std::filesystem::exists(path))
            {
                loaded = io.Fonts->AddFontFromFileTTF(path, 17.0f);
                if (loaded) break;
            }
        }
        if (!loaded)
        {
            loaded = io.Fonts->AddFontDefault();
        }

        // Merge CJK glyphs from Microsoft YaHei so UTF-8 Chinese subtitles render cleanly
        if (std::filesystem::exists("C:\\Windows\\Fonts\\msyh.ttc"))
        {
            ImFontConfig cjk_cfg{};
            cjk_cfg.MergeMode = true;
            io.Fonts->AddFontFromFileTTF("C:\\Windows\\Fonts\\msyh.ttc", 17.0f, &cjk_cfg);
        }

        // Fonts[1]: Bold UI header font (segoeuib.ttf)
        if (std::filesystem::exists("C:\\Windows\\Fonts\\segoeuib.ttf"))
        {
            io.Fonts->AddFontFromFileTTF("C:\\Windows\\Fonts\\segoeuib.ttf", 22.0f);
        }
        else
        {
            io.Fonts->AddFontDefault();
        }

        // Fonts[2]: System icon font (Windows 11 Segoe Fluent Icons -> Windows 10 Segoe MDL2 fallback)
        const char* icon_candidates[] = {"C:\\Windows\\Fonts\\SegoeIcons.ttf", "C:\\Windows\\Fonts\\segmdl2.ttf"};
        ImFont* icon_font = nullptr;
        for (const char* path : icon_candidates)
        {
            if (std::filesystem::exists(path))
            {
                ImFontConfig icon_cfg{};
                icon_cfg.PixelSnapH = true;
                icon_font = io.Fonts->AddFontFromFileTTF(path, 20.0f, &icon_cfg);
                if (icon_font) break;
            }
        }
        if (!icon_font)
        {
            io.Fonts->AddFontDefault();
        }
    }

    RenderSurface::~RenderSurface()
    {
        shutdown();
    }

    bool RenderSurface::create_render_target()
    {
        if (!m_swap_chain || !m_device || !m_device->device()) return false;

        ID3D11Texture2D* back_buffer = nullptr;
        HRESULT hr = m_swap_chain->GetBuffer(0, IID_PPV_ARGS(&back_buffer));
        if (FAILED(hr) || !back_buffer) return false;

        hr = m_device->device()->CreateRenderTargetView(back_buffer, nullptr, &m_rtv);
        back_buffer->Release();
        return SUCCEEDED(hr) && (m_rtv != nullptr);
    }

    void RenderSurface::cleanup_render_target()
    {
        if (m_rtv)
        {
            m_rtv->Release();
            m_rtv = nullptr;
        }
    }

    bool RenderSurface::init(RenderDevice& device, HWND hwnd, int width, int height)
    {
        if (m_initialized) return true;
        if (!device.is_initialized() || !hwnd) return false;

        m_device = &device;
        m_hwnd = hwnd;
        m_width = (width > 0) ? width : 1;
        m_height = (height > 0) ? height : 1;

        if (!m_device->create_swap_chain(m_hwnd, m_width, m_height, &m_swap_chain))
        {
            shutdown();
            return false;
        }

        if (!create_render_target())
        {
            shutdown();
            return false;
        }

        IMGUI_CHECKVERSION();
        m_imgui_ctx = ImGui::CreateContext();
        if (!m_imgui_ctx)
        {
            shutdown();
            return false;
        }

        ImGui::SetCurrentContext(m_imgui_ctx);
        configure_default_style_and_fonts(ImGui::GetIO());

        if (!ImGui_ImplWin32_Init(m_hwnd))
        {
            shutdown();
            return false;
        }

        if (!ImGui_ImplDX11_Init(m_device->device(), m_device->context()))
        {
            ImGui_ImplWin32_Shutdown();
            shutdown();
            return false;
        }

        m_initialized = true;
        return true;
    }

    void RenderSurface::resize(int width, int height)
    {
        if (!m_swap_chain || width <= 0 || height <= 0) return;
        if (width == m_width && height == m_height && m_rtv != nullptr) return;

        cleanup_render_target();
        m_swap_chain->ResizeBuffers(0, static_cast<UINT>(width), static_cast<UINT>(height), DXGI_FORMAT_UNKNOWN, 0);
        create_render_target();
        m_width = width;
        m_height = height;
    }

    void RenderSurface::make_current() const noexcept
    {
        if (m_imgui_ctx)
        {
            ImGui::SetCurrentContext(m_imgui_ctx);
        }
    }

    bool RenderSurface::begin_frame(const float clear_rgba[4])
    {
        if (!m_initialized || !m_device || !m_device->context() || !m_rtv) return false;

        ImGui::SetCurrentContext(m_imgui_ctx);

        auto* ctx = m_device->context();
        ctx->OMSetRenderTargets(1, &m_rtv, nullptr);
        ctx->ClearRenderTargetView(m_rtv, clear_rgba);

        ImGui_ImplDX11_NewFrame();
        ImGui_ImplWin32_NewFrame();
        ImGui::NewFrame();
        return true;
    }

    void RenderSurface::end_frame(bool vsync)
    {
        if (!m_initialized || !m_swap_chain) return;

        ImGui::SetCurrentContext(m_imgui_ctx);
        ImGui::Render();
        ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
        m_swap_chain->Present(vsync ? 1 : 0, 0);
    }

    bool RenderSurface::handle_wndproc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam, LRESULT& out_result) const
    {
        if (!m_initialized || !m_imgui_ctx) return false;

        ImGui::SetCurrentContext(m_imgui_ctx);
        LRESULT res = ImGui_ImplWin32_WndProcHandler(hwnd, msg, wParam, lParam);
        if (res != 0)
        {
            out_result = res;
            return true;
        }
        return false;
    }

    void RenderSurface::shutdown()
    {
        if (m_imgui_ctx)
        {
            ImGui::SetCurrentContext(m_imgui_ctx);
            if (ImGui::GetIO().BackendRendererUserData)
            {
                ImGui_ImplDX11_Shutdown();
            }
            if (ImGui::GetIO().BackendPlatformUserData)
            {
                ImGui_ImplWin32_Shutdown();
            }
            ImGui::DestroyContext(m_imgui_ctx);
            m_imgui_ctx = nullptr;
        }

        cleanup_render_target();

        if (m_swap_chain)
        {
            m_swap_chain->Release();
            m_swap_chain = nullptr;
        }

        m_hwnd = nullptr;
        m_device = nullptr;
        m_width = 0;
        m_height = 0;
        m_initialized = false;
    }

} // namespace gpg::render
