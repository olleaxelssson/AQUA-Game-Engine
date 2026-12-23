#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    int lives;
    std::string level;
    float seen = 0;
    explicit Code(const Component& c) : lives(int(c.values.at("lives"))), level(c.text) {}
    void start() override { world->keep("lives", world->kept("lives", float(lives))), seen = world->kept("deaths"); }
    void update(float) override {
        const float deaths = world->kept("deaths");
        if (deaths <= std::exchange(seen, deaths))
            return;
        const float left = world->kept("lives") - 1;
        world->keep("lives", left > 0 ? left : float(lives));
        if (left <= 0 && !level.empty())
            world->leave(level);
    }
};
Script script({.name = "ExtraLivesComponent",
               .help = "The player has some lives. {lives} shows them. Without lives the game goes to the level in the text, such as menu.level, or the lives are full again",
               .fields = {{"lives", 3, 1, 1000, true, "At the start"}},
               .make = makeBehaviour<Code>,
               .text = true});
}
