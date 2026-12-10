#pragma once

#include "AppWindow.hpp"
#include "OverlayWindow.hpp"
#include "RenderDevice.hpp"
#include "Tracker.hpp"

#include <functional>
#include <memory>
#include <string>

struct ImDrawList;

namespace gpg::render
{

    struct RenderConfig
    {
        std::string title{"GPG Application"};
        int app_width{900};
        int app_height{600};
        float app_clear_color[4]{0.08f, 0.09f, 0.11f, 1.0f};
        bool app_borderless{true};
        bool enable_app{false};
        bool enable_overlay{false};
        bool vsync{true};
    };

    struct FrameState
    {
        bool app_focused{false};
        bool overlay_visible{false};
        bool game_focused{false};
    };

    using SurfaceCallback = std::function<void(ImDrawList* canvas, float width, float height)>;

    class RenderSystem
    {
    public:
        RenderSystem() = default;
        ~RenderSystem();

        RenderSystem(const RenderSystem&) = delete;
        RenderSystem& operator=(const RenderSystem&) = delete;
        RenderSystem(RenderSystem&&) = delete;
        RenderSystem& operator=(RenderSystem&&) = delete;

        bool init(const RenderConfig& cfg);
        void shutdown();

        bool tick(const SurfaceCallback& on_app_frame, const SurfaceCallback& on_overlay_frame, FrameState& out_state);

        Tracker& tracker() noexcept
        {
            return m_tracker;
        }
        const Tracker& tracker() const noexcept
        {
            return m_tracker;
        }
        bool is_overlay_visible() const noexcept;
        bool is_app_visible() const noexcept;
        bool is_app_focused() const noexcept;
        void minimize_app() noexcept;
        void drag_app_window(bool active) noexcept;

    private:
        bool pump_messages();

        RenderDevice m_device;
        Tracker m_tracker;
        std::unique_ptr<AppWindow> m_app_window;
        std::unique_ptr<OverlayWindow> m_overlay_window;
        bool m_vsync{true};
        bool m_initialized{false};
    };

} // namespace gpg::render
