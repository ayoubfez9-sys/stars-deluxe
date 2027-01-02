// Copyright 2027 Alizé contributors
// Licensed under GPLv3 or any later version
#pragma once

#include <atomic>
#include <memory>
#include <mutex>
#include <vector>

#include "gl.h"
#include "larger.h"
#include "scene.h"

/**
 * The console's two pictures put together by the graphics card: the 3D as fine as it was drawn, and its 2D
 * smoothed around it. Everything is for the console's thread, but for Shown().
 */
class Stage : public Scene::Whole {
public:
    static std::unique_ptr<Stage> Open(); ///< Null when the phone can't
    ~Stage() override;

    bool Scale(int times);                ///< What comes after is this large
    Larger& Magnifier() { return *larger_; }
    bool Enter() { return context->Enter(); }
    void Leave() { context->Leave(); }
    void Fast(bool on) { fast = on; }     ///< Not every picture is looked at

    void Compose(const melonDS::GPU& gpu, const gl::Texture& scene) override;
    bool Wanted() override;

    struct View {
        GLuint texture = 0;
        int scale = 0;
        uint32_t number = 0;
    };
    /// The newest picture, the top screen then the bottom one. For one other thread, that shares the textures:
    /// what it was given before must not be drawn with any more.
    View Shown();
    /// The same, back in the computer's memory: for the tests
    void Read(std::vector<uint32_t>& out, int& w, int& h);

private:
    Stage() = default;
    bool Start();

    struct Out {
        gl::Texture texture;
        gl::Target target;
        int scale = 0;
        uint32_t number = 0;
        GLsync made = nullptr, read = nullptr;
    };
    std::unique_ptr<gl::Context> context;
    std::unique_ptr<Larger> larger_;
    gl::Texture lines, keys[2];
    std::vector<uint32_t> seen[2];          // what [lines] has of each screen
    const gl::Texture* places[2]{};         // and where its parts go; none: not looked at yet
    gl::Target keyTarget[2];
    GLuint key = 0, whole = 0;
    GLint keyFrom = -1, wholeFrom = -1, wholeScale = -1;
    int scale = 1;
    bool fast = false;
    int64_t last = 0;

    std::mutex lock;
    Out outs[4];
    int newest = -1, shown = -1;
    uint32_t number = 0;
};
