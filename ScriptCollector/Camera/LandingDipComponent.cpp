#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float amount, seconds;
    float air = 0, strength = 0, part = 1, last = 0;
    explicit Code(const Component& c) : amount(c.values.at("amount")), seconds(c.values.at("seconds")) {}
    void start() override {
        if (world->plane() != Plane::None)
            throw std::runtime_error("it is for 3D levels");
    }
    void update(float dt) override {
        auto* walker = world->walker();
        if (!walker)
            return;
        if (!walker->grounded())
            air += dt;
        else if (std::exchange(air, 0.f) > .25f && part >= 1)
            strength = amount * pi / 180, part = 0;
        if (part >= 1)
            return;
        part = std::min(1.f, part + dt / seconds);
        const float now = -strength * std::sin(part * pi) * (1 - part * .5f);
        world->turn(0, now - std::exchange(last, part < 1 ? now : 0));
        if (part >= 1)
            last = 0;
    }
};
Script script({"LandingDipComponent",
               "The view nods when the player lands after a fall",
               {{"amount", 4, 0, 45, false, "Degrees after a long fall"},
                {"seconds", .35f, .05f, 10, false, "Until it is back"}},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
}
