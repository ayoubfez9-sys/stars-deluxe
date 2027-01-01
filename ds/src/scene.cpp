// Copyright 2027 Alizé contributors
// Licensed under GPLv3 or any later version
//
// The passes and what the stencil holds in each are those of melonDS's GPU3D_OpenGL.cpp
// (Copyright 2016-2025 melonDS team, GPLv3 or any later version); the rest is ours.

#include "scene.h"

#include <algorithm>
#include <cmath>

#include "GPU.h"
#include "Platform.h"

using namespace melonDS;

namespace {
const char* const Tables = R"(
layout(std140) uniform Tables {
    vec4 toon[32];
    vec4 edge[8];
    vec4 fogColour;
    vec4 fog[34];
    ivec4 set; // DISP3DCNT, the least opacity, where fog starts, its step
};
)";

const char* const PolygonVs = R"(
layout(location = 0) in vec4 place; // in the console's pixels; depth, 24 bits; w
layout(location = 1) in vec4 colour;
layout(location = 2) in vec2 of;
layout(location = 3) in uint attr;
layout(location = 4) in vec3 side;
uniform float margin;
out vec4 tint;
out vec4 rim;
out vec2 at;
flat out uint what;
#ifdef W
out float deep;
#endif
void main() {
    // "As near" has a margin on the console: those polygons come that much closer
    float z = (attr & 0x4000u) != 0u ? max(place.z - margin, 0.0) : place.z;
    vec2 p = place.xy / vec2(128.0, 96.0) - 1.0;
#ifdef W
    deep = z / 16777216.0;
    gl_Position = vec4(p, 0.0, 1.0) * place.w;
#else
    gl_Position = vec4(p, z / 8388608.0 - 1.0, 1.0) * place.w;
#endif
    gl_Position.w = place.w;
    tint = colour;
    at = of;
    what = attr;
    rim = vec4(side, 1.0) * place.w; // the same everywhere on the screen, whatever the depth
}
)";

const char* const PolygonFs = R"(
in vec4 tint;
in vec4 rim;
in vec2 at;
flat in uint what;
#ifdef W
in float deep;
#endif
layout(location = 0) out vec4 colour;
layout(location = 1) out vec4 note; // the polygon's number, is it its edge, fog
uniform sampler2D picture;
uniform int look; // 0 no texture, 1 there or not, 2 as opaque as it says

vec4 shade() {
    uint mode = what >> 4 & 3u;
    vec4 v = tint;
    int tone = clamp(int(v.r * 32.0), 0, 31);
    bool highlight = (set.x & 2) != 0;
    if (mode == 2u) v.rgb = highlight ? v.rrr : toon[tone].rgb;
    vec4 c = v;
    if (look != 0) {
        vec4 t = texture(picture, at);
        if (look == 1) t.a = t.a >= 0.5 ? 1.0 : 0.0;
        c = (mode & 1u) != 0u ? vec4(mix(v.rgb, t.rgb, t.a), v.a) : v * t;
    }
    if (mode == 2u && highlight) c.rgb = min(c.rgb + toon[tone].rgb, 1.0);
    return c;
}

void main() {
#ifdef W
    gl_FragDepth = deep;
#endif
#ifdef MASK
    colour = vec4(0.0);
    note = vec4(0.0);
#else
    colour = shade();
    float a = colour.a * 31.0;
    if (a < 0.5 || a < float(set.y) + 0.5) discard;
#ifdef OPAQUE
    if (a < 30.5) discard;
    colour.a = 1.0;
    vec3 e = rim.xyz / rim.w;
    note = vec4(float(what >> 24 & 63u) / 63.0, min(e.x, min(e.y, e.z)) < 1.0 ? 1.0 : 0.0, (what & 0x8000u) != 0u ? 1.0 : 0.0, 1.0);
#else
    if (a >= 30.5) discard;
    note = vec4(0.0, 0.0, 0.0, 1.0);
#endif
#endif
}
)";

const char* const ClearFs = R"(
layout(location = 0) out vec4 colour;
layout(location = 1) out vec4 note;
uniform vec4 plain;
uniform vec3 rest; // number, fog, depth
uniform int drawn;
uniform sampler2D backColour;
uniform sampler2D backDepth;
uniform float scale;
void main() {
    colour = plain;
    note = vec4(rest.x, 0.0, rest.y, 1.0);
    gl_FragDepth = rest.z;
    if (drawn != 0) {
        ivec2 p = ivec2(gl_FragCoord.xy / scale);
        colour = texelFetch(backColour, p, 0);
        vec2 d = texelFetch(backDepth, p, 0).rg;
        gl_FragDepth = d.r;
        note.b = d.g;
    }
}
)";

