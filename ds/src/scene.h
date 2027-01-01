// Copyright 2027 Alizé contributors
// Licensed under GPLv3 or any later version
#pragma once

#include <array>
#include <memory>
#include <vector>

#include "GPU3D.h"
#include "GPU3D_Soft.h"
#include "GPU3D_Texcache.h"

#include "gl.h"
#include "larger.h"

/**
 * The DS's 3D drawn by the graphics card, several times finer than the console did, with smooth textures.
 * A renderer like those of melonDS, which it follows for the order things are drawn in; melonDS's own software
 * one still draws what a game takes back into the console's memory.
 */
class Scene : public melonDS::Renderer3D {
public:
    /// What puts the picture together once the lines are drawn
    class Whole {
    public:
        virtual ~Whole() = default;
        virtual void Compose(const melonDS::GPU& gpu, const gl::Texture& scene) = 0;
        virtual bool Wanted() = 0; ///< Will the next picture be looked at?
    };

    Scene(Whole& whole, Larger& larger, int scale, bool smooth);
    ~Scene() override;
    bool Good() const { return good; }

    void Reset(melonDS::GPU& gpu) override;
    void VCount144(melonDS::GPU& gpu) override;
    void RenderFrame(melonDS::GPU& gpu) override;
    void RestartFrame(melonDS::GPU& gpu) override;
    melonDS::u32* GetLine(int line) override;
    void Blit(const melonDS::GPU& gpu) override;

private:
    struct Kept { // a texture of the console's, as we have it
        gl::Texture texture;
    };
    struct Loader {
        Scene* scene;
        uint32_t GenerateTexture(uint32_t w, uint32_t h, uint32_t layers);
        void UploadTexture(uint32_t handle, uint32_t w, uint32_t h, uint32_t layer, void* data);
        void DeleteTexture(uint32_t handle) {}
    };
    using Cache = melonDS::Texcache<Loader, uint32_t>;

    struct Corner {
        float x, y, z, w;
        float r, g, b, a;
        float s, t;
        uint32_t attr;
        float edge[3]; // how far the polygon's own edges are, in the console's pixels
    };
    struct Piece { // drawn at once
        const melonDS::Polygon* polygon;
        GLenum kind;
        uint32_t first, count;
        GLuint texture, sampler;
        uint64_t key; // those with the same can be drawn together
    };
    struct Shader {
        GLuint id = 0;
        GLint look = -1, back = -1, margin = -1;
    };

    void Build(melonDS::GPU& gpu);
    void Draw(const melonDS::GPU3D& gpu);
    void Clear(melonDS::GPU& gpu);
    void After(const melonDS::GPU3D& gpu);
    void Use(int which);
    void One(const Piece& p);
    size_t Run(size_t i, bool alone);
    GLuint SamplerOf(uint32_t param);
    void Table(const melonDS::GPU3D& gpu);

    Whole& whole;
    Larger& larger;
    const int scale;
    const bool smooth;
    bool good = false;

    melonDS::SoftRenderer soft;
    melonDS::GPU* gpu = nullptr;
    int captured = 0;    // how long to keep the software one going after it was last needed
    bool softly = false; // it has this picture

    std::unique_ptr<Cache> cache;
    std::vector<Kept> kept;
    size_t weight = 0;

    gl::Texture colour, attributes, depth, finished, backColour, backDepth;
    gl::Target main, last;
    bool extra = false; // [finished] holds it
    bool drawn = false;

    std::array<Shader, 6> shaders; // opaque, see-through, shadow mask; then the same with W
    GLuint clear = 0, finish = 0, tables = 0, array = 0, corners = 0, order = 0;
    std::array<GLint, 5> clearAt{};
    std::array<GLint, 2> finishAt{};
    std::array<GLuint, 9> samplers{};
    int current = -1;
    int offset = 0;

    std::vector<Corner> cornerList;
    std::vector<uint16_t> orderList;
    std::vector<Piece> pieces;
};
