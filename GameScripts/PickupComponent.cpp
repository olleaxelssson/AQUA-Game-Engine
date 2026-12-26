#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    std::string name;
    float amount, most, reach;
    bool taken = false;
    explicit Code(const Component& c) : name(c.text), amount(c.values.at("amount")), most(c.values.at("most")), reach(c.values.at("reach")) {}
    void start() override {
        if (name.empty())
            throw std::runtime_error("write the name of the thing, for example coins");
        world->keep(name, world->kept(name));
    }
    void update(float) override {
        if (!world->walker() || world->hidden().contains(self))
            return;
        taken = false;
        const float far = length(world->position(self) - world->middle()), has = world->kept(name);
        if (far > reach)
            return;
        if (most > 0 && has >= most)
            return world->hint("No room for more " + name, far);
        world->keep(name, most > 0 ? std::min(most, has + amount) : has + amount);
        taken = true, world->show(self, false);
        if (!world->object(self).sound.file.empty())
            world->play(self);
    }
    std::vector<float> save() const override { return {float(taken)}; }
    void inspect(Values& v) override { v("taken", taken); }
    void load(const std::vector<float>& v) override {
        if ((taken = v.at(0) > 0))
            world->show(self, false);
    }
};
Script script({.name = "PickupComponent",
               .help = "The player takes it and keeps the number: coins, wood, health or spare ammunition. Text: its name. A Text with {coins} shows it, and InventoryComponent lists all",
               .fields = {{"amount", 1, -100000, 100000, false, "How many it gives"},
                          {"most", 0, 0, 1000000, false, "The player cannot carry more. 0: without an end"},
                          {"reach", 1.4f, .1f, 100, false, "Meters from the player"}},
               .make = makeBehaviour<Code>,
               .text = true});
}
