// Copyright 2027 Alizé contributors
// Licensed under GPLv3 or any later version

#include "gl.h"

#include <cstring>
#include <mutex>
#include <utility>

#include "Platform.h"

using melonDS::Platform::Log;
using melonDS::Platform::LogLevel;

namespace gl {
PFNGLCOLORMASKIPROC ColorMaski = nullptr;

namespace {
struct Display {
    EGLDisplay display = EGL_NO_DISPLAY;
    EGLConfig config{};
    EGLContext root = EGL_NO_CONTEXT;
    EGLSurface surface = EGL_NO_SURFACE;
    std::mutex root_; // one thread at a time has it
    bool ok = false;

    EGLContext Context(EGLContext with) const {
        const EGLint want[] = {EGL_CONTEXT_CLIENT_VERSION, 3, EGL_NONE};
        return eglCreateContext(display, config, with, want);
    }
    EGLSurface Surface() const {
        const EGLint size[] = {EGL_WIDTH, 16, EGL_HEIGHT, 16, EGL_NONE};
        return eglCreatePbufferSurface(display, config, size);
    }
    Display() {
#ifdef __ANDROID__
        display = eglGetDisplay(EGL_DEFAULT_DISPLAY);
#else
        // The tests, where there is no screen
        if (const auto get = (PFNEGLGETPLATFORMDISPLAYEXTPROC)eglGetProcAddress("eglGetPlatformDisplayEXT")) {
            display = get(0x31DD /* surfaceless */, nullptr, nullptr);
        }
#endif
        if (display == EGL_NO_DISPLAY || !eglInitialize(display, nullptr, nullptr)) {
            return;
        }
        eglBindAPI(EGL_OPENGL_ES_API);
        const EGLint want[] = {EGL_RENDERABLE_TYPE, EGL_OPENGL_ES3_BIT, EGL_SURFACE_TYPE, EGL_PBUFFER_BIT, EGL_RED_SIZE, 8,
                               EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8, EGL_NONE};
        EGLint n = 0;
        if (!eglChooseConfig(display, want, &config, 1, &n) || n < 1) {
            return;
        }
        root = Context(EGL_NO_CONTEXT);
        surface = Surface();
        ok = root != EGL_NO_CONTEXT && surface != EGL_NO_SURFACE;
    }
};
Display& Ours() {
    static Display d;
    return d;
}
} // namespace

bool Root(bool on) {
    Display& d = Ours();
    if (!d.ok) {
        return false;
    }
    if (on) {
        d.root_.lock();
        if (eglMakeCurrent(d.display, d.surface, d.surface, d.root)) {
            return true;
        }
    } else {
        eglMakeCurrent(d.display, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
    }
    d.root_.unlock();
    return false;
}

std::unique_ptr<Context> Context::Make() {
    Display& d = Ours();
    if (!d.ok) {
        Log(LogLevel::Error, "no graphics context: %x\n", eglGetError());
        return nullptr;
    }
    std::unique_ptr<Context> c(new Context());
    c->context = d.Context(d.root);
    c->surface = d.Surface();
    if (c->context == EGL_NO_CONTEXT || c->surface == EGL_NO_SURFACE || !c->Enter()) {
        Log(LogLevel::Error, "no graphics context of ours: %x\n", eglGetError());
        return nullptr;
    }
    GLint major = 0, minor = 0, units = 0;
    glGetIntegerv(GL_MAJOR_VERSION, &major);
    glGetIntegerv(GL_MINOR_VERSION, &minor);
    glGetIntegerv(GL_MAX_TEXTURE_SIZE, &units);
    const char* has = reinterpret_cast<const char*>(glGetString(GL_EXTENSIONS));
    const auto find = [](const char* name) { return (PFNGLCOLORMASKIPROC)eglGetProcAddress(name); };
    if (major > 3 || (major == 3 && minor >= 2)) {
        ColorMaski = find("glColorMaski");
    } else if (has && std::strstr(has, "GL_EXT_draw_buffers_indexed")) {
        ColorMaski = find("glColorMaskiEXT");
    } else if (has && std::strstr(has, "GL_OES_draw_buffers_indexed")) {
        ColorMaski = find("glColorMaskiOES");
    }
    Log(LogLevel::Info, "graphics: %s, OpenGL ES %d.%d, masks %s\n", reinterpret_cast<const char*>(glGetString(GL_RENDERER)), major,
        minor, ColorMaski ? "yes" : "no");
    if (!ColorMaski || units < 4096) {
        return nullptr;
    }
    return c;
}

Context::~Context() {
    Display& d = Ours();
    if (eglGetCurrentContext() == context) {
        Leave();
    }
    if (surface != EGL_NO_SURFACE) {
        eglDestroySurface(d.display, surface);
    }
    if (context != EGL_NO_CONTEXT) {
        eglDestroyContext(d.display, context);
    }
}

bool Context::Enter() {
    return eglGetCurrentContext() == context || eglMakeCurrent(Ours().display, surface, surface, context);
}

void Context::Leave() {
    eglMakeCurrent(Ours().display, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
}

GLuint Program(const char* name, const char* vs, const char* fs, const std::string& defines) {
    static const char* const all = R"(
void main() { gl_Position = vec4(gl_VertexID == 1 ? 3.0 : -1.0, gl_VertexID == 2 ? 3.0 : -1.0, 0.0, 1.0); }
)";
    const std::string head = "#version 300 es\nprecision highp float;\nprecision highp int;\nprecision highp sampler2D;\n"
                             "precision highp usampler2D;\n" + defines;
    const GLuint p = glCreateProgram();
    GLuint parts[2];
    GLint ok = 1;
    char said[2048] = "";
    for (int i = 0; i < 2; i++) {
        parts[i] = glCreateShader(i ? GL_FRAGMENT_SHADER : GL_VERTEX_SHADER);
        const char* text[] = {head.c_str(), i ? fs : vs ? vs : all};
        glShaderSource(parts[i], 2, text, nullptr);
        glCompileShader(parts[i]);
        GLint fine = 0;
        glGetShaderiv(parts[i], GL_COMPILE_STATUS, &fine);
        if (!fine) {
            glGetShaderInfoLog(parts[i], sizeof(said), nullptr, said);
            Log(LogLevel::Error, "%s, part %d: %s\n", name, i, said);
            ok = 0;
        }
        glAttachShader(p, parts[i]);
    }
    if (ok) {
        glLinkProgram(p);
        glGetProgramiv(p, GL_LINK_STATUS, &ok);
        if (!ok) {
            glGetProgramInfoLog(p, sizeof(said), nullptr, said);
            Log(LogLevel::Error, "%s: %s\n", name, said);
        }
    }
    for (const GLuint s : parts) {
        glDeleteShader(s);
    }
    if (!ok) {
        glDeleteProgram(p);
        return 0;
    }
    return p;
}

Texture::Texture(GLenum format, int w_, int h_, int levels, GLenum filter) : w(w_), h(h_) {
    glGenTextures(1, &id);
    Bind(7, id);
    glTexStorage2D(GL_TEXTURE_2D, levels, format, w, h);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, filter);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, filter);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
}

