#pragma once
// Private to Engine::Runtime. What a head does to a sound on its way to both ears, for headphones: the time and the shade of a ball, after
// Brown and Duda, "A Structural Model for Binaural Sound Synthesis" (1998), and one reflection of the outer ear.
#include <algorithm>
#include <array>
#include <cmath>
namespace engine::head {
constexpr float rate = 44100, radius = .0875f, speed = 343; // Hz, meters, meters per second.
constexpr float edge = 2 * speed / radius;                  // The shade begins at this frequency, in radians per second.
// angle: between the ear and the sound, 0 to pi. Seconds until the ear hears it, from the moment when it is at the middle of the head.
inline float delay(float angle) { return radius / speed * (angle < 1.5707963f ? -std::cos(angle) : angle - 1.5707963f); }
// How loud high sounds are at that ear, 1 is as without a head. They are the lowest at 150 degrees: behind that, they meet again.
inline float treble(float angle) { return 1.05f + .95f * std::cos(angle * 1.2f); }
struct Way { // Changes smoothly with the direction, also when a sound goes past an ear.
    struct Ear {
        float delay, treble; // Samples.
    };
    std::array<Ear, 2> ears; // Left and right.
    float later, again, front; // The outer ear: samples until its reflection, how loud that is, and what is left of the treble.
};
// The direction has a length of at most 1: shorter is nearer to the middle of the head.
inline Way way(float right, float up, float ahead) {
    Way out;
    for (int e : {0, 1}) {
        const float angle = std::acos(std::clamp(e ? right : -right, -1.f, 1.f));
        out.ears[size_t(e)] = {(delay(angle) + radius / speed) * rate + 1, treble(angle)};
    }
    // The reflection takes away a part of the treble: around 4.6 kHz for a sound from below, 6.5 kHz ahead and 11 kHz above.
    out.later = 3.4f - 1.4f * up, out.again = .35f + .2f * ahead, out.front = .7f + .3f * ahead;
    return out;
}
class Head {
    std::array<float, 64> line{};
    unsigned at = 0;
    float shade[2]{}, before[2]{}, soft = 0;
    std::array<float, 7> now{};
    bool begun = false;
    float past(float samples) const { // Between two samples, with the four around it: two would make it dull.
        const int whole = int(samples);
        const float t = samples - float(whole);
        auto s = [&](int k) { return line[(at - unsigned(whole + k)) & 63]; };
        const float a = s(-1), b = s(0), c = s(1), d = s(2);
        return b + .5f * t * (c - a + t * (2 * a - 5 * b + 4 * c - d + t * (3 * (b - c) + d - a)));
    }

  public:
    std::array<float, 7> step{};
    void block(const Way& to, int frames) { // Before each block of samples. It reaches the new direction at its end, so nothing clicks.
        const std::array<float, 7> goal{to.ears[0].delay, to.ears[1].delay, to.ears[0].treble, to.ears[1].treble, to.later, to.again, to.front};
        if (!begun)
            now = goal, begun = true;
        for (size_t k = 0; k < now.size(); k++)
            step[k] = (goal[k] - now[k]) / float(frames);
    }
    std::array<float, 2> operator()(float in) {
        constexpr float k = 2 * rate, low = .43f; // low: of the filter for what comes from behind, about 4 kHz.
        soft += (in - soft) * low;
        line[++at & 63] = soft + (in - soft) * now[6];
        std::array<float, 2> out;
        for (size_t e : {0, 1}) {
            const float x = (past(now[e]) + now[5] * past(now[e] + now[4])) / (1 + now[5]);
            shade[e] = (k * (x - before[e]) + (k - edge) * shade[e]) / (k + edge), before[e] = x; // What is above the edge.
            out[e] = x + (now[e + 2] - 1) * shade[e];
        }
        for (size_t i = 0; i < now.size(); i++)
            now[i] += step[i];
        return out;
    }
};
} // namespace engine::head
