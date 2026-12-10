#include "Context.hpp"

namespace gpg
{

    // Context::Impl Methods
    void Context::Impl::set_target(std::shared_ptr<core::ProcessImpl> proc_impl, std::shared_ptr<core::ModuleImpl> mod_impl)
    {
        if (proc_impl)
        {
            process = Process(std::make_shared<Process::Impl>(std::move(proc_impl)));
            attached = true;
        }
        else
        {
            process = Process();
            attached = false;
        }

        if (mod_impl)
        {
            default_module = Module(std::make_shared<Module::Impl>(std::move(mod_impl)));
        }
        else
        {
            default_module = Module();
        }
    }

    void Context::Impl::reset_target()
    {
        process = Process();
        default_module = Module();
        attached = false;
    }

    void Context::Impl::set_render_state(ImDrawList* dl, float w, float h) noexcept
    {
        draw_list = dl;
        width = w;
        height = h;
    }

    void Context::Impl::set_frame_flags(bool app_focus, bool ov_visible, bool game_focus) noexcept
    {
        app_focused = app_focus;
        overlay_visible = ov_visible;
        game_focused = game_focus;
    }

    // Context Methods
    Process& Context::process() noexcept
    {
        return m_impl->process;
    }

    Module& Context::module() noexcept
    {
        return m_impl->default_module;
    }

    std::optional<Module> Context::module(std::string_view name)
    {
        return m_impl->process.get_module(name);
    }

    ImDrawList* Context::canvas() noexcept
    {
        if (m_impl && m_impl->draw_list)
        {
            return m_impl->draw_list;
        }
        return ImGui::GetBackgroundDrawList();
    }

    float Context::width() const noexcept
    {
        return m_impl ? m_impl->width : 0.0f;
    }

    float Context::height() const noexcept
    {
        return m_impl ? m_impl->height : 0.0f;
    }

    bool Context::is_attached() const noexcept
    {
        return m_impl && m_impl->attached;
    }

    bool Context::is_app_focused() const noexcept
    {
        return m_impl && m_impl->app_focused;
    }

    bool Context::is_game_focused() const noexcept
    {
        return m_impl && m_impl->game_focused;
    }

    bool Context::is_overlay_visible() const noexcept
    {
        return m_impl && m_impl->overlay_visible;
    }

    void Context::minimize_app() noexcept
    {
        if (m_impl && m_impl->minimize_handler)
        {
            m_impl->minimize_handler();
        }
    }

    void Context::drag_app_window(bool active) noexcept
    {
        if (m_impl && m_impl->drag_handler)
        {
            m_impl->drag_handler(active);
        }
    }

    void Context::request_exit() noexcept
    {
        if (m_impl && m_impl->exit_handler)
        {
            m_impl->exit_handler();
        }
    }

    std::string_view Context::last_error() const noexcept
    {
        return m_impl ? std::string_view(m_impl->last_error) : std::string_view{};
    }

    // Process Methods
    uint32_t Process::pid() const noexcept
    {
        return (m_impl && m_impl->core) ? m_impl->core->pid() : 0;
    }

    std::string_view Process::comm() const noexcept
    {
        return (m_impl && m_impl->core) ? m_impl->core->comm() : "";
    }

    gpa_t Process::cr3() const noexcept
    {
        return (m_impl && m_impl->core) ? m_impl->core->cr3() : 0;
    }

    bool Process::is_valid() const noexcept
    {
        return m_impl && m_impl->core && m_impl->core->is_valid();
    }

    bool Process::is_alive() const noexcept
    {
        return m_impl && m_impl->core && m_impl->core->is_alive();
    }

    bool Process::read_raw(gva_t gva, void* buffer, size_t size) const
    {
        if (!m_impl || !m_impl->core) return false;
        return m_impl->core->read_raw(gva, buffer, size);
    }

    std::vector<uint8_t> Process::read_bytes(gva_t gva, size_t size) const
    {
        if (!m_impl || !m_impl->core) return {};
        return m_impl->core->read_bytes(gva, size);
    }

    std::string Process::read_string(gva_t gva, size_t max_len) const
    {
        if (!m_impl || !m_impl->core) return "";
        return m_impl->core->read_string(gva, max_len);
    }

    std::u16string Process::read_u16string(gva_t gva, size_t max_len) const
    {
        if (!m_impl || !m_impl->core) return u"";
        return m_impl->core->read_u16string(gva, max_len);
    }

    gva_t Process::read_pointer_chain(gva_t base, std::span<const uint64_t> offsets) const
    {
        if (!m_impl || !m_impl->core) return 0;
        return m_impl->core->read_pointer_chain(base, offsets);
    }

    std::optional<Module> Process::get_module(std::string_view module_name)
    {
        if (!m_impl || !m_impl->core) return std::nullopt;
        auto mod = m_impl->core->get_module(module_name);
        if (!mod) return std::nullopt;
        return Module(std::make_shared<Module::Impl>(std::move(mod)));
    }

    std::vector<Module> Process::get_all_modules()
    {
        std::vector<Module> result;
        if (!m_impl || !m_impl->core) return result;

        auto mods = m_impl->core->get_all_modules();
        result.reserve(mods.size());
        for (auto& mod : mods)
        {
            result.push_back(Module(std::make_shared<Module::Impl>(std::move(mod))));
        }
        return result;
    }

    void Process::flush_module_cache()
    {
        if (m_impl && m_impl->core)
        {
            m_impl->core->flush_module_cache();
        }
    }

    // Module Methods
    gva_t Module::base() const noexcept
    {
        return (m_impl && m_impl->core) ? m_impl->core->base() : 0;
    }

    size_t Module::size() const noexcept
    {
        return (m_impl && m_impl->core) ? m_impl->core->size() : 0;
    }

    std::string_view Module::name() const noexcept
    {
        return (m_impl && m_impl->core) ? m_impl->core->name() : "";
    }

    bool Module::is_valid() const noexcept
    {
        return m_impl && m_impl->core && m_impl->core->is_valid();
    }

    bool Module::read_raw(uint64_t offset, void* buffer, size_t size) const
    {
        if (!m_impl || !m_impl->core) return false;
        return m_impl->core->read_raw(offset, buffer, size);
    }

    std::vector<uint8_t> Module::read_bytes(uint64_t offset, size_t size) const
    {
        if (!m_impl || !m_impl->core) return {};
        return m_impl->core->read_bytes(offset, size);
    }

    std::string Module::read_string(uint64_t offset, size_t max_len) const
    {
        if (!m_impl || !m_impl->core) return "";
        return m_impl->core->read_string(offset, max_len);
    }

    std::u16string Module::read_u16string(uint64_t offset, size_t max_len) const
    {
        if (!m_impl || !m_impl->core) return u"";
        return m_impl->core->read_u16string(offset, max_len);
    }

    gva_t Module::read_pointer_chain(uint64_t initial_offset, std::span<const uint64_t> offsets) const
    {
        if (!m_impl || !m_impl->core) return 0;
        return m_impl->core->read_pointer_chain(initial_offset, offsets);
    }

    gva_t Module::get_export(std::string_view symbol_name) const
    {
        if (!m_impl || !m_impl->core) return 0;
        return m_impl->core->get_export(symbol_name);
    }

} // namespace gpg
