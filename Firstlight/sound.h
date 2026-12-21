#pragma once
// Bells for what the player does, over a low pad that opens up with the sky.
#include <engine/audio.hpp>
#include <array>
#include <atomic>
#include <cmath>
#include <mutex>
namespace firstlight {
class Sound {
    struct Bell {
        float hz = 0, phase = 0, volume = 0, pan = 0;
    };
    std::mutex lock;
    std::array<Bell, 14> bells;
    size_t next = 0;
    float pad[3]{}, loud = 0;
    engine::AudioStream stream{[this](float* out, int frames) { fill(out, frames); }}; // Last: its thread uses the rest.

    void fill(float* out, int frames) {
        constexpr float turn = 6.2831853f;
        std::lock_guard guard(lock);
        for (int i = 0; i < frames; i++) {
            loud += ((muted ? 0.f : .8f) - loud) * .001f;
            float l = 0, r = 0;
            for (auto& b : bells) {
                if (b.volume < 1e-4f)
                    continue;
                b.phase = std::fmod(b.phase + b.hz / stream.rate, 1.f);
                float v = (std::sin(b.phase * turn) + .3f * std::sin(b.phase * turn * 3) * b.volume) * b.volume;
                l += v * (1 - b.pan), r += v * b.pan;
                b.volume *= .99988f;
            }
            const float hz[] = {110, 164.8f, 220 + 27 * sky};
            for (int k = 0; k < 3; k++) {
                pad[k] = std::fmod(pad[k] + hz[k] / stream.rate, 1.f);
                float v = std::sin(pad[k] * turn) * (k == 2 ? .02f * sky : .022f);
                l += v, r += v;
            }
            out[i * 2] = std::tanh(l) * loud, out[i * 2 + 1] = std::tanh(r) * loud;
        }
    }

  public:
    std::atomic<bool> muted = false;
    std::atomic<float> sky = 0;
    void bell(int note, float volume = .18f) { // Steps of a pentatonic scale, so every mix of notes fits.
        static constexpr int scale[] = {0, 2, 4, 7, 9};
        std::lock_guard guard(lock);
        bells[next] = {220 * std::exp2((note / 5 * 12 + scale[note % 5]) / 12.f), 0, volume, .3f + .4f * (note % 3) / 2};
        next = (next + 1) % bells.size();
    }
};
} // namespace firstlight
