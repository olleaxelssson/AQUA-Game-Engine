#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float low, high;
    std::minstd_rand random{std::random_device{}()};
    explicit Code(const Component& c) : low(c.values.at("low")), high(c.values.at("high")) {}
    float any(float low, float high) {
        return low + (high - low) * float(random() % 10001) / 10000;
    }
    void start() override { world->resize(self, world->object(self).transform.scale * any(low, high)); }
};
Script script({"RandomSizeComponent",
               "Has another size each time that play starts, so that copies do not look the same",
               {{"low", .8f, .01f, 100, false, "Times its size, at the least"},
                {"high", 1.3f, .01f, 100, false, "Times its size, at the most"}},
               ComponentType::Needs::Still,
               makeBehaviour<Code>});
}
