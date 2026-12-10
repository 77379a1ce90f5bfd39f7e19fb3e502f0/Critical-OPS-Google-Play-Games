#include "Emulator.hpp"

#include <algorithm>
#include <map>
#include <psapi.h>
#include <stdexcept>
#include <string>
#include <tlhelp32.h>
#include <vector>

namespace gpg::core
{

    static void enable_debug_privilege()
    {
        HANDLE token = nullptr;
        if (!OpenProcessToken(GetCurrentProcess(), TOKEN_ADJUST_PRIVILEGES | TOKEN_QUERY, &token))
        {
            return;
        }

        TOKEN_PRIVILEGES tp{};
        tp.PrivilegeCount = 1;
        tp.Privileges[0].Attributes = SE_PRIVILEGE_ENABLED;
        if (LookupPrivilegeValueW(nullptr, SE_DEBUG_NAME, &tp.Privileges[0].Luid))
        {
            AdjustTokenPrivileges(token, FALSE, &tp, sizeof(tp), nullptr, nullptr);
        }
        CloseHandle(token);
    }

    std::shared_ptr<Emulator> Emulator::try_attach_pid(DWORD pid)
    {
        if (pid == 0) return nullptr;
        HANDLE h = OpenProcess(PROCESS_QUERY_INFORMATION | PROCESS_VM_READ, FALSE, pid);
        if (!h) return nullptr;

        auto emu = std::shared_ptr<Emulator>(new Emulator());
        emu->m_pid = pid;
        emu->m_handle = h;

        if (!emu->discover_memory_slabs())
        {
            return nullptr;
        }

        return emu;
    }

    std::vector<DWORD> Emulator::get_candidate_pids(DWORD preferred_pid)
    {
        std::vector<DWORD> pids;
        if (preferred_pid != 0)
        {
            pids.push_back(preferred_pid);
        }

        HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
        if (snap == INVALID_HANDLE_VALUE) return pids;

        struct Candidate
        {
            DWORD pid;
            SIZE_T ws;
        };
        std::vector<Candidate> candidates;

        PROCESSENTRY32W pe{};
        pe.dwSize = sizeof(pe);
        if (Process32FirstW(snap, &pe))
        {
            do
            {
                std::wstring name(pe.szExeFile);
                std::transform(name.begin(), name.end(), name.begin(), ::towlower);
                if (name == L"crosvm.exe")
                {
                    if (pe.th32ProcessID == preferred_pid) continue;

                    HANDLE h = OpenProcess(PROCESS_QUERY_INFORMATION | PROCESS_VM_READ, FALSE, pe.th32ProcessID);
                    if (h)
                    {
                        PROCESS_MEMORY_COUNTERS pmc{};
                        pmc.cb = sizeof(pmc);
                        if (GetProcessMemoryInfo(h, &pmc, sizeof(pmc)))
                        {
                            // Consider any crosvm holding substantial memory (>200 MB)
                            if (pmc.WorkingSetSize > 200 * 1024 * 1024)
                            {
                                candidates.push_back({pe.th32ProcessID, pmc.WorkingSetSize});
                            }
                        }
                        CloseHandle(h);
                    }
                }
            } while (Process32NextW(snap, &pe));
        }
        CloseHandle(snap);

        std::sort(candidates.begin(), candidates.end(), [](const auto& a, const auto& b) { return a.ws > b.ws; });

        for (const auto& c : candidates)
        {
            pids.push_back(c.pid);
        }

        return pids;
    }

    std::vector<std::shared_ptr<Emulator>> Emulator::attach_candidates(DWORD preferred_pid)
    {
        enable_debug_privilege();
        if (preferred_pid != 0)
        {
            if (auto preferred = try_attach_pid(preferred_pid))
            {
                return {std::move(preferred)};
            }
        }
        auto pids = get_candidate_pids(preferred_pid);
        std::vector<std::shared_ptr<Emulator>> emus;
        for (DWORD pid : pids)
        {
            auto emu = try_attach_pid(pid);
            if (emu)
            {
                emus.push_back(std::move(emu));
            }
        }
        return emus;
    }

