#pragma once
// Tracks: a text file becomes a sampled ribbon. Each sample holds a full frame, so banks and loops need no
// special cases in the car code. The format is described in Docs/Slipline.md.
#include <engine/runtime.hpp>
#include <algorithm>
#include <cmath>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <string>
namespace slipline {
using engine::Vec3;
inline Vec3 operator+(Vec3 a, Vec3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
inline Vec3 operator-(Vec3 a, Vec3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
inline Vec3 operator*(Vec3 a, float k) { return {a.x * k, a.y * k, a.z * k}; }
inline float dot(Vec3 a, Vec3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline Vec3 cross(Vec3 a, Vec3 b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
inline float length(Vec3 a) { return std::sqrt(dot(a, a)); }
inline Vec3 unit(Vec3 a, Vec3 fallback = {0, 0, 1}) {
    float l = length(a);
    return l > 1e-6f ? a * (1 / l) : fallback;
}
inline Vec3 mix(Vec3 a, Vec3 b, float t) { return a + (b - a) * t; }

enum class Sky : uint8_t { Noon, Dusk, Dawn };
enum class Ground : uint8_t { Asphalt, Dirt, Ice };
struct Sample {
    Vec3 p, f, u, r;      // Centre of the surface, forward, up, right.
    float s = 0, half = 7; // Distance from the start, half width.
    float bend = 0;       // Curvature in the surface plane, positive to the right. Set after building.
    Ground ground = Ground::Asphalt;
    bool road = true;     // false: nothing to drive on between this sample and the next one.
    bool rails = false, boost = false;
};
struct Gate {
    int sample;
    bool finish = false;
};
struct Track {
    std::string name = "Untitled", file;
    uint64_t hash = 0; // Of the file text. A record made on a different version of the track is ignored.
    std::vector<Sample> samples;
    std::vector<Gate> gates; // Checkpoints in order, then the finish.
    Sky sky = Sky::Noon;
    float floor = 0;         // Falling below this height loses the car.
    static constexpr int startSample = 12;

    static Track parse(const std::string& text, const std::string& file = "");
    static Track load(const std::string& file) {
        std::ifstream f(file, std::ios::binary);
        if (!f)
            throw std::runtime_error("Cannot open track " + file);
        std::stringstream text;
        text << f.rdbuf();
        return parse(text.str(), file);
    }
};

inline Track Track::parse(const std::string& text, const std::string& file) {
    constexpr float radians = 3.14159265f / 180;
    Track track;
    track.file = file;
    track.hash = 14695981039346656037ull;
    for (unsigned char c : text)
        if (c != '\r') // Git may change line endings.
            track.hash = (track.hash ^ c) * 1099511628211ull;
    Sample state;
    float yaw = 0, pitch = 0, roll = 0, half = 7, boost = 0;
    int number = 0;
    auto fail = [&](const std::string& why) {
        throw std::runtime_error(file + " line " + std::to_string(number) + ": " + why);
    };
    auto ease = [](float t) { return t * t * (3 - 2 * t); };
    auto orient = [&](Sample& a) {
        float cy = std::cos(yaw), sy = std::sin(yaw), cp = std::cos(pitch), sp = std::sin(pitch);
        a.f = {sy * cp, sp, cy * cp};
        Vec3 up{-sy * sp, cp, -cy * sp}, right{cy, 0, -sy};
        a.u = up * std::cos(roll) + right * std::sin(roll);
        a.r = right * std::cos(roll) - up * std::sin(roll);
    };
    auto push = [&](float ds) {
        if (track.samples.size() >= 20000)
            fail("The track is longer than 20 km");
        state.s += ds;
        state.half += std::clamp(half - state.half, -.2f * ds, .2f * ds);
        state.boost = boost > 0;
        boost -= ds;
        track.samples.push_back(state);
    };
    // Extends the road by length metres. shape sets yaw, pitch and roll for t in (0, 1]; side shifts it sideways.
    auto extend = [&](float length, auto shape, float side = 0) {
        int n = std::max(1, int(std::ceil(length)));
        float ds = length / n, before = 0;
        for (int i = 1; i <= n; i++) {
            Vec3 old = state.f;
            float t = float(i) / n;
            shape(t);
            orient(state);
            Vec3 level{std::cos(yaw), 0, -std::sin(yaw)};
            float now = ease(t) * side;
            state.p = state.p + unit(old + state.f) * ds + level * (now - before);
            before = now;
            push(ds);
        }
    };
    auto straight = [](float) {};
    orient(state);
    track.samples.push_back(state);
    extend(30, straight);
    bool finished = false;
    std::istringstream lines(text);
    for (std::string line; std::getline(lines, line);) {
        number++;
        if (auto hash = line.find('#'); hash != line.npos)
            line.erase(hash);
        std::istringstream in(line);
        std::string word;
        if (!(in >> word))
            continue;
        if (finished)
            fail("Nothing may follow finish");
        auto value = [&](const char* what, float lo, float hi) {
            float v;
            if (!(in >> v) || !(v >= lo && v <= hi))
                fail(std::string("Expected ") + what + " from " + std::to_string(int(lo)) + " to " +
                     std::to_string(int(hi)));
            return v;
        };
        auto choice = [&](std::initializer_list<const char*> names) {
            std::string v, all;
            in >> v;
            int i = 0;
            for (auto* n : names) {
                if (v == n)
                    return i;
                all += std::string(i++ ? ", " : "") + n;
            }
            fail("Expected one of: " + all);
            return 0;
        };
        if (word == "name") {
            std::getline(in >> std::ws, track.name);
            if (track.name.empty() || track.name.size() > 40)
                fail("Use a name of 1 to 40 characters");
            while (track.name.back() == '\r' || track.name.back() == ' ')
                track.name.pop_back();
        } else if (word == "sky") {
            track.sky = Sky(choice({"noon", "dusk", "dawn"}));
        } else if (word == "straight") {
            extend(value("a length", 1, 2000), straight);
        } else if (word == "left" || word == "right") {
            float sign = word == "left" ? -1.f : 1.f;
            float angle = value("an angle", 1, 720) * radians, radius = value("a radius", 15, 1000);
            float bank = in >> std::ws && !in.eof() ? value("a bank", 0, 80) * radians : 0, from = yaw;
            extend(angle * radius, [&](float t) {
                yaw = from + sign * angle * t;
                roll = sign * bank * ease(std::min(1.f, std::min(t, 1 - t) * 4));
            });
        } else if (word == "pitch") {
            float to = value("an angle", -60, 60) * radians, length = value("a length", 5, 500), from = pitch;
            extend(length, [&](float t) { pitch = from + (to - from) * ease(t); });
        } else if (word == "loop") {
            float radius = value("a radius", 8, 60), side = choice({"left", "right"}) ? 1.f : -1.f, from = pitch;
            if (std::abs(pitch) > .01f)
                fail("Level the road with pitch 0 before a loop");
            extend(2 * 3.14159265f * radius * 1.25f, [&](float t) { pitch = from + 2 * 3.14159265f * ease(t); },
                   side * (2 * half + 3));
            pitch = from;
        } else if (word == "jump") {
            float gap = value("a gap", 2, 400), rise = value("a height change", -200, 100);
            float landing = in >> std::ws && !in.eof() ? value("a landing angle", -60, 45) * radians : 0;
            track.samples.back().road = false;
            Vec3 from = state.p, ahead{std::sin(yaw), 0, std::cos(yaw)};
            pitch = landing;
            int n = std::max(2, int(gap / 4));
            for (int i = 1; i <= n; i++) {
                float t = float(i) / n;
                orient(state);
                state.p = from + ahead * (gap * t) + Vec3{0, rise * t, 0};
                state.road = i == n;
                push(gap / n);
            }
        } else if (word == "surface") {
            state.ground = Ground(choice({"asphalt", "dirt", "ice"}));
        } else if (word == "rails") {
            state.rails = choice({"off", "on"});
        } else if (word == "width") {
            half = value("a width", 6, 40) / 2;
        } else if (word == "boost") {
            boost = 9;
        } else if (word == "checkpoint" || word == "finish") {
            finished = word == "finish";
            if (track.gates.size() >= 64)
                fail("Use at most 63 checkpoints");
            if (int(track.samples.size()) < startSample + 10)
                fail("A gate needs road before it");
            track.gates.push_back({int(track.samples.size()) - 1, finished});
            if (finished) {
                state.rails = true;
                extend(90, straight); // Room to stop.
            }
        } else
            fail("Unknown command " + word);
        std::string extra;
        if (word != "name" && in >> extra)
            fail("Unexpected " + extra);
    }
    if (!finished)
        fail("The track has no finish");
    track.samples.back().road = false;
    auto& all = track.samples;
    track.floor = all.front().p.y;
    for (size_t i = 0; i < all.size(); i++) {
        if (i + 1 < all.size() && all[i].road && all[i + 1].s > all[i].s)
            all[i].bend = dot(all[i + 1].f - all[i].f, all[i].r) / (all[i + 1].s - all[i].s);
        track.floor = std::min(track.floor, all[i].p.y);
    }
    track.floor -= 14;
    return track;
}

// A position in road coordinates.
struct Spot {
    int i = 0;
    float t = 0, x = 0, h = 0; // Fraction to the next sample, offset to the right, height above the surface.
    Vec3 f, u, r;
    bool road = false;         // On a drivable part, between its edges.
};
inline Spot measure(const Track& track, Vec3 p, int i) {
    auto& a = track.samples[i];
    auto& b = track.samples[std::min(i + 1, int(track.samples.size()) - 1)];
    Vec3 d = b.p - a.p;
    float l = dot(d, d);
    Spot s;
    s.i = i;
    s.t = l > 1e-8f ? dot(p - a.p, d) / l : 0;
    float t = std::clamp(s.t, 0.f, 1.f);
    s.u = unit(mix(a.u, b.u, t));
    s.f = unit(mix(a.f, b.f, t));
    s.f = unit(s.f - s.u * dot(s.f, s.u));
    s.r = cross(s.u, s.f);
    Vec3 q = p - mix(a.p, b.p, t);
    s.x = dot(q, s.r);
    s.h = dot(q, s.u);
    s.road = a.road && std::abs(s.x) <= a.half + .2f && s.t > -.6f && s.t < 1.6f;
    return s;
}
// The nearest part of the road within a few metres of sample hint. For a car on the ground: sections that
// cross above or below cannot capture it.
inline Spot follow(const Track& track, Vec3 p, int hint) {
    int n = int(track.samples.size()), best = std::clamp(hint, 0, n - 2);
    float nearest = 1e30f;
    for (int i = std::max(0, hint - 6); i <= std::min(n - 2, hint + 8); i++) {
        Vec3 d = p - mix(track.samples[i].p, track.samples[i + 1].p, .5f);
        if (float l = dot(d, d); l < nearest)
            nearest = l, best = i;
    }
    return measure(track, p, best);
}
// The surface a falling car touches: at most one metre deep, anywhere on the track.
inline std::optional<Spot> land(const Track& track, Vec3 p, Vec3 v) {
    std::optional<Spot> found;
    for (int i = 0; i + 1 < int(track.samples.size()); i++) {
        auto& a = track.samples[i];
        Vec3 d = p - a.p;
        float reach = a.half + 3;
        if (!a.road || dot(d, d) > reach * reach)
            continue;
        Spot s = measure(track, p, i);
        if (s.road && s.t >= -.01f && s.t <= 1.01f && s.h <= 0 && s.h > -1 && dot(v, s.u) < 0 &&
            (!found || s.h > found->h))
            found = s;
    }
    return found;
}
} // namespace slipline
