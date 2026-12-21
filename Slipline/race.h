#pragma once
// The car, the race rules, replays and the autopilot. Everything here runs at 120 Hz from recorded input, so
// the same input always gives the same run: ghosts and records are input lists, not positions.
#include "track.h"
#include <engine/simulation.hpp>
#include <filesystem>
#include <iomanip>
namespace slipline {
constexpr float tick = 1.f / 120;
constexpr float gravity = 22; // Stronger than Earth's, so jumps at these speeds stay readable.
struct Input {
    int8_t steer = 0; // -100 to 100.
    uint8_t gas = 0;  // 0 to 100.
    bool brake = false, respawn = false;
    bool operator==(const Input&) const = default;
};
struct Handling {
    float grip, turn, roll; // Side grip and cornering in m/s^2, rolling resistance.
};
inline Handling handling(Ground g) {
    return g == Ground::Asphalt ? Handling{72, 58, .2f} : g == Ground::Dirt ? Handling{30, 42, 1.2f} : Handling{10, 24, 0};
}
struct Car {
    Vec3 p, v, f{0, 0, 1}, u{0, 1, 0};
    float steer = 0, side = 0; // side: sliding speed to the right.
    int hint = 0, boost = 0, air = 0;
    bool grounded = true, sliding = false, braking = false;
    Ground ground = Ground::Asphalt;
    float speed() const { return length(v); }
};
struct Run {
    Car car, saved;
    int ticks = 0, passed = 0, respawns = 0, lastRespawn = -100000, impacts = 0;
    double time = 0; // Seconds. Interpolated to the finish line once finished.
    bool finished = false;
    std::vector<double> splits;
};
inline Car placed(const Track& track, int sample) {
    auto& a = track.samples[sample];
    Car c;
    c.p = a.p;
    c.f = a.f;
    c.u = a.u;
    c.hint = sample;
    c.ground = a.ground;
    return c;
}
inline Run begin(const Track& track) {
    Run r;
    r.car = r.saved = placed(track, Track::startSample);
    return r;
}
inline void drive(Run& run, const Track& track, Input in) {
    Car& c = run.car;
    float target = in.steer / 100.f;
    c.steer += std::clamp(target - c.steer, -12 * tick, 12 * tick);
    c.braking = in.brake;
    if (c.boost > 0)
        c.boost--;
    if (!c.grounded) {
        c.air++;
        c.sliding = false;
        c.v.y -= gravity * tick;
        c.p = c.p + c.v * tick;
        // The nose follows the arc and the car levels out. Steering turns it for the landing.
        Vec3 r = cross(c.u, c.f);
        c.f = unit(c.f + (unit(c.v, c.f) - c.f) * (1.6f * tick) + r * (c.steer * .8f * tick));
        c.u = unit(c.u + Vec3{0, 1, 0} * (.9f * tick), {0, 1, 0});
        c.u = unit(c.u - c.f * dot(c.u, c.f), {0, 1, 0});
        if (auto s = land(track, c.p, c.v)) {
            c.p = c.p - s->u * s->h;
            c.v = c.v - s->u * dot(c.v, s->u);
            c.u = s->u;
            c.f = unit(c.f - c.u * dot(c.f, c.u), s->f);
            c.hint = s->i;
            c.grounded = true;
        }
        return;
    }
    c.air = 0;
    auto& here = track.samples[c.hint];
    c.ground = here.ground;
    if (here.boost)
        c.boost = 110;
    Handling h = handling(here.ground);
    float forward = dot(c.v, c.f), pace = std::abs(forward);
    // Brake and steer to start a slide: less grip, sharper turning. Release the brake to catch it.
    if (in.brake && std::abs(c.steer) > .3f && forward > 16)
        c.sliding = true;
    else if (std::abs(c.side) < 2.5f || forward < 8)
        c.sliding = false;
    float grip = c.sliding ? h.grip * .38f : h.grip, turn = c.sliding ? h.turn * 1.35f : h.turn;
    float rate = c.steer * std::min(pace / 7, turn / std::max(pace, 1.f)) * (forward < 0 ? -1.f : 1.f);
    c.f = unit(c.f * std::cos(rate * tick) + cross(c.u, c.f) * std::sin(rate * tick));
    Vec3 r = cross(c.u, c.f);
    forward = dot(c.v, c.f);
    c.side = dot(c.v, r);
    float top = c.boost ? 125.f : 92.f;
    float push = in.gas / 100.f * 21 * std::max(0.f, 1 - pace / top) + (c.boost ? 30 * std::max(0.f, 1 - pace / top) : 0);
    if (in.brake)
        push = c.boost ? push : 0;
    forward += push * tick;
    float drag = h.roll + .00035f * pace * pace + (in.gas ? 0.f : 2.f) + std::abs(c.steer) * .035f * pace;
    if (in.brake)
        drag += c.sliding ? 9.f : std::min(32.f, h.grip * .8f);
    if (in.brake && forward < .5f) // Held from a standstill, the brake reverses.
        forward = std::max(-12.f, forward - 9 * tick);
    else
        forward -= std::clamp(forward, -drag * tick, drag * tick);
    c.side -= std::clamp(c.side, -grip * tick, grip * tick);
    Vec3 pull{0, -gravity, 0};
    float normal = dot(pull, c.u);
    c.v = c.f * forward + r * c.side + (pull - c.u * normal) * tick; // Along the surface.
    float speed = c.speed();
    if (speed < .25f && !in.gas && !in.brake && c.u.y > .9f)
        c.v = {};
    Vec3 whole = c.v + c.u * (normal * tick);
    c.p = c.p + whole * tick;
    Spot s = follow(track, c.p, c.hint);
    c.hint = s.i;
    // Contact holds while the surface turns into the car. A little suction covers small crests; faster ones,
    // slow loops and the end of a ramp let go.
    if (!s.road || (s.h > 0 && dot(whole, s.u) > .09f)) {
        c.v = whole;
        c.grounded = false;
        return;
    }
    c.p = c.p - s.u * s.h;
    c.v = c.v - s.u * dot(c.v, s.u);
    if (speed > .01f)
        c.v = unit(c.v, s.f) * speed; // Turning with the surface costs no speed.
    c.u = s.u;
    c.f = unit(c.f - c.u * dot(c.f, c.u), s.f);
    auto& now = track.samples[s.i];
    float edge = now.half - 1.05f;
    if (now.rails && std::abs(s.x) > edge) {
        float sign = s.x > 0 ? 1.f : -1.f, into = dot(c.v, s.r) * sign;
        c.p = c.p - s.r * (s.x - sign * edge);
        if (into > 0) {
            if (into > 3)
                run.impacts++;
            c.v = (c.v - s.r * (into * sign)) * (1 - std::min(.25f, into * .012f));
            c.f = unit(c.f + s.f * (dot(c.v, s.f) >= 0 ? .1f : -.1f));
        }
    }
}
inline void step(Run& run, const Track& track, Input in) {
    if (run.finished)
        return drive(run, track, in);
    run.ticks++;
    Vec3 before = run.car.p;
    if (in.respawn || run.car.p.y < track.floor) {
        // Back to the last checkpoint at the speed it was crossed. Twice in a row: a standing start.
        int sample = run.passed ? track.gates[run.passed - 1].sample : int(Track::startSample);
        run.car = run.ticks - run.lastRespawn < 360 ? placed(track, sample) : run.saved;
        run.lastRespawn = run.ticks;
        run.respawns++;
        run.time = run.ticks * double(tick);
        return;
    }
    drive(run, track, in);
    run.time = run.ticks * double(tick);
    auto& gate = track.gates[run.passed];
    auto& a = track.samples[gate.sample];
    float from = dot(before - a.p, a.f), to = dot(run.car.p - a.p, a.f);
    Vec3 q = run.car.p - a.p;
    if (from < 0 && to >= 0 && std::abs(dot(q, a.r)) < a.half + 2 && dot(q, a.u) > -1.5f && dot(q, a.u) < 9) {
        run.time = (run.ticks - 1 + from / (from - to)) * double(tick);
        run.splits.push_back(run.time);
        if (gate.finish)
            run.finished = true;
        else {
            run.passed++;
            run.saved = run.car;
        }
    }
}

// Follows the centre line, braking for bends it cannot take. Sets the Ace time and proves a track works.
inline Input autopilot(const Run& run, const Track& track) {
    auto& c = run.car;
    Input in{0, 100};
    if (!c.grounded)
        return in;
    int n = int(track.samples.size());
    float speed = c.speed(), ahead = 7 + speed * .28f;
    int i = c.hint;
    while (i + 1 < n && track.samples[i].s < track.samples[c.hint].s + ahead && track.samples[i].road)
        i++;
    Vec3 d = track.samples[i].p - c.p;
    Vec3 r = cross(c.u, c.f);
    float x = dot(d, r), z = std::max(dot(d, c.f), .5f), curve = 2 * x / (x * x + z * z);
    Handling h = handling(c.ground);
    float rate = std::min(speed / 7, h.turn / std::max(speed, 1.f));
    in.steer = int8_t(std::clamp(curve * speed / std::max(rate, .01f) * 100, -100.f, 100.f));
    for (int k = c.hint; k < n && track.samples[k].road; k++) {
        auto& a = track.samples[k];
        float distance = a.s - track.samples[c.hint].s;
        if (distance > 160)
            break;
        Handling there = handling(a.ground);
        float limit = std::min(there.turn * .92f, there.grip * .95f) / std::max(std::abs(a.bend), 1e-4f);
        float stop = 2 * std::min(28.f, h.grip * .7f) * distance;
        if (speed * speed > limit + stop) {
            in.gas = 0;
            in.brake = speed * speed > (limit + stop) * 1.06f;
        }
    }
    if (in.brake) // Braking in a straight line: do not trigger a slide.
        in.steer = int8_t(std::clamp(int(in.steer), -29, 29));
    return in;
}

struct Record {
    double time = 0;
    std::vector<Input> inputs;
    std::vector<double> splits;
};
inline std::optional<Record> aceRun(const Track& track) {
    Run run = begin(track);
    Record record;
    while (!run.finished && run.ticks < 120 * 300) {
        record.inputs.push_back(autopilot(run, track));
        step(run, track, record.inputs.back());
        if (run.respawns > 3)
            return std::nullopt;
    }
    record.time = run.time;
    record.splits = run.splits;
    return run.finished ? std::optional(record) : std::nullopt;
}
// Change the number in SLIPLINE2 when the handling changes: old input no longer gives the same run.
// Records are run-length coded text: header, then "count steer gas flags" lines.
inline void saveRecord(const Record& record, const Track& track, const std::filesystem::path& path) {
    std::filesystem::create_directories(path.parent_path());
    auto temp = path;
    temp += ".tmp";
    {
        std::ofstream f(temp);
        f.exceptions(std::ios::failbit | std::ios::badbit);
        f << "SLIPLINE2 " << track.hash << " " << record.inputs.size() << "\n";
        for (size_t i = 0, k; i < record.inputs.size(); i = k) {
            auto a = record.inputs[i];
            for (k = i; k < record.inputs.size() && record.inputs[k] == a;)
                k++;
            f << k - i << " " << int(a.steer) << " " << int(a.gas) << " " << a.brake + 2 * a.respawn << "\n";
        }
    }
    std::filesystem::rename(temp, path);
}
// Drives the stored input again to get the time, so an edited file or an older track cannot set a record.
inline std::optional<Record> loadRecord(const Track& track, const std::filesystem::path& path) {
    std::ifstream f(path);
    std::string magic;
    uint64_t hash;
    size_t count;
    if (!(f >> magic >> hash >> count) || magic != "SLIPLINE2" || hash != track.hash || count > 120 * 3600)
        return std::nullopt;
    Record record;
    for (size_t n; record.inputs.size() < count;) {
        int steer, gas, flags;
        if (!(f >> n >> steer >> gas >> flags) || !n || n > count - record.inputs.size() || std::abs(steer) > 100 ||
            gas < 0 || gas > 100 || flags < 0 || flags > 3)
            return std::nullopt;
        record.inputs.insert(record.inputs.end(), n, Input{int8_t(steer), uint8_t(gas), bool(flags & 1), bool(flags & 2)});
    }
    Run run = begin(track);
    for (auto in : record.inputs)
        step(run, track, in);
    if (!run.finished)
        return std::nullopt;
    record.time = run.time;
    record.splits = run.splits;
    return record;
}
enum class Medal { None, Bronze, Silver, Gold, Ace };
inline double medalTime(Medal m, double ace) {
    return ace * (m == Medal::Ace ? 1 : m == Medal::Gold ? 1.06 : m == Medal::Silver ? 1.18 : 1.4);
}
inline Medal medal(double time, double ace) {
    for (Medal m : {Medal::Ace, Medal::Gold, Medal::Silver, Medal::Bronze})
        if (time <= medalTime(m, ace))
            return m;
    return Medal::None;
}
inline std::string clockText(double t) {
    int ms = int(std::lround(t * 1000));
    char out[32];
    std::snprintf(out, sizeof(out), "%d:%02d.%03d", ms / 60000, ms / 1000 % 60, ms % 1000);
    return out;
}
} // namespace slipline
