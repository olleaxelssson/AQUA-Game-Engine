#include "race.h"
#include <iostream>
using namespace slipline;
#define CHECK(x)                                                                                                       \
    if (!(x)) {                                                                                                        \
        std::cerr << "Failed line " << __LINE__ << ": " #x "\n";                                                       \
        return 1;                                                                                                      \
    }
static bool refused(const std::string& text) {
    try {
        Track::parse(text);
    } catch (const std::runtime_error&) {
        return true;
    }
    return false;
}
int main(int argc, char** argv) {
    // The file format reports mistakes and keeps loops level.
    CHECK(refused("straight 50"))
    CHECK(refused("straight 50\nfinish\nstraight 5"))
    CHECK(refused("teleport 5\nfinish"))
    CHECK(refused("left 90\nfinish"))
    CHECK(refused("surface lava\nfinish"))
    CHECK(refused("straight 50 60\nfinish"))
    CHECK(refused("pitch 10 20\nloop 15 left\nfinish"))
    CHECK(Track::parse("straight 50\r\nfinish\r\n").hash == Track::parse("straight 50\nfinish\n").hash)

    auto run = [](const Track& t, Input in, float speed, int ticks, auto each) {
        Run r = begin(t);
        r.car.v = r.car.f * speed;
        for (int i = 0; i < ticks; i++) {
            step(r, t, in);
            each(r);
        }
        return r;
    };
    auto quiet = [](Run&) {};
    // A fast car holds the road all the way round a loop. A slow one falls off the ceiling.
    auto loop = Track::parse("straight 5\nloop 15 right\nstraight 200\nfinish");
    float top = 1;
    bool flew = false;
    Run fast = begin(loop);
    fast.car.v = fast.car.f * 45;
    for (int i = 0; i < 480 && fast.car.hint < 200; i++) {
        step(fast, loop, autopilot(fast, loop));
        top = std::min(top, fast.car.u.y);
        flew |= !fast.car.grounded;
    }
    CHECK(top < -.98f && !flew && fast.car.hint >= 200)
    flew = false;
    Run slow = begin(loop);
    slow.car.v = slow.car.f * 26;
    for (int i = 0; i < 480; i++) {
        auto in = autopilot(slow, loop);
        in.gas = 30;
        step(slow, loop, in);
        flew |= !slow.car.grounded;
    }
    CHECK(flew)
    // Jumps leave the ground and land on the far side. Falling short returns to the last gate.
    auto jump = Track::parse("straight 10\npitch 12 20\njump 40 0 -8\npitch 0 30\nstraight 200\nfinish");
    int air = 0;
    auto over = run(jump, {0, 100}, 50, 330, [&](Run& r) { air = std::max(air, r.car.air); });
    CHECK(air > 40 && over.car.grounded && over.respawns == 0)
    auto shortfall = run(jump, {0, 0}, 26, 900, quiet);
    CHECK(shortfall.respawns >= 1)
    // Surfaces: a flick at speed slides further on dirt, further still on ice. Braking follows the same order.
    float slide[3], stop[3];
    const char* names[] = {"asphalt", "dirt", "ice"};
    for (int i = 0; i < 3; i++) {
        auto t = Track::parse(std::string("width 40\nsurface ") + names[i] + "\nstraight 900\nfinish");
        for (auto& s : t.samples)
            s.ground = Ground(i);
        slide[i] = 0;
        run(t, {100, 60}, 40, 60, [&](Run& r) { slide[i] = std::max(slide[i], std::abs(r.car.side)); });
        auto braked = run(t, {0, 0, true}, 40, 90, quiet);
        stop[i] = braked.car.speed();
    }
    CHECK(slide[0] < .5f && slide[1] > slide[0] + 1 && slide[2] > slide[1] && stop[0] < stop[1] && stop[1] < stop[2])
    // Brake and steer starts a drift on asphalt that turns further than steering alone.
    auto wide = Track::parse("width 40\nstraight 900\nfinish");
    auto grip = run(wide, {100, 100}, 40, 45, quiet);
    bool drifted = false;
    auto drift = run(wide, {100, 100, true}, 40, 45, [&](Run& r) { drifted |= r.car.sliding; });
    CHECK(drifted && drift.car.f.x > grip.car.f.x + .05f && grip.car.grounded && drift.car.grounded)
    // Rails keep the car on the road.
    auto railed = Track::parse("rails on\nstraight 900\nfinish");
    auto scraped = run(railed, {60, 100}, 40, 300, quiet);
    CHECK(scraped.car.grounded && scraped.respawns == 0 && scraped.impacts >= 1 && std::abs(scraped.car.p.x) < 6.1f)
    // Boost pads are faster than a clean road.
    auto plain = run(Track::parse("straight 500\nfinish"), {0, 100}, 40, 360, quiet);
    auto boosted = run(Track::parse("boost\nstraight 500\nfinish"), {0, 100}, 40, 360, quiet);
    CHECK(boosted.car.p.z > plain.car.p.z + 20)
    // A respawn restores the checkpoint speed, then a second one within three seconds stands still.
    auto gated = Track::parse("straight 40\ncheckpoint\nstraight 400\nfinish");
    auto r = run(gated, {0, 100}, 40, 200, quiet);
    CHECK(r.passed == 1 && r.splits.size() == 1)
    step(r, gated, {0, 100, false, true});
    CHECK(r.car.speed() > 40 && r.respawns == 1)
    step(r, gated, {0, 100, false, true});
    CHECK(r.car.speed() == 0 && r.respawns == 2 && r.passed == 1)

    // Every shipped track: the autopilot finishes cleanly, twice the same, and its record reloads.
    for (int i = 1; i < argc; i++)
        for (auto& e : std::filesystem::directory_iterator(argv[i])) {
            if (e.path().extension() != ".track")
                continue;
            auto t = Track::load(e.path().string());
            // The road never runs through itself: 6 m of headroom wherever it crosses.
            for (size_t a = 0; a < t.samples.size(); a++)
                for (size_t b = a + 1; b < t.samples.size(); b++) {
                    auto &p = t.samples[a], &q = t.samples[b];
                    Vec3 d = q.p - p.p;
                    if (q.s - p.s > 60 && std::hypot(d.x, d.z) < p.half + q.half && std::abs(d.y) < 6) {
                        std::cerr << t.name << " crosses itself at " << p.s << " m and " << q.s << " m\n";
                        return 1;
                    }
                }
            auto ace = aceRun(t);
            if (!ace) { // Say where it went wrong.
                Run bad = begin(t);
                for (int k = 0; k < 120 * 60 && !bad.respawns; k++) {
                    step(bad, t, autopilot(bad, t));
                    if (k % 60 == 0)
                        std::cerr << k / 120.f << "s at " << t.samples[bad.car.hint].s << " m, " << bad.car.speed() * 3.6f
                                  << " km/h " << (bad.car.grounded ? "" : "air") << "\n";
                }
                std::cerr << t.name << " cannot be finished\n";
                return 1;
            }
            Run again = begin(t);
            float peak = 0;
            int longest = 0;
            for (auto in : ace->inputs) {
                step(again, t, in);
                peak = std::max(peak, again.car.speed());
                longest = std::max(longest, again.car.air);
                CHECK(std::isfinite(again.car.p.x + again.car.p.y + again.car.p.z))
            }
            std::cout << t.name << ": " << int(t.samples.back().s) << " m, ace " << clockText(ace->time) << ", top "
                      << int(peak * 3.6f) << " km/h, longest jump " << longest * tick << " s, impacts " << again.impacts
                      << ", checkpoints " << t.gates.size() - 1 << "\n";
            CHECK(again.finished && again.time == ace->time && again.respawns == 0)
            CHECK(ace->time > 15 && ace->time < 120)
            // A keyboard is enough: full left, straight or full right, and no part throttle.
            Run keys = begin(t);
            int owed = 0, tap = 0;
            while (!keys.finished && keys.ticks < 120 * 120) {
                auto in = autopilot(keys, t);
                if (keys.ticks % 12 == 0) { // Taps of 0.1 s or longer that average out to the wanted steering.
                    owed = std::clamp(owed + in.steer, -150, 150);
                    tap = owed > 50 ? 100 : owed < -50 ? -100 : 0;
                    owed -= tap;
                }
                in.steer = int8_t(tap);
                step(keys, t, in);
            }
            std::cout << "  keys only: " << clockText(keys.time) << ", respawns " << keys.respawns << ", medal "
                      << int(medal(keys.time, ace->time)) << "\n";
            CHECK(keys.finished && keys.respawns == 0 && medal(keys.time, ace->time) >= Medal::Silver)
            auto file = std::filesystem::temp_directory_path() / "slipline-check.run";
            saveRecord(*ace, t, file);
            auto back = loadRecord(t, file);
            CHECK(back && back->time == ace->time && back->inputs == ace->inputs)
            auto edited = t;
            edited.hash++;
            CHECK(!loadRecord(edited, file))
            auto cut = *ace;
            cut.inputs.resize(cut.inputs.size() / 2);
            saveRecord(cut, t, file);
            CHECK(!loadRecord(t, file)) // Input that never reaches the finish is not a record.
            std::filesystem::remove(file);
            CHECK(medal(ace->time, ace->time) == Medal::Ace && medal(ace->time * 1.1, ace->time) == Medal::Silver &&
                  medal(ace->time * 2, ace->time) == Medal::None)
        }
    std::cout << "Slipline track, car, race and record checks passed\n";
}