const char* const FinishFs = R"(
out vec4 colour;
uniform sampler2D scene;
uniform sampler2D attributes;
uniform sampler2D depth;
uniform vec4 back; // number and depth of what is behind everything
uniform float scale;

bool outline(ivec2 p, ivec2 most, float mine, float z) {
    float r = scale <= 1.0 ? 1.0 : scale * 0.6;
    const vec2 ways[8] = vec2[8](vec2(1, 0), vec2(-1, 0), vec2(0, 1), vec2(0, -1), vec2(0.707, 0.707), vec2(-0.707, 0.707),
                                 vec2(0.707, -0.707), vec2(-0.707, -0.707));
    int n = scale <= 1.0 ? 4 : 8;
    for (int i = 0; i < n; i++) {
        ivec2 q = p + ivec2(round(ways[i] * r));
        bool off = any(lessThan(q, ivec2(0))) || any(greaterThan(q, most));
        float other = off ? back.x : texelFetch(attributes, q, 0).r;
        float far = off ? back.y : texelFetch(depth, q, 0).r;
        if (abs(other - mine) > 0.008 && z < far) return true;
    }
    return false;
}

float density(float z) {
    int d = int(z * 16777216.0) - set.z;
    if (d < 0) return fog[0].r;
    uint n = (uint(d) >> 2) << uint(set.w);
    int i = int(n >> 17);
    return i >= 32 ? fog[32].r : mix(fog[i].r, fog[i + 1].r, float(n & 0x1FFFFu) / 131072.0);
}

void main() {
    ivec2 p = ivec2(gl_FragCoord.xy), most = textureSize(scene, 0) - 1;
    colour = texelFetch(scene, p, 0);
    vec4 a = texelFetch(attributes, p, 0);
    float z = texelFetch(depth, p, 0).r;
    if ((set.x & 0x20) != 0 && a.g > 0.5 && outline(p, most, a.r, z)) {
        colour.rgb = mix(colour.rgb, edge[int(a.r * 63.0 + 0.5) >> 3].rgb, (set.x & 0x10) != 0 ? 0.55 : 1.0);
    }
    if ((set.x & 0x80) != 0 && a.b > 0.5) {
        float d = density(z);
        if ((set.x & 0x40) == 0) colour.rgb = mix(colour.rgb, fogColour.rgb, d);
        colour.a = mix(colour.a, fogColour.a, d);
    }
}
)";

struct TableData {
    float toon[32][4];
    float edge[8][4];
    float fogColour[4];
    float fog[34][4];
    int32_t set[4];
};

void Rgb(float* out, u32 c) {
    for (int i = 0; i < 3; i++) {
        out[i] = (c >> (5 * i) & 31) / 31.f;
    }
}

/// From [p] to the line through [a] and [b]
template <class C> float Away(const C& p, const C& a, const C& b) {
    const float x = b.x - a.x, y = b.y - a.y, l = std::sqrt(x * x + y * y);
    return l < 1e-3f ? 0.f : std::abs((p.x - a.x) * y - (p.y - a.y) * x) / l;
}

constexpr int W = 3;
enum { Opaque, Through, Mask };
constexpr size_t Most = size_t(160) << 20; // of textures, before starting again with none
} // namespace

uint32_t Scene::Loader::GenerateTexture(uint32_t, uint32_t, uint32_t layers) {
    const auto first = static_cast<uint32_t>(scene->kept.size());
    scene->kept.resize(first + layers);
    return first;
}

void Scene::Loader::UploadTexture(uint32_t handle, uint32_t w, uint32_t h, uint32_t layer, void* data) {
    Scene& s = *scene;
    const int times = !s.smooth ? 1 : w * h <= 256 * 256 ? 4 : w * h <= 512 * 512 ? 2 : 1;
    Kept& k = s.kept[handle + layer];
    s.weight -= k.texture ? size_t(k.texture.w) * k.texture.h * 4 : 0;
    k.texture = s.larger.Texels(static_cast<const uint32_t*>(data), static_cast<int>(w), static_cast<int>(h), times);
    s.weight += size_t(k.texture.w) * k.texture.h * 4;
}

