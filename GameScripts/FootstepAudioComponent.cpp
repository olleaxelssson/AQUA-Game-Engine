#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float step, far = 0;
    std::optional<Vec3> last;
    bool ground = true;
    explicit Code(const Component& c) : step(c.values.at("step")) {}
    void start() override {
        if (world->object(self).sound.file.empty())
            throw std::runtime_error("give the object a Sound with a short step");
    }
    void update(float dt) override {
        auto* walker = world->walker();
        if (!walker)
            return;
        const auto at = walker->feet();
        const auto way = last ? world->ground(at - *last) : Vec3{};
        last = at;
        const bool was = std::exchange(ground, world->plane() == Plane::Above || walker->grounded());
        if (!ground || length(way) > 2)
            return;
        const float speed = length(way) / dt;
        far = speed > .3f ? far + length(way) : 0;
        if (!was)
            far = step;
        if (far >= step)
            far = 0, world->play(self, std::clamp(.35f + speed * .1f, 0.f, 1.f));
    }
};
Script script({"FootstepAudioComponent",
               "Plays the sound of this object at each step of the player. Add a Sound with a short step, and reach 0 to hear it everywhere",
               {{"step", 1.6f, .1f, 100, false, "Meters between two steps"}},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
}
