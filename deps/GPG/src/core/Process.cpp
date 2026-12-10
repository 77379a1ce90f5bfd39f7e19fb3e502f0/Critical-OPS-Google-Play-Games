#include "Process.hpp"
#include "Paging.hpp"

#include <algorithm>
#include <atomic>
#include <cstring>
#include <format>
#include <mutex>
#include <thread>

namespace gpg::core
{

    std::shared_ptr<ProcessImpl> ProcessImpl::attach(std::string_view package_name, DWORD preferred_pid, const std::atomic<bool>* cancel)
    {
        auto candidates = Emulator::attach_candidates(preferred_pid);
        if (candidates.empty())
        {
            throw std::runtime_error("Failed to find any running crosvm hypervisor instance.");
        }

        for (auto& emu : candidates)
        {
            if (cancel && cancel->load(std::memory_order_relaxed))
            {
                return nullptr;
            }
            auto proc = std::make_shared<ProcessImpl>();
            proc->m_emu = std::move(emu);

            if (proc->locate_task(package_name, cancel))
            {
                return proc;
            }
        }

        throw std::runtime_error(std::format("Android process matching '{}' not found in any crosvm instance.", package_name));
    }

    bool ProcessImpl::is_alive() const noexcept
    {
        if (!m_emu || m_pid == 0 || m_cr3 == 0 || m_task_struct_gpa == 0)
        {
            return false;
        }

        // 1. Verify that crosvm.exe host process is still running
        DWORD exit_code = 0;
        if (GetExitCodeProcess(m_emu->handle(), &exit_code) && exit_code != STILL_ACTIVE)
        {
            return false;
        }

        // 2. Check task_struct in guest RAM: pid and tgid must still match m_pid
        uint32_t current_pid = 0;
        uint32_t current_tgid = 0;
        if (!m_emu->read_gpa(m_task_struct_gpa, &current_pid, sizeof(current_pid)))
        {
            return false;
        }
        if (current_pid != m_pid)
        {
            return false;
        }
        if (!m_emu->read_gpa(m_task_struct_gpa + 4, &current_tgid, sizeof(current_tgid)))
        {
            return false;
        }
        if (current_tgid != m_pid)
        {
            return false;
        }

        // 3. Verify task->mm is still valid (not an exiting/zombie process)
        if (m_task_struct_gpa >= 144)
        {
            uint64_t mm_kva = m_emu->read_u64_gpa(m_task_struct_gpa - 144);
            if (mm_kva < 0xFFFF800000000000ULL || mm_kva > 0xFFFFFFFFFFFFF000ULL)
            {
                return false;
            }
        }

        // 4. Verify that CR3 page table base GPA is still mapped in host memory
        if (m_emu->gpa_to_hva(m_cr3) == 0)
        {
            return false;
        }

        return true;
    }

