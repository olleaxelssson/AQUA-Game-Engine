#pragma once
// Wind, sea, stone, footsteps and a slow score, all synthesized. The game sets a mood and sends short sounds by name.
#include <engine/audio.hpp>
#include <algorithm>
#include <cmath>
#include <mutex>
#include <string>
#include <vector>
namespace ember {
class Sound {
  public:
    struct Mood {
        float outside = 1, tension = 0, music = .5f, volume = 0;
    };

  private:
    struct Hit {
        float time = 0, length, low, high, tone, gain, pan; // Filtered noise plus a falling tone.
        float a = 0, b = 0, phase = 0;
    };
    std::mutex lock;
    std::vector<Hit> hits;
    Mood wanted, now;
    uint32_t seed = 7;
    float clock = 0, windLow = 0, windBand = 0, sea = 0, volume = 0;
    float phases[6]{}, voices[6]{};
    std::vector<float> echo = std::vector<float>(2 * 17640);
    size_t cursor = 0;
    float white() {
        seed = seed * 1664525u + 1013904223u;
        return float(int32_t(seed)) / 2147483648.f;
    }
    void fill(float* out, int frames) {
        std::lock_guard hold(lock);
        // Four chords, eight seconds each: D minor, B flat, F, A minor.
        static const float chords[4][6] = {{73.42f, 146.83f, 220, 293.66f, 349.23f, 440}, {58.27f, 116.54f, 174.61f, 293.66f, 349.23f, 466.16f}, {87.31f, 130.81f, 220, 261.63f, 349.23f, 523.25f}, {55, 110, 164.81f, 261.63f, 329.63f, 440}};
        constexpr float rate = float(engine::AudioStream::rate);
        for (int i = 0; i < frames; i++) {
            auto near = [](float& v, float to) { v += (to - v) * .00004f; };
            near(now.outside, wanted.outside), near(now.tension, wanted.tension), near(now.music, wanted.music);
            volume += (wanted.volume - volume) * .0004f;
            clock += 1 / rate;
            float n = white();
            float gust = .55f + .45f * std::sin(clock * .23f) * std::sin(clock * .61f + 1);
            windLow += (n - windLow) * (.012f + .02f * gust);
            windBand += (windLow - windBand) * .004f;
            sea += (white() - sea) * .03f;
            float swell = std::pow(.5f + .5f * std::sin(clock * .7f), 2.f);
            float air = (windLow - windBand) * gust * 1.5f * (.25f + .75f * now.outside) + sea * swell * .16f * now.outside;
            float left = air, right = air * .85f + (windLow - windBand) * .2f;
            // The score.
            float place = clock / 8;
            auto& chord = chords[int(place) % 4];
            float tremble = 1 + now.tension * .6f * std::sin(clock * 38);
            for (int v = 0; v < 6; v++) {
                voices[v] += (chord[v] - voices[v]) * (voices[v] ? .00006f : 1.f);
                phases[v] = std::fmod(phases[v] + voices[v] / rate, 1.f);
                float a = phases[v] * 6.2831853f, breath = .5f + .5f * std::sin(clock * (.31f + v * .07f) + v * 1.9f);
                float s = (std::sin(a) + .35f * std::sin(2 * a) + (.12f + .3f * now.tension) * std::sin(3 * a)) * breath * now.music * tremble * (v < 2 ? .05f : .026f);
                left += s * (v % 2 ? .7f : 1), right += s * (v % 2 ? 1 : .7f);
            }
            if (now.tension > .01f) { // A pulse under the danger.
                float beat = std::fmod(clock * 2.4f, 1.f);
                float drum = std::sin(6.2831853f * (52 * beat - 14 * beat * beat)) * std::exp(-beat * 9) * now.tension * .4f;
                left += drum, right += drum;
            }
            float wet = 0;
            for (auto& h : hits) {
                float t = h.time / h.length, w = white();
                h.a += (w - h.a) * h.high, h.b += (h.a - h.b) * h.low;
                h.phase = std::fmod(h.phase + h.tone * (1 - .5f * t) / rate, 1.f);
                float s = ((h.a - h.b) + (h.tone > 0 ? std::sin(h.phase * 6.2831853f) * .7f : 0)) * h.gain * std::exp(-t * 5) * std::min(1.f, h.time * 300);
                left += s * (1 - h.pan), right += s * (1 + h.pan);
                wet += s;
                h.time += 1 / rate;
            }
            std::erase_if(hits, [](auto& h) { return h.time >= h.length; });
            // Halls answer; the open air does not.
            float back = echo[cursor];
            echo[cursor] = (wet + back * .45f) * (.25f + .5f * (1 - now.outside));
            cursor = (cursor + 1) % (echo.size() / 2);
            left += back * .5f, right += back * .5f;
            out[i * 2] = std::tanh(left) * volume, out[i * 2 + 1] = std::tanh(right) * volume;
        }
    }
    engine::AudioStream stream{[this](float* s, int n) { fill(s, n); }}; // Last: it uses everything above.

  public:
    void mood(Mood m) {
        std::lock_guard hold(lock);
        wanted = m;
    }
    void play(const std::string& name) {
        auto add = [&](float length, float low, float high, float tone, float gain, float pan = 0) {
            std::lock_guard hold(lock);
            if (hits.size() < 24)
                hits.push_back({0, length, low, high, tone, gain, pan});
        };
        if (name == "step")
            add(.16f, .02f, .22f, 0, .5f, (steps++ & 1) ? .12f : -.12f);
        else if (name == "jump" || name == "effort")
            add(.25f, .01f, .1f, 0, .35f);
        else if (name == "grab")
            add(.22f, .02f, .3f, 95, .55f);
        else if (name == "land")
            add(.3f, .01f, .16f, 70, .8f);
        else if (name == "land hard")
            add(.5f, .008f, .13f, 55, 1.3f);
        else if (name == "crack")
            add(.7f, .05f, .8f, 60, 1.1f);
        else if (name == "plank")
            add(.9f, .01f, .3f, 48, .7f, .3f);
        else if (name == "turn")
            add(.8f, .01f, .06f, 130, .5f);
        else if (name == "page")
            add(.35f, .15f, .7f, 0, .3f);
        else if (name == "door" || name == "rumble")
            add(5, .003f, .02f, 34, 2.4f);
        else if (name.starts_with("light"))
            add(1.5f, .02f, .25f, 58, .9f);
        else if (name == "title" || name == "finale" || name == "stranger")
            add(6, .002f, .01f, 36.7f, .9f);
        else if (name == "fall" || name == "dark")
            add(2, .004f, .03f, 41, 1.2f);
    }
    bool working() const { return stream.working(); }

  private:
    int steps = 0;
};
} // namespace ember
