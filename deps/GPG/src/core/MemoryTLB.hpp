#pragma once

#include "gpg/Types.hpp"

#include <array>
#include <cstdint>

namespace gpg::core
{

    class MemoryTLB
    {
    public:
        static constexpr size_t TLB_SIZE = 4096; // 4096 entries (covers 16 MB of active working set)

        struct Entry
        {
            uint64_t gva_page{0}; // GVA >> 12
            hva_t hva_page{0};    // HVA >> 12
            uint32_t gen{0};
        };

        MemoryTLB() noexcept = default;

        /// O(1) invalidation via generation bump; falls back to clearing array on wrap-around.
        void flush() noexcept
        {
            if (++m_gen == 0)
            {
                m_entries.fill(Entry{});
                m_gen = 1;
            }
            m_hits = 0;
            m_misses = 0;
        }

        inline hva_t lookup(gva_t gva) noexcept
        {
            uint64_t page = gva >> 12;
            size_t idx = page & (TLB_SIZE - 1);
            const auto& entry = m_entries[idx];

            if (entry.gen == m_gen && entry.gva_page == page)
            {
                m_hits++;
                return (entry.hva_page << 12) | x86_paging::page_offset(gva);
            }

            m_misses++;
            return 0; // Miss
        }

        inline void insert(gva_t gva, hva_t hva) noexcept
        {
            uint64_t gva_page = gva >> 12;
            uint64_t hva_page = hva >> 12;
            size_t idx = gva_page & (TLB_SIZE - 1);

            m_entries[idx].gva_page = gva_page;
            m_entries[idx].hva_page = hva_page;
            m_entries[idx].gen = m_gen;
        }

        uint64_t hits() const noexcept
        {
            return m_hits;
        }
        uint64_t misses() const noexcept
        {
            return m_misses;
        }
        double hit_rate() const noexcept
        {
            uint64_t total = m_hits + m_misses;
            return total > 0 ? (static_cast<double>(m_hits) / total) * 100.0 : 0.0;
        }

    private:
        std::array<Entry, TLB_SIZE> m_entries{};
        uint32_t m_gen{1};
        uint64_t m_hits{0};
        uint64_t m_misses{0};
    };

} // namespace gpg::core
