#pragma once

#include <cstddef>
#include <cstdint>

namespace gpg
{

    // Virtual and physical address types
    using gva_t = uint64_t;  // Guest Virtual Address (used by Android apps)
    using gpa_t = uint64_t;  // Guest Physical Address (RAM layout)
    using hva_t = uintptr_t; // Host Virtual Address (inside crosvm.exe on Windows)

    constexpr size_t PAGE_SIZE_4K = 4096;
    constexpr size_t PAGE_SIZE_2M = 2 * 1024 * 1024;
    constexpr size_t PAGE_SIZE_1G = 1024 * 1024 * 1024;

    enum class WindowState
    {
        Closed,    // Target window does not exist or was closed
        Minimized, // Target window is minimized (in taskbar)
        Hidden,    // Target window is hidden / not visible
        Normal,    // Target window is restored / normal size
        Maximized  // Target window is maximized / fullscreen
    };

    inline const char* to_string(WindowState state)
    {
        switch (state)
        {
        case WindowState::Closed:
            return "Closed";
        case WindowState::Minimized:
            return "Minimized";
        case WindowState::Hidden:
            return "Hidden";
        case WindowState::Normal:
            return "Normal";
        case WindowState::Maximized:
            return "Maximized";
        default:
            return "Unknown";
        }
    }

    struct ViewportRect
    {
        int x{0};
        int y{0};
        int width{0};
        int height{0};
        bool is_valid{false};
        bool is_visible{false};
        WindowState state{WindowState::Closed};

        bool operator==(const ViewportRect& o) const = default;
    };

    namespace x86_paging
    {
        constexpr uint64_t PTE_PRESENT = 1ULL << 0;
        constexpr uint64_t PTE_RW = 1ULL << 1;
        constexpr uint64_t PTE_USER = 1ULL << 2;
        constexpr uint64_t PTE_PS = 1ULL << 7; // 2MB / 1GB Page Size
        constexpr uint64_t ADDR_MASK_4K = 0x000FFFFFFFFFF000ULL;
        constexpr uint64_t ADDR_MASK_2M = 0x000FFFFFFFE00000ULL;
        constexpr uint64_t ADDR_MASK_1G = 0x000FFFFFC0000000ULL;

        inline int pml4_index(gva_t va)
        {
            return (va >> 39) & 0x1FF;
        }
        inline int pdpt_index(gva_t va)
        {
            return (va >> 30) & 0x1FF;
        }
        inline int pd_index(gva_t va)
        {
            return (va >> 21) & 0x1FF;
        }
        inline int pt_index(gva_t va)
        {
            return (va >> 12) & 0x1FF;
        }
        inline uint64_t page_offset(gva_t va)
        {
            return va & 0xFFF;
        }
    } // namespace x86_paging

} // namespace gpg
