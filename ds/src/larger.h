// Copyright 2027 Alizé contributors
// Licensed under GPLv3 or any later version
#pragma once

#include <cstdint>
#include <map>
#include <tuple>
#include <vector>

#include "gl.h"

/// picture.h's rules, done by the graphics card: for the console's textures and for its 2D pictures.
class Larger {
public:
    Larger();
    ~Larger();
    bool Good() const { return good; }

    /// [texels], [w] x [h], as melonDS has them (6 bits each of red, green and blue, then 5 of opacity), made
    /// [times] as large (1, 2 or 4) into a texture with its smaller copies.
    gl::Texture Texels(const uint32_t* texels, int w, int h, int times);

    /// Each texel of [keys] is one thing that may be seen: the colour it counts as in its low 24 bits, what kind
    /// it is above. What comes back says, for each of four by four places in each, which one to take.
    const gl::Texture& Places(const gl::Texture& keys, int which);

private:
    struct Step {
        gl::Texture key, place;
        gl::Target target;
    };
    Step& StepOf(int w, int h, bool places, int which);
    void Double(GLuint keys, GLuint places, int w, int h, const Step& to, bool opacity);

    GLuint twice[2]{}, last = 0;
    GLint twiceSize[2]{}, twiceOpacity[2]{}, lastTimes = -1;
    std::map<std::tuple<int, int, bool, int>, Step> steps;
    std::map<std::pair<int, int>, std::pair<std::vector<gl::Texture>, size_t>> sources;
    GLuint read = 0;
    bool good = false;
};
