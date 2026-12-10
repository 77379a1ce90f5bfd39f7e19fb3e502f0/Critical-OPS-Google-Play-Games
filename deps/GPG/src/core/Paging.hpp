#pragma once

#include "Emulator.hpp"
#include "gpg/Types.hpp"

namespace gpg::core
{

    // 4-level x86_64 page table translation
    gpa_t walk_page_table(const Emulator* emu, gpa_t cr3, gva_t gva) noexcept;

} // namespace gpg::core
