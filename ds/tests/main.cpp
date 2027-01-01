// Copyright 2027 Alizé contributors
// Licensed under GPLv3 or any later version
//
// ds_test ROM SAVE OUT: runs a free program and says what came of it; pictures in OUT-*.ppm

#include "../src/console.h"
#include "../src/picture.h"

#include <chrono>
#include <cstdio>
#include <cstring>
#include <unistd.h>

static void Ppm(const std::string& path, const uint32_t* p, int w, int h) {
    FILE* f = std::fopen(path.c_str(), "wb");
    std::fprintf(f, "P6\n%d %d\n255\n", w, h);
    for (int i = 0; i < w * h; i++) {
        const unsigned char c[3] = {(unsigned char)(p[i] >> 16), (unsigned char)(p[i] >> 8), (unsigned char)p[i]};
        std::fwrite(c, 1, 3, f);
    }
    std::fclose(f);
}

int main(int argc, char** argv) {
    FILE* f = std::fopen(argv[1], "rb");
    std::fseek(f, 0, SEEK_END);
    const long n = std::ftell(f);
    std::rewind(f);
    auto rom = std::make_unique<uint8_t[]>(n);
    if (std::fread(rom.get(), 1, n, f) != (size_t)n) return 1;
    std::fclose(f);
    Console::Owner me;
    me.name = u"Alizé";
    me.language = 2;
    auto c = Console::Open(std::move(rom), (uint32_t)n, argv[2], me);
    if (!c) {
        std::puts("not a game");
        return 1;
    }
    std::vector<uint32_t> p(256 * 384), q(512 * 768), r(1024 * 1536);
    const std::string out = argv[3];
    uint32_t seen = 0;
    const auto shot = [&](const char* name) {
        seen = c->Picture(0, p.data());
        Ppm(out + "-" + name + ".ppm", p.data(), 256, 384);
    };
    c->AdvanceFrames(120);
    shot("start");
    for (int i = 4; i < argc; i++) { // steps: kMASK, tX,Y, t, fN, wNAME, sFILE, lFILE, b0/1, r, xSPEED:SECONDS, gTIMES,SMOOTH, GNAME, cCODE,CODE...
        const char* a = argv[i] + 1;
        int x = 0, y = 0;
        switch (argv[i][0]) {
        case 'k': c->Keys(std::strtoul(a, nullptr, 16)); break;
        case 't': if (std::sscanf(a, "%d,%d", &x, &y) == 2) c->Touch(x, y); else c->Touch(-1, 0); break;
        case 'f': c->AdvanceFrames(std::atoi(a)); break;
        case 'w': shot(a); break;
        case 's': std::printf("state saved %d\n", c->SaveState(a)); break;
        case 'l': std::printf("state loaded %d\n", c->LoadState(a)); break;
        case 'b': c->Blow(*a == '1'); break;
        case 'r': c->Reset(); break;
        case 'g': if (std::sscanf(a, "%d,%d", &x, &y) == 2) c->Detail(x, y != 0); break;
        case 'c': { // figures only
            std::vector<std::vector<uint32_t>> codes;
            for (const char* p = a; *p;) {
                codes.emplace_back();
                for (; *p && *p != ','; p += 8) codes.back().push_back((uint32_t)std::strtoul(std::string(p, 8).c_str(), nullptr, 16));
                p += *p == ',';
            }
            std::printf("codes %zu\n", codes.size());
            c->Cheats(codes);
            break;
        }
        case 'G': {
            std::vector<uint32_t> big;
            c->Large(big, x, y);
            for (uint32_t& v : big) v = (v & 0xFF00FF00) | (v & 255) << 16 | (v >> 16 & 255);
            std::printf("drawn by the card: %d x %d, refused %d\n", x, y, c->Refused());
            if (x) Ppm(out + "-" + a + ".ppm", big.data(), x, y);
            break;
        }
        case 'x': {
            float speed = 1, seconds = 1;
            std::sscanf(a, "%f:%f", &speed, &seconds);
            c->Speed(speed);
            const uint32_t from = c->Picture(0, p.data());
            c->Run(true);
            int16_t heard[2 * 480];
            long silent = 0, all = 0;
            uint32_t least = 1 << 30, most = 0;
            int loudest = 0;
            const auto t0 = std::chrono::steady_clock::now();
            for (int k = 0; k < seconds * 100; k++) { // as the phone's sound would
                std::this_thread::sleep_until(t0 + std::chrono::milliseconds(10 * (k + 1)));
                if (k > 50) {
                    const uint32_t l = c->Sound().Level();
                    least = std::min(least, l);
                    most = std::max(most, l);
                    silent += l < 480;
                    all++;
                }
                c->Sound().Get(heard, 480);
                for (const int16_t v : heard) loudest = std::max(loudest, std::abs(int(v)));
            }
            c->Run(false);
            std::printf("x%.0f: %.1f pictures a second, sound ahead %u to %u, short %ld of %ld, loudest %d\n", speed,
                        (c->Picture(0, p.data()) - from) / seconds, least, most, silent, all, loudest);
            break;
        }
        }
    }
    const auto t0 = std::chrono::steady_clock::now();
    for (int i = 0; i < 100; i++) Magnify(p.data(), 256, 384, q.data());
    const auto t1 = std::chrono::steady_clock::now();
    for (int i = 0; i < 20; i++) Magnify(q.data(), 512, 768, r.data());
    const auto t2 = std::chrono::steady_clock::now();
    const auto ms = [](auto d) { return std::chrono::duration<double, std::milli>(d).count(); };
    std::printf("larger x2 %.2f ms, x4 %.2f ms more\n", ms(t1 - t0) / 100, ms(t2 - t1) / 20);
    Ppm(out + "-large.ppm", r.data(), 1024, 1536);
    c->AdvanceFrames(1);
    const auto t3 = std::chrono::steady_clock::now();
    c->AdvanceFrames(300);
    std::printf("%.0f pictures a second at most\n", 300000. / ms(std::chrono::steady_clock::now() - t3));
    c.reset();
    std::puts("closed");
}
