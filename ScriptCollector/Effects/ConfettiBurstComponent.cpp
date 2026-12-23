#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float speed;
    int count, channel;
    Particles paper;
    std::vector<float> ages;
    std::minstd_rand random{std::random_device{}()};
    bool was = false;
    explicit Code(const Component& c) : speed(c.values.at("speed")), count(int(c.values.at("count"))), channel(int(c.values.at("channel"))) {}
    float any(float low, float high) {
        return low + (high - low) * float(random() % 10001) / 10000;
    }
    void sound() {
        if (!world->object(self).sound.file.empty())
            world->play(self);
    }
    bool went() {
        const bool now = world->on(channel);
        return now != std::exchange(was, now) && now;
    }
    void update(float dt) override {
        if (went()) {
            static const Color colors[]{{.95f, .3f, .35f}, {.98f, .8f, .25f}, {.35f, .8f, .5f}, {.35f, .6f, .98f}, {.8f, .45f, .95f}};
            for (int i = 0; i < count && paper.all.size() < 4000; i++)
                paper.all.push_back({world->position(self), (Vec3{any(-.6f, .6f), 1, any(-.6f, .6f)}) * any(speed * .4f, speed), colors[size_t(any(0, 4.99f))], 1, any(.06f, .13f), any(0, 6)}), ages.push_back(0);
            sound();
        }
        for (size_t i = 0; i < paper.all.size();) {
            auto& p = paper.all[i];
            p.velocity = p.velocity * (1 - approach(1.6f, dt)) + Vec3{std::sin(ages[i] * 5 + p.angle) * 2, -4, std::cos(ages[i] * 4 + p.angle) * 2} * dt;
            p.position += p.velocity * dt, p.angle += dt * 6, p.opacity = std::min(1.f, 5 - ages[i]);
            if ((ages[i] += dt) < 5) {
                i++;
                continue;
            }
            p = paper.all.back(), paper.all.pop_back(), ages[i] = ages.back(), ages.pop_back();
        }
    }
    const Particles* particles() override { return &paper; }
};
Script script({"ConfettiBurstComponent",
               "Colored paper flies up and falls down when a channel goes on: a win, a birthday or a goal",
               {{"count", 150, 1, 2000, true, "How many pieces"},
                {"speed", 7, .1f, 100, false, "Meters per second"},
                {"channel", 1, 1, 64, true, "When this channel goes on"}},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
}
