#pragma once

#include <3ds.h>
#include <string>

// Whose level-up panel the game shows. The panel has only numbers; the message under it names the
// Pokemon and its new level ("Zorua grew to Lv. 12!"). Pure, host-tested (tests/level_up_who_test.cpp).
namespace OneScreen
{
    struct LevelUpMon
    {
        std::string name;       // as the game writes it
        u8 level = 0;
        int stats[6] = {};      // HP to Speed, 0 if not read
    };

    // Before or after the level: the battle's own numbers can be either while the panel is up.
    inline bool LevelUpFits(const LevelUpMon &mon, const int before[6], const int gain[6])
    {
        int read = 0;
        for (int i = 0; i < 6; i++)
        {
            if (mon.stats[i] <= 0) continue;
            read++;
            if (mon.stats[i] != before[i] && mon.stats[i] != before[i] + (gain[i] > 0 ? gain[i] : 0)) return false;
        }
        return read >= 4;
    }

    // Index in `team`, or -1; `level` as the message says it, else the Pokemon's own.
    // The only one with these stats, else the one named in the message (it can still be an older one).
    inline int LevelUpWho(const std::string &message, const LevelUpMon *team, int count, const int before[6], const int gain[6], u8 &level)
    {
        int best = -1, fits = 0, fit = -1;
        bool bestFits = false;
        for (int i = 0; i < count; i++)
        {
            const LevelUpMon &m = team[i];
            const bool f = LevelUpFits(m, before, gain);
            if (f) { fits++; fit = i; }
            if (m.name.empty() || message.find(m.name) == std::string::npos) continue;
            // Two names in it ("Mew" in "Mewtwo", two of the same): the stats decide, then the longer one.
            if (best < 0 || (f && !bestFits) || (f == bestFits && m.name.size() > team[best].name.size())) { best = i; bestFits = f; }
        }
        if (fits == 1) best = fit;
        if (best < 0) return -1;
        level = team[best].level;
        if (!team[best].name.empty() && message.find(team[best].name) != std::string::npos)
        {
            // The number outside the name ("Porygon2").
            std::string rest = message;
            rest.replace(rest.find(team[best].name), team[best].name.size(), " ");
            int n = 0, last = 0;
            for (char c : rest)
                if (c >= '0' && c <= '9') n = n < 1000 ? n * 10 + (c - '0') : n;
                else if (n > 0) { last = n; n = 0; }
            if (n > 0) last = n;
            if (last >= 1 && last <= 100) level = (u8)last;
        }
        return best;
    }
}
