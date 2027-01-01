// Copyright 2027 Alizé contributors
// Licensed under GPLv3 or any later version

#include "console.h"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <fcntl.h>
#include <unistd.h>

#include "Args.h"
#include "GPU.h"
#include "GPU3D_Soft.h"
#include "NDS.h"
#include "NDSCart.h"
#include "Platform.h"
#include "Savestate.h"
#include "SPI_Firmware.h"

#include "stage.h"

using namespace melonDS;

namespace {
constexpr double FrameTime = 560190.0 / 33513982.0; // 59.8261 in a second

int64_t Now() {
    return std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

std::vector<uint8_t> ReadAll(const std::string& path) {
    std::vector<uint8_t> out;
    if (FILE* f = std::fopen(path.c_str(), "rb")) {
        std::fseek(f, 0, SEEK_END);
        const long n = std::ftell(f);
        std::rewind(f);
        if (n > 0) {
            out.resize(n);
            if (std::fread(out.data(), 1, n, f) != static_cast<size_t>(n)) {
                out.clear();
            }
        }
        std::fclose(f);
    }
    return out;
}

/// Beside it first, then in its place: never half a file.
bool WriteAll(const std::string& path, const void* data, size_t n) {
    const std::string next = path + ".new";
    const int fd = open(next.c_str(), O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0660);
    if (fd < 0) {
        return false;
    }
    const auto* p = static_cast<const uint8_t*>(data);
    bool ok = true;
    for (size_t done = 0; ok && done < n;) {
        const ssize_t w = write(fd, p + done, n - done);
        ok = w > 0;
        done += ok ? w : 0;
    }
    ok = ok && fsync(fd) == 0;
    ok = close(fd) == 0 && ok;
    ok = ok && std::rename(next.c_str(), path.c_str()) == 0;
    if (!ok) {
        unlink(next.c_str());
    }
    return ok;
}
} // namespace

void Ring::Put(const int16_t* pairs, uint32_t n) {
    const uint32_t at = put.load(std::memory_order_relaxed);
    n = std::min(n, Size - (at - got.load(std::memory_order_acquire)));
    for (uint32_t i = 0; i < n; i++) {
        const uint32_t k = (at + i) % Size * 2;
        data[k] = pairs[i * 2];
        data[k + 1] = pairs[i * 2 + 1];
    }
    put.store(at + n, std::memory_order_release);
}

void Ring::Get(int16_t* out, uint32_t n) {
    uint32_t at = got.load(std::memory_order_relaxed);
    const uint32_t end = put.load(std::memory_order_acquire);
    if (dropped.exchange(false)) {
        at = end;
    }
    const uint32_t have = std::min(n, end - at);
    for (uint32_t i = 0; i < have; i++) {
        const uint32_t k = (at + i) % Size * 2;
        out[i * 2] = last[0] = data[k];
        out[i * 2 + 1] = last[1] = data[k + 1];
    }
    for (uint32_t i = have; i < n; i++) {
        out[i * 2] = last[0] = static_cast<int16_t>(last[0] * 250 / 256);
        out[i * 2 + 1] = last[1] = static_cast<int16_t>(last[1] * 250 / 256);
    }
    got.store(at + have, std::memory_order_release);
}

std::unique_ptr<Console> Console::Open(std::unique_ptr<uint8_t[]> rom, uint32_t size, const std::string& save, const Owner& owner) {
    std::unique_ptr<Console> c(new Console());
    c->savePath = save;
    if (!c->Start(std::move(rom), size, owner)) {
        return nullptr;
    }
    return c;
}

bool Console::Start(std::unique_ptr<uint8_t[]> rom, uint32_t size, const Owner& owner) {
    picture.assign(Wide * High * 2, 0xFF000000);
    save = ReadAll(savePath);

    NDSCart::NDSCartArgs with{};
    if (!save.empty()) {
        with.SRAM = std::make_unique<u8[]>(save.size());
        std::memcpy(with.SRAM.get(), save.data(), save.size());
        with.SRAMLength = static_cast<u32>(save.size());
    }
    auto cart = NDSCart::ParseROM(std::move(rom), size, this, std::move(with));
    if (!cart) {
        return false;
    }

    // No file of the console is needed: the engine has free ones of its own
    Firmware firmware{0};
    auto& user = firmware.GetEffectiveUserData();
    const size_t letters = std::min<size_t>(owner.name.size(), 10);
    if (letters > 0) {
        std::memset(user.Nickname, 0, sizeof(user.Nickname));
        std::memcpy(user.Nickname, owner.name.data(), letters * 2);
        user.NameLength = static_cast<u16>(letters);
    }
    user.Settings = static_cast<u16>((user.Settings & ~Firmware::Language::Reserved) | (owner.language & 7));
    user.ExtendedSettings.ExtendedLanguage = static_cast<Firmware::Language>(owner.language & 7);
    firmware.UpdateChecksums();

    NDSArgs args{};
    args.Firmware = std::move(firmware);
    args.JIT = JITArgs();
    args.Interpolation = AudioInterpolation::Linear;
    args.OutputSampleRate = Rate;
    nds = std::make_unique<NDS>(std::move(args), this);
    nds->GPU.SetRenderer3D(std::make_unique<SoftRenderer>());
    static_cast<SoftRenderer&>(nds->GPU.GetRenderer3D()).SetThreaded(true, nds->GPU);
    nds->SetNDSCart(std::move(cart));
    Reset();
    thread = std::thread([this] { Loop(); });
    return true;
}

Console::~Console() {
    {
        std::lock_guard l(lock);
        leaving = true;
        running = false;
    }
    changed.notify_all();
    if (thread.joinable()) {
        thread.join();
    }
    if (writer.joinable()) {
        writer.join();
    }
    Write();
    if (stage) {
        stage->Enter(); // what it drew with goes with it
    }
    nds.reset();
    stage.reset();
}

void Console::Clock() {
    const std::time_t t = std::time(nullptr);
    std::tm now{};
    localtime_r(&t, &now);
    nds->RTC.SetDateTime(now.tm_year + 1900, now.tm_mon + 1, now.tm_mday, now.tm_hour, now.tm_min, std::min(now.tm_sec, 59));
}

void Console::Reset() {
    const auto again = [this] {
        nds->Reset();
        nds->SetupDirectBoot("game.nds");
        Clock();
        nds->Start();
        stopped = false;
        ring.Clear();
        return true;
    };
    if (thread.joinable()) {
        Ask(again);
    } else {
        again();
    }
}

bool Console::Ask(std::function<bool()> what) {
    std::unique_lock l(lock);
    changed.wait(l, [this] { return !asked || leaving; });
    if (leaving) {
        return false;
    }
    asked = std::move(what);
    changed.notify_all();
    changed.wait(l, [this] { return !asked; });
    return answer;
}

void Console::Run(bool on) {
    std::unique_lock l(lock);
    running = on;
    changed.notify_all();
    if (!on) {
        changed.wait(l, [this] { return idle || leaving; });
        l.unlock();
        Platform::Log(Platform::LogLevel::Info, "waits; %.1f pictures a second\n", fps.load());
        Write();
    }
}

void Console::Loop() {
#ifdef __ANDROID__
    nice(-10);
#endif
    int64_t next = Now(), second = next;
    int frames = 0;
    for (;;) {
        {
            std::unique_lock l(lock);
            if (!running && !asked && !leaving) {
                idle = true;
                changed.notify_all();
                changed.wait(l, [this] { return running || asked || leaving; });
            }
            if (leaving) {
                asked = nullptr;
                changed.notify_all();
                if (stage) {
                    stage->Leave();
                }
                return;
            }
            if (asked) {
                answer = asked();
                asked = nullptr;
                changed.notify_all();
                next = Now();
                continue;
            }
            idle = false;
        }
        if (stopped) {
            std::this_thread::sleep_for(std::chrono::milliseconds(20));
            next = Now();
            continue;
        }
        Frame();

        // At the console's own pace, a hair more or less so that the sound neither runs out nor piles up
        const float times = std::max(speed.load(), 0.25f);
        const double level = ring.Level() / double(Rate); // seconds
        const double lean = std::clamp((level - 0.055) * 0.25, -0.01, 0.01);
        next += static_cast<int64_t>(FrameTime * 1e9 / times * (1.0 + lean));
        const int64_t now = Now();
        if (next > now) {
            std::this_thread::sleep_for(std::chrono::nanoseconds(next - now));
        } else if (now - next > 100'000'000) {
            next = now; // too slow: no hurry afterwards
        }
        frames++;
        if (now - second >= 1'000'000'000) {
            fps = static_cast<float>(frames * 1e9 / double(now - second));
            frames = 0;
            second = now;
        }
        // Once the game is done with it: it writes its save in many small pieces
        bool due;
        {
            std::lock_guard l(saveLock);
            due = saveNew && now - saveAt > 800'000'000;
        }
        if (due) {
            if (writer.joinable()) {
                writer.join();
            }
            writer = std::thread([this] { Write(); });
            std::lock_guard l(saveLock);
            saveAt = now + 5'000'000'000; // not twice while it writes
        }
    }
}

/// Another way to draw, without losing the picture that is on its way
void Console::Switch(int to) {
    detailNow = to;
    const int times = to / 2;
    if (times > 0 && !stage) {
        auto made = Stage::Open();
        std::lock_guard l(stageLock);
        stage = std::move(made);
    }
    std::unique_ptr<Renderer3D> with;
    if (times > 0 && stage && stage->Scale(times)) {
        auto scene = std::make_unique<Scene>(*stage, stage->Magnifier(), times, (to & 1) != 0);
        if (scene->Good()) {
            with = std::move(scene);
        }
    }
    refused = times > 0 && !with;
    staged = with != nullptr;
    if (!with) {
        with = std::make_unique<SoftRenderer>();
    }
    nds->GPU.SetRenderer3D(std::move(with));
    Renderer3D& now = nds->GPU.GetRenderer3D();
    if (!staged) {
        static_cast<SoftRenderer&>(now).SetThreaded(true, nds->GPU);
    }
    nds->GPU.GPU3D.RenderFrameIdentical = false;
    now.RenderFrame(nds->GPU);
}

void Console::Frame() {
    if (stage && !stage->Enter()) {
        Platform::Log(Platform::LogLevel::Error, "the graphics context is lost\n");
        detail = 0;
    }
    if (const int to = detail; to != detailNow) {
        Switch(to);
    }
    const uint32_t news = fresh.exchange(0), now = keys.load() | news;
    uint32_t held = 0;
    for (uint32_t i = 0; i < keyLeft.size(); i++) {
        if (news >> i & 1) {
            keyLeft[i] = 3;
        }
        if ((now >> i & 1) || keyLeft[i] > 0) {
            held |= 1u << i;
        }
        keyLeft[i] -= keyLeft[i] > 0;
    }
    nds->SetKeyMask(~held & 0xFFF);
    int t = touch;
    if (const int seen = touched.exchange(-1); seen >= 0) {
        if (touchLast < 0) {
            touchLeft = 3;
        }
        touchLast = seen;
    }
    if (t < 0 && touchLeft > 0) {
        t = touchLast;
    }
    touchLeft -= touchLeft > 0;
    if (t < 0) {
        touchLast = -1;
    }
    if (t >= 0) {
        nds->TouchScreen(static_cast<u16>(t & 0xFFFF), static_cast<u16>(t >> 16));
    } else {
        nds->ReleaseScreen();
    }
    const double rate = Rate / std::max(double(speed.load()), 1.0);
    if (rate != soundRate) {
        soundRate = rate;
        nds->SPU.SetOutputSampleRate(rate);
    }
    if (stage) {
        stage->Fast(rate < Rate);
    }
    nds->RunFrame();

    if (!staged) {
        std::lock_guard l(pictureLock);
        const int front = nds->GPU.FrontBuffer;
        for (int s = 0; s < 2; s++) {
            std::memcpy(&picture[s * Wide * High], nds->GPU.Framebuffer[front][s].get(), Wide * High * 4);
        }
        pictureNumber++;
    }
    int16_t heard[2 * 1024];
    while (const int n = nds->SPU.ReadOutput(heard, 1024)) {
        ring.Put(heard, n);
    }
}

void Console::AdvanceFrames(int n) {
    Ask([this, n] {
        for (int i = 0; i < n && !stopped; i++) {
            Frame();
        }
        return true;
    });
}

uint32_t Console::Picture(uint32_t last, uint32_t* out) {
    std::lock_guard l(pictureLock);
    if (pictureNumber != last) {
        std::memcpy(out, picture.data(), picture.size() * 4);
    }
    return pictureNumber;
}

Console::View Console::Shown() {
    std::lock_guard l(stageLock);
    if (!staged || !stage) {
        return {};
    }
    const Stage::View v = stage->Shown();
    return {v.texture, v.scale, v.number};
}

void Console::Large(std::vector<uint32_t>& out, int& w, int& h) {
    Ask([&] {
        w = h = 0;
        if (stage && stage->Enter()) {
            stage->Read(out, w, h);
        }
        return true;
    });
}

void Console::Cheats(std::vector<std::vector<uint32_t>> codes) {
    Ask([this, &codes] {
        auto& list = nds->AREngine.Cheats;
        list.clear();
        for (auto& c : codes) {
            if (!c.empty() && c.size() % 2 == 0) {
                list.push_back({nullptr, "", "", true, std::move(c)});
            }
        }
        return true;
    });
}

void Console::Saved(const uint8_t* data, uint32_t size) {
    std::lock_guard l(saveLock);
    save.assign(data, data + size);
    saveNew = true;
    saveAt = Now();
}

void Console::Write() {
    std::lock_guard one(writeLock);
    std::vector<uint8_t> data;
    {
        std::lock_guard l(saveLock);
        if (!saveNew) {
            return;
        }
        data = save;
        saveNew = false;
    }
    if (WriteAll(savePath, data.data(), data.size())) {
        trouble = false;
        return;
    }
    trouble = true;
    std::lock_guard l(saveLock);
    saveNew = true; // tried again
    saveAt = Now();
}

int Console::Breath(int16_t* out, int n) {
    const bool on = blowing;
    for (int i = 0; i < n; i++) {
        noise ^= noise << 13;
        noise ^= noise >> 17;
        noise ^= noise << 5;
        out[i] = on ? static_cast<int16_t>(noise) : 0;
    }
    return n;
}

bool Console::SaveState(const std::string& path) {
    return Ask([this, &path] {
        Savestate state;
        return !state.Error && nds->DoSavestate(&state) && !state.Error && WriteAll(path, state.Buffer(), state.Length());
    });
}

bool Console::Load(const std::vector<uint8_t>& from) {
    Savestate state(const_cast<uint8_t*>(from.data()), static_cast<u32>(from.size()), false);
    return !state.Error && nds->DoSavestate(&state) && !state.Error;
}

bool Console::LoadState(const std::string& path) {
    return Ask([this, &path] {
        const auto data = ReadAll(path);
        if (data.size() < 0x1000) {
            return false;
        }
        Savestate before;
        if (before.Error || !nds->DoSavestate(&before)) {
            return false;
        }
        const auto* b = static_cast<const uint8_t*>(before.Buffer());
        const std::vector<uint8_t> back(b, b + before.Length());
        const bool ok = Load(data);
        if (!ok) {
            Load(back);
        }
        Clock();
        stopped = false;
        ring.Clear();
        // The game's own save goes back with it
        if (const u32 n = nds->GetNDSSaveLength(); ok && n > 0) {
            Saved(nds->GetNDSSave(), n);
        }
        return ok;
    });
}
