#pragma once

#include <cstdint>

namespace OneScreen
{
    // Memory pages already checked this frame, readable or not. The game's layout hook checks each
    // pane's ancestors before reading them; one system call per check, for every ancestor of
    // every pane, slowed the battle Bag's item page (hundreds of panes) from 30 to 24 fps.
    // Pages stay mapped within a frame, and the cache is dropped when the frame changes.
    struct ReadablePages
    {
        static constexpr unsigned Slots = 64;   // by page address: one compare per check
        uint32_t page[Slots];                   // the page, +1 when it was not readable
        uint32_t frame = 0;

        ReadablePages() { Clear(); }

        void Clear()
        {
            for (uint32_t &p : page) p = 0xFFFFFFFF;   // neither a page nor a page + 1
        }

        template<class Check>
        bool Readable(uint32_t address, uint32_t now, Check check)
        {
            if (now != frame) { Clear(); frame = now; }
            const uint32_t at = address & ~0xFFFu;
            uint32_t &slot = page[(at >> 12) % Slots];
            if (slot == at) return true;
            if (slot == at + 1) return false;
            const bool readable = check(address);
            slot = readable ? at : at + 1;
            return readable;
        }
    };
}
