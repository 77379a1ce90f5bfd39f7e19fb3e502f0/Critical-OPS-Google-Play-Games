#pragma once

#include "Context.hpp"
#include "gpg/GPG.hpp"
#include "render/RenderSystem.hpp"

#include <atomic>
#include <chrono>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <thread>

namespace gpg
{

    struct RuntimeConfig
    {
        std::string target_package;
        std::string target_module;
        render::RenderConfig render{};
        std::chrono::milliseconds poll_interval{1000};
        std::function<void(Context&)> app_callback;
        std::function<void(Context&)> render_callback;
    };

    class Runtime : public App
    {
    public:
        explicit Runtime(RuntimeConfig cfg);
        ~Runtime() override;

        void run() override;
        bool tick() override;
        void stop() override;

        bool is_running() const noexcept override
        {
            return m_running;
        }
        bool is_attached() const noexcept override
        {
            return m_ctx_impl.attached;
        }
        bool is_visible() const noexcept override
        {
            return m_render_system.is_overlay_visible() || m_render_system.is_app_visible();
        }

    private:
        RuntimeConfig m_config;
        render::RenderSystem m_render_system;

        std::shared_ptr<core::ProcessImpl> m_proc_impl;
        std::shared_ptr<core::ModuleImpl> m_mod_impl;

        Context::Impl m_ctx_impl;
        Context m_ctx;

        std::atomic<bool> m_running{false};
        bool m_initialized{false};
        std::chrono::steady_clock::time_point m_last_attach_attempt{};
        std::chrono::steady_clock::time_point m_last_module_attempt{};
        std::chrono::milliseconds m_current_backoff{1000};
        DWORD m_last_tracker_pid{0};

        struct AttachResult
        {
            std::shared_ptr<core::ProcessImpl> proc;
            std::shared_ptr<core::ModuleImpl> mod;
            std::string error;
            DWORD pid{0};
            bool success{false};
        };

        std::atomic<bool> m_attach_running{false};
        std::atomic<bool> m_attach_cancel{false};
        std::thread m_attach_thread;
        std::mutex m_attach_mtx;
        std::optional<AttachResult> m_attach_result;

        bool init();
        void update_target_lifecycle();
    };

} // namespace gpg