Scene::Scene(Whole& whole_, Larger& larger_, int scale_, bool smooth_)
    : Renderer3D(true), whole(whole_), larger(larger_), scale(scale_), smooth(smooth_) {
    const int w = 256 * scale, h = 192 * scale;
    colour = gl::Texture(GL_RGBA8, w, h);
    attributes = gl::Texture(GL_RGBA8, w, h);
    depth = gl::Texture(GL_DEPTH24_STENCIL8, w, h);
    finished = gl::Texture(GL_RGBA8, w, h);
    main = gl::Target(colour, &attributes, &depth);
    last = gl::Target(finished);
    if (!main.Good() || !last.Good()) {
        return;
    }
    for (int i = 0; i < 6; i++) {
        const int kind = i % W;
        std::string defines = kind == Opaque ? "#define OPAQUE\n" : kind == Mask ? "#define MASK\n" : "";
        if (i >= W) {
            defines += "#define W\n";
        }
        defines += Tables;
        Shader& s = shaders[i];
        s.id = gl::Program("polygons", PolygonVs, PolygonFs, defines);
        if (!s.id) {
            return;
        }
        glUseProgram(s.id);
        s.look = glGetUniformLocation(s.id, "look");
        s.margin = glGetUniformLocation(s.id, "margin");
        glUniform1f(s.margin, i >= W ? 255.f : 512.f);
        glUniform1i(glGetUniformLocation(s.id, "picture"), 0);
        if (const GLuint b = glGetUniformBlockIndex(s.id, "Tables"); b != GL_INVALID_INDEX) {
            glUniformBlockBinding(s.id, b, 0);
        }
    }
    clear = gl::Program("clear", nullptr, ClearFs);
    finish = gl::Program("finish", nullptr, FinishFs, Tables);
    if (!clear || !finish) {
        return;
    }
    glUseProgram(clear);
    clearAt = {glGetUniformLocation(clear, "plain"), glGetUniformLocation(clear, "rest"), glGetUniformLocation(clear, "drawn"), -1, -1};
    glUniform1i(glGetUniformLocation(clear, "backColour"), 0);
    glUniform1i(glGetUniformLocation(clear, "backDepth"), 1);
    glUniform1f(glGetUniformLocation(clear, "scale"), float(scale));
    glUseProgram(finish);
    finishAt = {glGetUniformLocation(finish, "back"), -1};
    glUniform1i(glGetUniformLocation(finish, "scene"), 0);
    glUniform1i(glGetUniformLocation(finish, "attributes"), 1);
    glUniform1i(glGetUniformLocation(finish, "depth"), 2);
    glUniform1f(glGetUniformLocation(finish, "scale"), float(scale));
    glUniformBlockBinding(finish, glGetUniformBlockIndex(finish, "Tables"), 0);

    glGenBuffers(1, &tables);
    glGenBuffers(1, &corners);
    glGenBuffers(1, &order);
    glGenVertexArrays(1, &array);
    glBindVertexArray(array);
    glBindBuffer(GL_ARRAY_BUFFER, corners);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, order);
    const auto at = [](size_t n) { return reinterpret_cast<const void*>(n); };
    glVertexAttribPointer(0, 4, GL_FLOAT, GL_FALSE, sizeof(Corner), at(offsetof(Corner, x)));
    glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, sizeof(Corner), at(offsetof(Corner, r)));
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, sizeof(Corner), at(offsetof(Corner, s)));
    glVertexAttribIPointer(3, 1, GL_UNSIGNED_INT, sizeof(Corner), at(offsetof(Corner, attr)));
    glVertexAttribPointer(4, 3, GL_FLOAT, GL_FALSE, sizeof(Corner), at(offsetof(Corner, edge)));
    for (int i = 0; i < 5; i++) {
        glEnableVertexAttribArray(i);
    }
    glBindVertexArray(0);

    const char* has = reinterpret_cast<const char*>(glGetString(GL_EXTENSIONS));
    const bool slanted = has && std::string(has).find("GL_EXT_texture_filter_anisotropic") != std::string::npos;
    glGenSamplers(9, samplers.data());
    for (int i = 0; i < 9; i++) {
        const GLint ways[] = {GL_CLAMP_TO_EDGE, GL_REPEAT, GL_MIRRORED_REPEAT};
        glSamplerParameteri(samplers[i], GL_TEXTURE_WRAP_S, ways[i % 3]);
        glSamplerParameteri(samplers[i], GL_TEXTURE_WRAP_T, ways[i / 3]);
        glSamplerParameteri(samplers[i], GL_TEXTURE_MAG_FILTER, smooth ? GL_LINEAR : GL_NEAREST);
        glSamplerParameteri(samplers[i], GL_TEXTURE_MIN_FILTER, smooth ? GL_LINEAR_MIPMAP_LINEAR : GL_NEAREST);
        if (smooth && slanted) {
            glSamplerParameterf(samplers[i], 0x84FE /* anisotropy */, 4.f);
        }
    }
    cache = std::make_unique<Cache>(Loader{this});
    good = glGetError() == GL_NO_ERROR;
}

