// Copyright 2027 Alizé contributors
// Licensed under GPLv3 or any later version

#include "sound.h"

Sound::~Sound() {
    Play(false);
    if (again.joinable()) {
        again.join();
    }
}

aaudio_data_callback_result_t Sound::Wanted(AAudioStream*, void* self, void* out, int32_t n) {
    auto& s = *static_cast<Sound*>(self);
    auto* p = static_cast<int16_t*>(out);
    s.ring.Get(p, n);
    if (const float v = s.volume; v < 0.999f) {
        for (int i = 0; i < n * 2; i++) {
            p[i] = static_cast<int16_t>(p[i] * v);
        }
    }
    return AAUDIO_CALLBACK_RESULT_CONTINUE;
}

void Sound::Lost(AAudioStream*, void* self, aaudio_result_t) {
    // Not from here: the stream can't be closed in its own callback
    auto& s = *static_cast<Sound*>(self);
    std::lock_guard l(s.lock);
    if (!s.wanted) {
        return;
    }
    if (s.again.joinable()) {
        s.again.detach();
    }
    s.again = std::thread([&s] {
        std::lock_guard l(s.lock);
        s.Close();
        if (s.wanted) {
            s.Open();
        }
    });
}

void Sound::Open() {
    AAudioStreamBuilder* b = nullptr;
    if (AAudio_createStreamBuilder(&b) != AAUDIO_OK) {
        return;
    }
    AAudioStreamBuilder_setFormat(b, AAUDIO_FORMAT_PCM_I16);
    AAudioStreamBuilder_setChannelCount(b, 2);
    AAudioStreamBuilder_setSampleRate(b, Console::Rate);
    AAudioStreamBuilder_setPerformanceMode(b, AAUDIO_PERFORMANCE_MODE_LOW_LATENCY);
    AAudioStreamBuilder_setUsage(b, AAUDIO_USAGE_GAME);
    AAudioStreamBuilder_setDataCallback(b, Wanted, this);
    AAudioStreamBuilder_setErrorCallback(b, Lost, this);
    if (AAudioStreamBuilder_openStream(b, &stream) == AAUDIO_OK) {
        // Two bursts of its own are heard too soon on a phone that is busy
        AAudioStream_setBufferSizeInFrames(stream, AAudioStream_getFramesPerBurst(stream) * 3);
        AAudioStream_requestStart(stream);
    } else {
        stream = nullptr;
    }
    AAudioStreamBuilder_delete(b);
}

void Sound::Close() {
    if (stream) {
        AAudioStream_requestStop(stream);
        AAudioStream_close(stream);
        stream = nullptr;
    }
}

void Sound::Play(bool on) {
    std::lock_guard l(lock);
    if (on == wanted) {
        return;
    }
    wanted = on;
    if (on) {
        ring.Clear();
        Open();
    } else {
        Close();
    }
}
