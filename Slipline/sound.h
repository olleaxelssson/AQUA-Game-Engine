#pragma once
// Engine, wind, tyres and signals, synthesized and streamed in small blocks through WinMM.
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <mmsystem.h>
namespace slipline {
struct Tone {
    float speed = 0, gas = 0, slide = 0; // m/s, 0 to 1, 0 to 1.
    bool air = false, boost = false;
};
struct Synth {
    static constexpr int rate = 44100;
    float phase = 0, pitch = 40, gas = 0, wind = 0, slide = 0, low = 0, band = 0, note = 0, noteVolume = 0, notePhase = 0, thump = 0;
    uint32_t noise = 1;
    void beep(float hz) { note = hz, noteVolume = .3f; }
    void hit() { thump = .5f; }
    void render(const Tone& t, float volume, short* out, int count) {
        // Six gears: the revs climb with speed inside each one.
        float gear = std::min(t.speed / 15, 5.99f), revs = t.speed < 1 ? 0 : .45f + .55f * (gear - std::floor(gear));
        float target = 38 + 75 * revs + t.speed * .35f + (t.air ? 25 * t.gas : 0);
        for (int i = 0; i < count; i++) {
            auto ease = [](float& v, float to, float k) { v += (to - v) * k; };
            ease(pitch, target, .0007f);
            ease(gas, .35f + .65f * t.gas, .001f);
            ease(wind, std::min(1.f, t.speed / 90) * (t.boost ? 1.6f : 1), .0005f);
            ease(slide, t.slide, .002f);
            phase = std::fmod(phase + pitch / rate, 1.f);
            float a = phase * 6.2831853f;
            float motor = std::sin(a) * .5f + std::sin(a * 2 + .6f * std::sin(a)) * .45f + std::sin(a * 3) * .22f + std::sin(a * 6) * .1f * gas;
            noise = noise * 1664525u + 1013904223u;
            float white = float(int32_t(noise)) / 2147483648.f;
            low += (white - low) * .06f;
            band += (white - band) * .35f;
            notePhase = std::fmod(notePhase + note / rate, 1.f);
            float s = motor * .17f * gas + low * wind * .55f + (band - low) * slide * .22f + std::sin(notePhase * 6.2831853f) * noteVolume + low * thump * 3;
            noteVolume *= .99985f;
            thump *= .9994f;
            out[i] = short(std::tanh(s) * volume * 30000);
        }
    }
};
class Sound {
    static constexpr int block = 1024;
    HWAVEOUT device = nullptr;
    std::array<WAVEHDR, 4> headers{};
    std::array<std::array<short, block>, 4> data{};

  public:
    Synth synth;
    bool muted = false;
    Sound() {
        WAVEFORMATEX f{WAVE_FORMAT_PCM, 1, Synth::rate, Synth::rate * 2, 2, 16, 0};
        if (waveOutOpen(&device, WAVE_MAPPER, &f, 0, 0, CALLBACK_NULL) != MMSYSERR_NOERROR) {
            device = nullptr; // No audio device: the game runs silently.
            return;
        }
        for (size_t i = 0; i < headers.size(); i++) {
            headers[i].lpData = reinterpret_cast<char*>(data[i].data());
            headers[i].dwBufferLength = block * 2;
            waveOutPrepareHeader(device, &headers[i], sizeof(WAVEHDR));
            headers[i].dwFlags |= WHDR_DONE;
        }
    }
    Sound(const Sound&) = delete;
    ~Sound() {
        if (!device)
            return;
        waveOutReset(device);
        for (auto& h : headers)
            waveOutUnprepareHeader(device, &h, sizeof(h));
        waveOutClose(device);
    }
    bool working() const { return device; }
    // shortcut: filled from the frame loop, so a frame longer than 90 ms leaves a gap. Use a thread if that is heard.
    void update(const Tone& tone, bool silent) {
        for (size_t i = 0; device && i < headers.size(); i++)
            if (headers[i].dwFlags & WHDR_DONE) {
                synth.render(tone, muted || silent ? 0.f : .6f, data[i].data(), block);
                waveOutWrite(device, &headers[i], sizeof(WAVEHDR));
            }
    }
};
} // namespace slipline
