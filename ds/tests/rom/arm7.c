// Copyright 2027 Alizé contributors
// Licensed under GPLv3 or any later version
typedef unsigned char u8;
typedef unsigned short u16;
typedef unsigned int u32;
#define R8(a) (*(volatile u8*)(a))
#define R16(a) (*(volatile u16*)(a))
#define R32(a) (*(volatile u32*)(a))
#define SHARED ((volatile u32*)0x027FF000)
static u8 spi(u8 v, int more) {
    R16(0x040001C0) = 0x8201 | (more ? 0x800 : 0);
    R16(0x040001C2) = v;
    while (R16(0x040001C0) & 0x80) {}
    return (u8)R16(0x040001C2);
}
static u32 ask(u8 what) { spi(what, 1); const u32 h = spi(0, 1); return (h << 8 | spi(0, 0)) >> 3 & 0xFFF; }
// Once a picture, as games have it: this is when codes are applied
static void picture(void) { R32(0x04000214) = R32(0x04000214); }
int main(void) {
    *(void (**)(void))0x0380FFFC = picture;
    R16(0x04000004) = 8; R32(0x04000210) = 1; R32(0x04000208) = 1;
    __asm__ volatile("msr cpsr_c, #0x1F");
    R16(0x04000304) |= 1;
    R16(0x04000500) = 0x807F;
    // A note, softly
    R32(0x04000400 + 8 * 16 + 8) = (u16)(0x10000 - 16756991 / (440 * 8));
    R32(0x04000400 + 8 * 16) = 0xE3400010;
    for (;;) {
        while (R16(0x04000004) & 1) {}
        while (!(R16(0x04000004) & 1)) {}
        if (!(R16(0x04000136) & 0x40)) {
            const u32 x = ask(0xD0), y = ask(0x90);
            SHARED[0] = (y >> 4) << 16 | x >> 4;
        } else SHARED[0] = 0xFFFFFFFF;
        u32 most = 0;
        for (int i = 0; i < 64; i++) { const int v = (int)ask(0xE0) - 2048; const u32 a = v < 0 ? -v : v; if (a > most) most = a; }
        SHARED[1] = most;
    }
}
__attribute__((section(".start"), naked)) void start(void) { __asm__("msr cpsr_c, #0xDF\n ldr sp, =0x0380FD00\n b main\n .ltorg"); }
