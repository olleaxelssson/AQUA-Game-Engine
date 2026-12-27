#pragma once
// The rules of a time trial: a level with an object that has the role Player. Components has one while such a level plays.
#include "component.hpp"
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace engine {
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
    std::vector<size_t> sweepers;
    std::set<size_t> taken; // Pickups, shields and boosts that are gone.
    float shieldLeft = 0, boostLeft = 0, multiplier = 1, grace = 0, noticeLeft = 0;
    std::string notice;
    unsigned events = 0; // Rises with each notice.
    struct SavePoint {
        size_t index = SIZE_MAX;
        Vec3 spawn{};
        std::set<size_t> taken;
        unsigned cores = 0;
        float shield = 0, speed = 0, gain = 1;
    } checkpoint;
    bool saves = false; // It came to a checkpoint in this step. For the program, which keeps the level and a copy of this.
    static bool in(const Level& level) { return std::ranges::any_of(level.objects, [](auto& o) { return o.role == GameRole::Player; }); }
    void announce(std::string text) {
        notice = std::move(text);
        noticeLeft = 1.1f;
        ++events;
    }
    void capture(Vec3 p) {
        auto& save = checkpoint;
        save.spawn = p;
        save.taken = taken;
        save.cores = collected;
        save.shield = shieldLeft;
        save.speed = boostLeft;
        save.gain = multiplier;
        saves = true;
    }
    bool canResume() const { return checkpoint.index != SIZE_MAX && state == State::Crashed; }
    bool resume(const Level& level, Physics& world) {
        auto& save = checkpoint;
        if (!canResume())
            return false;
        taken = save.taken;
        world.pose(player, {save.spawn, world.pose(player).rotation, {}, {}});
        elapsed += level.objects[save.index].penalty;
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
    explicit Course(const Level& scene) {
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
    // Before the step of the physics.
    void drive(const Level& level, Physics& world, float x, float z, float dt) {
        if (x || z)
            state = State::Running;
        if (state == State::Running)
            elapsed += dt;
        for (auto t : {&shieldLeft, &boostLeft, &grace, &noticeLeft})
            *t = std::max(0.f, *t - dt);
        flash = std::max(0.f, flash - dt);
        auto v = world.velocity(player);
        float speed =
            (boostLeft > 0 ? multiplier : 1) * level.objects[player].driveSpeed / std::max(1.f, std::hypot(x, z));
        float gain = std::min(1.f, dt * level.objects[player].response) * level.objects[player].mass;
        world.impulse(player, {(x * speed - v.x) * gain, 0, (z * speed - v.z) * gain});
        for (auto i : sweepers)
            world.moveSensor(i, sweepPosition(level.objects[i], elapsed), dt);
    }
    // After it, for each contact. Then after().
    void contact(const Level& level, const Physics::Contact& e) {
        if (!e.trigger || over() || (e.a != player && e.b != player))
            return;
        const auto other = e.a == player ? e.b : e.a;
        auto& o = level.objects[other];
        const bool there = o.visible && !taken.contains(other);
        if ((o.role == GameRole::Hazard || o.role == GameRole::Sweeper) && e.begin && grace <= 0) {
            if (shieldLeft > 0) {
                shieldLeft = 0;
                grace = .55f;
                announce("SHIELD BLOCKED A HIT");
            } else
                state = State::Crashed;
        }
        if (e.begin && there && o.role == GameRole::Shield) {
            shieldLeft = o.duration;
            taken.insert(other);
            announce("SHIELD ONLINE");
        }
        if (e.begin && there && o.role == GameRole::Boost) {
            boostLeft = o.duration;
            multiplier = o.boost;
            taken.insert(other);
            announce("SPEED BOOST");
        }
        if (e.begin && o.role == GameRole::Checkpoint) {
            if (checkpoint.index == SIZE_MAX ||
                o.transform.position.z > level.objects[checkpoint.index].transform.position.z) {
                checkpoint.index = other, reached = true;
                announce("CHECKPOINT SAVED");
            }
        }
        if (o.role == GameRole::Pickup && e.begin && there) {
            ++collected;
            taken.insert(other);
            flash = .45f;
        }
        if (o.role == GameRole::Finish)
            atFinish = e.begin;
    }
    void after(Vec3 p) {
        if (std::exchange(reached, false))
            capture(p);
        check(p.y);
    }
    void check(float y) {
        if (y < floor)
            state = State::Crashed;
        if (!over() && atFinish && collected == total)
            state = State::Finished;
    }
    void pose(const Level& level, std::vector<Matrix>& poses) const { // For the picture: pickups and shields turn in the air.
        for (size_t i = 0; i < std::min(poses.size(), level.objects.size()); ++i)
            if (auto& o = level.objects[i]; o.role == GameRole::Pickup || o.role == GameRole::Shield) {
                auto t = o.transform;
                t.rotation.y += elapsed * 2, t.position.y += .12f * std::sin(elapsed * 4);
                poses[i] = t.matrix();
            }
    }
    Components::Tint shine() const { // Of the player.
        return shieldLeft > 0 ? Components::Tint{{.013f, .2f, 1}, 0, 3} : Components::Tint{{.04f, 1, .17f}, 0, 2};
    }

  private:
    bool reached = false;
};
} // namespace engine
