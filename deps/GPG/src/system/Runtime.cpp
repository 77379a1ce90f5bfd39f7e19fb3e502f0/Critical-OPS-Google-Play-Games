#include "Runtime.hpp"

namespace gpg
{

    Runtime::Runtime(RuntimeConfig cfg) : m_config(std::move(cfg)), m_ctx(&m_ctx_impl), m_current_backoff(m_config.poll_interval)
    {
        m_ctx_impl.exit_handler = [this]() { stop(); };
        m_ctx_impl.minimize_handler = [this]() { m_render_system.minimize_app(); };
        m_ctx_impl.drag_handler = [this](bool active) { m_render_system.drag_app_window(active); };
    }

    Runtime::~Runtime()
    {
        m_attach_cancel.store(true, std::memory_order_release);
        stop();
        if (m_attach_thread.joinable())
        {
            m_attach_thread.join();
        }
        m_render_system.shutdown();
    }

    bool Runtime::init()
    {
        if (m_initialized) return true;

        if (!m_render_system.init(m_config.render))
        {
            return false;
        }

        m_initialized = true;
        return true;
    }

    void Runtime::update_target_lifecycle()
    {
        auto& tracker = m_render_system.tracker();
        const bool require_tracker = m_config.render.enable_overlay;

        // 0. Harvest completed background attach if ready
        if (m_attach_thread.joinable() && !m_attach_running.load(std::memory_order_acquire))
        {
            m_attach_thread.join();

            std::optional<AttachResult> completed;
            {
                std::lock_guard<std::mutex> lock(m_attach_mtx);
                completed = std::move(m_attach_result);
                m_attach_result.reset();
            }

            if (completed && completed->success && completed->proc)
            {
                m_proc_impl = std::move(completed->proc);
                m_mod_impl = std::move(completed->mod);
                m_ctx_impl.set_target(m_proc_impl, m_mod_impl);
                m_ctx_impl.last_error = std::move(completed->error);
                m_current_backoff = m_config.poll_interval;
                m_last_attach_attempt = std::chrono::steady_clock::now();
            }
            else
            {
                m_proc_impl.reset();
                m_mod_impl.reset();
                m_ctx_impl.reset_target();
                if (completed && !completed->error.empty())
                {
                    m_ctx_impl.last_error = std::move(completed->error);
                }
                const auto max_backoff = (std::max)(m_config.poll_interval, std::chrono::milliseconds(5000));
                m_current_backoff = (std::min)(max_backoff, m_current_backoff * 2);
                m_last_attach_attempt = std::chrono::steady_clock::now();
            }
        }

        // 1. If currently attached, verify liveness
        if (m_proc_impl)
        {
            bool alive = m_proc_impl->is_alive() && (!require_tracker || tracker.is_valid());
            if (alive && m_mod_impl)
            {
                uint8_t magic[4]{};
                if (!m_proc_impl->read_raw(m_mod_impl->base(), magic, 4) || magic[0] != 0x7F || magic[1] != 'E' || magic[2] != 'L' || magic[3] != 'F')
                {
                    alive = false;
                }
            }

            if (!alive)
            {
                m_proc_impl.reset();
                m_mod_impl.reset();
                m_ctx_impl.reset_target();
                m_current_backoff = m_config.poll_interval;
                m_last_attach_attempt = {};
                m_ctx_impl.last_error = "Target process or module ELF header no longer alive";
            }
            else if (!m_mod_impl && !m_config.target_module.empty())
            {
                auto now = std::chrono::steady_clock::now();
                if ((now - m_last_module_attempt) >= std::chrono::milliseconds(500))
                {
                    m_last_module_attempt = now;
                    m_mod_impl = m_proc_impl->get_module(m_config.target_module);
                    if (m_mod_impl)
                    {
                        m_ctx_impl.set_target(m_proc_impl, m_mod_impl);
                        m_ctx_impl.last_error.clear();
                    }
                    else
                    {
                        m_ctx_impl.last_error = std::format("Attached PID {} ({}), waiting for module '{}'", m_proc_impl->pid(), m_proc_impl->comm(), m_config.target_module);
                    }
                }
            }
        }

        // 2. If detached, launch asynchronous background re-attachment with exponential backoff
        if (!m_proc_impl && !m_attach_running.load(std::memory_order_acquire))
        {
            const DWORD tracker_pid = require_tracker ? tracker.target_pid() : 0;
            if (tracker_pid != m_last_tracker_pid)
            {
                m_last_tracker_pid = tracker_pid;
                m_current_backoff = m_config.poll_interval;
                m_last_attach_attempt = {};
            }

            const auto now = std::chrono::steady_clock::now();
            if (m_last_attach_attempt != std::chrono::steady_clock::time_point{} && (now - m_last_attach_attempt) < m_current_backoff)
            {
                return;
            }

            if (require_tracker && !tracker.is_valid())
            {
                m_last_attach_attempt = now;
                m_ctx_impl.last_error = "Tracker window invalid (no visible CROSVM_ / subWin found)";
                return;
            }

            m_last_attach_attempt = now;
            m_attach_running.store(true, std::memory_order_release);
            m_attach_cancel.store(false, std::memory_order_release);

            const std::string pkg = m_config.target_package;
            const std::string mod_name = m_config.target_module;

            m_attach_thread = std::thread(
                [this, pkg, mod_name, tracker_pid]()
                {
                    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL);

                    AttachResult res{};
                    res.pid = tracker_pid;
                    try
                    {
                        res.proc = core::ProcessImpl::attach(pkg, tracker_pid, &m_attach_cancel);
                        if (res.proc && !m_attach_cancel.load(std::memory_order_relaxed))
                        {
                            res.success = true;
                            if (!mod_name.empty())
                            {
                                res.mod = res.proc->get_module(mod_name);
                                if (!res.mod)
                                {
                                    res.error = std::format("Attached PID {} ({}), waiting for module '{}'", res.proc->pid(), res.proc->comm(), mod_name);
                                }
                            }
                        }
                    }
                    catch (const std::exception& e)
                    {
                        res.error = e.what();
                    }
                    catch (...)
                    {
                        res.error = "Unknown exception in ProcessImpl::attach";
                    }

                    {
                        std::lock_guard<std::mutex> lock(m_attach_mtx);
                        m_attach_result = std::move(res);
                    }
                    m_attach_running.store(false, std::memory_order_release);
                });
        }
    }

    void Runtime::run()
    {
        m_running = true;
        while (m_running.load() && tick())
        {
        }
    }

    bool Runtime::tick()
    {
        if (!m_initialized)
        {
            if (!init()) return false;
        }

        if (!m_config.target_package.empty())
        {
            update_target_lifecycle();
        }

        // Invalidate per-frame GVA->HVA cache (O(1) generation bump) so COW/compacted/remapped guest pages never go stale
        if (m_proc_impl)
        {
            m_proc_impl->flush_tlb();
        }

        render::FrameState frame_state{};

        render::SurfaceCallback app_cb;
        if (m_config.app_callback)
        {
            app_cb = [&](ImDrawList* canvas, float width, float height)
            {
                m_ctx_impl.set_frame_flags(frame_state.app_focused, frame_state.overlay_visible, frame_state.game_focused);
                m_ctx_impl.set_render_state(canvas, width, height);
                m_config.app_callback(m_ctx);
            };
        }

        render::SurfaceCallback overlay_cb;
        if (m_config.render_callback)
        {
            overlay_cb = [&](ImDrawList* canvas, float width, float height)
            {
                m_ctx_impl.set_frame_flags(frame_state.app_focused, frame_state.overlay_visible, frame_state.game_focused);
                m_ctx_impl.set_render_state(canvas, width, height);
                m_config.render_callback(m_ctx);
            };
        }

        if (!m_render_system.tick(app_cb, overlay_cb, frame_state))
        {
            m_running = false;
            return false;
        }

        return m_running.load();
    }

    void Runtime::stop()
    {
        m_running = false;
        m_attach_cancel.store(true, std::memory_order_release);
    }

} // namespace gpg
