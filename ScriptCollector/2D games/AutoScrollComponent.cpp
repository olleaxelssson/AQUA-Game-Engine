#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float speed, up, size;
    int channel;
    bool pushes;
    FlatView view;
    explicit Code(const Component& c)
        : speed(c.values.at("speed")), up(c.values.at("up")), size(c.values.at("size")), channel(int(c.values.at("channel"))), pushes(c.values.at("pushes") > 0) {}
    bool on() const { return !channel || world->on(channel); }
    void start() override {
        if (world->plane() == Plane::None)
            throw std::runtime_error("it is for 2D levels");
        view.at = world->position(self), view.size = size;
        world->look(view);
    }
    void update(float dt) override {
        if (on())
            view.at += Vec3{speed, up, 0} * dt;
        world->look(view);
        if (!world->walker() || !on())
            return;
        const float edge = view.at.x - size * 8 / 9 + .5f, x = world->walker()->feet().x;
        if (x >= edge)
            return;
        if (pushes)
            world->carry({std::max(speed, 0.f) + (edge - x) * 4, 0, 0});
        else if (x < edge - 1.5f)
            view.at = world->position(self), world->sendBack();
    }
    std::vector<float> save() const override { return {view.at.x, view.at.y}; }
    void load(const std::vector<float>& v) override { view.at.x = v.at(0), view.at.y = v.at(1), world->look(view); }
};
Script script({"AutoScrollComponent",
               "The view goes on by itself and the player must keep up. Use it in place of a Camera2D",
               {{"speed", 2, -100, 100, false, "Meters per second along x"},
                {"up", 0, -100, 100, false, "Meters per second along y"},
                {"size", 12, 1, 500, false, "Meters from the lower to the upper edge"},
                {"pushes", 1, 0, 1, true, "The left edge pushes the player along. Else the player goes back to the start"},
                {"channel", 0, 0, 64, true, "Only while this channel is on. 0: always"}},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
}
