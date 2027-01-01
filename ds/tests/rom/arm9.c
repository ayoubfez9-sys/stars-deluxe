// Copyright 2027 Alizé contributors
// Licensed under GPLv3 or any later version
//
// A small DS program of our own, to try the console without anyone's game: a turning triangle in 3D at the
// top; below, a drawing board for the stylus whose drawing is kept in the cartridge's save when START is pressed.
typedef unsigned char u8;
typedef unsigned short u16;
typedef unsigned int u32;
#define R16(a) (*(volatile u16*)(a))
#define R32(a) (*(volatile u32*)(a))
#define SHARED ((volatile u32*)0x027FF000) // from the ARM7: 0 touch (y << 16 | x, or -1), 1 loudest of the microphone
#define SCREEN ((volatile u16*)0x06200000)

static void spi_wait(void) { while (R16(0x040001A0) & 0x80) {} }
static u8 spi(u8 v) { R16(0x040001A2) = v; spi_wait(); return (u8)R16(0x040001A2); }
static void spi_on(void) { R16(0x040001A0) = 0xA040; }
static void spi_last(void) { R16(0x040001A0) = 0xA000; } // let go after the next byte
static void save_read(u32 at, u8* out, u32 n) {
    spi_on(); spi(3); spi(at >> 8); spi(at);
    for (u32 i = 0; i < n; i++) { if (i == n - 1) spi_last(); out[i] = spi(0); }
}
static void save_write(u32 at, const u8* in, u32 n) {
    for (u32 done = 0; done < n; done += 32) {
        spi_last(); spi(6);
        spi_on(); spi(2); spi((at + done) >> 8); spi(at + done);
        for (u32 i = 0; i < 32; i++) { if (i == 31) spi_last(); spi(in[done + i]); }
        u8 busy;
        do { spi_on(); spi(5); spi_last(); busy = spi(0) & 1; } while (busy);
    }
}
static u8 board[64 * 48 / 8]; // one for each 4 x 4
static void cell(int i, u16 c) {
    for (int y = 0; y < 4; y++) for (int x = 0; x < 4; x++) SCREEN[((i / 64) * 4 + y) * 256 + (i % 64) * 4 + x] = c;
}
static short wave(int a) { // a sine, near enough; 1024 a turn, 4096 high
    a &= 1023;
    const int s = a < 512 ? 1 : -1, b = a & 511;
    return (short)(s * (b * (512 - b)) / 16);
}
int main(void) {
    R16(0x04000304) = 0x820F;                 // both screens, 2D and 3D; the main one at the top
    R16(0x04000204) &= ~0x0880;               // the cartridge is the ARM9's
    *(volatile u8*)0x04000242 = 0x84;         // bank C: the lower screen's background
    R32(0x04001000) = 0x00010405;             // a picture of 256 x 256, its own colours
    R16(0x0400100C) = 0x4084;
    R16(0x04001030 - 0x10) = 0x100; R16(0x04001022) = 0; R16(0x04001024) = 0; R16(0x04001026) = 0x100;
    R32(0x04001028) = 0; R32(0x0400102C) = 0;
    R32(0x04000000) = 0x00010108;             // 3D on layer 0
    R16(0x04000008) = 0;
    R16(0x04000060) = 0x0008;
    R32(0x04000350) = 0x001F2108 | 0x3F000000; R16(0x04000354) = 0x7FFF;
    R32(0x04000580) = 0xBFFF0000;             // the whole screen
    R32(0x04000440) = 0; R32(0x04000454) = 0;
    R32(0x04000440) = 1; R32(0x04000454) = 0;

    save_read(0, board, sizeof(board));
    int kept = 1;
    for (u32 i = 0; i < sizeof(board); i++) if (board[i] != 0xFF) kept = 0;
    if (kept) for (u32 i = 0; i < sizeof(board); i++) board[i] = 0; // a new cartridge
    for (int i = 0; i < 64 * 48; i++) cell(i, board[i / 8] >> (i & 7) & 1 ? 0x83FF : 0xB0C2);

    int turn = 0;
    u16 before = 0x3FF;
    for (;;) {
        while (R16(0x04000004) & 1) {}
        while (!(R16(0x04000004) & 1)) {}
        const u16 keys = R16(0x04000130);
        turn += keys & 1 ? 6 : 24;            // A: faster
        R32(0x040004A4) = 0x001F00C0;
        R32(0x04000500) = 0;
        const u16 colours[3] = {0x001F, 0x03E0, 0x7C00};
        for (int i = 0; i < 3; i++) {
            R32(0x04000480) = colours[i];
            const int a = turn + i * 341;
            R32(0x0400048C) = (u32)(u16)(wave(a + 256) * 5 / 16) | (u32)(u16)(wave(a) * 5 / 12) << 16;
            R32(0x0400048C) = 0;
        }
        R32(0x04000504) = 0;
        R32(0x04000540) = 0;
        const u32 t = SHARED[0];
        if (t != 0xFFFFFFFF) {
            const int i = (t >> 16) / 4 * 64 + (t & 0xFFFF) / 4;
            if (i < 64 * 48) { board[i / 8] |= 1 << (i & 7); cell(i, 0x83FF); }
        }
        for (int x = 0; x < 32; x++) SCREEN[x + 2 * 256] = x < (int)(SHARED[1] >> 7) ? 0x801F : R32(0x02300000) == 0x0098967F ? 0x83E0 : 0xFFFF; // green: a code was there
        if (!(keys & 8) && (before & 8)) save_write(0, board, sizeof(board));
        before = keys;
    }
}
__attribute__((section(".start"), naked)) void start(void) { __asm__("ldr sp, =0x0237F000\n b main\n .ltorg"); }
