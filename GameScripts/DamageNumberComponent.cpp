#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    struct One {
        Vec3 at;
        float amount, age;
        size_t who;
    };
    std::vector<One> all;
    bool mine;
    explicit Code(const Component& c) : mine(c.values.at("player") > 0) {}
    void hurt(size_t who, float amount, Vec3) override {
        if (amount == 0 || (who == player && !mine))
            return;
        if (!all.empty() && all.back().who == who && all.back().age < .06f && all.back().amount * amount > 0)
            return void(all.back().amount += amount);
        auto at = who == player ? world->middle() : world->position(who);
        at.x += float(int(all.size() % 3) - 1) * .25f, at.y += .8f;
        if (all.size() > 40)
            all.erase(all.begin());
        all.push_back({at, amount, 0, who});
    }
    void update(float dt) override {
        for (auto& o : all) {
            o.age += dt, o.at.y += dt * 1.2f;
            const auto words = std::to_string(std::max(1, int(std::lround(std::abs(o.amount)))));
            world->label(o.at, o.amount < 0 ? "+" + words : words, o.amount < 0 ? Color{.4f, 1, .5f} : o.who == player ? Color{1, .35f, .3f} : Color{1, .9f, .5f}, 26 - 10 * o.age);
        }
        std::erase_if(all, [](auto& o) { return o.age > .9f; });
    }
};
Script script({"DamageNumberComponent",
               "Shows the number of each hit in the level. One object needs it",
               {{"player", 1, 0, 1, true, "Also those of the player"}},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
}
