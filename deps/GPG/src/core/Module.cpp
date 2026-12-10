#include "Module.hpp"
#include "Process.hpp"

#include <cstring>

namespace gpg::core
{

    ModuleImpl::ModuleImpl(ProcessImpl* proc, gva_t base, size_t size, std::string name) noexcept : m_proc(proc), m_base(base), m_size(size), m_name(std::move(name)) {}

    bool ModuleImpl::read_raw(uint64_t offset, void* buffer, size_t size) const noexcept
    {
        if (!m_proc || m_base == 0) return false;
        return m_proc->read_raw(m_base + offset, buffer, size);
    }

    std::vector<uint8_t> ModuleImpl::read_bytes(uint64_t offset, size_t size) const
    {
        if (!m_proc) return {};
        return m_proc->read_bytes(m_base + offset, size);
    }

    std::string ModuleImpl::read_string(uint64_t offset, size_t max_len) const
    {
        if (!m_proc) return "";
        return m_proc->read_string(m_base + offset, max_len);
    }

    std::u16string ModuleImpl::read_u16string(uint64_t offset, size_t max_len) const
    {
        if (!m_proc) return u"";
        return m_proc->read_u16string(m_base + offset, max_len);
    }

    gva_t ModuleImpl::read_pointer_chain(uint64_t initial_offset, std::span<const uint64_t> offsets) const
    {
        if (!m_proc) return 0;
        return m_proc->read_pointer_chain(m_base + initial_offset, offsets);
    }

    std::vector<Elf64_Phdr> ModuleImpl::get_segments() const
    {
        std::vector<Elf64_Phdr> segments;
        if (!m_proc || m_base == 0) return segments;

        Elf64_Ehdr ehdr{};
        if (!m_proc->read_raw(m_base, &ehdr, sizeof(ehdr))) return segments;
        if (memcmp(ehdr.e_ident, ELFMAG, 4) != 0 || ehdr.e_phnum == 0 || ehdr.e_phnum > 64) return segments;

        segments.resize(ehdr.e_phnum);
        if (!m_proc->read_raw(m_base + ehdr.e_phoff, segments.data(), ehdr.e_phnum * sizeof(Elf64_Phdr)))
        {
            segments.clear();
        }
        return segments;
    }

    std::vector<std::string> ModuleImpl::get_dependencies() const
    {
        std::vector<std::string> deps;
        if (!m_proc || m_base == 0) return deps;

        auto phdrs = get_segments();
        gva_t dyn_vaddr = 0;
        size_t dyn_memsz = 0;

        for (const auto& ph : phdrs)
        {
            if (ph.p_type == PT_DYNAMIC)
            {
                dyn_vaddr = ph.p_vaddr;
                dyn_memsz = ph.p_memsz;
                break;
            }
        }
        if (dyn_vaddr == 0 || dyn_memsz == 0) return deps;

        gva_t dyn_gva = (dyn_vaddr < m_base) ? (m_base + dyn_vaddr) : dyn_vaddr;
        size_t dyn_count = dyn_memsz / sizeof(Elf64_Dyn);
        std::vector<Elf64_Dyn> dyns(dyn_count);
        if (!m_proc->read_raw(dyn_gva, dyns.data(), dyn_memsz)) return deps;

        gva_t strtab_vaddr = 0;
        std::vector<uint64_t> needed_offsets;

        for (const auto& d : dyns)
        {
            if (d.d_tag == DT_STRTAB) strtab_vaddr = d.d_un.d_ptr;
            if (d.d_tag == DT_NEEDED) needed_offsets.push_back(d.d_un.d_val);
            if (d.d_tag == DT_NULL) break;
        }

        if (strtab_vaddr == 0) return deps;
        gva_t strtab_gva = (strtab_vaddr < m_base) ? (m_base + strtab_vaddr) : strtab_vaddr;

        for (uint64_t off : needed_offsets)
        {
            std::string dep_name = m_proc->read_string(strtab_gva + off, 128);
            if (!dep_name.empty())
            {
                deps.push_back(dep_name);
            }
        }

        return deps;
    }

    gva_t ModuleImpl::get_export(std::string_view symbol_name) const
    {
        if (!m_proc || m_base == 0 || symbol_name.empty()) return 0;

        auto phdrs = get_segments();
        gva_t dyn_vaddr = 0;
        size_t dyn_memsz = 0;

        for (const auto& ph : phdrs)
        {
            if (ph.p_type == PT_DYNAMIC)
            {
                dyn_vaddr = ph.p_vaddr;
                dyn_memsz = ph.p_memsz;
                break;
            }
        }
        if (dyn_vaddr == 0 || dyn_memsz == 0) return 0;

        gva_t dyn_gva = (dyn_vaddr < m_base) ? (m_base + dyn_vaddr) : dyn_vaddr;
        size_t dyn_count = dyn_memsz / sizeof(Elf64_Dyn);
        std::vector<Elf64_Dyn> dyns(dyn_count);
        if (!m_proc->read_raw(dyn_gva, dyns.data(), dyn_memsz)) return 0;

        gva_t strtab_vaddr = 0;
        gva_t symtab_vaddr = 0;

        for (const auto& d : dyns)
        {
            if (d.d_tag == DT_STRTAB) strtab_vaddr = d.d_un.d_ptr;
            if (d.d_tag == DT_SYMTAB) symtab_vaddr = d.d_un.d_ptr;
            if (d.d_tag == DT_NULL) break;
        }

        if (strtab_vaddr == 0 || symtab_vaddr == 0) return 0;
        gva_t strtab_gva = (strtab_vaddr < m_base) ? (m_base + strtab_vaddr) : strtab_vaddr;
        gva_t symtab_gva = (symtab_vaddr < m_base) ? (m_base + symtab_vaddr) : symtab_vaddr;

        constexpr size_t BATCH_SIZE = 256;
        std::vector<Elf64_Sym> sym_batch(BATCH_SIZE);

        for (size_t batch_idx = 0; batch_idx < 50; batch_idx++)
        {
            gva_t batch_gva = symtab_gva + batch_idx * BATCH_SIZE * sizeof(Elf64_Sym);
            if (!m_proc->read_raw(batch_gva, sym_batch.data(), BATCH_SIZE * sizeof(Elf64_Sym))) break;

            for (size_t i = 0; i < BATCH_SIZE; i++)
            {
                const auto& sym = sym_batch[i];
                if (sym.st_name == 0 && sym.st_value == 0 && batch_idx > 0) continue;

                if (sym.st_name != 0)
                {
                    std::string s_name = m_proc->read_string(strtab_gva + sym.st_name, 128);
                    if (s_name == symbol_name)
                    {
                        return m_base + sym.st_value;
                    }
                }
            }
        }

        return 0;
    }

} // namespace gpg::core
