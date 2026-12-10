#pragma once

#include "core/Module.hpp"
#include "core/Process.hpp"
#include "gpg/GPG.hpp"

#include <functional>
#include <memory>
#include <string>

namespace gpg
{

    class Process::Impl
    {
    public:
        std::shared_ptr<core::ProcessImpl> core;
        explicit Impl(std::shared_ptr<core::ProcessImpl> c) noexcept : core(std::move(c)) {}
    };

    class Module::Impl
    {
    public:
        std::shared_ptr<core::ModuleImpl> core;
        explicit Impl(std::shared_ptr<core::ModuleImpl> c) noexcept : core(std::move(c)) {}
    };

    class Context::Impl
    {
    public:
        Process process;
        Module default_module;
        ImDrawList* draw_list{nullptr};
        float width{0.0f};
        float height{0.0f};
        bool attached{false};
        bool app_focused{false};
        bool overlay_visible{false};
        bool game_focused{false};
        std::string last_error;
        std::function<void()> exit_handler;
        std::function<void()> minimize_handler;
        std::function<void(bool)> drag_handler;

        void set_target(std::shared_ptr<core::ProcessImpl> proc_impl, std::shared_ptr<core::ModuleImpl> mod_impl);
        void reset_target();
        void set_render_state(ImDrawList* dl, float w, float h) noexcept;
        void set_frame_flags(bool app_focus, bool ov_visible, bool game_focus) noexcept;
    };

} // namespace gpg
