#pragma once

#include <string>

namespace OneScreen
{
    // Stars Deluxe (owner, 11 Dec): Ultra Moon's wild exclusives in Ultra Sun, and rare SOS
    // answers. Every wild Pokémon and SOS ally the game picks goes through one slot function
    // (0x3A8580); the plugin hands it a different species there:
    //  - an Ultra Sun exclusive's slot gives its Ultra Moon counterpart half the time
    //    (Alolan Vulpix / Alolan Sandshrew, Houndoom / Manectric, ...), in the grass and in SOS calls;
    //  - an SOS ally that is a middle stage (Haunter, Machoke, ...) is its final stage 1% of the time;
    //  - Kadabra, Timburr, Gurdurr and Pumpkaboo share Abra's, Machop's, Machoke's and Gastly's slots.
    // Rates, shininess and everything else stay the game's (Kadabra's level is raised to 16+).
    bool StartEncounters(std::string &report);
    std::string EncountersStatus(void);
    // Main loop, each frame: starts a new visit when the zone changes (log text when it matters).
    std::string EncountersFrame(void);
    // Test only: "always" forces every swap and every rare answer, "normal" goes back.
    void EncountersForce(bool always);
    // Test only: field scripts are told the game is Ultra Moon everywhere.
    void EncountersMoon(bool on);
    // Test only: every wild slot reads as this Pokémon (0 = off).
    void EncountersTest(unsigned short species, unsigned short form);

    // Ultra Space (owner, 12 Dec): Ultra Moon's wormhole legendaries and Ultra Beasts (the swaps,
    // the last Pokémon made, the den being watched).
    std::string UltraSpaceStatus(void);
    // The Ultra Space setting: 0 mixed, 1 Ultra Sun only, 2 Ultra Moon only (Settings ultraSpace).
    void UltraSpaceSetMode(unsigned mode);
    // Test only: every Pokémon `from` is made as `to` (0 0 = off); in a den, a pair that always swaps.
    void UltraSpaceTest(unsigned short from, unsigned short to);
    // Debug: the records of a species (address, index from Articuno's, bytes +8..+0x37).
    std::string UltraSpaceList(unsigned short species);
}
