// Copyright 2027 Alizé contributors
// Licensed under GPLv3 or any later version
#pragma once

#include <array>
#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace melonDS {
class NDS;
}
class Stage;

/// What is played, kept until the phone wants it.
class Ring {
public:
    static constexpr uint32_t Size = 16384; // pairs, about a third of a second
    void Put(const int16_t* pairs, uint32_t n);
    /// Always fills [out]; what is missing fades to silence.
    void Get(int16_t* out, uint32_t n);
    uint32_t Level() const { return put.load(std::memory_order_acquire) - got.load(std::memory_order_acquire); }
    void Clear() { dropped.store(true); }

private:
    std::array<int16_t, Size * 2> data{};
    std::atomic<uint32_t> put{0}, got{0};
    std::atomic<bool> dropped{false};
    int16_t last[2]{};
};

/**
 * One DS with its game in it, running on a thread of its own. Everything here can be called from any
 * other thread.
 */
class Console {
public:
    static constexpr int Wide = 256, High = 192, Rate = 48000;

    struct Owner {
        std::u16string name;
        int language = 1; // as the DS has them: 1 English, 2 French, 3 German, 4 Italian, 5 Spanish
    };

    /// [rom] is taken over. Null when it is no DS game. The save is read from, and written to, [save].
    static std::unique_ptr<Console> Open(std::unique_ptr<uint8_t[]> rom, uint32_t size, const std::string& save, const Owner& owner);
    ~Console();

    void Run(bool on);              ///< Runs or waits; waiting, the save is on the disk once this is back
    /// A B Select Start Right Left Up Down R L X Y, from bit 0. However short, a press lasts three pictures.
    void Keys(uint32_t pressed) {
        keys = pressed;
        fresh |= pressed;
    }
    void Touch(int x, int y) {
        const int t = x < 0 ? -1 : (y << 16 | x);
        touch = t;
        if (t >= 0) {
            touched = t;
        }
    }
    void Speed(float times) { speed = times; }
    void Blow(bool on) { blowing = on; }
    void Reset();
    bool SaveState(const std::string& path);
    bool LoadState(const std::string& path);

    /// 0: melonDS's own picture. Else the graphics card draws it, [times] as fine, from the next picture on;
    /// [smooth]: with smooth textures.
    void Detail(int times, bool smooth) { detail = times * 2 + (smooth ? 1 : 0); }
    bool Refused() const { return refused; }   ///< The graphics card can't
    struct View {
        uint32_t texture = 0;
        int scale = 0;
        uint32_t number = 0;
    };
    /// What the graphics card drew last; none when it isn't the one drawing. See Stage::Shown.
    View Shown();

    /// Action Replay codes: each as its numbers, two for each line. They replace those there were.
    void Cheats(std::vector<std::vector<uint32_t>> codes);

    /// The newest picture, the top screen then the bottom one, when it isn't number [last]. Returns its number.
    uint32_t Picture(uint32_t last, uint32_t* out);
    bool Stopped() const { return stopped; }   ///< The game turned the console off
    bool Trouble() const { return trouble; }   ///< The save couldn't be written
    float Fps() const { return fps; }
    Ring& Sound() { return ring; }

    // From the engine
    void Saved(const uint8_t* data, uint32_t size);
    void Off() { stopped = true; }
    int Breath(int16_t* out, int n);
    void AdvanceFrames(int n); ///< For the tests: [n] pictures, as fast as they come, without the thread
    void Large(std::vector<uint32_t>& out, int& w, int& h); ///< For the tests: what Shown() has

private:
    Console() = default;
    bool Start(std::unique_ptr<uint8_t[]> rom, uint32_t size, const Owner& owner);
    void Loop();
    void Frame();
    void Clock();
    bool Ask(std::function<bool()> what); ///< Done between two pictures
    bool Load(const std::vector<uint8_t>& from);
    void Switch(int to);
    void Write();

    std::unique_ptr<Stage> stage;
    std::mutex stageLock;
    std::atomic<int> detail{0};
    int detailNow = 0;
    std::atomic<bool> refused{false}, staged{false};
    std::unique_ptr<melonDS::NDS> nds;
    std::string savePath;

    std::thread thread, writer;
    std::mutex lock;
    std::condition_variable changed;
    bool running = false, leaving = false, idle = true;
    std::function<bool()> asked;
    bool answer = false;

    std::atomic<uint32_t> keys{0}, fresh{0};
    std::atomic<int> touch{-1}, touched{-1};
    std::array<uint8_t, 12> keyLeft{}; // pictures it is still held for
    int touchLeft = 0, touchLast = -1;
    std::atomic<float> speed{1.f}, fps{0.f};
    std::atomic<bool> blowing{false}, stopped{false}, trouble{false};
    uint32_t noise = 0x2545F491;
    double soundRate = 0;

    std::mutex pictureLock;
    std::vector<uint32_t> picture;
    uint32_t pictureNumber = 0;

    std::mutex saveLock, writeLock;
    std::vector<uint8_t> save;
    bool saveNew = false;
    int64_t saveAt = 0;

    Ring ring;
};
