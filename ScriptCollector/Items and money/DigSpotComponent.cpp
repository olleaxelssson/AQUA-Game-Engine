#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float reach;
    int times;
    std::string gives;
    int done = 0;
    float left = 0;
    Vec3 home, full;
    explicit Code(const Component& c) : reach(c.values.at("reach")), times(int(c.values.at("times"))), gives(c.text) {}
    float away() const { return world->walker() ? length(world->middle() - world->position(self)) : 1e9f; }
    void sound() {
        if (!world->object(self).sound.file.empty())
            world->play(self);
    }
    void start() override {
        if (gives.empty())
            throw std::runtime_error("write the words");
        home = world->object(self).transform.position, full = world->object(self).transform.scale;
    }
    void update(float dt) override {
        if (left > 0)
            left -= dt, world->label(home + Vec3{0, 1, 0}, Deal::say(Deal::list(gives)), {1, .88f, .45f}, 24);
        if (done >= times) {
            if (left <= 0)
                world->show(self, false);
            return;
        }
        const float far = away();
        if (far > reach || !world->use(Act::Use, "Dig", far))
            return;
        done++, sound(), world->shake(.02f);
        const float part = std::max(.02f, 1 - float(done) / float(times));
        world->resize(self, {full.x, full.y * part, full.z});
        world->move(self, home - Vec3{0, full.y * (1 - part) / 2, 0}, world->object(self).transform.rotation);
        if (done < times)
            return;
        left = 2.5f;
        for (auto& [name, amount] : Deal::list(gives))
            world->keep(name, world->kept(name) + amount);
    }
    std::vector<float> save() const override { return {float(done)}; }
    void load(const std::vector<float>& v) override { done = int(v.at(0)); }
};
Script script({.name = "DigSpotComponent",
               .help = "The player digs with E some times. It gets lower, and then gives what the text says, such as: coins 30, map 1",
               .fields = {{"times", 5, 1, 1000, true, "How often"},
                          {"reach", 2, .1f, 100, false, "Meters from the player"}},
               .needs = ComponentType::Needs::Still,
               .make = makeBehaviour<Code>,
               .text = true});
}
