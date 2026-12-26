#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float speed, jump, seconds, back, time = -1;
    explicit Code(const Component& c) : speed(c.values.at("speed")), jump(c.values.at("jump")), seconds(c.values.at("seconds")), back(c.values.at("back")) {}
    void start() override {
        if (world->plane() != Plane::None)
            throw std::runtime_error("it is for 3D levels");
    }
    void touch(size_t other, bool begin) override {
        if (other != player || !begin || time >= 0)
            return;
        time = 0;
        if (!world->object(self).sound.file.empty())
            world->play(self);
    }
    void update(float dt) override {
        if (time < 0)
            return;
        if (time == 0)
            world->show(self, false);
        time += dt;
        if (time <= seconds)
            world->boost({speed, speed, jump, 1});
        else if (back > 0 && time > seconds + back)
            world->show(self, true), time = -1;
    }
    std::vector<float> save() const override { return {time}; }
    void inspect(Values& v) override { v("time", time); }
    void load(const std::vector<float>& v) override { time = v.at(0); }
};
Script script({"SpeedBoostComponent",
               "The player who takes it runs faster and jumps higher for some seconds. Give it a trigger",
               {{"speed", 1.6f, .1f, 20, false, "Times faster"},
                {"jump", 1.5f, .1f, 20, false, "Times higher"},
                {"seconds", 5, .1f, 3600, false, "How long it works"},
                {"back", 5, 0, 3600, false, "Seconds after that until it is here again. 0: never"}},
               ComponentType::Needs::Solid,
               makeBehaviour<Code>});
}
