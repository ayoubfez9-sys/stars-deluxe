// Copyright 2027 Alizé contributors
// Licensed under GPLv3 or any later version
//
// The rules are those of MMPX, "Style-Preserving Pixel Art Magnification" (McGuire and Gagiu, 2021), as in
// picture.cpp:
// Copyright 2020 Morgan McGuire & Mara Gagiu, under the MIT license
// (https://opensource.org/licenses/MIT): permission is granted, free of charge, to any person obtaining a
// copy of this software to deal in it without restriction, provided this notice is kept. It comes as is,
// without warranty of any kind.

#include "larger.h"

#include <algorithm>

namespace {
const char* const Twice = R"(
uniform usampler2D keys;
#ifdef PLACES
uniform usampler2D places;
layout(location = 1) out uvec4 place;
#endif
layout(location = 0) out uint key;
uniform ivec2 size;
uniform int opacity;

ivec2 own;
uint at(int dx, int dy) { return texelFetch(keys, clamp(own + ivec2(dx, dy), ivec2(0), size - 1), 0).r; }
int luma(uint c) {
    if (opacity != 0 && (c >> 24) == 0u) return 64;
    return int(c & 255u) + int(c >> 8 & 255u) + int(c >> 16 & 255u) + 1;
}
bool all2(uint b, uint x, uint y) { return b == x && b == y; }
bool all3(uint b, uint x, uint y, uint z) { return b == x && b == y && b == z; }
bool all4(uint b, uint x, uint y, uint z, uint w) { return b == x && b == y && b == z && b == w; }
bool any3(uint b, uint x, uint y, uint z) { return b == x || b == y || b == z; }
bool none2(uint b, uint x, uint y) { return b != x && b != y; }
bool none4(uint b, uint x, uint y, uint z, uint w) { return b != x && b != y && b != z && b != w; }

void main() {
    ivec2 p = ivec2(gl_FragCoord.xy);
    own = p >> 1;
    uint A = at(-1, -1), B = at(0, -1), C = at(1, -1), D = at(-1, 0), E = at(0, 0), F = at(1, 0), G = at(-1, 1), H = at(0, 1),
         I = at(1, 1);
    // For each of the four: which neighbour, by its number below; 0 is itself
    const int b = 1, d = 2, f = 3, h = 4;
    int J = 0, K = 0, L = 0, N = 0;
    if (!(all4(E, A, B, C, D) && all4(E, F, G, H, I))) {
        uint P = at(0, -2), S = at(0, 2), Q = at(-2, 0), R = at(2, 0);
        int Bl = luma(B), Dl = luma(D), El = luma(E), Fl = luma(F), Hl = luma(H);
        if (D == B && D != H && D != F && (El >= Dl || E == A) && any3(E, A, C, G) && (El < Dl || A != D || E != P || E != Q)) J = d;
        if (B == F && B != D && B != H && (El >= Bl || E == C) && any3(E, A, C, I) && (El < Bl || C != B || E != P || E != R)) K = b;
        if (H == D && H != F && H != B && (El >= Hl || E == G) && any3(E, A, G, I) && (El < Hl || G != H || E != S || E != Q)) L = h;
        if (F == H && F != B && F != D && (El >= Fl || E == I) && any3(E, C, G, I) && (El < Fl || I != H || E != R || E != S)) N = f;
        if (E != F && all4(E, C, I, D, Q) && all2(F, B, H) && F != at(3, 0)) { K = f; N = f; }
        if (E != D && all4(E, A, G, F, R) && all2(D, B, H) && D != at(-3, 0)) { J = d; L = d; }
        if (E != H && all4(E, G, I, B, P) && all2(H, D, F) && H != at(0, 3)) { L = h; N = h; }
        if (E != B && all4(E, A, C, H, S) && all2(B, D, F) && B != at(0, -3)) { J = b; K = b; }
        if (Bl < El && all4(E, G, H, I, S) && none4(E, A, D, C, F)) { J = b; K = b; }
        if (Hl < El && all4(E, A, B, C, P) && none4(E, D, G, I, F)) { L = h; N = h; }
        if (Fl < El && all4(E, A, D, G, Q) && none4(E, B, C, I, H)) { K = f; N = f; }
        if (Dl < El && all4(E, C, F, I, R) && none4(E, B, A, G, H)) { J = d; L = d; }
        if (H != B) {
            if (H != A && H != E && H != C) {
                if (all3(H, G, F, R) && none2(H, D, at(2, -1))) L = N;
                if (all3(H, I, D, Q) && none2(H, F, at(-2, -1))) N = L;
            }
            if (B != I && B != G && B != E) {
                if (all3(B, A, F, R) && none2(B, D, at(2, 1))) J = K;
                if (all3(B, C, D, Q) && none2(B, F, at(-2, 1))) K = J;
            }
        }
        if (F != D) {
            if (D != I && D != E && D != C) {
                if (all3(D, A, H, S) && none2(D, B, at(1, 2))) J = L;
                if (all3(D, G, B, P) && none2(D, H, at(1, -2))) L = J;
            }
            if (F != E && F != A && F != G) {
                if (all3(F, C, H, S) && none2(F, B, at(-1, 2))) K = N;
                if (all3(F, I, B, P) && none2(F, H, at(-1, -2))) N = K;
            }
        }
    }
    int one = (p.y & 1) == 0 ? ((p.x & 1) == 0 ? J : K) : ((p.x & 1) == 0 ? L : N);
    ivec2 from = clamp(own + (one == b ? ivec2(0, -1) : one == d ? ivec2(-1, 0) : one == f ? ivec2(1, 0) : one == h ? ivec2(0, 1) : ivec2(0)),
                       ivec2(0), size - 1);
    key = texelFetch(keys, from, 0).r;
#ifdef PLACES
    place = opacity < 0 ? uvec4(from, 0, 0) : uvec4(texelFetch(places, from, 0).rg, 0, 0);
#endif
}
)";

