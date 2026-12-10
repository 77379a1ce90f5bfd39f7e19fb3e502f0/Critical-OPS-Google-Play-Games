#pragma once

#include "Emulator.hpp"
#include "MemoryTLB.hpp"
#include "Module.hpp"

#include <atomic>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace gpg::core
{

    class ProcessImpl
    {
    public:
        static std::shared_ptr<ProcessImpl> attach(std::string_view package_name, DWORD preferred_pid = 0, const std::atomic<bool>* cancel = nullptr);

        ProcessImpl() = default;
        ~ProcessImpl() = default;

        uint32_t pid() const noexcept
        {
            return m_pid;
        }
        std::string_view comm() const noexcept
        {
            return m_comm;
        }
        gpa_t cr3() const noexcept
        {
            return m_cr3;
        }
        bool is_valid() const noexcept
        {
            return m_cr3 != 0;
        }
        bool is_alive() const noexcept;

        gpa_t translate_gva(gva_t gva) noexcept;
        hva_t gva_to_hva(gva_t gva) noexcept;

        bool read_raw(gva_t gva, void* buffer, size_t size) noexcept;

        template <typename T> std::optional<T> try_read(gva_t gva) noexcept
        {
            static_assert(std::is_trivially_copyable_v<T>, "T must be trivially copyable");
            T val{};
            if (read_raw(gva, &val, sizeof(T))) return val;
            return std::nullopt;
        }

        template <typename T> T read(gva_t gva)
        {
            auto val = try_read<T>(gva);
            if (!val)
            {
                throw std::runtime_error(std::format("Failed to read {} at GVA 0x{:016X}", typeid(T).name(), gva));
            }
            return *val;
        }
        std::vector<uint8_t> read_bytes(gva_t gva, size_t size) const;
        std::string read_string(gva_t gva, size_t max_len = 256) noexcept;
        std::u16string read_u16string(gva_t gva, size_t max_len = 256) noexcept;
        gva_t read_pointer_chain(gva_t base, std::span<const uint64_t> offsets) noexcept;

        std::shared_ptr<ModuleImpl> get_module(std::string_view module_name);
        std::vector<std::shared_ptr<ModuleImpl>> get_all_modules();
        void flush_module_cache() noexcept;
        void flush_tlb() noexcept
        {
            m_tlb.flush();
        }

        std::shared_ptr<Emulator> emulator() const noexcept
        {
            return m_emu;
        }

    private:
        std::shared_ptr<Emulator> m_emu;
        uint32_t m_pid{0};
        std::string m_comm;

        gpa_t m_task_struct_gpa{0};
        gpa_t m_mm_struct_gpa{0};
        uint64_t m_page_offset{0};
        gpa_t m_cr3{0};
        gva_t m_arg_start{0};

        MemoryTLB m_tlb{};
        bool m_tlb_enabled{true};

        std::unordered_map<std::string, std::shared_ptr<ModuleImpl>> m_module_cache{};
        bool m_modules_fully_cached{false};

        bool locate_task(std::string_view package_name, const std::atomic<bool>* cancel = nullptr);
        std::shared_ptr<ModuleImpl> find_module_internal(std::string_view target_name, bool stop_on_first);
    };

} // namespace gpg::core
