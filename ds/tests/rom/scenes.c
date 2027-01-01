// Copyright 2027 Alizé contributors
// Licensed under GPLv3 or any later version
//
// Another small DS program of our own: one scene for each thing the DS's 3D can do, to compare two ways of
// drawing them. A: the next scene. Nothing moves, but while R is held.
typedef unsigned char u8;
typedef unsigned short u16;
typedef unsigned int u32;
#define R8(a) (*(volatile u8*)(a))
#define R16(a) (*(volatile u16*)(a))
#define R32(a) (*(volatile u32*)(a))
#define TEX ((volatile u16*)0x06800000)
#define PAL ((volatile u16*)0x06880000)
#define RGB(r, g, b) ((r) | (g) << 5 | (b) << 10)

// What the compiler may call
void __aeabi_memset(void* to, u32 n, int v) { for (volatile u8* p = to; n--;) *p++ = (u8)v; }
void __aeabi_memclr(void* to, u32 n) { __aeabi_memset(to, n, 0); }
void __aeabi_memclr4(void* to, u32 n) { __aeabi_memset(to, n, 0); }
void __aeabi_memclr8(void* to, u32 n) { __aeabi_memset(to, n, 0); }
void __aeabi_memcpy(void* to, const void* from, u32 n) { const u8* f = from; for (volatile u8* p = to; n--;) *p++ = *f++; }
void __aeabi_memcpy4(void* to, const void* from, u32 n) { __aeabi_memcpy(to, from, n); }
static int wave(int a) { // 1024 a turn, 4096 high
    a &= 1023;
    const int s = a < 512 ? 1 : -1, b = a & 511;
    return s * (b * (512 - b)) / 16;
}
// A little face of our own, 16 x 16: . nothing, 1 to 5 its colours
static const char face[16][17] = {
    ".....111111.....", "...1122222211...", "..122222222221..", ".12222222222221.", ".12233222233221.", "1222132222132221",
    "1222112222112221", "1222222222222221", "1222222442222221", "1552222222222551", "1552422222242551", ".12224444442221.",
    ".12222222222221.", "..122222222221..", "...1122222211...", ".....111111....."};
