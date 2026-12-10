#include "RenderSystem.hpp"

#include <imgui.h>
#include <windows.h>

namespace gpg::render
{

    RenderSystem::~RenderSystem()
    {
        shutdown();
    }

    bool RenderSystem::is_overlay_visible() const noexcept
    {
        return m_overlay_window && m_overlay_window->is_visible();
    }

    bool RenderSystem::is_app_visible() const noexcept
    {
        return m_app_window && m_app_window->is_visible();
    }

    bool RenderSystem::is_app_focused() const noexcept
    {
        return m_app_window && m_app_window->is_focused();
    }

    void RenderSystem::minimize_app() noexcept
    {
        if (m_app_window) m_app_window->minimize();
    }

    void RenderSystem::drag_app_window(bool active) noexcept
    {
        if (m_app_window) m_app_window->drag_with_cursor(active);
    }

    bool RenderSystem::init(const RenderConfig& cfg)
    {
        if (m_initialized) return true;
        if (!cfg.enable_app && !cfg.enable_overlay) return false;

        m_vsync = cfg.vsync;
        if (!m_device.init()) return false;

        if (cfg.enable_overlay)
        {
            m_tracker.find_target();
            m_overlay_window = std::make_unique<OverlayWindow>();
            if (!m_overlay_window->init(m_device, m_tracker, cfg.title))
            {
                shutdown();
                return false;
            }
        }

        if (cfg.enable_app)
        {
            m_app_window = std::make_unique<AppWindow>();
            if (!m_app_window->init(m_device, cfg.title, cfg.app_width, cfg.app_height, cfg.app_clear_color, cfg.app_borderless))
            {
                shutdown();
                return false;
            }
        }

        m_initialized = true;
        return true;
    }

    bool RenderSystem::pump_messages()
    {
        MSG msg{};
        while (PeekMessageW(&msg, nullptr, 0U, 0U, PM_REMOVE))
        {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
            if (msg.message == WM_QUIT) return false;
        }

        if (m_app_window && m_app_window->close_requested())
        {
            return false;
        }
        return true;
    }

    bool RenderSystem::tick(const SurfaceCallback& on_app_frame, const SurfaceCallback& on_overlay_frame, FrameState& out_state)
    {
        if (!m_initialized) return false;
        if (!pump_messages()) return false;

        const bool overlay_visible = (m_overlay_window && on_overlay_frame) ? m_overlay_window->sync_viewport(m_tracker) : false;
        const bool app_focused = m_app_window && m_app_window->is_focused();
        const bool game_focused = overlay_visible && m_tracker.is_focused();

        out_state.overlay_visible = overlay_visible;
        out_state.app_focused = app_focused;
        out_state.game_focused = game_focused;

        bool presented_any = false;

        if (m_app_window && on_app_frame && m_app_window->begin_frame())
        {
            on_app_frame(ImGui::GetBackgroundDrawList(), static_cast<float>(m_app_window->width()), static_cast<float>(m_app_window->height()));
            // Arbitrate VSync so at most one active swapchain waits for vblank per tick
            m_app_window->end_frame(m_vsync && !overlay_visible);
            presented_any = true;
        }

        if (overlay_visible && m_overlay_window->begin_frame())
        {
            on_overlay_frame(ImGui::GetBackgroundDrawList(), static_cast<float>(m_overlay_window->width()), static_cast<float>(m_overlay_window->height()));
            m_overlay_window->end_frame(m_vsync);
            presented_any = true;
        }

        if (!presented_any)
        {
            Sleep(16);
        }

        return true;
    }

    void RenderSystem::shutdown()
    {
        m_initialized = false;
        if (m_overlay_window)
        {
            m_overlay_window->shutdown();
            m_overlay_window.reset();
        }
        if (m_app_window)
        {
            m_app_window->shutdown();
            m_app_window.reset();
        }
        m_device.shutdown();
    }

} // namespace gpg::render
