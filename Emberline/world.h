#pragma once
// The playable section: collision, movement, climbing, the falling bridge, the mirror puzzle and the story. No graphics.
// It runs at 120 Hz. checks.cpp plays it from start to end.
#include <engine/math.hpp>
#include <engine/sequence.hpp>
#include <engine/studio.hpp>
#include <deque>
#include <set>
namespace ember {
using namespace engine;
constexpr float tick = 1.f / 120;
struct Input {
    Vec3 move{};      // World direction on the ground, up to length 1.
    bool walk = false;
    bool jump = false, use = false, drop = false; // True on the tick of the press.
};
enum class Stuff : uint8_t { Rock, Brick, Floor, Wood, Bronze, Hidden };
struct Block {
    std::string name;
    Vec3 center, size;
    Stuff stuff = Stuff::Rock;
};
// An edge to hang from. out points away from the wall. top: there is room to stand above it.
struct Ledge {
    Vec3 a, b, out;
    bool top = false;
    Vec3 nearest(Vec3 p) const {
        Vec3 d = b - a;
        return a + d * std::clamp(dot(p - a, d) / dot(d, d), 0.f, 1.f);
    }
};
struct Mirror {
    Vec3 position;
    int step;        // Eighths of a turn.
    float angle;     // Radians. Follows step.
    Vec3 normal() const { return heading(angle); }
};
struct Spoken {
    std::string speaker, text;
    float left;
};
enum class State { Ground, Air, Hang, Leap, Mantle, Use, Dead };
enum class Phase { Arrival, Play, Finale, End };

namespace layout {
constexpr float top = 7;        // Height of the upper part.
constexpr float reachUp = 1.86f; // From the feet to a ledge while hanging.
constexpr float bridge = 40, bridgeEnd = 64;
constexpr int planks = 12;
constexpr float beamHeight = 8.5f, door = 92;
inline const Vec3 emitter{-9, beamHeight, 72}, seal{0, beamHeight, 91.6f}, journal{2.2f, top, 33};
inline std::vector<Block> blocks() {
    std::vector<Block> b{
        {"landing", {0, -2, 4}, {9, 4, 20}},
        {"terrace", {0, -2, 21.25f}, {9, 4, 9.5f}},
        {"cliff", {0, 1.5f, 33}, {9, 11, 14}},
        {"court", {0, 1, 80}, {26, 12, 32}, Stuff::Floor},
        {"cliff side", {-7.5f, 12, 27}, {6, 50, 74}, Stuff::Hidden},
        {"shore", {0, 2, -6.6f}, {9, 8, 1}, Stuff::Hidden},
        {"gate left", {-7.4f, 9.2f, 64.6f}, {11.2f, 4.4f, 1.2f}, Stuff::Brick},
        {"gate right", {7.4f, 8.5f, 64.6f}, {11.2f, 3, 1.2f}, Stuff::Brick},
        {"wall left", {-12.4f, 11, 78}, {1.2f, 8, 28}, Stuff::Brick},
        {"wall right", {12.4f, 7.65f, 78}, {1.2f, 1.3f, 28}, Stuff::Brick},
        {"front left", {-7.5f, 14, 93}, {11, 14, 2}, Stuff::Brick},
        {"front right", {7.5f, 14, 93}, {11, 14, 2}, Stuff::Brick},
        {"lintel", {0, 17, 93}, {4, 8, 2}, Stuff::Brick},
        {"lens stand", {-9.4f, 7.5f, 72}, {1.2f, 1, 1.2f}, Stuff::Brick},
        {"hall floor", {0, 6, 103}, {18, 2, 14}, Stuff::Floor},
        {"hall left", {-9.5f, 14, 103}, {1, 16, 18}, Stuff::Brick},
        {"hall right", {9.5f, 14, 103}, {1, 16, 18}, Stuff::Brick},
        {"hall end", {0, 9, 110.4f}, {18, 6, .6f}, Stuff::Hidden}};
    return b;
}
inline std::vector<Ledge> ledges() {
    const Vec3 south{0, 0, -1};
    auto wall = [&](float x0, float x1, float y, bool top) { return Ledge{{x0, y, 25.78f}, {x1, y, 25.78f}, south, top}; };
    return {{{-4.2f, 0, 16.5f}, {4.2f, 0, 16.5f}, south, true},
            wall(-3.4f, -.6f, 2.5f, false),
            wall(-3.8f, -1.6f, 4.3f, false),
            wall(1.1f, 3.6f, 4.6f, false),
            wall(.6f, 4, 7, true),
            {{-1.5f, top, 64}, {1.5f, top, 64}, south, true}};
}
inline std::vector<Mirror> mirrors() {
    return {{{7, beamHeight, 72}, 1, pi / 4}, {{7, beamHeight, 85}, 6, 6 * pi / 4}, {{0, beamHeight, 85}, 4, pi}};
}
} // namespace layout

class World {
  public:
    std::vector<Block> blocks = layout::blocks();
    std::vector<Ledge> ledges = layout::ledges();
    std::vector<Mirror> mirrors = layout::mirrors();
    struct Plank {
        float falling = -1; // Seconds since it broke. Negative: in place.
    };
    std::array<Plank, layout::planks> planks;
    float collapse = -1; // Seconds since the bridge started to break.
    std::vector<Vec3> beam;
    bool sealLit = false;
    float door = 0; // 1 is open.
    int braziers = 0;
    bool stranger = false, read = false, title = false;
    float titleTime = 0;

