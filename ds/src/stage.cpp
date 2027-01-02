// Copyright 2027 Alizé contributors
// Licensed under GPLv3 or any later version

#include "stage.h"

#include <chrono>
#include <cstring>

#include "GPU.h"

namespace {
// What melonDS leaves for each line with a renderer like ours: three times 256 (what is on top, what is under it,
// how they mix), then the screen's brightness and the 3D's place
const char* const Lines = R"(
uniform usampler2D lines;
uniform int from; // which screen
ivec4 line(int y) { return ivec4(texelFetch(lines, ivec2(768, y + from * 192), 0)); }
ivec4 layer(ivec2 p, int n) { return ivec4(texelFetch(lines, ivec2(p.x + n * 256, p.y + from * 192), 0)); }
bool over(int mode) { return mode == 4 || (mode <= 3 && mode != 1); } // the 3D is on top
)";

const char* const KeyFs = R"(
out uint key;
void main() {
    ivec2 p = ivec2(gl_FragCoord.xy);
    ivec4 c = layer(p, 0);
    int kind = 0;
    if ((line(p.y).b & 3) == 1) {
        ivec4 how = layer(p, 2);
        int mode = how.a & 15;
        if (over(mode)) { c = layer(p, 1); kind = 128 + mode; }
        else if (mode == 1) kind = 64 + (how.g & 31);
    }
    key = uint(c.r & 63) | uint(c.g & 63) << 8 | uint(c.b & 63) << 16 | uint(kind) << 24;
}
)";

const char* const WholeFs = R"(
out vec4 colour;
uniform usampler2D places;
uniform sampler2D scene;
uniform int scale;
void main() {
    vec2 p = gl_FragCoord.xy / float(scale); // in the console's pixels
    p.y -= float(from * 192);
    ivec2 q = scale == 1 ? ivec2(p) : ivec2(texelFetch(places, ivec2(p * 4.0), 0).rg);
    ivec4 l = line(int(p.y));
    int shown = l.b & 3;
    vec3 c = vec3(layer(q, 0).rgb & 63);
    if (shown == 1) {
        ivec4 how = layer(q, 2);
        int mode = how.a & 15;
        if (mode <= 4) {
            vec3 under = vec3(layer(q, 1).rgb & 63);
            int across = l.a - (l.b & 128) * 2;
            ivec2 at = ivec2(gl_FragCoord.xy) + ivec2(across * scale, -from * 192 * scale);
            vec4 s = at.x < 0 || at.x >= 256 * scale ? vec4(0.0) : texelFetch(scene, at, 0) * vec4(63.0, 63.0, 63.0, 31.0);
            if (s.a < 0.5) c = under;
            else if (mode == 4) c = mix(c, s.rgb, (s.a + 1.0) / 32.0);
            else if (mode == 1) c = min((c * float(how.g) + s.rgb * float(how.b)) / 16.0, 63.0);
            else if (mode == 2) c = s.rgb + (63.0 - s.rgb) * float(how.g) / 16.0;
            else if (mode == 3) c = s.rgb - s.rgb * float(how.g) / 16.0;
            else c = s.rgb;
        }
    }
    if (shown != 0) {
        int way = l.g >> 6;
        float much = float(min(l.r & 31, 16)) / 16.0;
        if (way == 1) c += (63.0 - c) * much;
        else if (way == 2) c -= c * much;
    }
    colour = vec4(c / 63.0, 1.0);
}
)";

int64_t Now() {
    return std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

void Drop(GLsync& s) {
    if (s) {
        glDeleteSync(s);
        s = nullptr;
    }
}
} // namespace

std::unique_ptr<Stage> Stage::Open() {
    auto context = gl::Context::Make();
    if (!context) {
        return nullptr;
    }
    std::unique_ptr<Stage> s(new Stage());
    s->context = std::move(context);
    if (!s->Start()) {
        return nullptr;
    }
    return s;
}

bool Stage::Start() {
    larger_ = std::make_unique<Larger>();
    if (!larger_->Good()) {
        return false;
    }
    key = gl::Program("keys", nullptr, KeyFs, Lines);
    whole = gl::Program("whole", nullptr, WholeFs, Lines);
    if (!key || !whole) {
        return false;
    }
    lines = gl::Texture(GL_RGBA8UI, 769, 384);
    for (int i = 0; i < 2; i++) {
        keys[i] = gl::Texture(GL_R32UI, 256, 192);
        keyTarget[i] = gl::Target(keys[i]);
    }
    glUseProgram(key);
    glUniform1i(glGetUniformLocation(key, "lines"), 0);
    keyFrom = glGetUniformLocation(key, "from");
    glUseProgram(whole);
    glUniform1i(glGetUniformLocation(whole, "lines"), 0);
    glUniform1i(glGetUniformLocation(whole, "places"), 1);
    glUniform1i(glGetUniformLocation(whole, "scene"), 2);
    wholeFrom = glGetUniformLocation(whole, "from");
    wholeScale = glGetUniformLocation(whole, "scale");
    return keyTarget[0].Good() && keyTarget[1].Good();
}