// Where nothing is there, the colour of what is beside it: what blends over the edge then stays clean
const char* const Last = R"(
uniform usampler2D keys;
out vec4 colour;
vec4 of(uint c) { return vec4(uvec4(c, c >> 8, c >> 16, c >> 24) & uvec4(63, 63, 63, 31)) / vec4(63.0, 63.0, 63.0, 31.0); }
void main() {
    ivec2 p = ivec2(gl_FragCoord.xy), most = textureSize(keys, 0) - 1;
    colour = of(texelFetch(keys, p, 0).r);
    if (colour.a == 0.0) {
        vec4 sum = vec4(0.0);
        for (int y = -2; y <= 2; y++) for (int x = -2; x <= 2; x++) {
            vec4 c = of(texelFetch(keys, clamp(p + ivec2(x, y), ivec2(0), most), 0).r);
            if (c.a > 0.0) sum += vec4(c.rgb, 1.0) / float(1 + x * x + y * y);
        }
        colour.rgb = sum.a > 0.0 ? sum.rgb / sum.a : vec3(0.0);
    }
}
)";
} // namespace

Larger::Larger() {
    good = true;
    for (int i = 0; i < 2; i++) {
        twice[i] = gl::Program("twice", nullptr, Twice, i ? "#define PLACES\n" : "");
        if (!twice[i]) {
            good = false;
            return;
        }
        glUseProgram(twice[i]);
        glUniform1i(glGetUniformLocation(twice[i], "keys"), 0);
        glUniform1i(glGetUniformLocation(twice[i], "places"), 1);
        twiceSize[i] = glGetUniformLocation(twice[i], "size");
        twiceOpacity[i] = glGetUniformLocation(twice[i], "opacity");
    }
    last = gl::Program("last", nullptr, Last);
    good = last != 0;
    if (good) {
        glUseProgram(last);
        glUniform1i(glGetUniformLocation(last, "keys"), 0);
        glGenFramebuffers(1, &read);
    }
}

Larger::~Larger() {
    glDeleteProgram(twice[0]);
    glDeleteProgram(twice[1]);
    glDeleteProgram(last);
    glDeleteFramebuffers(1, &read);
}

Larger::Step& Larger::StepOf(int w, int h, bool places, int which) {
    Step& s = steps[{w, h, places, which}];
    if (!s.key) {
        s.key = gl::Texture(GL_R32UI, w, h);
        if (places) {
            s.place = gl::Texture(GL_RG16UI, w, h);
        }
        s.target = gl::Target(s.key, places ? &s.place : nullptr);
    }
    return s;
}

void Larger::Double(GLuint keys, GLuint places, int w, int h, const Step& to, bool opacity) {
    const int kind = to.place ? 1 : 0;
    to.target.Use(w * 2, h * 2);
    glUseProgram(twice[kind]);
    glUniform2i(twiceSize[kind], w, h);
    glUniform1i(twiceOpacity[kind], opacity ? 1 : kind && !places ? -1 : 0);
    gl::Bind(0, keys);
    if (places) {
        gl::Bind(1, places);
    }
    gl::Cover();
}

gl::Texture Larger::Texels(const uint32_t* texels, int w, int h, int times) {
    // Not the same one again at once: the card may still be reading it
    auto& [pool, next] = sources[{w, h}];
    if (pool.size() < 6) {
        pool.emplace_back(GL_R32UI, w, h);
        next = pool.size() - 1;
    }
    const gl::Texture& source = pool[next];
    next = (next + 1) % pool.size();
    thread_local std::vector<uint32_t> clean;
    clean.assign(texels, texels + static_cast<size_t>(w) * h);
    for (uint32_t& c : clean) {
        c = c >> 24 ? c : 0; // what can't be seen is all the same
    }
    gl::Bind(0, source.id);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
    glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, w, h, GL_RED_INTEGER, GL_UNSIGNED_INT, clean.data());

    glDisable(GL_BLEND);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_STENCIL_TEST);
    glDisable(GL_SCISSOR_TEST);
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    GLuint from = source.id;
    int n = 1;
    for (; n < times; n *= 2) {
        const Step& s = StepOf(w * n * 2, h * n * 2, false, 0);
        Double(from, 0, w * n, h * n, s, true);
        from = s.key.id;
    }
    int levels = 1;
    while ((1 << (levels - 1)) < times) {
        levels++; // down to the size it was
    }
    gl::Texture out(GL_RGBA8, w * n, h * n, levels, GL_LINEAR);
    const gl::Target into(out);
    into.Use(w * n, h * n);
    glUseProgram(last);
    gl::Bind(0, from);
    gl::Cover();
    if (levels > 1) {
        gl::Bind(0, out.id);
        glGenerateMipmap(GL_TEXTURE_2D);
    }
    return out;
}

const gl::Texture& Larger::Places(const gl::Texture& keys, int which) {
    const Step& one = StepOf(keys.w * 2, keys.h * 2, true, which);
    const Step& two = StepOf(keys.w * 4, keys.h * 4, true, which);
    Double(keys.id, 0, keys.w, keys.h, one, false);
    Double(one.key.id, one.place.id, keys.w * 2, keys.h * 2, two, false);
    return two.place;
}
