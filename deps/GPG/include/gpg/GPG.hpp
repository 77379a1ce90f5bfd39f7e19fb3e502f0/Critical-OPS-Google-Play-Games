#pragma once

#include "Types.hpp"

#include <chrono>
#include <concepts>
#include <format>
#include <functional>
#include <initializer_list>
#include <imgui.h>
#include <memory>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace gpg
{

    class Process;
    class Module;
    class Context;
    class App;
    class AppBuilder;

    class Module
    {
    public:
        Module() = default;

        gva_t base() const noexcept;
        size_t size() const noexcept;
        std::string_view name() const noexcept;
        bool is_valid() const noexcept;

        bool read_raw(uint64_t offset, void* buffer, size_t size) const;

        template <typename T> T read(uint64_t offset) const;

        template <typename T> std::optional<T> try_read(uint64_t offset) const;

        std::vector<uint8_t> read_bytes(uint64_t offset, size_t size) const;
        std::string read_string(uint64_t offset, size_t max_len = 256) const;
        std::u16string read_u16string(uint64_t offset, size_t max_len = 256) const;

        gva_t read_pointer_chain(uint64_t initial_offset, std::span<const uint64_t> offsets) const;
        gva_t read_pointer_chain(uint64_t initial_offset, std::initializer_list<uint64_t> offsets) const
        {
            return read_pointer_chain(initial_offset, std::span<const uint64_t>(offsets.begin(), offsets.end()));
        }
        gva_t get_export(std::string_view symbol_name) const;

    private:
        friend class Process;
        friend class Context;
        class Impl;
        std::shared_ptr<Impl> m_impl;
        explicit Module(std::shared_ptr<Impl> impl) noexcept : m_impl(std::move(impl)) {}
    };

    class Process
    {
    public:
        Process() = default;

        uint32_t pid() const noexcept;
        std::string_view comm() const noexcept;
        gpa_t cr3() const noexcept;
        bool is_valid() const noexcept;
        bool is_alive() const noexcept;

        bool read_raw(gva_t gva, void* buffer, size_t size) const;

        template <typename T> T read(gva_t gva) const
        {
            static_assert(std::is_trivially_copyable_v<T>, "T must be trivially copyable");
            T val{};
            if (!read_raw(gva, &val, sizeof(T)))
            {
                throw std::runtime_error(std::format("Failed to read {} at GVA 0x{:016X}", typeid(T).name(), gva));
            }
            return val;
        }

        template <typename T> std::optional<T> try_read(gva_t gva) const
        {
            static_assert(std::is_trivially_copyable_v<T>, "T must be trivially copyable");
            T val{};
            if (read_raw(gva, &val, sizeof(T))) return val;
            return std::nullopt;
        }

        std::vector<uint8_t> read_bytes(gva_t gva, size_t size) const;
        std::string read_string(gva_t gva, size_t max_len = 256) const;
        std::u16string read_u16string(gva_t gva, size_t max_len = 256) const;
        gva_t read_pointer_chain(gva_t base, std::span<const uint64_t> offsets) const;
        gva_t read_pointer_chain(gva_t base, std::initializer_list<uint64_t> offsets) const
        {
            return read_pointer_chain(base, std::span<const uint64_t>(offsets.begin(), offsets.end()));
        }

        std::optional<Module> get_module(std::string_view module_name);
        std::vector<Module> get_all_modules();
        void flush_module_cache();

    private:
        friend class Context;
        friend class Runtime;
        class Impl;
        std::shared_ptr<Impl> m_impl;
        explicit Process(std::shared_ptr<Impl> impl) noexcept : m_impl(std::move(impl)) {}
    };

    template <typename T> inline std::optional<T> Module::try_read(uint64_t offset) const
    {
        static_assert(std::is_trivially_copyable_v<T>, "T must be trivially copyable");
        T val{};
        if (read_raw(offset, &val, sizeof(T))) return val;
        return std::nullopt;
    }

    template <typename T> inline T Module::read(uint64_t offset) const
    {
        auto val = try_read<T>(offset);
        if (!val)
        {
            throw std::runtime_error(std::format("Failed to read {} at module offset 0x{:X}", typeid(T).name(), offset));
        }
        return *val;
    }

    class Context
    {
    public:
        Context() = default;

        Process& process() noexcept;
        Module& module() noexcept;
        std::optional<Module> module(std::string_view name);

        ImDrawList* canvas() noexcept;
        ImDrawList* draw_list() noexcept
        {
            return canvas();
        }

        float width() const noexcept;
        float height() const noexcept;
        bool is_attached() const noexcept;
        bool is_app_focused() const noexcept;
        bool is_game_focused() const noexcept;
        bool is_overlay_visible() const noexcept;
        void minimize_app() noexcept;
        void drag_app_window(bool active) noexcept;
        void request_exit() noexcept;
        std::string_view last_error() const noexcept;

    private:
        friend class Runtime;
        class Impl;
        Impl* m_impl{nullptr};
        explicit Context(Impl* impl) noexcept : m_impl(impl) {}
    };

    template <typename F>
    concept RenderCallback = std::invocable<F, Context&>;

    class AppBuilder
    {
    public:
        explicit AppBuilder(std::string_view package_name = {});
        ~AppBuilder();

        AppBuilder(const AppBuilder&) = delete;
        AppBuilder& operator=(const AppBuilder&) = delete;
        AppBuilder(AppBuilder&&) noexcept;
        AppBuilder& operator=(AppBuilder&&) noexcept;

        AppBuilder& with_module(std::string_view module_name);
        AppBuilder& with_title(std::string_view title);
        AppBuilder& with_app_window(int width = 900, int height = 600, bool borderless = true);
        AppBuilder& with_app_clear_color(float r, float g, float b, float a = 1.0f);
        AppBuilder& with_vsync(bool enabled);
        AppBuilder& with_poll_interval(std::chrono::milliseconds interval);
        AppBuilder& on_app(std::function<void(Context&)> callback);
        AppBuilder& on_render(std::function<void(Context&)> callback);

        std::unique_ptr<App> build();

    private:
        class Impl;
        std::unique_ptr<Impl> m_impl;
    };

    class App
    {
    public:
        static AppBuilder create(std::string_view package_name = {})
        {
            return AppBuilder(package_name);
        }

        virtual ~App() = default;

        virtual void run() = 0;
        virtual bool tick() = 0;
        virtual void stop() = 0;

        virtual bool is_running() const noexcept = 0;
        virtual bool is_attached() const noexcept = 0;
        virtual bool is_visible() const noexcept = 0;
    };

} // namespace gpg
