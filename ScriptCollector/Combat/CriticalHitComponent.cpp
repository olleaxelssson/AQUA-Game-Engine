#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float chance, times;
    std::vector<std::pair<size_t, float>> extra, mine;
    float left = 0;
    Vec3 place;
    explicit Code(const Component& c) : chance(c.values.at("chance")), times(c.values.at("times")) {}
    void hurt(size_t who, float amount, Vec3 from) override {
        if (who == player || amount <= 0 || !world->walker() || length(from - world->middle()) > .6f)
            return;
        if (auto it = std::find(mine.begin(), mine.end(), std::pair(who, amount)); it != mine.end())
            return void(mine.erase(it));
        if (any(0, 100) >= chance)
            return;
        extra.emplace_back(who, amount * (times - 1)), sound();
        world->hurt(who, extra.back().second, from);
        place = world->position(who) + Vec3{0, 1.2f, 0}, left = .7f;
    }
    void update(float dt) override {
        mine = std::exchange(extra, {});
        if (left > 0)
            left -= dt, world->label(place + Vec3{0, .7f - left, 0}, "Critical!", {1, .7f, .2f}, 30);
    }
};
Script script({"CriticalHitComponent",
               "Some hits of the player count more, by chance. One object in the level is enough",
               {{"chance", 20, 0, 100, false, "Percent of the hits"},
                {"times", 2, 1, 100, false, "Times the damage"}},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
}
