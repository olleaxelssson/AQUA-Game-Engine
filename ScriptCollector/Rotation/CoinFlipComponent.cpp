#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float height, seconds, every;
    int turns;
    float time = 0;
    Transform home;
    explicit Code(const Component& c) : height(c.values.at("height")), seconds(c.values.at("seconds")), every(c.values.at("every")), turns(int(c.values.at("turns"))) {}
    void start() override { home = world->object(self).transform; }
    void update(float dt) override {
        time = std::fmod(time + dt, std::max(every, seconds));
        const float part = std::min(1.f, time / seconds);
        world->move(self, home.position + Vec3{0, height * 4 * part * (1 - part), 0}, home.rotation + Vec3{part * float(turns) * 2 * pi, 0, 0});
    }
    std::vector<float> save() const override { return {time}; }
    void load(const std::vector<float>& v) override { time = v.at(0); }
};
Script script({"CoinFlipComponent",
               "Jumps up and turns over some times, like a coin that is thrown",
               {{"height", 1.5f, 0, 100, false, "Meters up"},
                {"turns", 3, 1, 100, true, "Whole turns in the air"},
                {"seconds", .8f, .05f, 60, false, "For one flip"},
                {"every", 3, .05f, 600, false, "Seconds between two"}},
               ComponentType::Needs::Still,
               makeBehaviour<Code>});
}
