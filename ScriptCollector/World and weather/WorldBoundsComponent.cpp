#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float radius, seconds;
    std::string words;
    float time = 0;
    explicit Code(const Component& c) : radius(c.values.at("radius")), seconds(c.values.at("seconds")), words(c.text) {}
    void update(float dt) override {
        if (!world->walker())
            return;
        if (length(world->ground(world->middle() - world->position(self))) < radius)
            return void(time = 0);
        time += dt;
        if (time >= seconds)
            time = 0, world->sendBack();
        else
            world->hint((words.empty() ? "Go back: " : words + " ") + std::to_string(int(std::ceil(seconds - time))), 0);
    }
};
Script script({.name = "WorldBoundsComponent",
               .help = "The player must stay near this object. Outside there are some seconds to come back, and then the last checkpoint",
               .fields = {{"radius", 50, 1, 100000, false, "Meters along the ground"},
                          {"seconds", 5, 0, 600, false, "Seconds to come back"}},
               .make = makeBehaviour<Code>,
               .text = true});
}
