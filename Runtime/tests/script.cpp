#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float height, seconds, time = 0;
    Vec3 home;
    explicit Code(const Component& c) : height(c.values.at("height")), seconds(c.values.at("seconds")) {}
    void start() override {
        home = world->object(self).transform.position;
    }
    void update(float dt) override {
        time += dt;
        float up = height * std::sin(time / seconds * 2 * pi);
        world->move(self, home + Vec3{0, up, 0}, world->object(self).transform.rotation);
    }
    void touch(size_t other, bool began) override {}
    void inspect(Values& v) override { v("time", time), v("home", home); }
};
Script script({"Sample",
               "Goes up and down",
               {{"height", .5f, -100, 100, false, "Meters up and down from the start"},
                {"seconds", 2, .1f, 600, false, "The time for one round"}},
               ComponentType::Needs::Still,
               makeBehaviour<Code>});
}
