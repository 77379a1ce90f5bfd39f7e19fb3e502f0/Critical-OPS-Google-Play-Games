#include "Paging.hpp"

namespace gpg::core
{

    gpa_t walk_page_table(const Emulator* emu, gpa_t cr3, gva_t gva) noexcept
    {
        if (cr3 == 0 || emu == nullptr) return 0;

        int pml4_idx = x86_paging::pml4_index(gva);
        int pdpt_idx = x86_paging::pdpt_index(gva);
        int pd_idx = x86_paging::pd_index(gva);
        int pt_idx = x86_paging::pt_index(gva);
        uint64_t offset = x86_paging::page_offset(gva);

        // 1. PML4 (Level 4)
        uint64_t pml4_entry = emu->read_u64_gpa(cr3 + (pml4_idx * 8));
        if (!(pml4_entry & x86_paging::PTE_PRESENT)) return 0;

        // 2. PDPT (Level 3)
        gpa_t pdpt_gpa = pml4_entry & x86_paging::ADDR_MASK_4K;
        uint64_t pdpt_entry = emu->read_u64_gpa(pdpt_gpa + (pdpt_idx * 8));
        if (!(pdpt_entry & x86_paging::PTE_PRESENT)) return 0;

        // Check for 1GB huge page
        if (pdpt_entry & x86_paging::PTE_PS)
        {
            return (pdpt_entry & x86_paging::ADDR_MASK_1G) | (gva & 0x3FFFFFFFULL);
        }

        // 3. PD (Level 2)
        gpa_t pd_gpa = pdpt_entry & x86_paging::ADDR_MASK_4K;
        uint64_t pd_entry = emu->read_u64_gpa(pd_gpa + (pd_idx * 8));
        if (!(pd_entry & x86_paging::PTE_PRESENT)) return 0;

        // Check for 2MB large page
        if (pd_entry & x86_paging::PTE_PS)
        {
            return (pd_entry & x86_paging::ADDR_MASK_2M) | (gva & 0x1FFFFFULL);
        }

        // 4. PT (Level 1)
        gpa_t pt_gpa = pd_entry & x86_paging::ADDR_MASK_4K;
        uint64_t pt_entry = emu->read_u64_gpa(pt_gpa + (pt_idx * 8));
        if (!(pt_entry & x86_paging::PTE_PRESENT)) return 0;

        // Standard 4KB page
        return (pt_entry & x86_paging::ADDR_MASK_4K) | offset;
    }

} // namespace gpg::core
