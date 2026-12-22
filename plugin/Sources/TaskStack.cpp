#include "TaskStack.hpp"

#include <new>

namespace OneScreen
{
    static const u32 Fill = 0xA5A5A5A5u;

    // Calls fn() with sp = top; back on the caller's stack after.
    __attribute__((naked, noinline)) static void CallWithStack(void (*fn)(void), void *top)
    {
        __asm__ volatile(
            "push {r4, lr}\n"
            "mov r4, sp\n"
            "mov sp, r1\n"
            "blx r0\n"
            "mov sp, r4\n"
            "pop {r4, pc}\n");
    }

    u32 RunOnOwnStack(void (*fn)(void), u32 bytes)
    {
        const u32 words = bytes / 8 * 2;
        u64 *memory = new (std::nothrow) u64[words / 2];    // 8-byte aligned, as the stack must be
        if (memory == nullptr) return 0;
        u32 *stack = (u32 *)memory;
        for (u32 i = 0; i < words; i++) stack[i] = Fill;
        CallWithStack(fn, stack + words);
        u32 untouched = 0;
        while (untouched < words && stack[untouched] == Fill) untouched++;
        delete[] memory;
        return (words - untouched) * 4;
    }
}
