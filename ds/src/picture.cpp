// Copyright 2027 Alizé contributors
// Licensed under GPLv3 or any later version
//
// The rules are those of MMPX, "Style-Preserving Pixel Art Magnification" (McGuire and Gagiu, 2021):
// Copyright 2020 Morgan McGuire & Mara Gagiu, under the MIT license
// (https://opensource.org/licenses/MIT): permission is granted, free of charge, to any person obtaining a
// copy of this software to deal in it without restriction, provided this notice is kept. It comes as is,
// without warranty of any kind.

#include "picture.h"

#include <cstring>
#include <vector>

namespace {
using u32 = uint32_t;
inline u32 Luma(u32 c) {
    return (c & 255) + (c >> 8 & 255) + (c >> 16 & 255) + 1;
}
inline bool All2(u32 b, u32 a0, u32 a1) { return ((b ^ a0) | (b ^ a1)) == 0; }
inline bool All3(u32 b, u32 a0, u32 a1, u32 a2) { return ((b ^ a0) | (b ^ a1) | (b ^ a2)) == 0; }
inline bool All4(u32 b, u32 a0, u32 a1, u32 a2, u32 a3) { return ((b ^ a0) | (b ^ a1) | (b ^ a2) | (b ^ a3)) == 0; }
inline bool Any3(u32 b, u32 a0, u32 a1, u32 a2) { return b == a0 || b == a1 || b == a2; }
inline bool None2(u32 b, u32 a0, u32 a1) { return b != a0 && b != a1; }
inline bool None4(u32 b, u32 a0, u32 a1, u32 a2, u32 a3) { return b != a0 && b != a1 && b != a2 && b != a3; }
} // namespace

void Magnify(const u32* src, int w, int h, u32* dst) {
    // Three more on each side, the same as the edge
    constexpr int M = 3;
    const int sw = w + 2 * M;
    thread_local std::vector<u32> padded;
    padded.resize(static_cast<size_t>(sw) * (h + 2 * M));
    for (int y = 0; y < h + 2 * M; y++) {
        const int from = y < M ? 0 : y - M >= h ? h - 1 : y - M;
        u32* row = &padded[static_cast<size_t>(y) * sw];
        std::memcpy(row + M, src + static_cast<size_t>(from) * w, w * 4);
        for (int i = 0; i < M; i++) {
            row[i] = row[M];
            row[M + w + i] = row[M + w - 1];
        }
    }
    for (int y = 0; y < h; y++) {
        const u32* p = &padded[static_cast<size_t>(y + M) * sw + M];
        u32* top = dst + static_cast<size_t>(y) * 4 * w;
        u32* low = top + 2 * w;
        for (int x = 0; x < w; x++, p++, top += 2, low += 2) {
            const auto at = [p, sw](int dx, int dy) { return p[dy * sw + dx]; };
            const u32 A = at(-1, -1), B = at(0, -1), C = at(1, -1), D = at(-1, 0), E = p[0], F = at(1, 0), G = at(-1, 1),
                      H = at(0, 1), I = at(1, 1);
            u32 J = E, K = E, L = E, N = E;
            if (((A ^ E) | (B ^ E) | (C ^ E) | (D ^ E) | (F ^ E) | (G ^ E) | (H ^ E) | (I ^ E)) != 0) {
                const u32 P = at(0, -2), S = at(0, 2), Q = at(-2, 0), R = at(2, 0);
                const u32 Bl = Luma(B), Dl = Luma(D), El = Luma(E), Fl = Luma(F), Hl = Luma(H);
                // Slopes of 1:1
                if (D == B && D != H && D != F && (El >= Dl || E == A) && Any3(E, A, C, G) && (El < Dl || A != D || E != P || E != Q)) J = D;
                if (B == F && B != D && B != H && (El >= Bl || E == C) && Any3(E, A, C, I) && (El < Bl || C != B || E != P || E != R)) K = B;
                if (H == D && H != F && H != B && (El >= Hl || E == G) && Any3(E, A, G, I) && (El < Hl || G != H || E != S || E != Q)) L = H;
                if (F == H && F != B && F != D && (El >= Fl || E == I) && Any3(E, C, G, I) && (El < Fl || I != H || E != R || E != S)) N = F;
                // Where lines meet
                if (E != F && All4(E, C, I, D, Q) && All2(F, B, H) && F != at(3, 0)) K = N = F;
                if (E != D && All4(E, A, G, F, R) && All2(D, B, H) && D != at(-3, 0)) J = L = D;
                if (E != H && All4(E, G, I, B, P) && All2(H, D, F) && H != at(0, 3)) L = N = H;
                if (E != B && All4(E, A, C, H, S) && All2(B, D, F) && B != at(0, -3)) J = K = B;
                if (Bl < El && All4(E, G, H, I, S) && None4(E, A, D, C, F)) J = K = B;
                if (Hl < El && All4(E, A, B, C, P) && None4(E, D, G, I, F)) L = N = H;
                if (Fl < El && All4(E, A, D, G, Q) && None4(E, B, C, I, H)) K = N = F;
                if (Dl < El && All4(E, C, F, I, R) && None4(E, B, A, G, H)) J = L = D;
                // Slopes of 2:1
                if (H != B) {
                    if (H != A && H != E && H != C) {
                        if (All3(H, G, F, R) && None2(H, D, at(2, -1))) L = N;
                        if (All3(H, I, D, Q) && None2(H, F, at(-2, -1))) N = L;
                    }
                    if (B != I && B != G && B != E) {
                        if (All3(B, A, F, R) && None2(B, D, at(2, 1))) J = K;
                        if (All3(B, C, D, Q) && None2(B, F, at(-2, 1))) K = J;
                    }
                }
                if (F != D) {
                    if (D != I && D != E && D != C) {
                        if (All3(D, A, H, S) && None2(D, B, at(1, 2))) J = L;
                        if (All3(D, G, B, P) && None2(D, H, at(1, -2))) L = J;
                    }
                    if (F != E && F != A && F != G) {
                        if (All3(F, C, H, S) && None2(F, B, at(-1, 2))) K = N;
                        if (All3(F, I, B, P) && None2(F, H, at(-1, -2))) N = K;
                    }
                }
            }
            top[0] = J;
            top[1] = K;
            low[0] = L;
            low[1] = N;
        }
    }
}
