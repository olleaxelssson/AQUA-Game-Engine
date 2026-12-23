#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float reach;
    int least, most;
    std::string name;
    float left = 0;
    int got = 0;
    Vec3 place;
    std::minstd_rand random{std::random_device{}()};
    explicit Code(const Component& c) : reach(c.values.at("reach")), least(int(c.values.at("least"))), most(int(c.values.at("most"))), name(c.text) {}
    float any(float low, float high) {
        return low + (high - low) * float(random() % 10001) / 10000;
    }
    float away() const { return world->walker() ? length(world->middle() - world->position(self)) : 1e9f; }
    void sound() {
        if (!world->object(self).sound.file.empty())
            world->play(self);
    }
    void start() override {
        if (name.empty())
            throw std::runtime_error("write the name of the number");
    }
    void update(float dt) override {
        if (left > 0)
            left -= dt, world->label(place + Vec3{0, 1.2f - left, 0}, (got < 0 ? "" : "+") + std::to_string(got), {1, .85f, .35f}, 28);
        if (world->hidden().contains(self) || away() > reach)
            return;
        got = std::min(std::max(least, most), std::min(least, most) + int(any(0, float(std::abs(most - least) + 1))));
        world->keep(name, world->kept(name) + float(got));
        left = .9f, place = world->position(self), sound();
        world->show(self, false);
    }
    std::vector<float> save() const override { return {float(got)}; }
    void load(const std::vector<float>& v) override { got = int(v.at(0)); }
};
Script script({.name = "LuckyCoinComponent",
               .help = "The player takes it and gets a number by chance, which it shows. Text: the name of the number, such as coins",
               .fields = {{"least", 1, -1000000, 1000000, true, "At the least"},
                          {"most", 10, -1000000, 1000000, true, "At the most"},
                          {"reach", 1.2f, .1f, 100, false, "Meters from the player"}},
               .make = makeBehaviour<Code>,
               .text = true});
}
