#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float amount, steps;
    float phase = 0, side = 0, up = 0;
    std::optional<Vec3> last;
    explicit Code(const Component& c) : amount(c.values.at("amount")), steps(c.values.at("steps")) {}
    void start() override {
        if (world->plane() != Plane::None)
            throw std::runtime_error("it is for 3D levels");
    }
    void update(float dt) override {
        auto* walker = world->walker();
        if (!walker)
            return;
        const auto feet = walker->feet();
        const float way = last ? length(flat(feet - *last)) : 0;
        last = feet;
        const bool walks = walker->grounded() && way > .2f * dt && way < 1;
        phase = walks ? std::fmod(phase + way * steps, 2.f) : phase;
        const float most = walks ? amount * pi / 180 : 0, toSide = most * .5f * std::sin(phase * pi), toUp = most * std::sin(phase * 2 * pi), part = approach(14, dt);
        const float moreSide = (toSide - side) * part, moreUp = (toUp - up) * part;
        side += moreSide, up += moreUp;
        world->turn(moreSide, moreUp);
    }
};
Script script({"HeadBobComponent",
               "The view goes up and down a little with each step of the player",
               {{"amount", .35f, 0, 10, false, "Degrees"},
                {"steps", .55f, .05f, 10, false, "Steps for each meter"}},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
}
