#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float x, y, z, smooth;
    std::optional<Vec3> last;
    explicit Code(const Component& c) : x(c.values.at("x")), y(c.values.at("y")), z(c.values.at("z")), smooth(c.values.at("smooth")) {}
    void start() override {
        if (world->object(self).parent >= 0)
            throw std::runtime_error("it must have no parent");
        if (world->plane() != Plane::None)
            throw std::runtime_error("it is for 3D levels");
    }
    void update(float dt) override {
        if (!world->walker())
            return;
        const auto ahead = world->aim(), right = unit(Vec3{ahead.z, 0, -ahead.x}, {1, 0, 0}), up = cross(ahead, right);
        const auto turn = right * x + up * y + ahead * z;
        last = last && smooth > 0 ? mix(*last, turn, approach(1 / smooth, dt)) : turn;
        world->move(self, world->walker()->feet() + Vec3{0, world->walker()->height() - .15f, 0} + *last, {std::asin(std::clamp(ahead.y, -1.f, 1.f)), -yawOf(ahead), 0});
    }
};
Script script({"AttachToPlayerComponent",
               "Goes with the player and turns with the view: a lamp, a tool, a hat or a shield",
               {{"x", .35f, -100, 100, false, "Meters to the right"},
                {"y", -.3f, -100, 100, false, "Meters over the eyes"},
                {"z", .7f, -100, 100, false, "Meters ahead"},
                {"smooth", .03f, 0, 10, false, "Seconds that it comes behind"}},
               ComponentType::Needs::Still,
               makeBehaviour<Code>});
}
