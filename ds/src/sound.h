// Copyright 2027 Alizé contributors
// Licensed under GPLv3 or any later version
#pragma once

#include <atomic>
#include <mutex>
#include <thread>

#include <aaudio/AAudio.h>

#include "console.h"

/// Plays a console's sound; opens again by itself when the headphones come or go.
class Sound {
public:
    explicit Sound(Ring& ring) : ring(ring) {}
    ~Sound();
    void Play(bool on);
    void Volume(float v) { volume = v; }

private:
    static aaudio_data_callback_result_t Wanted(AAudioStream*, void* self, void* out, int32_t n);
    static void Lost(AAudioStream*, void* self, aaudio_result_t why);
    void Open();
    void Close();

    Ring& ring;
    std::mutex lock;
    std::thread again;
    AAudioStream* stream = nullptr;
    bool wanted = false;
    std::atomic<float> volume{1.f};
};
