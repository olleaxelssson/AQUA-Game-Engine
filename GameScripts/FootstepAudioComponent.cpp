#include <engine/component.hpp>
#include <engine/math.hpp>
#include <sstream>
using namespace engine;
namespace {
struct Code : Behaviour {
    float step, far = 0;
    std::optional<Vec3> last;
    bool ground = true;
    std::vector<std::string> names;
    explicit Code(const Component& c) : step(c.values.at("step")) {
        std::istringstream all(c.text);
        for (std::string one; std::getline(all >> std::ws, one, ',');)
            names.push_back(one);
    }
    bool here(Vec3 at) const {
        return names.empty() || std::ranges::any_of(names, [&](auto& n) { return std::ranges::any_of(world->find(n), [&](size_t i) { return world->inside(i, at); }); });
    }
    void start() override {
        if (world->object(self).sound.file.empty())
            throw std::runtime_error("give the object a Sound with a short step");
        for (auto& name : names)
            if (world->find(name).empty())
                throw std::runtime_error("no object is named " + name);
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
        if (far < step)
            return;
        far = 0;
        if (here(world->middle()))
            world->play(self, std::clamp(.35f + speed * .1f, 0.f, 1.f));
    }
};
Script script({.name = "FootstepAudioComponent",
               .help = "Plays the sound of this object at each step of the player. Add a Sound with a short step, and reach 0 to hear it everywhere. For grounds that sound different, use one "
                       "object for each, with the names of boxes: it plays only while the player is in one of them",
               .fields = {{"step", 1.6f, .1f, 100, false, "Meters between two steps"}},
               .make = makeBehaviour<Code>,
               .text = true,
               .names = true});
}
