#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    int hits, channel;
    float reach;
    bool was = true; // A button that is down when the level begins does nothing.
    explicit Code(const Component& c) : hits(int(c.values.at("hits"))), channel(int(c.values.at("channel"))), reach(c.values.at("reach")) {}
    void update(float) override {
        const bool down = world->walker() && world->held(Act::Attack), hit = !std::exchange(was, down) && down;
        if (hits <= 0 || !world->walker())
            return;
        const float far = length(world->position(self) - world->middle());
        if (far > reach)
            return;
        world->hint(Act::Attack, "Hit", far);
        if (!hit)
            return;
        if (!world->object(self).sound.file.empty())
            world->play(self);
        if (--hits)
            return;
        world->show(self, false);
        if (channel)
            world->send(channel, true);
    }
    std::vector<float> save() const override { return {float(hits)}; }
    void load(const std::vector<float>& v) override { hits = int(v.at(0)); }
};
Script script({"Breakable",
               "Breaks when the player hits it with the left mouse button: crates, locks and targets",
               {{"hits", 3, 1, 1000, true, "How many it takes"},
                {"reach", 2, .1f, 100, false, "Meters from the player"},
                {"channel", 0, 0, 64, true, "Turned on when it breaks. 0: none"}},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
} // namespace