    std::shared_ptr<Emulator> Emulator::attach(DWORD preferred_pid)
    {
        enable_debug_privilege();
        if (preferred_pid != 0)
        {
            auto emu = try_attach_pid(preferred_pid);
            if (emu) return emu;
        }

        auto emus = attach_candidates(preferred_pid);
        if (!emus.empty())
        {
            return emus.front();
        }

        throw std::runtime_error("Failed to find and attach to any crosvm.exe hypervisor process.");
    }

    Emulator::~Emulator()
    {
        if (m_handle)
        {
            CloseHandle(m_handle);
            m_handle = nullptr;
        }
    }

    bool Emulator::discover_memory_slabs()
    {
        MEMORY_BASIC_INFORMATION mbi{};
        uintptr_t addr = 0;

        struct AllocSpan
        {
            uintptr_t alloc_base;
            size_t total_size;
            DWORD type;
        };
        std::map<uintptr_t, AllocSpan> allocs;

        while (VirtualQueryEx(m_handle, reinterpret_cast<LPCVOID>(addr), &mbi, sizeof(mbi)) == sizeof(mbi))
        {
            uintptr_t ab = reinterpret_cast<uintptr_t>(mbi.AllocationBase);
            if (ab != 0)
            {
                auto& span = allocs[ab];
                span.alloc_base = ab;
                span.total_size += mbi.RegionSize;
                span.type = mbi.Type;
            }

            uintptr_t next = reinterpret_cast<uintptr_t>(mbi.BaseAddress) + mbi.RegionSize;
            if (next <= addr) break;
            addr = next;
        }

        for (const auto& [ab, span] : allocs)
        {
            if (span.type == MEM_MAPPED)
            {
                // Low RAM: ~3.25 GB (GPA 0x0 to 0xD0000000)
                if (span.total_size >= 0xC0000000ULL && span.total_size <= 0xE0000000ULL)
                {
                    m_low_ram.hva_base = ab;
                    m_low_ram.gpa_base = 0;
                    m_low_ram.size = span.total_size;
                }
                // High RAM: ~2.75 GB (GPA 0x100000000 to 0x1B0000000)
                else if (span.total_size >= 0xA0000000ULL && span.total_size <= 0xC0000000ULL)
                {
                    m_high_ram.hva_base = ab;
                    m_high_ram.gpa_base = 0x100000000ULL;
                    m_high_ram.size = span.total_size;
                }
            }
        }

        return (m_low_ram.hva_base != 0 && m_high_ram.hva_base != 0);
    }

    hva_t Emulator::gpa_to_hva(gpa_t gpa) const noexcept
    {
        if (gpa < m_low_ram.size)
        {
            return m_low_ram.hva_base + static_cast<hva_t>(gpa);
        }
        else if (gpa >= m_high_ram.gpa_base && (gpa - m_high_ram.gpa_base) < m_high_ram.size)
        {
            return m_high_ram.hva_base + static_cast<hva_t>(gpa - m_high_ram.gpa_base);
        }
        return 0; // In MMIO PCI hole or unmapped
    }

    bool Emulator::read_hva(hva_t hva, void* buffer, size_t size) const noexcept
    {
        if (hva == 0 || buffer == nullptr || size == 0) return false;
        SIZE_T bytes_read = 0;
        return ReadProcessMemory(m_handle, reinterpret_cast<LPCVOID>(hva), buffer, size, &bytes_read) && bytes_read == size;
    }

    bool Emulator::read_gpa(gpa_t gpa, void* buffer, size_t size) const noexcept
    {
        hva_t hva = gpa_to_hva(gpa);
        if (hva == 0) return false;
        return read_hva(hva, buffer, size);
    }

    uint64_t Emulator::read_u64_gpa(gpa_t gpa) const noexcept
    {
        uint64_t val = 0;
        read_gpa(gpa, &val, sizeof(val));
        return val;
    }

} // namespace gpg::core
