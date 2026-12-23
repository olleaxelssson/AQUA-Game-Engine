#include <engine/component.hpp>
#include <engine/flat.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    bool sent = false;
    int hits, channel;
    float reach;
    const int whole = hits;
    bool was = true; // A button that is down when the level begins does nothing.
    explicit Code(const Component& c) : hits(int(c.values.at("hits"))), channel(int(c.values.at("channel"))), reach(c.values.at("reach")) {}
    void update(float) override {
        const bool down = world->walker() && world->held(Act::Attack), hit = !std::exchange(was, down) && down;
        if (world->hidden().contains(self))
            return;
        if (hits <= 0) // It came back, from a Spawner.
            hits = whole;
        if (!world->walker())
            return;
        const float far = length(world->position(self) - world->middle());
        if (far > reach)
            return;
        world->hint(Act::Attack, "Hit", far);
        if (hit)
            strike();
    }
    void touch(size_t other, bool begin) override {
        if (begin && hits > 0 && other != player && findComponent(world->object(other), "Bullet"))
            strike();
    }
    void strike() {
        if (!world->object(self).sound.file.empty())
            world->play(self);
        if (--hits)
            return;
        world->show(self, false);
        if (channel && !std::exchange(sent, true))
            world->send(channel, true);
    }
    std::vector<float> save() const override { return {float(hits), float(sent)}; }
    void load(const std::vector<float>& v) override {
        hits = int(v.at(0));
        if (v.size() > 1 && v[1] > 0 && channel)
            world->send(channel, sent = true);
    }
};
Script script({"Breakable",
               "Breaks when the player hits it with the left mouse button or a Bullet: crates, targets and enemies",
               {{"hits", 3, 1, 1000, true, "How many it takes"},
                {"reach", 2, .1f, 100, false, "Meters from the player"},
                {"channel", 0, 0, 64, true, "Turned on when it breaks. 0: none"}},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
} // namespace
