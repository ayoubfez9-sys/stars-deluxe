// Copyright 2027 Alizé contributors
// Licensed under GPLv3 or any later version
//
// For org.citra.citra_emu.ds.DsCore, on Android.

#include <jni.h>

#include <cerrno>
#include <memory>
#include <sys/stat.h>
#include <unistd.h>

#include "console.h"
#include "gl.h"
#include "picture.h"
#include "sound.h"

namespace {
struct Session {
    std::unique_ptr<Console> console;
    std::unique_ptr<Sound> sound;
    std::vector<uint32_t> plain, twice;
};
Session* Of(jlong h) {
    return reinterpret_cast<Session*>(h);
}
std::string Text(JNIEnv* env, jstring s) {
    const char* c = env->GetStringUTFChars(s, nullptr);
    std::string out = c ? c : "";
    env->ReleaseStringUTFChars(s, c);
    return out;
}
} // namespace

#define DS(type, name) extern "C" JNIEXPORT type JNICALL Java_org_citra_citra_1emu_ds_DsCore_##name

/// [fd] stays the caller's. 0 when it is no DS game, -1 when it can't be read, -2 when it doesn't fit in memory.
DS(jlong, open)(JNIEnv* env, jobject, jint fd, jstring save, jstring name, jint language) {
    struct stat st{};
    if (fstat(fd, &st) != 0 || st.st_size < 0x200) {
        return -1;
    }
    if (st.st_size > 0x20000000) {
        return 0;
    }
    const auto size = static_cast<uint32_t>(st.st_size);
    std::unique_ptr<uint8_t[]> rom(new (std::nothrow) uint8_t[size]);
    if (!rom) {
        return -2;
    }
    for (uint32_t done = 0; done < size;) {
        const ssize_t n = pread(fd, rom.get() + done, size - done, done);
        if (n < 0 && errno == EINTR) {
            continue;
        }
        if (n <= 0) {
            return -1;
        }
        done += static_cast<uint32_t>(n);
    }
    Console::Owner owner;
    owner.language = language;
    const jchar* letters = env->GetStringChars(name, nullptr);
    owner.name.assign(reinterpret_cast<const char16_t*>(letters), env->GetStringLength(name));
    env->ReleaseStringChars(name, letters);

    auto s = std::make_unique<Session>();
    s->console = Console::Open(std::move(rom), size, Text(env, save), owner);
    if (!s->console) {
        return 0;
    }
    s->sound = std::make_unique<Sound>(s->console->Sound());
    return reinterpret_cast<jlong>(s.release());
}

DS(void, close)(JNIEnv*, jobject, jlong h) {
    Of(h)->sound.reset();
    delete Of(h);
}

DS(void, run)(JNIEnv*, jobject, jlong h, jboolean on) {
    if (on) {
        Of(h)->console->Run(true);
        Of(h)->sound->Play(true);
    } else {
        Of(h)->sound->Play(false);
        Of(h)->console->Run(false);
    }
}

DS(void, keys)(JNIEnv*, jobject, jlong h, jint pressed) {
    Of(h)->console->Keys(static_cast<uint32_t>(pressed));
}
DS(void, touch)(JNIEnv*, jobject, jlong h, jint x, jint y) {
    Of(h)->console->Touch(x, y);
}
DS(void, speed)(JNIEnv*, jobject, jlong h, jfloat times) {
    Of(h)->console->Speed(times);
}
DS(void, volume)(JNIEnv*, jobject, jlong h, jfloat v) {
    Of(h)->sound->Volume(v);
}
DS(void, blow)(JNIEnv*, jobject, jlong h, jboolean on) {
    Of(h)->console->Blow(on);
}
DS(void, reset)(JNIEnv*, jobject, jlong h) {
    Of(h)->console->Reset();
}
DS(jboolean, saveState)(JNIEnv* env, jobject, jlong h, jstring path) {
    return Of(h)->console->SaveState(Text(env, path));
}
DS(jboolean, loadState)(JNIEnv* env, jobject, jlong h, jstring path) {
    return Of(h)->console->LoadState(Text(env, path));
}
DS(jfloat, fps)(JNIEnv*, jobject, jlong h) {
    return Of(h)->console->Fps();
}
/// 1: the game turned the console off; 2: the save couldn't be written; 4: the graphics card can't draw the 3D
DS(jint, news)(JNIEnv*, jobject, jlong h) {
    return (Of(h)->console->Stopped() ? 1 : 0) | (Of(h)->console->Trouble() ? 2 : 0) | (Of(h)->console->Refused() ? 4 : 0);
}

DS(void, detail)(JNIEnv*, jobject, jlong h, jint times, jboolean smooth) {
    Of(h)->console->Detail(times, smooth);
}
/// The texture the graphics card drew both screens into, then how large it is; 0 when it isn't the one drawing.
/// Only on the thread of the window's own context, which shares them: see root.
DS(jlong, shown)(JNIEnv*, jobject, jlong h) {
    const Console::View v = Of(h)->console->Shown();
    return static_cast<jlong>(v.texture) | static_cast<jlong>(v.scale) << 32;
}
/// The context whose textures the window's shares is this thread's own, or no longer
DS(jboolean, root)(JNIEnv*, jobject, jboolean on) {
    return gl::Root(on);
}
/// Codes, one after the other: how many numbers, then those
DS(void, cheats)(JNIEnv* env, jobject, jlong h, jintArray all) {
    const jsize n = env->GetArrayLength(all);
    std::vector<jint> in(n);
    env->GetIntArrayRegion(all, 0, n, in.data());
    std::vector<std::vector<uint32_t>> codes;
    for (jsize i = 0; i < n;) {
        const jsize size = in[i++];
        if (size < 0 || size > n - i) {
            break;
        }
        codes.emplace_back(in.begin() + i, in.begin() + i + size);
        i += size;
    }
    Of(h)->console->Cheats(std::move(codes));
}

/// Both screens into [out], 1, 2 or 4 times as large, when there is a newer picture than [last]. Its number.
DS(jint, picture)(JNIEnv* env, jobject, jlong h, jint last, jobject out, jint larger) {
    auto& s = *Of(h);
    constexpr int W = Console::Wide, H = Console::High * 2;
    auto* to = static_cast<uint32_t*>(env->GetDirectBufferAddress(out));
    if (!to || env->GetDirectBufferCapacity(out) < jlong(W) * H * 4 * larger * larger) {
        return last;
    }
    if (larger == 1) {
        return static_cast<jint>(s.console->Picture(static_cast<uint32_t>(last), to));
    }
    s.plain.resize(W * H);
    const auto number = s.console->Picture(static_cast<uint32_t>(last), s.plain.data());
    if (number == static_cast<uint32_t>(last)) {
        return last;
    }
    // Each on its own, or the edge of one would lean on the other
    constexpr int One = W * Console::High;
    for (int i = 0; i < 2; i++) {
        if (larger == 2) {
            Magnify(&s.plain[i * One], W, Console::High, to + i * One * 4);
        } else {
            s.twice.resize(One * 4);
            Magnify(&s.plain[i * One], W, Console::High, s.twice.data());
            Magnify(s.twice.data(), W * 2, Console::High * 2, to + i * One * 16);
        }
    }
    return static_cast<jint>(number);
}