static u32 at[8]; // where each texture is
static int rnd = 1;
static int random(void) { rnd = rnd * 1103515245 + 12345; return rnd >> 16 & 0x7FFF; }
static u8 buffer[64 * 64 * 2];
static void put(u32 to, int size) { for (int i = 0; i < size / 2; i++) TEX[to / 2 + i] = ((u16*)buffer)[i]; }
static void wipe(void) { for (u32 i = 0; i < sizeof(buffer); i++) buffer[i] = 0; }
static void textures(void) {
    const u16 c[6] = {RGB(31, 0, 31), RGB(4, 3, 8), RGB(31, 24, 6), RGB(31, 31, 31), RGB(24, 4, 6), RGB(31, 14, 12)};
    for (int i = 0; i < 6; i++) PAL[i] = c[i];                                      // 0: the face, 16 and 256 colours
    for (int i = 0; i < 8; i++) PAL[16 + i] = RGB(8 + i * 3, 31, 31 - i * 2);       // 32 bytes on: for A5I3
    for (int i = 0; i < 32; i++) PAL[32 + i] = RGB(31, i, 31 - i);                  // 64 bytes on: for A3I5
    PAL[64] = RGB(6, 14, 5); PAL[65] = RGB(10, 20, 7); PAL[66] = RGB(18, 15, 8); PAL[67] = RGB(22, 20, 12); // 128: grass, 4 colours
    for (int i = 0; i < 8; i++) PAL[72 + i] = i & 1 ? RGB(28, 28, 20) : RGB(4 * i, 6, 20); // 144: 4 x 4 blocks
    u32 to = 0;
    wipe(); for (int y = 0; y < 16; y++) for (int x = 0; x < 16; x++) buffer[(y * 16 + x) / 2] |= (face[y][x] == '.' ? 0 : face[y][x] - '0') << (x & 1) * 4;
    at[3] = to; put(to, 128); to += 0x800;
    wipe(); for (int y = 0; y < 16; y++) for (int x = 0; x < 16; x++) buffer[y * 16 + x] = face[y][x] == '.' ? 0 : face[y][x] - '0';
    at[4] = to; put(to, 256); to += 0x800;
    wipe(); for (int y = 0; y < 32; y++) for (int x = 0; x < 32; x++) { // A5I3: a glow
        const int d = (x * 2 - 31) * (x * 2 - 31) + (y * 2 - 31) * (y * 2 - 31), a = d > 960 ? 0 : 31 - d / 31;
        buffer[y * 32 + x] = a << 3 | (x + y) / 8;
    }
    at[6] = to; put(to, 1024); to += 0x800;
    wipe(); for (int y = 0; y < 32; y++) for (int x = 0; x < 32; x++) buffer[y * 32 + x] = (x / 4) << 5 | y; // A3I5: steps
    at[1] = to; put(to, 1024); to += 0x800;
    wipe(); for (int y = 0; y < 32; y++) for (int x = 0; x < 32; x++) { // 4 colours: grass
        const int r = random() % 16, v = ((x - 20) * (x - 20) + (y - 10) * (y - 10) < 40) ? 2 + (r < 5) : r < 4;
        buffer[(y * 32 + x) / 4] |= v << (x & 3) * 2;
    }
    at[2] = to; put(to, 256); to += 0x800;
    wipe(); for (int y = 0; y < 64; y++) for (int x = 0; x < 64; x++) // its own colours
        ((u16*)buffer)[y * 64 + x] = (x - 32) * (x - 32) + (y - 32) * (y - 32) > 980 ? 0 : 0x8000 | RGB(x / 2, y / 2, (x ^ y) & 8 ? 31 : 10);
    at[7] = to; put(to, 8192); to += 0x2000;
    wipe(); for (int y = 0; y < 8; y++) for (int x = 0; x < 8; x++) for (int l = 0; l < 4; l++) // 4 x 4 blocks
        buffer[(y * 8 + x) * 4 + l] = ((x + y) & 1) ? 0xE4 : (l & 1 ? 0x1B : 0xB1);
    at[5] = to; put(to, 256);
    for (int i = 0; i < 64; i++) TEX[(0x20000 + to / 2) / 2 + i] = (u16)((i & 3) << 14 | (i & 1) * 2); // in the next bank
}
static void gx(u32 reg, u32 v) { R32(0x04000000 + reg) = v; }
static void identity(void) { gx(0x454, 0); }
static void move(int x, int y, int z) { gx(0x470, x); gx(0x470, y); gx(0x470, z); }
static void turn(int ax, int ay) {
    const int s = wave(ay), c = wave(ay + 256), sx = wave(ax), cx = wave(ax + 256);
    const int m[9] = {c, 0, -s, 0, 4096, 0, s, 0, c}, n[9] = {4096, 0, 0, 0, cx, sx, 0, -sx, cx};
    for (int i = 0; i < 9; i++) gx(0x468, n[i]);
    for (int i = 0; i < 9; i++) gx(0x468, m[i]);
}
static void eye(void) {
    gx(0x440, 0); // perspective, near 0.5, far 40
    const int n = 2048, f = 40 * 4096, w = 1365;
    const int m[16] = {4096 * n / w, 0, 0, 0, 0, 4096 * n / 1024, 0, 0, 0, 0, -(f + n) / ((f - n) >> 12), -4096, 0, 0, -(int)((2 * (long long)n * (f >> 12)) / ((f - n) >> 12)), 0};
    for (int i = 0; i < 16; i++) gx(0x458, m[i]);
    gx(0x440, 2); identity();
    gx(0x440, 3); identity();
    gx(0x440, 2);
}
static void corner(int x, int y, int z, int s, int t) { gx(0x488, (u16)(s * 16) | (u32)(u16)(t * 16) << 16); gx(0x48C, (u16)x | (u32)(u16)y << 16); gx(0x48C, (u16)z); }
static void texture(int fmt, int size, u32 pal, u32 more) { gx(0x4A8, fmt ? (u32)fmt << 26 | size << 20 | size << 23 | at[fmt] / 8 | more : 0); gx(0x4AC, pal / (fmt == 2 ? 8 : 16)); }
static void card(int w, int h, int s, int t) { gx(0x500, 1); corner(-w, h, 0, 0, 0); corner(-w, -h, 0, 0, t); corner(w, -h, 0, s, t); corner(w, h, 0, s, 0); gx(0x504, 0); }
static void box(int r, const u16* c) {
    static const signed char q[6][4][3] = {{{-1, 1, 1}, {-1, -1, 1}, {1, -1, 1}, {1, 1, 1}}, {{1, 1, -1}, {1, -1, -1}, {-1, -1, -1}, {-1, 1, -1}}, {{1, 1, 1}, {1, -1, 1}, {1, -1, -1}, {1, 1, -1}},
        {{-1, 1, -1}, {-1, -1, -1}, {-1, -1, 1}, {-1, 1, 1}}, {{-1, 1, -1}, {-1, 1, 1}, {1, 1, 1}, {1, 1, -1}}, {{-1, -1, 1}, {-1, -1, -1}, {1, -1, -1}, {1, -1, 1}}};
    gx(0x500, 1);
    for (int i = 0; i < 6; i++) { gx(0x480, c[i]); for (int k = 0; k < 4; k++) corner(q[i][k][0] * r, q[i][k][1] * r, q[i][k][2] * r, k > 1 ? 16 : 0, k == 1 || k == 2 ? 16 : 0); }
    gx(0x504, 0);
}
#define ATTR(id, alpha, mode, more) gx(0x4A4, 0xC0 | (u32)(id) << 24 | (alpha) << 16 | (mode) << 4 | (more))
#define WHITE gx(0x480, 0x7FFF)
#define AT(x, y, z) (identity(), move((x) * 41, (y) * 41, (z) * 41)) // hundredths
static const u16 warm[6] = {RGB(31, 20, 8), RGB(20, 8, 4), RGB(28, 14, 6), RGB(22, 12, 8), RGB(31, 28, 16), RGB(12, 6, 4)};
static const u16 cold[6] = {RGB(8, 20, 31), RGB(4, 8, 20), RGB(6, 14, 28), RGB(8, 12, 22), RGB(16, 28, 31), RGB(4, 6, 12)};
static const u16 grey[6] = {0x7FFF, 0x294A, 0x56B5, 0x39CE, 0x7FFF, 0x1CE7};
static void ground(int id, u32 more) {
    identity(); move(0, -4096, 0);
    ATTR(id, 31, 0, more); texture(2, 2, 128, 3 << 16); WHITE;
    gx(0x500, 1); corner(-32000, 0, -200, -256, 0); corner(-32000, 0, -32000, -256, 256); corner(32000, 0, -32000, 256, 256); corner(32000, 0, -200, 256, 0); gx(0x504, 0);
}
static void letters(void) { // on layer 1, over the 3D
    for (int i = 0; i < 16; i++) { R16(0x05000000 + i * 2) = i == 1 ? 0x7FFF : i == 2 ? RGB(3, 3, 10) : RGB(4, 8, 20); }
    volatile u16* t = (volatile u16*)0x06000000;
    for (int i = 0; i < 16 * 4; i++) t[i] = 0;
    for (int i = 16; i < 32; i++) t[i] = 0x3333;                                   // 1: plain
    for (int k = 0; k < 4; k++) for (int y = 0; y < 8; y++) {                      // 2 to 5: the face again, in two colours
        u32 v = 0;
        for (int x = 0; x < 8; x++) { const char c = face[(k >> 1) * 8 + y][(k & 1) * 8 + x]; v |= (u32)(c == '.' ? 3 : c == '1' ? 2 : c == '2' ? 3 : 1) << x * 4; }
        t[32 + k * 16 + y * 2] = (u16)v; t[32 + k * 16 + y * 2 + 1] = (u16)(v >> 16);
    }
    volatile u16* m = (volatile u16*)0x06001000;
    for (int i = 0; i < 32 * 32; i++) m[i] = 0;
    for (int y = 17; y < 23; y++) for (int x = 1; x < 31; x++) m[y * 32 + x] = y > 18 && y < 21 && x > 2 && x < 29 ? 2 + (y - 19) * 2 + ((x - 3) & 1) : 1;
}
int main(void) {
    R16(0x04000304) = 0x820F;
    R8(0x04000240) = 0x80; R8(0x04000241) = 0x80; R8(0x04000243) = 0x80; R8(0x04000244) = 0x80;
    textures();
    R8(0x04000242) = 0x80; // behind everything, for the last scene: colours, and how far
    for (int y = 0; y < 256; y++) for (int x = 0; x < 256; x++) {
        ((volatile u16*)0x06840000)[y * 256 + x] = 0x8000 | RGB(x / 8, y / 8, 31 - x / 8);
        ((volatile u16*)0x06860000)[y * 256 + x] = (x / 32 + y / 32) & 1 ? 0x7FFF : 0x2000;
    }
    R8(0x04000240) = 0x83; R8(0x04000241) = 0x8B; R8(0x04000244) = 0x83; // textures, and their colours
    R8(0x04000246) = 0x81; // layers of the main screen
    R32(0x04000000) = 0x00010308;
    R16(0x04000008) = 1; R16(0x0400000A) = 0x0200; // the letters are nearer than the 3D
    letters();
    R32(0x04001000) = 0;
    R32(0x04000580) = 0xBFFF0000; R16(0x04000610) = 0x7FFF;
    for (int i = 0; i < 32; i++) R16(0x04000380 + i * 2) = i < 10 ? RGB(8, 6, 16) : i < 20 ? RGB(18, 14, 24) : RGB(28, 26, 31);
    for (int i = 0; i < 8; i++) R16(0x04000330 + i * 2) = i & 1 ? RGB(20, 0, 0) : 0;
    for (int i = 0; i < 32; i++) R8(0x04000360 + i) = i * 4;
    int scene = 0, spin = 40;
    u16 before = 0x3FF;
    for (;;) {
        while (R16(0x04000004) & 1) {}
        while (!(R16(0x04000004) & 1)) {}
        const u16 keys = R16(0x04000130);
        if (!(keys & 1) && (before & 1)) scene = (scene + 1) % 11;
        if (!(keys & 0x100)) spin += 3;
        before = keys;
        u32 how = 1 | 1 << 3, back = 0x001F4A52 | 0x3F000000, flush = 0;
        R32(0x04000000) = scene >= 6 && scene < 8 ? 0x00010308 : 0x00010108;
        R16(0x04000050) = scene == 7 ? 0x0142 : 0; R16(0x04000052) = 0x0A08;
        if (scene == 9) { R32(0x04000000) = 0x000E0108; R32(0x04000064) = 0x81330010; } // seen once it was taken back
        if (scene == 10) {
            how |= 1 << 14; R8(0x04000242) = 0x93; R8(0x04000243) = 0x9B; R32(0x04000354) = 0x7FFF;
        }
        eye();
        gx(0x4A8, 0);
        if (scene == 0 || scene == 6 || scene == 7 || scene == 10) { // every kind of texture, as cards
            const int kind[8] = {3, 4, 2, 7, 1, 6, 5, 3}, size[8] = {1, 1, 2, 3, 2, 2, 2, 1};
            const u32 pal[8] = {0, 0, 128, 0, 64, 32, 144, 0};
            for (int i = 0; i < 8; i++) {
                AT(-165 + i % 4 * 110, 60 - i / 4 * 120, -350); turn(0, i == 7 ? spin : 0);
                const int s = 8 << size[i];
                ATTR(i + 1, 31, 0, 0); texture(kind[i], size[i], pal[i], (i == 7 ? 0xF0000 : 0) | (kind[i] == 3 || kind[i] == 4 ? 1 << 29 : 0)); WHITE;
                card(1800, 1800, i == 7 ? s * 2 : s, i == 7 ? s * 2 : s);
            }
        } else if (scene == 1) { // outlines
            how |= 1 << 5;
            ground(0, 0);
            texture(0, 0, 0, 0);
            AT(-90, -40, -330); turn(60, spin); ATTR(9, 31, 0, 0); box(2000, warm);
            AT(80, -30, -420); turn(40, spin + 130); ATTR(18, 31, 0, 0); box(2600, cold);
            AT(0, 40, -300); ATTR(26, 31, 0, 0); texture(3, 1, 0, 1 << 29); WHITE; card(1600, 1600, 16, 16);
        } else if (scene == 2) { // fog
            how |= 1 << 7 | 3 << 8; back |= 0x8000;
            R32(0x04000358) = 0x001F0000 | RGB(20, 24, 31); R16(0x0400035C) = 0x6800;
            ground(1, 0x8000);
            texture(0, 0, 0, 0);
            for (int i = 0; i < 5; i++) { AT(-120 + i * 70, -50, -250 - i * 380); turn(40, spin + i * 50); ATTR(2 + i, 31, 0, 0x8000); box(2000, i & 1 ? warm : cold); }
        } else if (scene == 3) { // seen through, one over the other, and with nothing behind
            back = 0; 
            texture(0, 0, 0, 0);
            AT(-60, 0, -380); turn(40, spin); ATTR(1, 31, 0, 0); box(2400, warm);
            AT(-20, 20, -300); turn(30, spin + 60); ATTR(2, 14, 0, 0); box(1700, cold);
            AT(60, 0, -320); turn(90, spin + 20); ATTR(3, 8, 0, 0); box(2100, grey);
            AT(120, -40, -260); ATTR(4, 31, 0, 0); texture(6, 2, 32, 0); WHITE; card(2400, 2400, 32, 32);
            AT(-130, 50, -260); ATTR(5, 20, 0, 0); texture(3, 1, 0, 1 << 29); WHITE; card(1600, 1600, 16, 16);
        } else if (scene == 4) { // shadows
            ground(1, 0);
            texture(0, 0, 0, 0);
            AT(0, -10, -400); turn(0, spin); ATTR(5, 31, 0, 0); box(1600, cold);
            identity(); move(0, -4096, -400 * 41);
            gx(0x4A4, 0x40 | 0 << 24 | 12 << 16 | 3 << 4); gx(0x480, 0);           // what it hides
            gx(0x500, 1); corner(-2600, 1400, 2600, 0, 0); corner(-2600, -1400, 2600, 0, 0); corner(2600, -1400, 2600, 0, 0); corner(2600, 1400, 2600, 0, 0);
            corner(-2600, 1400, 2600, 0, 0); corner(2600, 1400, 2600, 0, 0); corner(2600, 1400, -2600, 0, 0); corner(-2600, 1400, -2600, 0, 0);
            corner(2600, -1400, -2600, 0, 0); corner(-2600, -1400, -2600, 0, 0); corner(-2600, 1400, -2600, 0, 0); corner(2600, 1400, -2600, 0, 0); gx(0x504, 0);
            gx(0x4A4, 0x80 | 6u << 24 | 12 << 16 | 3 << 4);
            gx(0x500, 1); corner(-2600, 1400, 2600, 0, 0); corner(-2600, -1400, 2600, 0, 0); corner(2600, -1400, 2600, 0, 0); corner(2600, 1400, 2600, 0, 0);
            corner(-2600, 1400, 2600, 0, 0); corner(2600, 1400, 2600, 0, 0); corner(2600, 1400, -2600, 0, 0); corner(-2600, 1400, -2600, 0, 0); gx(0x504, 0);
        } else if (scene == 5) { // toon, wires, lines, the behind
            texture(0, 0, 0, 0);
            AT(-90, 0, -330); turn(60, spin); ATTR(1, 31, 2, 0); box(2300, grey);
            AT(60, 30, -330); turn(60, spin + 90); ATTR(2, 0, 0, 0); box(2000, warm);
            AT(60, -60, -330); ATTR(3, 31, 0, 0); WHITE;
            gx(0x500, 0); corner(-3000, 0, 0, 0, 0); corner(3000, 900, 0, 0, 0); corner(3000, 900, 0, 0, 0); gx(0x504, 0);
        } else { // nearer by W, and highlights
            how |= 1 << 1; flush = 2;
            ground(1, 0);
            texture(0, 0, 0, 0);
            AT(-60, -20, -330); turn(60, spin); ATTR(2, 31, 2, 0); box(2300, grey);
            AT(40, -10, -380); turn(30, spin + 60); ATTR(3, 31, 0, 0); box(2300, warm);
        }
        R16(0x04000060) = how; R32(0x04000350) = back; if (scene != 10) R16(0x04000354) = 0x7FFF;
        gx(0x540, flush);
    }
}
__attribute__((section(".start"), naked)) void start(void) { __asm__("ldr sp, =0x0237F000\n b main\n .ltorg"); }
