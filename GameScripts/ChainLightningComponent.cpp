#include <engine/component.hpp>
#include <engine/flat.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float reach, part, shine = 0;
    int jumps;
    std::vector<std::pair<size_t, float>> mine;
    Particles light;
    explicit Code(const Component& c) : reach(c.values.at("reach")), part(c.values.at("part") / 100), jumps(int(c.values.at("jumps"))) { light.glow = 5; }
    void start() override {
        int count = 0;
        for (size_t i = 0; i <= self; i++)
            for (auto& c : world->object(i).components)
                count += c.type == "ChainLightningComponent";
        if (count > 1)
            throw std::runtime_error("the level has another ChainLightningComponent, and one is enough for all");
    }
    void hurt(size_t who, float amount, Vec3) override {
        if (who == player || amount <= 0 || !findComponent(world->object(who), "HealthComponent"))
            return;
        if (const auto own = std::find(mine.begin(), mine.end(), std::pair(who, amount)); own != mine.end())
            return void(mine.erase(own));
        std::set<size_t> done{who};
        auto at = world->position(who);
        light.all.clear(), shine = .12f;
        for (int k = 0; k < jumps; k++) {
            const auto close = world->around(at, reach);
            const auto next = std::find_if(close.begin(), close.end(), [&](auto& c) { return !done.contains(c.first) && findComponent(world->object(c.first), "HealthComponent"); });
            if (next == close.end())
                break;
            amount *= part;
            const auto to = world->position(next->first);
            addLine(light, at, to, {.5f, .75f, 1}, .09f, .9f);
            done.insert(next->first), mine.emplace_back(next->first, amount), world->hurt(next->first, amount, at);
            at = to;
        }
    }
    void update(float dt) override {
        if ((shine -= dt) <= 0)
            light.all.clear(), mine.clear();
    }
    const Particles* particles() override { return &light; }
};
Script script({"ChainLightningComponent",
               "Each hit on something with HealthComponent jumps on to others near it. One object in the level is enough",
               {{"jumps", 3, 1, 20, true, "How many others it reaches"},
                {"reach", 6, .1f, 100, false, "Meters for one jump"},
                {"part", 60, 1, 100, false, "Percent of the damage that is left after each jump"}},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
}
