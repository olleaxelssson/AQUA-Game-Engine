#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float height = .5f, seconds = 2, time = 0;
    Vec3 home;
    void inspect(Values& v) override {
        v("height", height, -100, 100, "Meters up and down from the start");
        v("seconds", seconds, .1f, 600, "The time for one round");
        v("time", time);
        v("home", home);
    }
    void start() override {
        home = world->object(self).transform.position;
    }
    void update(float dt) override {
        time += dt;
        float up = height * std::sin(time / seconds * 2 * pi);
        world->move(self, home + Vec3{0, up, 0}, world->object(self).transform.rotation);
    }
    void touch(size_t other, bool began) override {}
};
Script script(scriptOf<Code>("Sample", "Goes up and down", ComponentType::Needs::Still));
}
