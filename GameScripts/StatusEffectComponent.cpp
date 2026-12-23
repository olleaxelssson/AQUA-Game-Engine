#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float seconds, damage, speed;
    std::map<size_t, float> who;
    std::set<size_t> in;
    std::string name;
    float tick = 0;
    explicit Code(const Component& c) : seconds(c.values.at("seconds")), damage(c.values.at("damage")), speed(c.values.at("speed")), name(c.text) {}
    void touch(size_t other, bool begin) override { begin ? void(in.insert(other)) : void(in.erase(other)); }
    void update(float dt) override {
        for (auto i : in)
            who[i] = seconds;
        const bool now = (tick += dt) >= .5f;
        if (now)
            tick -= .5f;
        for (auto& [i, left] : who) {
            left -= dt;
            if (now && damage != 0)
                world->hurt(i, damage / 2, i == player && world->walker() ? world->middle() : i == player ? Vec3{} : world->position(i));
            if (i != player || !world->walker())
                continue;
            world->boost({speed, speed, 1, 1});
            if (!name.empty())
                world->hint(name + " " + std::to_string(int(std::ceil(left))), 100);
        }
        std::erase_if(who, [](auto& w) { return w.second <= 0; });
    }
};
Script script({.name = "StatusEffectComponent",
               .help = "Poison, fire, ice or healing: it stays for some time on the player and the objects that touched this. Text: words that show while the player has it",
               .fields = {{"seconds", 5, .1f, 3600, false, "How long it stays after the touch"},
                          {"damage", 5, -100000, 100000, false, "Health that it takes each second. Less than 0 heals"},
                          {"speed", 1, .05f, 10, false, "Of the player. .5: half as fast"}},
               .needs = ComponentType::Needs::Solid,
               .make = makeBehaviour<Code>,
               .text = true});
}
