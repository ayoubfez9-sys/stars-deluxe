// Copyright 2027 Alizé contributors
// Licensed under GPLv3 or any later version
#pragma once

#include <EGL/egl.h>
#include <EGL/eglext.h>
#include <GLES3/gl32.h>

#include <memory>
#include <string>

namespace gl {
/// A place to draw from on one thread, without a window; all of them share their textures.
class Context {
public:
    static std::unique_ptr<Context> Make(); ///< Null when this phone's graphics can't do what is needed
    ~Context();
    bool Enter();
    void Leave();

private:
    Context() = default;
    EGLContext context = EGL_NO_CONTEXT;
    EGLSurface surface = EGL_NO_SURFACE;
};

/// For a window's own context to share the textures too: made current on this thread, or let go.
bool Root(bool on);

/// From OpenGL ES 3.2, or its extension before that. Null without either.
extern PFNGLCOLORMASKIPROC ColorMaski;

/// [vs] null: a triangle that covers everything. Zero, and a line in the log, when it doesn't compile.
GLuint Program(const char* name, const char* vs, const char* fs, const std::string& defines = "");

/// A texture, or nothing once it is gone.
class Texture {
public:
    Texture() = default;
    Texture(GLenum format, int w, int h, int levels = 1, GLenum filter = GL_NEAREST);
    ~Texture();
    Texture(Texture&& o) noexcept { *this = std::move(o); }
    Texture& operator=(Texture&& o) noexcept;
    explicit operator bool() const { return id != 0; }
    GLuint id = 0;
    int w = 0, h = 0;
};

/// What is drawn into: one or two textures, and a depth one.
class Target {
public:
    Target() = default;
    Target(const Texture& a, const Texture* b = nullptr, const Texture* depth = nullptr);
    ~Target();
    Target(Target&& o) noexcept { *this = std::move(o); }
    Target& operator=(Target&& o) noexcept;
    void Use(int w, int h) const;
    bool Good() const { return good; }

private:
    GLuint id = 0;
    bool good = false;
};

void Bind(int unit, GLuint texture, GLuint sampler = 0);
inline void Cover() { glDrawArrays(GL_TRIANGLES, 0, 3); }
} // namespace gl
