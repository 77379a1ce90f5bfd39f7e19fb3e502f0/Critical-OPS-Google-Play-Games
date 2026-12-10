#pragma once

#include "RenderDevice.hpp"

#include <d3d11.h>
#include <dxgi.h>
#include <windows.h>

struct ImGuiContext;

namespace gpg::render
{

    class RenderSurface
    {
    public:
        RenderSurface() = default;
        ~RenderSurface();

        RenderSurface(const RenderSurface&) = delete;
        RenderSurface& operator=(const RenderSurface&) = delete;
        RenderSurface(RenderSurface&&) = delete;
        RenderSurface& operator=(RenderSurface&&) = delete;

        bool init(RenderDevice& device, HWND hwnd, int width, int height);
        void shutdown();

        void resize(int width, int height);
        bool begin_frame(const float clear_rgba[4]);
        void end_frame(bool vsync);

        bool handle_wndproc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam, LRESULT& out_result) const;
        void make_current() const noexcept;

        bool is_initialized() const noexcept
        {
            return m_initialized;
        }
        int width() const noexcept
        {
            return m_width;
        }
        int height() const noexcept
        {
            return m_height;
        }
        ImGuiContext* imgui_context() const noexcept
        {
            return m_imgui_ctx;
        }

    private:
        bool create_render_target();
        void cleanup_render_target();

        RenderDevice* m_device{nullptr};
        HWND m_hwnd{nullptr};
        IDXGISwapChain* m_swap_chain{nullptr};
        ID3D11RenderTargetView* m_rtv{nullptr};
        ImGuiContext* m_imgui_ctx{nullptr};
        int m_width{0};
        int m_height{0};
        bool m_initialized{false};
    };

} // namespace gpg::render
