#pragma once
#include <engine/studio.hpp>
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace engine {
// Fixed-tick game state. Keep collected objects out of the authored level.
inline Vec3 sweepPosition(const Object& o, float seconds) {
    Vec3 p = o.transform.position;
    p.x += o.travel * std::sin(6.2831853f * (seconds / o.period + o.phase));
    return p;
}
struct Course {
    enum class State { Ready, Running, Crashed, Finished };
    State state = State::Ready;
    size_t player = SIZE_MAX;
    unsigned total = 0, collected = 0;
    float elapsed = 0, flash = 0, floor = 0;
    bool atFinish = false;
    Level display;
    std::vector<size_t> sweepers;
    float shieldLeft = 0, boostLeft = 0, multiplier = 1, grace = 0, noticeLeft = 0;
    std::string notice;
    unsigned events = 0;
    struct SavePoint {
        size_t index = SIZE_MAX;
        Vec3 spawn{};
        std::vector<bool> visible;
        unsigned cores = 0;
        float shield = 0, speed = 0, gain = 1;
    } checkpoint;
    void announce(std::string text) {
        notice = std::move(text);
        noticeLeft = 1.1f;
        ++events;
    }
    void capture(Vec3 p) {
        auto& save = checkpoint;
        save.spawn = p;
        save.visible.clear();
        for (auto& o : display.objects)
            save.visible.push_back(o.visible);
        save.cores = collected;
        save.shield = shieldLeft;
        save.speed = boostLeft;
        save.gain = multiplier;
    }
    bool resume() {
        auto& save = checkpoint;
        if (save.index == SIZE_MAX || state != State::Crashed || save.visible.empty())
            return false;
        for (size_t i = 0; i < display.objects.size(); ++i)
            display.objects[i].visible = save.visible[i];
        display.objects[player].transform.position = save.spawn;
        elapsed += display.objects[save.index].penalty;
        collected = save.cores;
        shieldLeft = save.shield;
        boostLeft = save.speed;
        multiplier = save.gain;
        flash = 0;
        grace = .65f;
        atFinish = false;
        state = State::Running;
        announce("CHECKPOINT RESTORED");
        return true;
    }
    void step(Physics& world, float x, float z, float dt) {
        drive(world, x, z, dt);
        for (auto i : sweepers)
            world.moveSensor(i, sweepPosition(display.objects[i], elapsed), dt);
        world.step(dt);
        auto old = checkpoint.index;
        for (auto& event : world.contacts())
            contact(event);
        auto p = world.position(player);
        if (old != checkpoint.index)
            capture(p);
        check(p.y);
    }
    explicit Course(const Level& scene) : display(scene) {
        int goals = 0;
        for (size_t i = 0; i < scene.objects.size(); ++i) {
            const auto& o = scene.objects[i];
            if (o.role == GameRole::None)
                continue;
            if (o.role == GameRole::Player) {
                if (player != SIZE_MAX || o.body != Body::Dynamic)
                    throw std::runtime_error("Use exactly one dynamic player");
                player = i;
                floor = o.transform.position.y - 5;
            } else {
                if (!o.trigger || o.body != Body::Fixed)
                    throw std::runtime_error("Game targets need a static trigger: " + o.name);
                if (o.role == GameRole::Pickup && !o.visible)
                    throw std::runtime_error("Make this pickup visible: " + o.name);
                if (o.role == GameRole::Sweeper)
                    sweepers.push_back(i);
                total += o.role == GameRole::Pickup;
                goals += o.role == GameRole::Finish;
            }
        }
        if (player == SIZE_MAX || !goals)
            throw std::runtime_error("Assign one Player and a Finish in the Inspector");
    }
    bool over() const { return state == State::Crashed || state == State::Finished; }
    void drive(Physics& world, float x, float z, float dt) {
        if (x || z)
            state = State::Running;
        if (state == State::Running)
            elapsed += dt;
        for (auto t : {&shieldLeft, &boostLeft, &grace, &noticeLeft})
            *t = std::max(0.f, *t - dt);
        flash = std::max(0.f, flash - dt);
        auto v = world.velocity(player);
        float speed =
            (boostLeft > 0 ? multiplier : 1) * display.objects[player].driveSpeed / std::max(1.f, std::hypot(x, z));
        float gain = std::min(1.f, dt * display.objects[player].response) * display.objects[player].mass;
        world.impulse(player, {(x * speed - v.x) * gain, 0, (z * speed - v.z) * gain});
    }
    void contact(const Physics::Contact& e) {
        if (!e.trigger || over() || (e.a != player && e.b != player))
            return;
        auto& o = display.objects[e.a == player ? e.b : e.a];
        if ((o.role == GameRole::Hazard || o.role == GameRole::Sweeper) && e.begin && grace <= 0) {
            if (shieldLeft > 0) {
                shieldLeft = 0;
                grace = .55f;
                announce("SHIELD BLOCKED A HIT");
            } else
                state = State::Crashed;
        }
        if (e.begin && o.visible && o.role == GameRole::Shield) {
            shieldLeft = o.duration;
            o.visible = false;
            announce("SHIELD ONLINE");
        }
        if (e.begin && o.visible && o.role == GameRole::Boost) {
            boostLeft = o.duration;
            multiplier = o.boost;
            o.visible = false;
            announce("SPEED BOOST");
        }
        if (e.begin && o.role == GameRole::Checkpoint) {
            auto index = e.a == player ? e.b : e.a;
            if (checkpoint.index == SIZE_MAX ||
                o.transform.position.z > display.objects[checkpoint.index].transform.position.z) {
                checkpoint.index = index;
                announce("CHECKPOINT SAVED");
            }
        }
        if (o.role == GameRole::Pickup && e.begin && o.visible) {
            ++collected;
            o.visible = false;
            flash = .45f;
        }
        if (o.role == GameRole::Finish)
            atFinish = e.begin;
    }
    void check(float y) {
        if (y < floor)
            state = State::Crashed;
        if (!over() && atFinish && collected == total)
            state = State::Finished;
    }
};
} // namespace engine
