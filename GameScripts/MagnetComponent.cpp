#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float reach, speed;
    explicit Code(const Component& c) : reach(c.values.at("reach")), speed(c.values.at("speed")) {}
    void start() override {
        if (world->object(self).parent >= 0)
            throw std::runtime_error("it must have no parent");
    }
    void update(float dt) override {
        if (!world->walker())
            return;
        auto& t = world->object(self).transform;
        const auto way = world->middle() - t.position;
        if (const float far = length(way); far < reach && far > .01f)
            world->move(self, t.position + way * std::min(1.f, speed * dt / far), t.rotation);
    }
};
Script script({"MagnetComponent",
               "Flies to the player who comes near. Add CollectibleComponent, and coins come by themselves",
               {{"reach", 4, .1f, 1000, false, "Meters from the player"},
                {"speed", 8, .1f, 1000, false, "Meters per second"}},
               ComponentType::Needs::Still,
               makeBehaviour<Code>});
}