    // The heroine.
    State state = State::Ground;
    Vec3 feet{0, 0, 1.5f}, velocity;
    float yaw = 0, stateTime = 0, distance = 0;
    int ledge = -1;
    Vec3 grip;      // Where the hands hold.
    float shimmy = 0; // Speed along the ledge.
    float landing = 0; // Impact speed of the last landing, fades out.
    int deaths = 0;

    Phase phase = Phase::Arrival;
    Sequence arrival, finale;
    float sceneTime = 0;
    float black = 1;
    std::optional<Spoken> spoken;
    std::string objective;
    std::vector<std::string> signals; // For sound and effects. The host clears it.

    explicit World(const std::filesystem::path& data)
        : arrival(Sequence::load(data / "arrival.sequence")), finale(Sequence::load(data / "lantern-stair.sequence")) {
        Level level;
        level.lights.clear();
        auto add = [&](Vec3 center, Vec3 size) {
            Object o;
            o.body = Body::Fixed;
            o.transform.position = center;
            o.transform.scale = size;
            level.objects.push_back(o);
            return level.objects.size() - 1;
        };
        for (auto& b : blocks)
            add(b.center, b.size);
        firstPlank = level.objects.size();
        for (int i = 0; i < layout::planks; i++)
            add(plank(i), {2.4f, .2f, 1.98f});
        for (auto& m : mirrors)
            add({m.position.x, layout::top + .5f, m.position.z}, {.9f, 1, .9f});
        doorBody = add(doorCenter(), {4, 6, .6f});
        physics.emplace(level);
        body.emplace(*physics, feet, .3f, 1.72f);
        trace();
    }
    const Sequence* sequence() const { return phase == Phase::Arrival ? &arrival : phase == Phase::Finale ? &finale : nullptr; }
    static Vec3 plank(int i) { return {0, layout::top - .1f, layout::bridge + 1 + 2.f * i}; }
    Vec3 doorCenter() const { return {0, 10 + door * 5.8f, layout::door + .4f}; }
    // The thing to use within reach: 0 to 2 a mirror, 3 the journal, -1 nothing.
    int usable() const {
        if (state != State::Ground || phase != Phase::Play)
            return -1;
        int best = -1;
        float nearest = 1.75f;
        for (int i = 0; i < 4; i++) {
            Vec3 p = i < 3 ? mirrors[i].position : layout::journal;
            float d = length(flat(p - feet));
            if (d < nearest && std::abs(p.y - feet.y) < 2.5f && !(i < 3 && sealLit) && !(i == 3 && read))
                nearest = d, best = i;
        }
        return best;
    }
    bool usingMirror() const { return usedMirror >= 0; }
    std::optional<Physics::Hit> ray(Vec3 from, Vec3 direction, float length) const { return physics->raycast(from, direction, length); }

    void skip() {
        if (auto* s = sequence())
            advance(*s, s->length() - sceneTime);
    }
    void step(Input in) {
        titleTime += title ? tick : 0;
        if (spoken && (spoken->left -= tick) <= 0)
            spoken.reset();
        if (auto* s = sequence())
            return advance(*s, tick);
        if (phase == Phase::End)
            return;
        black = state == State::Dead ? std::min(1.f, stateTime / .7f) : std::max(0.f, black - tick * 1.6f);
        landing = std::max(0.f, landing - tick * 14);
        stateTime += tick;
        if (state != State::Dead)
            move(in);
        else if (stateTime > .9f)
            respawn();
        bridgeStep();
        puzzleStep();
        storyStep();
        physics->step(tick);
    }

