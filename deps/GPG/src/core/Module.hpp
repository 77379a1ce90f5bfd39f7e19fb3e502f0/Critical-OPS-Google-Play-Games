#pragma once

#include "gpg/Types.hpp"

#include <format>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace gpg::core
{

    class ProcessImpl;

    // ELF64 Structure Definitions
    constexpr uint8_t ELFMAG[] = {0x7f, 'E', 'L', 'F'};

#pragma pack(push, 1)
    struct Elf64_Ehdr
    {
        uint8_t e_ident[16];
        uint16_t e_type;
        uint16_t e_machine;
        uint32_t e_version;
        uint64_t e_entry;
        uint64_t e_phoff;
        uint64_t e_shoff;
        uint32_t e_flags;
        uint16_t e_ehsize;
        uint16_t e_phentsize;
        uint16_t e_phnum;
        uint16_t e_shentsize;
        uint16_t e_shnum;
        uint16_t e_shstrndx;
    };

    struct Elf64_Phdr
    {
        uint32_t p_type;
        uint32_t p_flags;
        uint64_t p_offset;
        uint64_t p_vaddr;
        uint64_t p_paddr;
        uint64_t p_filesz;
        uint64_t p_memsz;
        uint64_t p_align;
    };

    struct Elf64_Dyn
    {
        int64_t d_tag;
        union
        {
            uint64_t d_val;
            uint64_t d_ptr;
        } d_un;
    };

    struct Elf64_Sym
    {
        uint32_t st_name;
        uint8_t st_info;
        uint8_t st_other;
        uint16_t st_shndx;
        uint64_t st_value;
        uint64_t st_size;
    };
#pragma pack(pop)

    constexpr int64_t DT_NULL = 0;
    constexpr int64_t DT_NEEDED = 1;
    constexpr int64_t DT_STRTAB = 5;
    constexpr int64_t DT_SYMTAB = 6;
    constexpr int64_t DT_SONAME = 14;

    constexpr uint32_t PT_LOAD = 1;
    constexpr uint32_t PT_DYNAMIC = 2;
    constexpr uint32_t PF_W = 2;

    class ModuleImpl
    {
    public:
        ModuleImpl(ProcessImpl* proc, gva_t base, size_t size, std::string name) noexcept;

        gva_t base() const noexcept
        {
            return m_base;
        }
        size_t size() const noexcept
        {
            return m_size;
        }
        std::string_view name() const noexcept
        {
            return m_name;
        }
        bool is_valid() const noexcept
        {
            return m_base != 0 && m_proc != nullptr;
        }

        bool read_raw(uint64_t offset, void* buffer, size_t size) const noexcept;

        template <typename T> std::optional<T> try_read(uint64_t offset) const noexcept
        {
            static_assert(std::is_trivially_copyable_v<T>, "T must be trivially copyable");
            T val{};
            if (read_raw(offset, &val, sizeof(T))) return val;
            return std::nullopt;
        }

        template <typename T> T read(uint64_t offset) const
        {
            auto val = try_read<T>(offset);
            if (!val)
            {
                throw std::runtime_error(std::format("Failed to read {} at module offset 0x{:X}", typeid(T).name(), offset));
            }
            return *val;
        }
        std::vector<uint8_t> read_bytes(uint64_t offset, size_t size) const;
        std::string read_string(uint64_t offset, size_t max_len = 256) const;
        std::u16string read_u16string(uint64_t offset, size_t max_len = 256) const;
        gva_t read_pointer_chain(uint64_t initial_offset, std::span<const uint64_t> offsets) const;

        std::vector<Elf64_Phdr> get_segments() const;
        std::vector<std::string> get_dependencies() const;
        gva_t get_export(std::string_view symbol_name) const;

    private:
        ProcessImpl* m_proc{nullptr};
        gva_t m_base{0};
        size_t m_size{0};
        std::string m_name;
    };

} // namespace gpg::core
