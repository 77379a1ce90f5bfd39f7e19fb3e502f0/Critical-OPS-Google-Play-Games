#pragma once

#include "gpg/Types.hpp"

#include <memory>
#include <vector>
#include <windows.h>

namespace gpg::core
{

    struct RamSlab
    {
        hva_t hva_base{0};
        uint64_t gpa_base{0};
        uint64_t size{0};
    };

    class Emulator
    {
    public:
        static std::shared_ptr<Emulator> attach(DWORD preferred_pid = 0);
        static std::vector<std::shared_ptr<Emulator>> attach_candidates(DWORD preferred_pid = 0);
        static std::vector<DWORD> get_candidate_pids(DWORD preferred_pid = 0);
        ~Emulator();

        Emulator(const Emulator&) = delete;
        Emulator& operator=(const Emulator&) = delete;

        hva_t gpa_to_hva(gpa_t gpa) const noexcept;
        bool read_hva(hva_t hva, void* buffer, size_t size) const noexcept;
        bool read_gpa(gpa_t gpa, void* buffer, size_t size) const noexcept;
        uint64_t read_u64_gpa(gpa_t gpa) const noexcept;

        DWORD pid() const noexcept
        {
            return m_pid;
        }
        HANDLE handle() const noexcept
        {
            return m_handle;
        }

        const RamSlab& low_ram() const noexcept
        {
            return m_low_ram;
        }
        const RamSlab& high_ram() const noexcept
        {
            return m_high_ram;
        }

    private:
        Emulator() = default;
        static std::shared_ptr<Emulator> try_attach_pid(DWORD pid);

        DWORD m_pid{0};
        HANDLE m_handle{nullptr};

        RamSlab m_low_ram{};  // GPA 0x00000000 to ~0xD0000000 (3.25 GB)
        RamSlab m_high_ram{}; // GPA 0x100000000 to ~0x1B0000000 (2.75 GB)

        bool discover_memory_slabs();
    };

} // namespace gpg::core
