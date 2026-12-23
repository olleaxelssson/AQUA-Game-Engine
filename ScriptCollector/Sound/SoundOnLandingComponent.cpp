#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float speed, least;
    float fall = 0;
    std::optional<float> last;
    explicit Code(const Component& c) : speed(c.values.at("speed")), least(c.values.at("least")) {}
    void start() override {
        if (world->object(self).sound.file.empty())
            throw std::runtime_error("give the object a Sound");
    }
    void update(float dt) override {
        auto* walker = world->walker();
        if (!walker)
            return;
        const float at = walker->feet().y, down = last ? (*last - at) / dt : 0;
        last = at;
        if (!walker->grounded())
            fall = std::max(fall, down);
        else if (const float hit = std::exchange(fall, 0.f); hit > least)
            world->play(self, std::clamp(hit / speed, .1f, 1.f));
    }
};
Script script({"SoundOnLandingComponent",
               "Plays the sound of this object when the player lands. A longer fall is louder",
               {{"speed", 12, .1f, 200, false, "Meters per second for the full volume"},
                {"least", 2, 0, 200, false, "Meters per second. A slower landing is silent"}},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
}
