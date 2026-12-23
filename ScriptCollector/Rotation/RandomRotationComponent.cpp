#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float tilt;
    std::minstd_rand random{std::random_device{}()};
    explicit Code(const Component& c) : tilt(c.values.at("tilt")) {}
    float any(float low, float high) {
        return low + (high - low) * float(random() % 10001) / 10000;
    }
    void start() override {
        auto t = world->object(self).transform;
        const float lean = tilt * pi / 180;
        t.rotation = t.rotation + Vec3{any(-lean, lean), world->plane() == Plane::None ? any(-pi, pi) : 0, world->plane() == Plane::None ? any(-lean, lean) : any(-pi, pi)};
        world->move(self, t.position, t.rotation);
    }
};
Script script({"RandomRotationComponent",
               "Has another turn each time that play starts, so that copies do not look the same",
               {{"tilt", 0, 0, 180, false, "Degrees that it can also lean"}},
               ComponentType::Needs::Still,
               makeBehaviour<Code>});
}
