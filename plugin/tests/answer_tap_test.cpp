// Screens/AnswerTap.hpp: a tap on an answer never confirms another one, even when the game misses presses.
#include <cstdio>
#include <functional>

#include "Screens/AnswerTap.hpp"

using OneScreen::AnswerTap;
static int s_checks = 0, s_failed = 0;
#define CHECK(c) do { s_checks++; if (!(c)) { s_failed++; std::printf("FAIL %d: %s\n", __LINE__, #c); } } while (0)

// The game's side: a cursor that shows a press `lag` frames later and drops those `lost` says so.
struct Game
{
    int cursor = 0, count = 2, taken = -1, lag = 2, presses = 0;
    std::function<bool(int)> lost = [](int) { return false; };
    int due = -1, wait = 0;
    void Frame(AnswerTap::Press p)
    {
        if (due >= 0 && wait-- <= 0) { cursor = due; due = -1; }
        if (p == AnswerTap::Press::None) return;
        if (lost(presses++)) return;
        if (p == AnswerTap::Press::A) { taken = cursor; return; }
        const int step = p == AnswerTap::Press::Down ? 1 : -1, from = due >= 0 ? due : cursor;
        due = (from + step + count) % count;      // the game's lists wrap
        wait = lag;
    }
};
static void Run(Game &g, AnswerTap &t, int frames = 600)
{
    for (int i = 0; i < frames && t.Active(); i++) g.Frame(t.Step(g.taken < 0, g.cursor, g.count));
}

int main()
{
    for (int count = 2; count <= 9; count++)
        for (int from = 0; from < count; from++)
            for (int to = 0; to < count; to++)
                for (int lag = 0; lag <= 5; lag++)
                    for (int drop = 0; drop < 4; drop++)       // none, every first, every second, two of three
                    {
                        Game g;
                        g.count = count; g.cursor = from; g.lag = lag;
                        g.lost = [drop](int n) { return drop == 1 ? n == 0 : drop == 2 ? n % 2 == 0 : drop == 3 ? n % 3 != 2 : false; };
                        AnswerTap t;
                        t.Start(to, true);
                        Run(g, t);
                        CHECK(!t.Active() && (g.taken == to || g.taken == -1));   // the tapped one, or none: never another
                        if (drop == 0) CHECK(g.taken == to);
                    }
    {
        // Every press lost: "No" is never answered with "Yes".
        Game g; g.lost = [](int) { return true; };
        AnswerTap t; t.Start(1, true); Run(g, t);
        CHECK(g.taken == -1 && !t.Active());
    }
    {
        // Only move (the first tap on a long list): no A.
        Game g; g.count = 6;
        AnswerTap t; t.Start(4, false); Run(g, t);
        CHECK(g.cursor == 4 && g.taken == -1 && !t.Active());
    }
    {
        // The question goes away, or the cursor can't be read: nothing more is pressed.
        AnswerTap t; t.Start(1, true);
        CHECK(t.Step(false, 0, 2) == AnswerTap::Press::None && !t.Active());
        t.Start(1, true);
        for (int i = 0; i < 200; i++) CHECK(t.Step(true, -1, 2) == AnswerTap::Press::None);
        CHECK(!t.Active());
        t.Start(3, true);
        CHECK(t.Step(true, 0, 2) == AnswerTap::Press::None && !t.Active());   // another, shorter list
    }
    std::printf("answer_tap_test: %d checks, %d failed\n", s_checks, s_failed);
    return s_failed != 0;
}