Scene::~Scene() {
    for (const Shader& s : shaders) {
        glDeleteProgram(s.id);
    }
    glDeleteProgram(clear);
    glDeleteProgram(finish);
    const GLuint buffers[] = {tables, corners, order};
    glDeleteBuffers(3, buffers);
    glDeleteVertexArrays(1, &array);
    glDeleteSamplers(9, samplers.data());
}

void Scene::Reset(GPU& g) {
    gpu = &g;
    if (cache) {
        cache->Reset();
    }
    kept.clear();
    weight = 0;
    drawn = false;
    softly = false;
    captured = 0;
    soft.Reset(g);
    soft.SetThreaded(true, g);
}

GLuint Scene::SamplerOf(u32 param) {
    const auto way = [param](int i) { return !(param >> (16 + i) & 1) ? 0 : !(param >> (18 + i) & 1) ? 1 : 2; };
    return samplers[way(0) + 3 * way(1)];
}

/// Every polygon of the picture, as corners and pieces
void Scene::Build(GPU& g) {
    GPU3D& d = g.GPU3D;
    cornerList.clear();
    orderList.clear();
    pieces.clear();
    const bool rims = (d.RenderDispCnt & 1 << 5) != 0;
    for (u32 i = 0; i < d.RenderNumPolygons; i++) {
        const Polygon* p = d.RenderPolygonRAM[i];
        const u32 n = p->NumVertices;
        if (p->Degenerate || n < 2 || cornerList.size() + n * 3 + 1 > 65535) {
            continue;
        }
        Piece piece{};
        piece.polygon = p;
        float sizeS = 1, sizeT = 1;
        if ((p->TexParam >> 26 & 7) != 0 && (d.RenderDispCnt & 1)) {
            u32 handle = 0, layer = 0;
            u32* unused = nullptr;
            cache->GetTexture(g, p->TexParam, p->TexPalette, handle, layer, unused);
            piece.texture = kept[handle + layer].texture.id;
            piece.sampler = SamplerOf(p->TexParam);
            sizeS = 1.f / (16.f * TextureWidth(p->TexParam));
            sizeT = 1.f / (16.f * TextureHeight(p->TexParam));
        }
        const u32 alpha = p->Attr >> 16 & 31;
        const bool wires = alpha == 0 && !p->IsShadowMask;
        const auto base = static_cast<uint16_t>(cornerList.size());
        const auto corner = [&](u32 k) {
            const Vertex* v = p->Vertices[k];
            Corner c{};
            c.x = v->HiresPosition[0] / 16.f;
            c.y = v->HiresPosition[1] / 16.f;
            c.z = static_cast<float>(p->FinalZ[k]);
            c.w = static_cast<float>(std::max(p->FinalW[k], 1));
            c.r = v->FinalColor[0] / 511.f;
            c.g = v->FinalColor[1] / 511.f;
            c.b = v->FinalColor[2] / 511.f;
            c.a = (alpha ? alpha : 31) / 31.f;
            c.s = v->TexCoords[0] * sizeS;
            c.t = v->TexCoords[1] * sizeT;
            c.attr = p->Attr;
            c.edge[0] = c.edge[1] = c.edge[2] = 1e4f;
            return c;
        };
        piece.first = static_cast<u32>(orderList.size());
        if (p->Type == 1 || wires) {
            piece.kind = GL_LINES;
            for (u32 k = 0; k < n; k++) {
                cornerList.push_back(corner(k));
            }
            for (u32 k = 0; k + 1 < n; k++) {
                orderList.push_back(static_cast<uint16_t>(base + k));
                orderList.push_back(static_cast<uint16_t>(base + k + 1));
            }
            if (n > 2) {
                orderList.push_back(static_cast<uint16_t>(base + n - 1));
                orderList.push_back(base);
            }
        } else {
            piece.kind = GL_TRIANGLES;
            if (n == 3) {
                for (u32 k = 0; k < 3; k++) {
                    cornerList.push_back(corner(k));
                    orderList.push_back(static_cast<uint16_t>(base + k));
                }
                if (rims) {
                    Corner* c = &cornerList[base];
                    for (int k = 0; k < 3; k++) { // each side's is 0 at its two ends
                        const Corner &a = c[(k + 1) % 3], &b = c[(k + 2) % 3];
                        for (int j = 0; j < 3; j++) {
                            c[j].edge[k] = j == k ? Away(c[k], a, b) : 0.f;
                        }
                    }
                }
            } else {
                // Around a middle one: closer to how the console fills a shape with four sides or more
                Corner m{};
                float over = 0;
                cornerList.push_back(m);
                for (u32 k = 0; k < n; k++) {
                    const Corner c = corner(k);
                    cornerList.push_back(c);
                    const float f = 1.f / c.w;
                    over += f;
                    m.x += c.x / n;
                    m.y += c.y / n;
                    m.z += p->WBuffer ? c.z * f : c.z / n;
                    m.r += c.r * f;
                    m.g += c.g * f;
                    m.b += c.b * f;
                    m.s += c.s * f;
                    m.t += c.t * f;
                    m.a = c.a;
                    orderList.push_back(base);
                    orderList.push_back(static_cast<uint16_t>(base + 1 + k));
                    orderList.push_back(static_cast<uint16_t>(base + 1 + (k + 1) % n));
                }
                for (float* v : {&m.r, &m.g, &m.b, &m.s, &m.t}) {
                    *v /= over;
                }
                if (p->WBuffer) {
                    m.z /= over;
                }
                m.w = n / over;
                m.attr = p->Attr;
                m.edge[0] = m.edge[1] = m.edge[2] = 1e4f;
                cornerList[base] = m;
                if (rims) {
                    // Each of its triangles has one side that is the polygon's: no corner can serve two
                    std::array<Corner, 10> own{};
                    std::copy_n(cornerList.begin() + base + 1, n, own.begin());
                    cornerList.resize(base);
                    orderList.resize(piece.first);
                    for (u32 k = 0; k < n; k++) {
                        Corner a = own[k], b = own[(k + 1) % n];
                        m.edge[0] = Away(m, a, b);
                        a.edge[0] = b.edge[0] = 0.f;
                        for (const Corner& c : {m, a, b}) {
                            orderList.push_back(static_cast<uint16_t>(cornerList.size()));
                            cornerList.push_back(c);
                        }
                    }
                }
            }
        }
        piece.count = static_cast<u32>(orderList.size()) - piece.first;
        // What the card must be told for it
        const u32 look = piece.texture == 0 ? 0 : (p->TexParam >> 26 & 7) == 1 || (p->TexParam >> 26 & 7) == 6 ? 2 : 1;
        const u32 told = (p->Attr & 0x3F00C800) | (p->IsShadowMask ? 1 : 0) | (p->IsShadow ? 2 : 0) | (p->Translucent ? 4 : 0) |
                         (alpha == 31 ? 8 : 0) | (piece.kind == GL_LINES ? 16 : 0) | look << 5;
        piece.key = static_cast<u64>(told) << 32 | static_cast<u64>(piece.texture) << 8 | piece.sampler % 256;
        pieces.push_back(piece);
    }
}

