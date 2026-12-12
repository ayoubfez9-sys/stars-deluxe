#pragma once
#include <cstdint>

namespace OneScreen {

// The HD overlay hides a pane when it or one of its 5 nearest ancestors matches a hidden name.
// Checked for every pane the game lays out (~1100 a frame on the battle Bag's item page), the
// walk compared the same parents again for each sibling; interpreted on iOS (no JIT) that was
// enough to drop the page under full speed. This remembers, per frame, how far up each pane's
// nearest match is, so a walk stops at the first ancestor already answered. Same answers as
// the plain walk, the 6-level window included.
struct PaneHideMemo
{
    static constexpr int Window = 6;                 // the pane and 5 ancestors
    static constexpr unsigned Slots = 2048;          // by pane address: one compare per lookup
    static constexpr uint8_t None = 0xFF;            // no match in the pane's window
    struct Entry { uint32_t pane = 0, frame = 0; uint8_t distance = None; };
    Entry entry[Slots];

    // parent(p): its parent, 0 at the root or when it can't be read; match(p): its name is hidden.
    template<class Parent, class Match>
    bool Hidden(uint32_t pane, uint32_t now, Parent parent, Match match)
    {
        uint32_t chain[Window];
        int n = 0, found = -1;          // found: distance from `pane` of the match, -1 none
        bool ended = false;             // the chain ran out (root or unreadable) inside the window
        for (uint32_t at = pane; n < Window; at = parent(at))
        {
            if (at == 0) { ended = true; break; }
            const Entry &e = entry[(at >> 4) % Slots];
            if (e.pane == at && e.frame == now)
            {
                // Its window reaches at least as far up as ours and those of the panes below it.
                if (e.distance == None) { Store(chain, n, -1, true, now); return false; }
                found = n + e.distance < Window ? n + e.distance : -1;
                Store(chain, n, found, false, now);
                return found >= 0;
            }
            chain[n++] = at;
            if (match(at)) { found = n - 1; break; }
        }
        Store(chain, n, found, ended, now);
        return found >= 0;
    }

private:
    // chain[i]'s nearest match is found - i up; with none found, only a chain that ended
    // inside the window says the same for the ancestors (their windows end there too).
    void Store(const uint32_t *chain, int n, int found, bool ended, uint32_t now)
    {
        for (int i = 0; i < n; i++)
        {
            if (found < 0 && i > 0 && !ended) break;
            if (found >= 0 && i > found) break;
            Entry &e = entry[(chain[i] >> 4) % Slots];
            e.pane = chain[i];
            e.frame = now;
            e.distance = found >= 0 ? (uint8_t)(found - i) : None;
        }
    }
};

}
