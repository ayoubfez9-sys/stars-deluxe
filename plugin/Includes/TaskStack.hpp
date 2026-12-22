#pragma once

#include <3ds/types.h>

namespace OneScreen
{
    // CTRPF's Task runs on a worker thread with a 4 KB stack (GetTaskWorkerStackSize), and the thread's C
    // library state lies just below it. The asset loaders need more than that: they wrote into that state,
    // and the next thing on the same worker that formatted a number crashed (22 Dec: black screen on
    // entering the field, _svfprintf_r in ResidentTask after LoadTask).
    // Runs fn on a stack of its own, taken from the heap for that long. Returns the bytes it used, 0 if
    // there was no memory: then fn did not run.
    u32 RunOnOwnStack(void (*fn)(void), u32 bytes);
}