void Scene::Use(int which) {
    if (current != which) {
        current = which;
        glUseProgram(shaders[which + offset].id);
    }
}

void Scene::One(const Piece& p) {
    const u32 look = static_cast<u32>(p.key >> 37) & 3;
    glUniform1i(shaders[current + offset].look, static_cast<GLint>(look));
    if (p.texture) {
        gl::Bind(0, p.texture, p.sampler);
    }
}

/// Draws the piece, and those after it that are alike; says which comes next
size_t Scene::Run(size_t i, bool alone) {
    const Piece& p = pieces[i];
    u32 count = p.count;
    size_t next = i + 1;
    while (!alone && next < pieces.size() && pieces[next].key == p.key) {
        count += pieces[next++].count;
    }
    One(p);
    glDrawElements(p.kind, static_cast<GLsizei>(count), GL_UNSIGNED_SHORT, reinterpret_cast<const void*>(size_t(p.first) * 2));
    return next;
}

void Scene::Table(const GPU3D& d) {
    TableData t{};
    for (int i = 0; i < 32; i++) {
        Rgb(t.toon[i], d.RenderToonTable[i]);
    }
    for (int i = 0; i < 8; i++) {
        Rgb(t.edge[i], d.RenderEdgeTable[i]);
    }
    Rgb(t.fogColour, d.RenderFogColor);
    t.fogColour[3] = (d.RenderFogColor >> 16 & 31) / 31.f;
    for (int i = 0; i < 34; i++) {
        t.fog[i][0] = std::min(1.f, d.RenderFogDensityTable[i] / 127.f);
    }
    t.set[0] = static_cast<int32_t>(d.RenderDispCnt);
    t.set[1] = d.RenderAlphaRef;
    t.set[2] = static_cast<int32_t>(d.RenderFogOffset);
    t.set[3] = static_cast<int32_t>(d.RenderFogShift);
    glBindBuffer(GL_UNIFORM_BUFFER, tables);
    glBufferData(GL_UNIFORM_BUFFER, sizeof(t), &t, GL_STREAM_DRAW);
    glBindBufferBase(GL_UNIFORM_BUFFER, 0, tables);
}

