#pragma once
#include "studio.hpp"
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace engine {
// Fixed-tick game state. Keep collected objects out of the authored level.
struct Course {
    enum class State { Ready, Running, Crashed, Finished };
    State state = State::Ready;
    size_t player = SIZE_MAX;
    unsigned total = 0, collected = 0;
    float elapsed = 0, flash = 0, floor = 0;
    bool atFinish = false;
    Level display;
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
        flash = std::max(0.f, flash - dt);
        auto v = world.velocity(player);
        float speed = display.objects[player].driveSpeed / std::max(1.f, std::hypot(x, z));
        float gain = std::min(1.f, dt * display.objects[player].response) * display.objects[player].mass;
        world.impulse(player, {(x * speed - v.x) * gain, 0, (z * speed - v.z) * gain});
    }
    void contact(const Physics::Contact& e) {
        if (!e.trigger || over() || (e.a != player && e.b != player))
            return;
        auto& o = display.objects[e.a == player ? e.b : e.a];
        if (o.role == GameRole::Hazard && e.begin)
            state = State::Crashed;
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
