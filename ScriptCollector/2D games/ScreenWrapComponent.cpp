#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float edge;
    bool up;
    explicit Code(const Component& c) : edge(c.values.at("edge")), up(c.values.at("up") > 0) {}
    void start() override {
        if (world->object(self).parent >= 0)
            throw std::runtime_error("it must have no parent");
        if (world->plane() == Plane::None)
            throw std::runtime_error("it is for 2D levels");
    }
    void update(float) override {
        const auto& view = world->look();
        const auto middle = view.centre(16 / 9.f);
        const float wide = view.size * 8 / 9 + edge, high = view.size / 2 + edge;
        auto t = world->object(self).transform;
        const auto before = t.position;
        if (std::abs(t.position.x - middle.x) > wide)
            t.position.x = middle.x + (t.position.x > middle.x ? -wide : wide);
        if (up && std::abs(t.position.y - middle.y) > high)
            t.position.y = middle.y + (t.position.y > middle.y ? -high : high);
        if (t.position.x != before.x || t.position.y != before.y)
            world->move(self, t.position, t.rotation);
    }
};
Script script({"ScreenWrapComponent",
               "Leaves the picture at one side and comes in at the other: a ship among stones, a ghost or a snake",
               {{"edge", .5f, 0, 100, false, "Meters outside the picture before it comes in again"},
                {"up", 1, 0, 1, true, "Also above and below"}},
               ComponentType::Needs::Still,
               makeBehaviour<Code>});
}