Texture::~Texture() {
    if (id) {
        glDeleteTextures(1, &id);
    }
}

Texture& Texture::operator=(Texture&& o) noexcept {
    std::swap(id, o.id);
    std::swap(w, o.w);
    std::swap(h, o.h);
    return *this;
}

Target::Target(const Texture& a, const Texture* b, const Texture* depth) {
    glGenFramebuffers(1, &id);
    glBindFramebuffer(GL_FRAMEBUFFER, id);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, a.id, 0);
    if (b) {
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT1, GL_TEXTURE_2D, b->id, 0);
        const GLenum both[] = {GL_COLOR_ATTACHMENT0, GL_COLOR_ATTACHMENT1};
        glDrawBuffers(2, both);
    }
    if (depth) {
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_TEXTURE_2D, depth->id, 0);
    }
    const GLenum state = glCheckFramebufferStatus(GL_FRAMEBUFFER);
    good = state == GL_FRAMEBUFFER_COMPLETE;
    if (!good) {
        Log(LogLevel::Error, "a target isn't complete: %x\n", state);
    }
}

Target::~Target() {
    if (id) {
        glDeleteFramebuffers(1, &id);
    }
}

Target& Target::operator=(Target&& o) noexcept {
    std::swap(id, o.id);
    std::swap(good, o.good);
    return *this;
}

void Target::Use(int w, int h) const {
    glBindFramebuffer(GL_FRAMEBUFFER, id);
    glViewport(0, 0, w, h);
}

void Bind(int unit, GLuint texture, GLuint sampler) {
    glActiveTexture(GL_TEXTURE0 + unit);
    glBindTexture(GL_TEXTURE_2D, texture);
    glBindSampler(unit, sampler);
}
} // namespace gl