void Scene::Clear(GPU& g) {
    const GPU3D& d = g.GPU3D;
    const u32 a = d.RenderClearAttr1;
    const bool picture = (d.RenderDispCnt & (1 << 14)) != 0;
    if (picture) {
        // Out of the console's memory, where the game put it
        std::vector<u32> c(256 * 192);
        std::vector<float> z(256 * 192 * 2);
        u8 y = static_cast<u8>(d.RenderClearAttr2 >> 24);
        for (int j = 0; j < 192; j++, y++) {
            u8 x = static_cast<u8>(d.RenderClearAttr2 >> 16);
            for (int i = 0; i < 256; i++, x++) {
                const u32 at = (u32(y) << 9) + (u32(x) << 1);
                const u16 v = g.ReadVRAMFlat_Texture<u16>(0x40000 + at), w = g.ReadVRAMFlat_Texture<u16>(0x60000 + at);
                const auto up = [v](int s) { return ((v >> s & 31) * 255u + 15u) / 31u; };
                c[j * 256 + i] = up(0) | up(5) << 8 | up(10) << 16 | (v & 0x8000 ? 0xFF000000u : 0u);
                z[(j * 256 + i) * 2] = ((w & 0x7FFF) * 0x200 + 0x1FF) / 16777216.f;
                z[(j * 256 + i) * 2 + 1] = w & 0x8000 ? 1.f : 0.f;
            }
        }
        if (!backColour) {
            backColour = gl::Texture(GL_RGBA8, 256, 192);
            backDepth = gl::Texture(GL_RG32F, 256, 192);
        }
        gl::Bind(0, backColour.id);
        glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, 256, 192, GL_RGBA, GL_UNSIGNED_BYTE, c.data());
        gl::Bind(1, backDepth.id);
        glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, 256, 192, GL_RG, GL_FLOAT, z.data());
    }
    main.Use(256 * scale, 192 * scale);
    glDisable(GL_SCISSOR_TEST);
    glDisable(GL_CULL_FACE);
    glDisable(GL_BLEND);
    gl::ColorMaski(0, GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    gl::ColorMaski(1, GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_ALWAYS);
    glDepthMask(GL_TRUE);
    glEnable(GL_STENCIL_TEST);
    glStencilMask(0xFF);
    glStencilFunc(GL_ALWAYS, 0xFF, 0xFF);
    glStencilOp(GL_REPLACE, GL_REPLACE, GL_REPLACE);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT | GL_STENCIL_BUFFER_BIT); // nothing of before is wanted
    glUseProgram(clear);
    float c[4];
    Rgb(c, a);
    c[3] = (a >> 16 & 31) / 31.f;
    glUniform4fv(clearAt[0], 1, c);
    glUniform3f(clearAt[1], (a >> 24 & 63) / 63.f, a >> 15 & 1 ? 1.f : 0.f, ((d.RenderClearAttr2 & 0x7FFF) * 0x200 + 0x1FF) / 16777216.f);
    glUniform1i(clearAt[2], picture);
    gl::Cover();
    current = -1;
}

