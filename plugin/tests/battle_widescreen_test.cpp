#include "BattleWidescreen.hpp"
#include "ReadablePages.hpp"
#include "PaneHideMemo.hpp"
#include <random>
#include <algorithm>
#include <vector>

#include <cassert>
#include <iostream>
#include <map>
#include <vector>

namespace B = OneScreen::BattleWidescreen;

struct Fake
{
    B::Lifetime state;
    std::map<uint32_t, uint32_t> memory;
    std::vector<uint32_t> installs, removes;
    uint32_t target = 0;
    bool installOK = true, removeOK = true;

    void Load(uint32_t base)
    {
        memory[base + B::PerspectiveOffset] = 0xE92D4030;
        memory[base + B::PerspectiveOffset + 4] = 0xE1A05001;
        memory[base + B::DivideOffset] = 0xEEC01AA9;
    }
    bool Read(uint32_t a, uint32_t &w)
    {
        auto it = memory.find(a);
        if (it == memory.end()) return false;
        w = it->second;
        return true;
    }
    bool Remove()
    {
        // A remove after unmap must fail the test, even when removal fails.
        assert(memory.count(target));
        removes.push_back(target);
        if (!removeOK) return false;
        memory[target] = 0xE92D4030;
        target = 0;
        return true;
    }
    bool Unload(uint32_t base)
    {
        if (!state.BeforeUnload(base, [&] { return Remove(); })) return false;
        memory.erase(base + B::PerspectiveOffset);
        memory.erase(base + B::PerspectiveOffset + 4);
        memory.erase(base + B::DivideOffset);
        return true;
    }
    B::Event Frame(uint32_t base, bool enabled = true)
    {
        return state.Update(base, enabled, [&](uint32_t a, uint32_t &w) { return Read(a, w); },
            [&](uint32_t a) {
                installs.push_back(a);
                if (!installOK) return false;
                target = a;
                memory[a] = 0xEA000000;
                return true;
            }, [&] { return Remove(); });
    }
};