  private:
    std::optional<Physics> physics;
    std::optional<Character> body;
    size_t firstPlank = 0, doorBody = 0;
    int lastLedge = -1, usedMirror = -1;
    float regrab = 0, sinceFloor = 0, highest = 0, sealTime = 0;
    Vec3 from, to, checkpoint{0, 0, 1.5f};
    float fromYaw = 0;
    std::set<std::string> told;
    std::deque<Spoken> queue;

    void enter(State s) {
        state = s;
        stateTime = 0;
    }
    void face(Vec3 d, float rate) {
        if (length(d) > .05f)
            yaw = wrap(yaw + wrap(yawOf(d) - yaw) * approach(rate, tick));
    }
    static Vec3 hangFeet(const Ledge& l, Vec3 g) { return g + l.out * .36f - Vec3{0, layout::reachUp, 0}; }
    void hold(int index, Vec3 at) {
        ledge = index;
        grip = ledges[index].nearest(at);
        velocity = {};
        shimmy = 0;
    }
    void place(Vec3 p) {
        feet = p;
        body->place(p);
    }
    void leap(int index, Vec3 at) {
        from = feet;
        hold(index, at);
        to = hangFeet(ledges[index], grip);
        signals.push_back("effort");
        enter(State::Leap);
    }
    void move(Input in) {
        float wish = std::min(1.f, length(in.move));
        regrab -= tick;
        if (state == State::Ground || state == State::Air) {
            bool ground = state == State::Ground;
            Vec3 target = in.move * (in.walk ? 1.9f : 5.1f);
            Vec3 along = flat(velocity), change = target - along;
            float limit = (ground ? (wish > .1f ? 24.f : 30.f) : wish > .1f ? 7.f : 0.f) * tick;
            along += unit(change) * std::min(length(change), limit);
            velocity = {along.x, velocity.y, along.z};
            face(in.move, ground ? 11.f : 3.f);
            if (ground && in.use && usable() >= 0)
                return use(usable());
            if (ground && in.jump) {
                velocity.y = 6.2f;
                highest = feet.y;
                signals.push_back("jump");
                enter(State::Air);
                ground = false;
            }
            if (!ground)
                velocity.y -= 17 * tick;
            else
                velocity.y = -2;
            Vec3 before = feet;
            body->move(velocity, tick, ground);
            feet = body->feet();
            Vec3 moved = (feet - before) * (1 / tick);
            distance += ground ? length(flat(moved)) * tick : 0;
            // Walls take away the speed into them.
            if (length(flat(moved)) < length(flat(velocity)) - .4f)
                velocity = {moved.x, velocity.y, moved.z};
            if (ground) {
                sinceFloor = body->grounded() ? 0 : sinceFloor + tick;
                if (sinceFloor > .08f) {
                    velocity.y = 0;
                    highest = feet.y;
                    enter(State::Air);
                }
            } else {
                highest = std::max(highest, feet.y);
                if (velocity.y > 0 && moved.y < velocity.y * .3f)
                    velocity.y = 0; // Hit something overhead.
                if (body->grounded() && velocity.y <= 0) {
                    landing = -velocity.y;
                    signals.push_back(landing > 9 ? "land hard" : "land");
                    sinceFloor = 0;
                    enter(highest - feet.y > 9 ? State::Dead : State::Ground);
                    return;
                }
                grab(in);
            }
            if (feet.y < layout::top - 27 || (highest - feet.y > 15 && state == State::Air))
                die();
        } else if (state == State::Hang) {
            hang(in);
        } else if (state == State::Leap) {
            float t = std::min(1.f, stateTime / .42f), s = ease(t);
            place(mix(from, to, s) + Vec3{0, .25f * std::sin(t * pi), 0} + ledges[ledge].out * (.18f * std::sin(t * pi)));
            face(-ledges[ledge].out, 16);
            if (t >= 1) {
                signals.push_back("grab");
                enter(State::Hang);
            }
        } else if (state == State::Mantle) {
            float t = stateTime / 1.05f;
            place(mix(from, {from.x, to.y, from.z}, ease(t / .62f)) + flat(to - from) * ease((t - .5f) / .5f));
            if (t >= 1) {
                place(to);
                sinceFloor = 0;
                velocity = {};
                enter(State::Ground);
            }
        } else if (state == State::Use) {
            Vec3 p = usedMirror >= 0 ? mirrors[usedMirror].position : layout::journal;
            velocity = {};
            face(flat(p - feet), 12);
            if (stateTime > (usedMirror >= 0 ? .75f : 1.6f))
                enter(State::Ground);
        }
    }
    void grab(Input in) {
        if (velocity.y > 3.2f)
            return;
        float hands = feet.y + layout::reachUp;
        for (int i = 0; i < int(ledges.size()); i++) {
            auto& l = ledges[i];
            Vec3 g = l.nearest(feet), d = flat(g - feet);
            bool towards = dot(heading(yaw), -l.out) > .35f || dot(in.move, -l.out) > .35f;
            if ((i == lastLedge && regrab > 0) || !towards || dot(d, -l.out) < -.1f || length(d) > .85f)
                continue;
            if (hands > g.y - .32f && hands < g.y + .3f) {
                hold(i, feet);
                from = feet;
                to = hangFeet(l, grip);
                signals.push_back("grab");
                enter(State::Hang);
                return;
            }
        }
    }
    void hang(Input in) {
        auto& l = ledges[ledge];
        Vec3 along = unit(l.b - l.a);
        face(-l.out, 14);
        shimmy = mix(shimmy, dot(in.move, along) * 1.25f, approach(12, tick));
        grip = l.nearest(grip + along * (shimmy * tick));
        // Settle quickly after a grab, then follow the hands.
        place(mix(feet, hangFeet(l, grip), approach(18, tick)));
        if (in.drop) {
            lastLedge = ledge;
            regrab = .45f;
            highest = feet.y;
            velocity = l.out * .8f;
            signals.push_back("jump");
            return enter(State::Air);
        }
        float up = dot(in.move, -l.out), side = dot(in.move, along);
        if (stateTime < .22f || !(in.jump || up > .6f))
            return;
        // The best hold above, or to the side when leaning that way.
        int best = -1;
        float cost = 1e9f;
        for (int i = 0; i < int(ledges.size()); i++) {
            if (i == ledge || dot(ledges[i].out, l.out) < .7f)
                continue;
            Vec3 d = ledges[i].nearest(grip) - grip;
            float across = dot(d, along), rise = d.y;
            bool above = rise > .4f && rise < 2.55f && std::abs(across) < .9f;
            bool beside = in.jump && std::abs(side) > .4f && across * side > .1f && std::abs(across) < 3.3f && rise > -1.3f && rise < 1.5f;
            if (length(flat(d) - along * across) > .8f || !(std::abs(side) > .4f && in.jump ? beside || above : above))
                continue;
            float c = length(d) - (beside ? 3 : 0);
            if (c < cost)
                cost = c, best = i;
        }
        if (best >= 0)
            return leap(best, grip);
        if (l.top) {
            from = feet;
            to = grip - l.out * .62f;
            signals.push_back("effort");
            enter(State::Mantle);
        }
    }
    void use(int what) {
        usedMirror = what < 3 ? what : -1;
        enter(State::Use);
        if (what < 3) {
            mirrors[what].step = (mirrors[what].step + 1) % 8;
            signals.push_back("turn");
        } else {
            read = true;
            signals.push_back("page");
            say("Tove", "Aksel's notes. \"The Keepers carried no fuel up here. They carried mirrors.\"", 6);
            say("Tove", "\"Send the sun from glass to glass, and the door will know you.\"", 5);
        }
    }
    void die() {
        if (state == State::Dead)
            return;
        deaths++;
        signals.push_back("fall");
        enter(State::Dead);
    }
    void respawn() {
        place(checkpoint);
        velocity = {};
        yaw = 0;
        ledge = -1;
        if (checkpoint.z < layout::bridgeEnd) { // The bridge is whole again.
            collapse = -1;
            for (int i = 0; i < layout::planks; i++) {
                planks[i].falling = -1;
                physics->enable(firstPlank + i, true);
            }
        }
        black = 1;
        sinceFloor = 0;
        enter(State::Ground);
    }
    void bridgeStep() {
        bool on = state == State::Ground && std::abs(feet.x) < 1.5f && feet.y > layout::top - .5f;
        if (collapse < 0 && on && feet.z > layout::bridge + 7.5f && feet.z < layout::bridgeEnd) {
            collapse = 0;
            signals.push_back("crack");
            queue.clear(); // This cannot wait.
            spoken = Spoken{"Tove", "No. No, no, no!", 2};
        }
        if (collapse < 0)
            return;
        collapse += tick;
        for (int i = 0; i < layout::planks; i++) {
            // From behind, faster than a walk. The last two go early: the end needs a jump.
            float when = i >= layout::planks - 2 ? 1.1f + .15f * (layout::planks - i) : .35f + .3f * i;
            if (planks[i].falling >= 0)
                planks[i].falling += tick;
            else if (collapse >= when) {
                planks[i].falling = 0;
                physics->enable(firstPlank + i, false);
                signals.push_back("plank");
            }
        }
    }
    // Follows the light from the lens. Mirrors reflect on their front side.
    void trace() {
        beam = {layout::emitter};
        Vec3 p = layout::emitter, d{1, 0, 0};
        int last = -1;
        sealLit = false;
        for (int bounce = 0; bounce < 6; bounce++) {
            int hit = -1;
            float nearest = 60;
            for (int i = 0; i < 3; i++) {
                Vec3 to = mirrors[i].position - p;
                float along = dot(to, d);
                if (i != last && along > .1f && along < nearest && length(to - d * along) < .3f)
                    nearest = along, hit = i;
            }
            // Stone, or the seal on the door.
            if (auto s = physics->raycast(p + d * .7f, d, 60); s && s->distance + .7f < nearest)
                nearest = s->distance + .7f, hit = -1;
            Vec3 end = p + d * nearest;
            beam.push_back(end);
            if (hit < 0) {
                sealLit = door > 0 || length(end - layout::seal) < .7f;
                return;
            }
            Vec3 n = mirrors[hit].normal();
            if (dot(n, d) > -.05f)
                return; // The back or the edge.
            d = unit(d - n * (2 * dot(n, d)));
            p = mirrors[hit].position;
            last = hit;
        }
    }
    void puzzleStep() {
        bool turning = false;
        for (auto& m : mirrors) {
            float left = wrap(m.step * pi / 4 - m.angle);
            turning |= std::abs(left) > 1e-3f;
            m.angle = wrap(m.angle + std::clamp(left, -1.3f * tick, 1.3f * tick));
        }
        if (door <= 0)
            trace();
        sealTime = sealLit && !turning ? sealTime + tick : 0;
        if (sealTime > .9f && door <= 0) {
            door = 1e-4f;
            signals.push_back("door");
            say("Tove", "And the door knows me.", 3);
        }
        if (door > 0 && door < 1) {
            door = std::min(1.f, door + tick / 4);
            physics->place(doorBody, doorCenter());
        }
    }
    void say(const std::string& who, const std::string& text, float seconds) { queue.push_back({who, text, seconds}); }
    bool once(const std::string& key) { return told.insert(key).second; }
    void storyStep() {
        auto reached = [&](float z, Vec3 at) {
            if (feet.z > z && state == State::Ground && checkpoint.z < at.z)
                checkpoint = at;
        };
        if (feet.y > layout::top - .5f) {
            reached(27, {2, layout::top, 27.5f});
            reached(38, {0, layout::top, 38.5f});
            reached(64.4f, {0, layout::top, 66.5f});
        } else
            reached(17, {0, 0, 18});
        objective = feet.y < 6.5f && feet.z < 27 ? "Climb to the ruin" : feet.z < 40 ? "Find a way across" : feet.z < 64 && collapse >= 0 ? "Run!"
                    : feet.z < 64 ? "Cross the bridge" : door <= 0 ? "Open the Keepers' door" : "Enter the hall";
        if (feet.z > 9 && once("gap"))
            say("Tove", "The path is gone. I can clear that with a run.", 3.2f);
        if (feet.z > 21 && once("wall"))
            say("Tove", "Handholds. Cut by someone who meant them to be used.", 3.6f);
        if (feet.y > 6.5f && once("top"))
            say("Juno", "I can see you from the boat. Please look down less than I do.", 3.8f);
        if (feet.z > 38.5f && feet.y > 6 && once("bridge"))
            say("Tove", "Two hundred years of salt. It only has to hold once.", 3.6f);
        if (feet.z > 65 && once("court")) {
            say("Juno", "Tove! What was that noise?", 2.2f);
            say("Tove", "The way back.", 2);
            say("Tove", "A lens that still catches the sun. So where does the light go?", 4);
        }
        if (!spoken && !queue.empty()) {
            spoken = queue.front();
            queue.pop_front();
        }
        if (door >= 1 && feet.z > 95.3f) {
            phase = Phase::Finale;
            sceneTime = 0;
            spoken.reset();
            queue.clear();
            signals.push_back("finale");
        }
    }
    void advance(const Sequence& s, float dt) {
        float before = sceneTime > 0 ? sceneTime : -1;
        sceneTime += dt;
        for (auto& e : s.events(before, sceneTime)) {
            if (e.starts_with("light"))
                braziers = e[5] - '0';
            stranger |= e == "stranger";
            title |= e == "title";
            signals.push_back(e);
        }
        auto frame = s.sample(sceneTime);
        black = frame.black;
        spoken.reset();
        if (frame.line)
            spoken = Spoken{frame.line->speaker, frame.line->text, 1};
        if (auto a = frame.actors.find("tove"); a != frame.actors.end()) {
            distance += length(a->second.position - feet);
            place(a->second.position);
            yaw = a->second.yaw;
        }
        if (sceneTime >= s.length() - 1e-4f) {
            phase = phase == Phase::Arrival ? Phase::Play : Phase::End;
            spoken.reset();
            enter(State::Ground);
        }
    }
};

// Plays the section with the same input a person has. For checks and unattended screenshots.
struct Bot {
    int stage = 0;
    float wait = 0;
    Input next(const World& w) {
        Input in;
        wait -= tick;
        auto go = [&](Vec3 p, float close = .35f) {
            Vec3 d = flat(p - w.feet);
            in.move = unit(d) * std::min(1.f, length(d) * 2);
            in.walk = length(d) < .8f;
            return length(d) < close;
        };
        auto press = [&](bool& key, float pause = .3f) {
            if (wait <= 0)
                key = true, wait = pause;
        };
        if (w.state == State::Dead)
            stage = 0;
        const Vec3 north{0, 0, 1};
        if (w.phase != Phase::Play || w.state == State::Dead)
            return in;
        if (w.state == State::Hang) {
            // Up the wall: first hold, second, across to the third, the top.
            if (w.ledge == 1)
                in.move = w.grip.x > -2 ? Vec3{-1, 0, 0} : north;
            else if (w.ledge == 2) {
                in.move = {1, 0, 0};
                if (w.grip.x > -1.65f)
                    press(in.jump);
            } else
                in.move = north;
            return in;
        }
        if (w.state != State::Ground) {
            in.move = w.state == State::Air ? heading(w.yaw) : Vec3{};
            return in;
        }
        Vec3 p = w.feet;
        if (p.z < 16) { // The gap.
            in.move = unit(Vec3{-p.x, 0, 4});
            in.jump = p.z > 13.5f;
        } else if (p.y < 6) { // The wall.
            if (go({-2, 0, 25.3f}, .3f) || p.z > 25.2f) {
                in.move = north;
                press(in.jump, 1);
            }
        } else if (!w.read && p.z < 38) {
            if (go(layout::journal + Vec3{0, 0, -1.1f}, .5f))
                press(in.use);
        } else if (p.z < 39.5f) {
            go({0, 0, 39.8f}, .2f);
        } else if (p.z < 64) { // The bridge.
            in.move = unit(Vec3{-p.x, 0, 3});
            in.jump = p.z > 59.4f;
        } else if (w.door <= 0) {
            // Which way each mirror must face to pass the light on.
            const int wanted[] = {7, 5, 1};
            int m = stage;
            while (m < 3 && w.mirrors[m].step == wanted[m])
                m++;
            stage = std::min(m, 3);
            if (m < 3) {
                Vec3 at = w.mirrors[m].position;
                if (p.z < 66)
                    go({0, 0, 67});
                else if (go(at + Vec3{at.x > 1 ? -1.2f : 1.2f, 0, 0}, .4f))
                    press(in.use, 1);
            }
        } else if (p.z < 86.8f) { // Round the last mirror.
            go({2, 0, 88});
        } else if (w.door >= 1)
            go({0, 0, 99});
        return in;
    }
};
} // namespace ember