void Scene::Draw(const GPU3D& d) {
    if (pieces.empty()) {
        return;
    }
    offset = d.RenderPolygonRAM[0]->WBuffer ? W : 0;
    const GLboolean fog = d.RenderDispCnt >> 7 & 1 ? GL_TRUE : GL_FALSE;
    glBindVertexArray(array);
    glBindBuffer(GL_ARRAY_BUFFER, corners);
    glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(cornerList.size() * sizeof(Corner)), cornerList.data(), GL_STREAM_DRAW);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, static_cast<GLsizeiptr>(orderList.size() * 2), orderList.data(), GL_STREAM_DRAW);
    glLineWidth(static_cast<float>(scale));

    const auto colours = [](GLboolean on) { gl::ColorMaski(0, on, on, on, on); };
    const auto near = [](const Polygon* p) { glDepthFunc(p->Attr & (1 << 14) ? GL_LEQUAL : GL_LESS); };
    const auto number = [](const Polygon* p) { return static_cast<GLint>(p->Attr >> 24 & 0x3F); };
    const auto deep = [](const Polygon* p) { glDepthMask(p->Attr & (1 << 11) ? GL_TRUE : GL_FALSE); };
    const auto through = [fog](const Polygon* p) {
        gl::ColorMaski(1, GL_FALSE, GL_FALSE, p->Attr & (1 << 15) ? GL_FALSE : fog, GL_FALSE);
    };
    const auto whole_ = [&](size_t i) { // its opaque part first
        const Polygon* p = pieces[i].polygon;
        Use(Opaque);
        glDisable(GL_BLEND);
        colours(GL_TRUE);
        gl::ColorMaski(1, GL_TRUE, GL_TRUE, fog, GL_FALSE);
        glStencilFunc(GL_ALWAYS, number(p), 0xFF);
        glStencilOp(GL_KEEP, GL_KEEP, GL_REPLACE);
        glStencilMask(0xFF);
        glDepthMask(GL_TRUE);
        Run(i, true);
    };

    // 1: what can't be seen through
    Use(Opaque);
    gl::ColorMaski(1, GL_TRUE, GL_TRUE, fog, GL_FALSE);
    glDepthMask(GL_TRUE);
    glStencilOp(GL_KEEP, GL_KEEP, GL_REPLACE);
    glStencilMask(0xFF);
    bool others = false;
    for (size_t i = 0; i < pieces.size();) {
        const Polygon* p = pieces[i].polygon;
        if (p->IsShadowMask || p->Translucent) {
            others = true;
            i++;
            continue;
        }
        near(p);
        glStencilFunc(GL_ALWAYS, number(p), 0xFF);
        i = Run(i, false);
    }
    if (!others) {
        return;
    }

    glBlendEquationSeparate(GL_FUNC_ADD, GL_MAX);
    if (d.RenderDispCnt & (1 << 3)) {
        glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE);
    } else {
        glBlendFuncSeparate(GL_ONE, GL_ZERO, GL_ONE, GL_ONE);
    }

    // 2: what is seen through, where nothing at all is behind: there it isn't mixed
    if ((d.RenderClearAttr1 & 0x001F0000) == 0) {
        for (size_t i = 0; i < pieces.size();) {
            const Polygon* p = pieces[i].polygon;
            if (p->IsShadowMask) {
                Use(Mask);
                glDisable(GL_BLEND);
                colours(GL_FALSE);
                gl::ColorMaski(1, GL_FALSE, GL_FALSE, GL_FALSE, GL_FALSE);
                glDepthMask(GL_FALSE);
                glDepthFunc(GL_LESS);
                glStencilFunc(GL_EQUAL, 0xFF, 0xFF);
                glStencilOp(GL_KEEP, GL_INVERT, GL_KEEP);
                glStencilMask(0x01);
                i = Run(i, false);
            } else if (p->Translucent) {
                const bool both = (p->Attr & 0x001F0000) == 0x001F0000;
                near(p);
                if (both) {
                    whole_(i);
                }
                if (p->IsShadow && number(p) != static_cast<GLint>(d.RenderClearAttr1 >> 24 & 0x3F)) {
                    i++;
                    continue;
                }
                Use(Through);
                if (p->IsShadow) {
                    glEnable(GL_BLEND);
                    glStencilFunc(GL_EQUAL, 0xFE, 0xFF);
                } else {
                    glDisable(GL_BLEND);
                    glStencilFunc(GL_EQUAL, 0xFF, 0xFE);
                }
                colours(GL_TRUE);
                through(p);
                glStencilOp(GL_KEEP, GL_KEEP, GL_INVERT);
                glStencilMask(~(0x40 | number(p)) & 0xFF);
                deep(p);
                i = Run(i, both);
            } else {
                i++;
            }
        }
    }

    // 3: what is seen through, over the rest
    for (size_t i = 0; i < pieces.size();) {
        const Polygon* p = pieces[i].polygon;
        if (p->IsShadowMask) {
            glStencilMask(0x80);
            glClearStencil(0);
            glClear(GL_STENCIL_BUFFER_BIT);
            Use(Mask);
            glDisable(GL_BLEND);
            colours(GL_FALSE);
            gl::ColorMaski(1, GL_FALSE, GL_FALSE, GL_FALSE, GL_FALSE);
            glDepthMask(GL_FALSE);
            glDepthFunc(GL_LESS);
            glStencilFunc(GL_ALWAYS, 0x80, 0x80);
            glStencilOp(GL_KEEP, GL_REPLACE, GL_KEEP);
            i = Run(i, false);
        } else if (p->Translucent) {
            const bool both = (p->Attr & 0x001F0000) == 0x001F0000;
            near(p);
            if (both) {
                whole_(i);
            }
            Use(Through);
            if (p->IsShadow) {
                glDisable(GL_BLEND);
                colours(GL_FALSE);
                gl::ColorMaski(1, GL_FALSE, GL_FALSE, GL_FALSE, GL_FALSE);
                glDepthMask(GL_FALSE);
                glStencilFunc(GL_EQUAL, number(p), 0x3F);
                glStencilOp(GL_KEEP, GL_KEEP, GL_ZERO);
                glStencilMask(0x80);
                Run(i, true);
                glStencilFunc(GL_EQUAL, 0xC0 | number(p), 0x80);
            } else {
                glStencilFunc(GL_NOTEQUAL, 0x40 | number(p), 0x7F);
            }
            glEnable(GL_BLEND);
            colours(GL_TRUE);
            through(p);
            glStencilOp(GL_KEEP, GL_KEEP, GL_REPLACE);
            glStencilMask(0x7F);
            deep(p);
            i = Run(i, both || p->IsShadow);
        } else {
            i++;
        }
    }
}