int main()
{
    constexpr uint32_t a = 0x6DF000, b = 0x800000;
    uint32_t address = 0;
    assert(B::Address(a, address) && address == 0x7526D0);
    for (uint32_t invalid : {0u, 0x100000u, a + 4, 0xFFFFF000u})
        assert(!B::Address(invalid, address));

    // The animated cameras' authored 1.67 counts as the top screen's 5:3; nothing else moves.
    assert(B::CameraAspect(1.67f) == 400.0f / 240.0f);
    assert(B::CameraAspect(400.0f / 240.0f) == 400.0f / 240.0f);
    for (float other : {320.0f / 240.0f, 1.66f, 1.68f, 16.0f / 9.0f})
        assert(B::CameraAspect(other) == other);

    // Checked pages: one check per page per frame, readable or not; a new frame asks again.
    {
        OneScreen::ReadablePages pages;
        int asked = 0;
        bool ok = true;
        const auto check = [&](uint32_t) { asked++; return ok; };
        assert(pages.Readable(0x30001234, 1, check) && asked == 1);
        assert(pages.Readable(0x30001FFF, 1, check) && asked == 1);   // same page
        assert(pages.Readable(0x30002000, 1, check) && asked == 2);   // next page
        assert(pages.Readable(0x30001000, 2, check) && asked == 3);   // new frame
        ok = false;
        assert(!pages.Readable(0x40000000, 2, check) && asked == 4);
        assert(!pages.Readable(0x40000FF0, 2, check) && asked == 4);  // the failure is kept
        assert(!pages.Readable(0x00000010, 2, check) && asked == 5);
        ok = true;
        assert(pages.Readable(0x40000000, 3, check) && asked == 6);   // until the next frame
        for (uint32_t i = 0; i < 64; i++) assert(pages.Readable(0x50000000 + i * 0x1000, 3, check));
        assert(asked == 70 && pages.Readable(0x5003F000, 3, check) && asked == 70);
        assert(pages.Readable(0x50040000, 3, check) && asked == 71);  // same slot as 0x50000000
        assert(pages.Readable(0x50000000, 3, check) && asked == 72);  // which was replaced
    }

    Fake wrapper;
    for (unsigned i = 0; i < sizeof(B::UnloadWords) / sizeof(B::UnloadWords[0]); ++i)
        wrapper.memory[B::UnloadAddress + i * 4] = B::UnloadWords[i];
    auto readWrapper = [&](uint32_t at, uint32_t &word) { return wrapper.Read(at, word); };
    assert(B::UnloadSignature(readWrapper));
    for (unsigned i = 0; i < sizeof(B::UnloadWords) / sizeof(B::UnloadWords[0]); ++i)
    {
        const uint32_t at = B::UnloadAddress + i * 4;
        wrapper.memory[at] ^= 1;
        assert(!B::UnloadSignature(readWrapper));
        wrapper.memory.erase(at);
        assert(!B::UnloadSignature(readWrapper));
        wrapper.memory[at] = B::UnloadWords[i];
    }

    for (uint32_t offset : {B::PerspectiveOffset, B::PerspectiveOffset + 4, B::DivideOffset})
    {
        Fake f;
        f.Load(a);
        f.memory[a + offset] ^= 1;
        assert(f.Frame(a) == B::Event::Mismatch);
        assert(f.Frame(a) == B::Event::None);
        assert(f.installs.empty());
        f.Frame(0);
        f.memory.erase(a + offset);
        assert(f.Frame(a) == B::Event::Mismatch);
        assert(f.installs.empty());
    }

    Fake f;
    assert(f.Frame(0) == B::Event::None);
    f.Load(a);
    assert(f.Frame(a, false) == B::Event::None);
    assert(f.Frame(a) == B::Event::Installed);
    assert(f.Frame(a) == B::Event::None);
    assert(f.Unload(b)); // unrelated unload leaves Battle hooked
    assert(f.state.active == a && f.removes.empty());
    assert(f.Unload(a)); // remove while mapped, then unmap
    assert(f.state.active == 0 && f.removes.size() == 1);
    assert(f.Frame(a) == B::Event::None); // stale scene during SDK cleanup
    assert(f.Frame(0) == B::Event::None); // no writes into unmapped memory
    f.Load(b);
    assert(f.Frame(b) == B::Event::Installed);
    assert(f.installs.back() == b + B::PerspectiveOffset);
    assert(f.Unload(b));
    f.Frame(0);
    f.Load(b); // same-address reload gets a fresh hook
    assert(f.Frame(b) == B::Event::Installed);
    assert(f.Frame(b, false) == B::Event::Removed);
    assert(f.Frame(b) == B::Event::Installed);
    f.Load(a); // base changes while old CRO remains mapped
    assert(f.Frame(a) == B::Event::Installed);
    assert(f.removes.back() == b + B::PerspectiveOffset);

    Fake failed;
    failed.Load(a);
    failed.installOK = false;
    assert(failed.Frame(a) == B::Event::InstallFailed);
    assert(failed.state.active == 0);
    assert(failed.Frame(a) == B::Event::None);
    assert(failed.Unload(a));
    failed.Frame(0);
    failed.Load(a);
    failed.installOK = true;
    assert(failed.Frame(a) == B::Event::Installed);
    failed.removeOK = false;
    assert(!failed.Unload(a)); // veto unload while a hook remains active
    assert(failed.state.active == a && failed.memory.count(failed.target));
    assert(failed.Frame(0) == B::Event::RemoveFailed);
    failed.removeOK = true;
    assert(failed.Unload(a));
    assert(failed.Frame(0) == B::Event::None);

    Fake noGap;
    noGap.Load(a);
    assert(noGap.Frame(a) == B::Event::Installed);
    assert(noGap.Unload(a));
    noGap.Load(b);
    assert(noGap.Frame(b) == B::Event::Installed); // new base, no absent frame
    {
        // PaneHideMemo gives the plain walk's answer (pane + 5 ancestors), whatever order the
        // panes come in, with unreadable parents, collisions and frames changing.
        std::mt19937 rng(7);
        for (int round = 0; round < 400; round++)
        {
            const int count = 2 + (int)(rng() % 400);
            std::vector<uint32_t> parent(count + 1, 0), address(count + 1, 0);
            std::vector<bool> match(count + 1), readable(count + 1, true);
            for (int i = 1; i <= count; i++)
            {
                parent[i] = i == 1 ? 0 : 1 + rng() % (i - 1);                  // a tree, root 1
                if (rng() % 3 == 0 && i > 1) parent[i] = i - 1;                 // and long chains
                address[i] = 0x30000000u + (uint32_t)i * 0x40 + (rng() % 2) * 0x8000 * 16; // collisions
                match[i] = rng() % 23 == 0;
                readable[i] = rng() % 40 != 0;
            }
            auto index = [&](uint32_t a) { for (int i = 1; i <= count; i++) if (address[i] == a) return i; return 0; };
            auto up = [&](uint32_t a) -> uint32_t { const int p = parent[index(a)]; return p && readable[p] ? address[p] : 0; };
            auto hidden = [&](uint32_t a) { return (bool)match[index(a)]; };
            static OneScreen::PaneHideMemo memo;
            for (uint32_t frame = 1; frame <= 3; frame++)
            {
                if (frame == 3) for (int i = 1; i <= count; i++) match[i] = rng() % 23 == 0;  // new frame, new names
                std::vector<int> order(count);
                for (int i = 0; i < count; i++) order[i] = 1 + i;
                if (rng() % 2) std::shuffle(order.begin(), order.end(), rng);
                else if (rng() % 2) std::reverse(order.begin(), order.end());
                for (int i : order)
                {
                    bool plain = false;
                    uint32_t at = address[i];
                    for (int d = 0; d < 6 && at != 0 && !plain; d++) { plain = hidden(at); at = up(at); }
                    const uint32_t now = round * 4 + frame;
                    assert(memo.Hidden(address[i], now, up, hidden) == plain);
                    assert(memo.Hidden(address[i], now, up, hidden) == plain);   // and from the memo
                }
            }
        }
    }
    std::cout << "battle_widescreen_test: passed\n";
}