Stage::~Stage() {
    if (!context || !context->Enter()) {
        return;
    }
    for (Out& o : outs) {
        Drop(o.made);
        Drop(o.read);
        o.target = {};
        o.texture = {};
    }
    glDeleteProgram(key);
    glDeleteProgram(whole);
    for (int i = 0; i < 2; i++) {
        keyTarget[i] = {};
        keys[i] = {};
    }
    lines = {};
    larger_.reset();
    glFinish();
}

bool Stage::Scale(int times) {
    scale = times;
    GLint most = 0;
    glGetIntegerv(GL_MAX_TEXTURE_SIZE, &most);
    return 384 * scale <= most;
}

bool Stage::Wanted() {
    return !fast || Now() - last > 11'000'000;
}

void Stage::Compose(const melonDS::GPU& gpu, const gl::Texture& scene) {
    int to = -1;
    {
        std::lock_guard l(lock);
        for (int i = 0; i < 4; i++) { // the oldest that nobody has
            if (i != newest && i != shown && (to < 0 || outs[i].number < outs[to].number)) {
                to = i;
            }
        }
        if (const GLsync before = newest >= 0 ? outs[newest].made : nullptr) {
            glClientWaitSync(before, GL_SYNC_FLUSH_COMMANDS_BIT, 100'000'000); // never more than one ahead of the card
        }
    }
    Out& o = outs[to];
    if (o.read) {
        glWaitSync(o.read, 0, GL_TIMEOUT_IGNORED);
        Drop(o.read);
    }
    Drop(o.made);
    if (o.scale != scale) {
        o.target = {};
        o.texture = {};
        o.texture = gl::Texture(GL_RGBA8, 256 * scale, 384 * scale, 1, GL_LINEAR);
        o.target = gl::Target(o.texture);
        o.scale = scale;
    }

    const int back = gpu.FrontBuffer ^ 1;
    glDisable(GL_BLEND);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_STENCIL_TEST);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
    for (int i = 0; i < 2; i++) {
        // A screen whose 2D is still, as most are most of the time, costs nothing again
        constexpr size_t Size = 769 * 192;
        const uint32_t* now = gpu.Framebuffer[back][i].get();
        if (seen[i].size() != Size || std::memcmp(seen[i].data(), now, Size * 4) != 0) {
            seen[i].assign(now, now + Size);
            places[i] = nullptr;
            gl::Bind(0, lines.id);
            glTexSubImage2D(GL_TEXTURE_2D, 0, 0, i * 192, 769, 192, GL_RGBA_INTEGER, GL_UNSIGNED_BYTE, now);
        }
    }
    if (scale > 1) {
        for (int i = 0; i < 2; i++) {
            if (places[i]) {
                continue;
            }
            keyTarget[i].Use(256, 192);
            glUseProgram(key);
            glUniform1i(keyFrom, i);
            gl::Bind(0, lines.id);
            gl::Cover();
            places[i] = &larger_->Places(keys[i], i);
        }
    }
    o.target.Use(256 * scale, 384 * scale);
    glUseProgram(whole);
    glUniform1i(wholeScale, scale);
    gl::Bind(0, lines.id);
    gl::Bind(2, scene.id);
    for (int i = 0; i < 2; i++) {
        glEnable(GL_SCISSOR_TEST);
        glScissor(0, i * 192 * scale, 256 * scale, 192 * scale);
        glUniform1i(wholeFrom, i);
        gl::Bind(1, places[i] ? places[i]->id : 0);
        gl::Cover();
    }
    glDisable(GL_SCISSOR_TEST);
    o.made = glFenceSync(GL_SYNC_GPU_COMMANDS_COMPLETE, 0);
    glFlush();
    last = Now();
    std::lock_guard l(lock);
    o.number = ++number;
    newest = to;
}

Stage::View Stage::Shown() {
    std::lock_guard l(lock);
    if (newest < 0) {
        return {};
    }
    if (shown != newest) {
        if (shown >= 0) {
            // What was drawn with it until now is done after this
            Drop(outs[shown].read);
            outs[shown].read = glFenceSync(GL_SYNC_GPU_COMMANDS_COMPLETE, 0);
            glFlush();
        }
        shown = newest;
    }
    Out& o = outs[shown];
    if (o.made) {
        glWaitSync(o.made, 0, GL_TIMEOUT_IGNORED);
    }
    return {o.texture.id, o.scale, o.number};
}

void Stage::Read(std::vector<uint32_t>& out, int& w, int& h) {
    w = h = 0;
    if (newest < 0) {
        return;
    }
    const Out& o = outs[newest];
    w = o.texture.w;
    h = o.texture.h;
    out.resize(static_cast<size_t>(w) * h);
    o.target.Use(w, h);
    glReadPixels(0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, out.data());
}