/// Outlines and fog
void Scene::After(const GPU3D& d) {
    extra = (d.RenderDispCnt & 0xA0) != 0;
    gl::ColorMaski(0, GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    gl::ColorMaski(1, GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    glDepthMask(GL_TRUE);
    glStencilMask(0xFF);
    glDisable(GL_BLEND);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_STENCIL_TEST);
    glBindVertexArray(0);
    if (!extra) {
        const GLenum gone[] = {GL_COLOR_ATTACHMENT1, GL_DEPTH_STENCIL_ATTACHMENT};
        glInvalidateFramebuffer(GL_FRAMEBUFFER, 2, gone);
        return;
    }
    last.Use(256 * scale, 192 * scale);
    glUseProgram(finish);
    glUniform4f(finishAt[0], (d.RenderClearAttr1 >> 24 & 63) / 63.f, ((d.RenderClearAttr2 & 0x7FFF) * 0x200 + 0x1FF) / 16777216.f, 0, 0);
    gl::Bind(0, colour.id);
    gl::Bind(1, attributes.id);
    gl::Bind(2, depth.id);
    gl::Cover();
}

void Scene::RenderFrame(GPU& g) {
    gpu = &g;
    if (weight > Most) {
        cache->Reset();
        kept.clear();
        weight = 0;
    }
    const bool other = cache->Update(g);
    softly = false;
    if (captured > 0) {
        captured--;
        softly = true;
        // It can't know by itself that something changed: the textures were just looked at above
        const bool same = g.GPU3D.RenderFrameIdentical;
        g.GPU3D.RenderFrameIdentical = false;
        soft.RenderFrame(g);
        g.GPU3D.RenderFrameIdentical = same;
    }
    if (drawn && !other && g.GPU3D.RenderFrameIdentical) {
        return;
    }
    if (!whole.Wanted()) {
        drawn = false;
        return;
    }
    Build(g);
    Table(g.GPU3D);
    Clear(g);
    Draw(g.GPU3D);
    After(g.GPU3D);
    glFlush(); // it can start, while the console goes on
    drawn = true;
}

void Scene::RestartFrame(GPU& g) {
    drawn = false;
    RenderFrame(g);
}

void Scene::VCount144(GPU& g) {
    if (softly) {
        softly = false; // it is waited for once
        soft.VCount144(g);
    }
}

u32* Scene::GetLine(int line) {
    if (!softly && gpu) {
        softly = true;
        const bool same = gpu->GPU3D.RenderFrameIdentical;
        gpu->GPU3D.RenderFrameIdentical = false;
        soft.RenderFrame(*gpu);
        gpu->GPU3D.RenderFrameIdentical = same;
        for (int i = 0; i < line; i++) {
            soft.GetLine(i); // it hands them out in order
        }
    }
    captured = 30;
    return soft.GetLine(line);
}

void Scene::Blit(const GPU& g) {
    if (drawn) {
        whole.Compose(g, extra ? finished : colour);
    }
}
