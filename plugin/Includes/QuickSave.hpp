#pragma once
#include "QuickSaveRules.hpp"
namespace OneScreen
{
    // Plugin thread only. Request is explicit authorization to answer Yes.
    // fromMenu: the X menu is up (the native X menu's Save): its Y, no close and reopen.
    void QuickSaveRequest(u32 sceneManager, std::vector<std::string> &log, bool fromMenu = false);
    void QuickSaveUpdate(u32 sceneManager, std::vector<std::string> &log);
    bool QuickSaveRunning(void);
    // Sampled immediately before action input, not from cached scene polling.
    u32 QuickSaveWorldFlags(u32 sceneManager);
}