    bool ProcessImpl::locate_task(std::string_view package_name, const std::atomic<bool>* cancel)
    {
        if (package_name.empty() || !m_emu) return false;

        constexpr size_t CHUNK = 2 * 1024 * 1024;
        constexpr size_t OVERLAP = 4096;

        std::atomic<bool> found{false};
        std::atomic<uint64_t> known_page_offset{0};
        std::mutex found_mtx;
        std::string pkg_str(package_name);

        auto should_stop = [&]() -> bool
        {
            return found.load(std::memory_order_relaxed) || (cancel && cancel->load(std::memory_order_relaxed));
        };

        auto scan_ram_range = [&](uint64_t ram_start, uint64_t ram_end)
        {
            if (ram_start >= ram_end || should_stop()) return;

            const uint64_t total_ram = ram_end - ram_start;
            const unsigned int hw = std::thread::hardware_concurrency();
            unsigned int max_threads = (hw >= 8u) ? 2u : 1u;
            if (total_ram < CHUNK * 2)
            {
                max_threads = 1u;
            }

            uint64_t slice_size = (total_ram + max_threads - 1) / max_threads;
            slice_size = (slice_size + 0xFFFULL) & ~0xFFFULL;

            std::vector<std::thread> workers;
            workers.reserve(max_threads);

            for (unsigned int t = 0; t < max_threads; t++)
            {
                uint64_t t_start = ram_start + static_cast<uint64_t>(t) * slice_size;
                if (t_start >= ram_end) break;

                uint64_t t_end = std::min(ram_end, t_start + slice_size + CHUNK);

                workers.emplace_back(
                    [this, &pkg_str, t_start, t_end, &found, &known_page_offset, &found_mtx, &should_stop]()
                    {
                        SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL);
                        std::vector<uint8_t> chunk(CHUNK);
                        uint32_t chunks_scanned = 0;

                        for (uint64_t gpa = t_start; gpa < t_end && !should_stop(); )
                        {
                            size_t to_scan = (t_end - gpa < CHUNK) ? static_cast<size_t>(t_end - gpa) : CHUNK;
                            if (to_scan < 8) break;
                            if (!m_emu->read_gpa(gpa, chunk.data(), to_scan))
                            {
                                if (gpa + to_scan >= t_end) break;
                                gpa += (CHUNK - OVERLAP);
                                continue;
                            }

                            if ((++chunks_scanned & 15u) == 0u)
                            {
                                Sleep(1);
                            }

                            auto try_page_offset = [&](uint64_t hit_gpa, uint64_t mm_kva, uint64_t page_offset) -> bool
                            {
                                if (mm_kva <= page_offset) return false;

                                const gpa_t mm_gpa = mm_kva - page_offset;
                                if (m_emu->gpa_to_hva(mm_gpa) == 0) return false;

                                // Batch-read mm_struct [0x48 .. 0x158): pgd at +0x48, arg_start at +0x150
                                uint8_t mm_buf[0x110];
                                if (!m_emu->read_gpa(mm_gpa + 0x48, mm_buf, sizeof(mm_buf))) return false;

                                const uint64_t pgd_kva = *reinterpret_cast<const uint64_t*>(mm_buf);
                                const gva_t arg_start = *reinterpret_cast<const uint64_t*>(mm_buf + 0x108);
                                if (pgd_kva <= page_offset || pgd_kva > 0xFFFFFFFFFFFFF000ULL) return false;

                                const gpa_t cr3 = pgd_kva - page_offset;
                                if ((cr3 & 0xFFFULL) != 0 || cr3 == 0 || m_emu->gpa_to_hva(cr3) == 0) return false;
                                if (arg_start < 0x10000ULL || arg_start >= 0x800000000000ULL) return false;

                                const gpa_t arg_gpa = walk_page_table(m_emu.get(), cr3, arg_start);
                                if (arg_gpa == 0 || m_emu->gpa_to_hva(arg_gpa) == 0) return false;

                                const uint64_t page_off = arg_start & 0xFFFULL;
                                const size_t to_read = std::min<size_t>(256, 4096 - page_off);
                                char cmd_buf[257]{};
                                if (!m_emu->read_gpa(arg_gpa, cmd_buf, to_read)) return false;
                                cmd_buf[to_read] = '\0';

                                if (known_page_offset.load(std::memory_order_relaxed) == 0)
                                {
                                    known_page_offset.store(page_offset, std::memory_order_relaxed);
                                }

                                if (strcmp(cmd_buf, pkg_str.c_str()) == 0 ||
                                    strncmp(cmd_buf, pkg_str.c_str(), pkg_str.length()) == 0)
                                {
                                    std::lock_guard<std::mutex> lock(found_mtx);
                                    if (!found.load(std::memory_order_relaxed))
                                    {
                                        m_pid = *reinterpret_cast<const uint32_t*>(chunk.data() + (hit_gpa - gpa));
                                        m_comm = cmd_buf;
                                        m_task_struct_gpa = hit_gpa;
                                        m_mm_struct_gpa = mm_gpa;
                                        m_page_offset = page_offset;
                                        m_cr3 = cr3;
                                        m_arg_start = arg_start;
                                        found.store(true, std::memory_order_release);
                                    }
                                    return true;
                                }
                                return false;
                            };

                            // 8-byte aligned step: in Linux 6.1 x86_64 task_struct slab objects are at least 8-byte aligned
                            for (size_t i = 0; i <= to_scan - 8; i += 8)
                            {
                                if (should_stop()) return;

                                const uint32_t pid_val = *reinterpret_cast<const uint32_t*>(chunk.data() + i);
                                const uint32_t tgid_val = *reinterpret_cast<const uint32_t*>(chunk.data() + i + 4);

                                // In Linux task_struct, pid and tgid match for thread group leader
                                if (pid_val <= 100 || pid_val >= 32768 || pid_val != tgid_val) continue;

                                const uint64_t hit_gpa = gpa + i;
                                if (hit_gpa < 144) continue;

                                // Read mm pointer directly from buffered chunk when in bounds (zero syscall)
                                const uint64_t mm_kva = (i >= 144)
                                    ? *reinterpret_cast<const uint64_t*>(chunk.data() + i - 144)
                                    : m_emu->read_u64_gpa(hit_gpa - 144);
                                if ((mm_kva & 0x7ULL) != 0 || mm_kva < 0xFFFF800000000000ULL || mm_kva > 0xFFFFFFFFFFFFF000ULL) continue;

                                const uint64_t cached_po = known_page_offset.load(std::memory_order_relaxed);
                                if (cached_po != 0)
                                {
                                    if (try_page_offset(hit_gpa, mm_kva, cached_po)) return;
                                    continue;
                                }

                                // Dynamically derive Linux PAGE_OFFSET with zero hardcoded offsets
                                const uint64_t page_offset_base = mm_kva & 0xFFFFFFFFC0000000ULL;
                                for (long delta = -6; delta <= 6; delta++)
                                {
                                    if (should_stop()) return;
                                    const uint64_t page_offset = static_cast<uint64_t>(static_cast<int64_t>(page_offset_base) + delta * 0x40000000LL);
                                    if (try_page_offset(hit_gpa, mm_kva, page_offset)) return;
                                }
                            }
                            if (gpa + to_scan >= t_end) break;
                            gpa += (CHUNK - OVERLAP);
                        }
                    });
            }

            for (auto& w : workers)
            {
                if (w.joinable())
                {
                    w.join();
                }
            }
        };

        // 1. Scan all of Low RAM (kernel SLAB task_struct can live below 512MB, e.g. ~0x13A70000)
        if (m_emu->low_ram().size > 0)
        {
            scan_ram_range(0x0ULL, m_emu->low_ram().size);
        }

        // 2. If not found, scan High RAM
        if (!should_stop() && m_emu->high_ram().size > 0)
        {
            scan_ram_range(m_emu->high_ram().gpa_base, m_emu->high_ram().gpa_base + m_emu->high_ram().size);
        }

        return found.load(std::memory_order_acquire);
    }

    gpa_t ProcessImpl::translate_gva(gva_t gva) noexcept
    {
        if (m_cr3 == 0 || !m_emu) return 0;
        return walk_page_table(m_emu.get(), m_cr3, gva);
    }

    hva_t ProcessImpl::gva_to_hva(gva_t gva) noexcept
    {
        if (m_tlb_enabled)
        {
            hva_t cached = m_tlb.lookup(gva);
            if (cached != 0) return cached;
        }

        gpa_t gpa = walk_page_table(m_emu.get(), m_cr3, gva);
        if (gpa == 0) return 0;

        hva_t hva = m_emu->gpa_to_hva(gpa);
        if (hva != 0 && m_tlb_enabled)
        {
            m_tlb.insert(gva, hva);
        }
        return hva;
    }

    bool ProcessImpl::read_raw(gva_t gva, void* buffer, size_t size) noexcept
    {
        if (gva == 0 || buffer == nullptr || size == 0) return false;

        size_t bytes_read = 0;
        uint8_t* out = reinterpret_cast<uint8_t*>(buffer);

        while (bytes_read < size)
        {
            gva_t cur_gva = gva + bytes_read;
            uint64_t page_offset = cur_gva & 0xFFFULL;
            size_t to_read_in_page = std::min(size - bytes_read, static_cast<size_t>(4096 - page_offset));

            hva_t hva = gva_to_hva(cur_gva);
            if (hva == 0) return false;

            if (!m_emu->read_hva(hva, out + bytes_read, to_read_in_page))
            {
                return false;
            }

            bytes_read += to_read_in_page;
        }
        return true;
    }

    std::vector<uint8_t> ProcessImpl::read_bytes(gva_t gva, size_t size) const
    {
        std::vector<uint8_t> buf(size);
        if (!const_cast<ProcessImpl*>(this)->read_raw(gva, buf.data(), size))
        {
            buf.clear();
        }
        return buf;
    }

    std::string ProcessImpl::read_string(gva_t gva, size_t max_len) noexcept
    {
        std::string result;
        result.reserve(32);
        for (size_t i = 0; i < max_len; i++)
        {
            char c = 0;
            if (!read_raw(gva + i, &c, 1) || c == '\0') break;
            result.push_back(c);
        }
        return result;
    }

    std::u16string ProcessImpl::read_u16string(gva_t gva, size_t max_len) noexcept
    {
        std::u16string result;
        result.reserve(32);
        for (size_t i = 0; i < max_len; i++)
        {
            char16_t c = 0;
            if (!read_raw(gva + i * sizeof(char16_t), &c, sizeof(c)) || c == u'\0') break;
            result.push_back(c);
        }
        return result;
    }

    gva_t ProcessImpl::read_pointer_chain(gva_t base, std::span<const uint64_t> offsets) noexcept
    {
        gva_t current = base;
        for (size_t i = 0; i < offsets.size(); i++)
        {
            current = current + offsets[i];
            if (i + 1 < offsets.size())
            {
                gva_t next = 0;
                if (!read_raw(current, &next, sizeof(next)) || next == 0) return 0;
                current = next;
            }
        }
        return current;
    }

    static size_t compute_elf_mod_size(ProcessImpl* proc, gva_t elf_gva)
    {
        Elf64_Ehdr ehdr{};
        if (!proc->read_raw(elf_gva, &ehdr, sizeof(ehdr))) return 0;
        if (memcmp(ehdr.e_ident, ELFMAG, 4) != 0 || ehdr.e_phnum == 0 || ehdr.e_phnum > 64) return 0;

        Elf64_Phdr phdrs[64];
        if (!proc->read_raw(elf_gva + ehdr.e_phoff, phdrs, ehdr.e_phnum * sizeof(Elf64_Phdr))) return 0;

        size_t mod_size = 0;
        for (uint16_t k = 0; k < ehdr.e_phnum; k++)
        {
            if (phdrs[k].p_type == PT_LOAD)
            {
                size_t seg_end = phdrs[k].p_vaddr + phdrs[k].p_memsz;
                if (seg_end > mod_size) mod_size = seg_end;
            }
        }
        return mod_size;
    }

    std::shared_ptr<ModuleImpl> ProcessImpl::find_module_internal(std::string_view target_name, bool stop_on_first)
    {
        if (!m_emu || m_cr3 == 0 || m_mm_struct_gpa == 0 || m_page_offset == 0) return nullptr;

        // Linux 6.1 x86_64: mm_struct + 0x08 is mm_mt.ma_root (maple_tree root)
        uint64_t root_entry = m_emu->read_u64_gpa(m_mm_struct_gpa + 0x08);
        if (root_entry <= m_page_offset) return nullptr;

        struct VmaInfo
        {
            uint64_t start{0};
            uint64_t end{0};
            uint64_t flags{0};
        };

        std::vector<uint64_t> vma_kvas;
        std::vector<std::pair<uint64_t, int>> stack;
        stack.emplace_back(root_entry, 0);
        constexpr size_t kMaxMapleNodes = 8192;
        size_t visited_nodes = 0;

        while (!stack.empty() && visited_nodes < kMaxMapleNodes)
        {
            auto [entry, depth] = stack.back();
            stack.pop_back();
            if (entry <= m_page_offset || depth > 10) continue;

            if ((entry & 0x7ULL) == 0)
            {
                vma_kvas.push_back(entry);
                continue;
            }

            ++visited_nodes;
            const uint64_t type = (entry >> 3) & 0xFULL;
            const uint64_t node_gpa = (entry & ~0xFFULL) - m_page_offset;
            uint64_t node_words[32]{};
            if (!m_emu->read_gpa(node_gpa, node_words, sizeof(node_words))) continue;

            auto push_slots = [&](size_t byte_offset, int count)
            {
                const size_t base_word = byte_offset / 8;
                for (int i = count - 1; i >= 0; --i)
                {
                    const uint64_t child = node_words[base_word + static_cast<size_t>(i)];
                    if (child > m_page_offset) stack.emplace_back(child, depth + 1);
                }
            };

            if (type == 3) push_slots(0x50, 10);       // maple_arange_64
            else if (type == 1 || type == 2) push_slots(0x80, 16); // maple_leaf_64 / maple_range_64
            else if (type == 0) push_slots(0x08, 31);  // maple_dense
        }

        const uint64_t expected_mm_kva = m_mm_struct_gpa + m_page_offset;
        std::unordered_map<std::string, std::vector<VmaInfo>> named_vmas;

        for (uint64_t vma_kva : vma_kvas)
        {
            const uint64_t vma_gpa = vma_kva - m_page_offset;
            uint64_t vma_words[18]{};
            if (!m_emu->read_gpa(vma_gpa, vma_words, sizeof(vma_words))) continue;

            // Validate mm_struct back-pointer at vm_area_struct + 0x10
            if (vma_words[2] != expected_mm_kva) continue;

            const uint64_t vm_start = vma_words[0];
            const uint64_t vm_end = vma_words[1];
            if (vm_start >= vm_end || vm_end >= 0x800000000000ULL) continue;

            const uint64_t vm_file = vma_words[17]; // 0x88 / 8 = 17
            if (vm_file <= m_page_offset || (vm_file & 0x7ULL) != 0) continue;
            const uint64_t file_gpa = vm_file - m_page_offset;
            if (m_emu->gpa_to_hva(file_gpa) == 0) continue;

            const uint64_t dentry = m_emu->read_u64_gpa(file_gpa + 0x18);
            if (dentry <= m_page_offset || (dentry & 0x7ULL) != 0) continue;
            const uint64_t dentry_gpa = dentry - m_page_offset;
            if (m_emu->gpa_to_hva(dentry_gpa) == 0) continue;

            const uint64_t name_kva = m_emu->read_u64_gpa(dentry_gpa + 0x28);
            if (name_kva <= m_page_offset) continue;

            char name_buf[128]{};
            if (!m_emu->read_gpa(name_kva - m_page_offset, name_buf, sizeof(name_buf) - 1)) continue;
            name_buf[sizeof(name_buf) - 1] = '\0';

            std::string_view fname(name_buf);
            if (fname.empty()) continue;
            if (!target_name.empty() && fname != target_name) continue;

            const uint64_t vm_flags = vma_words[4]; // 0x20 / 8 = 4
            named_vmas[std::string(fname)].push_back({vm_start, vm_end, vm_flags});
        }

        constexpr uint64_t VM_EXEC_FLAG = 0x04ULL;
        for (const auto& [name, vmas] : named_vmas)
        {
            std::shared_ptr<ModuleImpl> fallback_mod;
            std::shared_ptr<ModuleImpl> exec_mod;

            for (const auto& v : vmas)
            {
                const size_t mod_size = compute_elf_mod_size(this, v.start);
                if (mod_size == 0) continue;

                // Prefer the live linker-mapped ELF image (has a VM_EXEC segment inside [base, base + mod_size))
                bool has_exec_segment = false;
                for (const auto& seg : vmas)
                {
                    if ((seg.flags & VM_EXEC_FLAG) != 0 && seg.start >= v.start && seg.start < v.start + mod_size)
                    {
                        has_exec_segment = true;
                        break;
                    }
                }

                auto mod = std::make_shared<ModuleImpl>(this, v.start, mod_size, name);
                if (has_exec_segment)
                {
                    exec_mod = std::move(mod);
                    break;
                }
                if (!fallback_mod)
                {
                    fallback_mod = std::move(mod);
                }
            }

            auto chosen = exec_mod ? exec_mod : fallback_mod;
            if (chosen)
            {
                m_module_cache[name] = chosen;
                if (stop_on_first && !target_name.empty() && name == target_name)
                {
                    return chosen;
                }
            }
        }

        if (!stop_on_first && !m_module_cache.empty())
        {
            m_modules_fully_cached = true;
        }
        return nullptr;
    }

    std::shared_ptr<ModuleImpl> ProcessImpl::get_module(std::string_view module_name)
    {
        if (module_name.empty()) return nullptr;

        std::string mod_str(module_name);

        // 1. Check in-memory cache
        auto it = m_module_cache.find(mod_str);
        if (it != m_module_cache.end())
        {
            const auto& cached = it->second;
            uint8_t magic[4]{};
            if (read_raw(cached->base(), magic, 4) && magic[0] == 0x7F && magic[1] == 'E' && magic[2] == 'L' && magic[3] == 'F')
            {
                return cached;
            }
            flush_module_cache();
        }

        // 2. Scan with early-exit on first match
        return find_module_internal(module_name, true);
    }

    std::vector<std::shared_ptr<ModuleImpl>> ProcessImpl::get_all_modules()
    {
        if (!m_modules_fully_cached)
        {
            find_module_internal("", false);
        }

        std::vector<std::shared_ptr<ModuleImpl>> result;
        result.reserve(m_module_cache.size());
        for (const auto& [name, mod] : m_module_cache)
        {
            result.push_back(mod);
        }
        return result;
    }

    void ProcessImpl::flush_module_cache() noexcept
    {
        m_module_cache.clear();
        m_modules_fully_cached = false;
    }

} // namespace gpg::core
