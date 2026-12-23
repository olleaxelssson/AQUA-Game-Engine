#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float price, times, reach;
    int most;
    std::vector<std::string> names;
    explicit Code(const Component& c)
        : price(c.values.at("price")), times(c.values.at("times")), reach(c.values.at("reach")), most(int(c.values.at("most"))), names(splitNames(c.text)) {}
    float away() const { return world->walker() ? length(world->middle() - world->position(self)) : 1e9f; }
    void sound() {
        if (!world->object(self).sound.file.empty())
            world->play(self);
    }
    void start() override {
        if (names.empty())
            throw std::runtime_error("write the names of the objects");
        if (names.size() != 2)
            throw std::runtime_error("write what it costs and the name of the level, such as: coins, speed");
        world->keep(names[1], world->kept(names[1]));
    }
    void update(float) override {
        const float far = away(), level = world->kept(names[1]), cost = std::floor(price * std::pow(times, level));
        if (far > reach)
            return;
        const auto title = names[1] + " " + std::to_string(int(level));
        if (level >= float(most))
            return world->hint(title + " is the highest", far);
        if (world->kept(names[0]) < cost)
            return world->hint(title + ". The next one costs " + std::to_string(int(cost)) + " " + names[0], far);
        if (world->use(Act::Use, title + ". Buy the next one for " + std::to_string(int(cost)) + " " + names[0], far))
            world->keep(names[0], world->kept(names[0]) - cost), world->keep(names[1], level + 1), sound();
    }
};
Script script({.name = "UpgradeButtonComponent",
               .help = "The player buys a level with E. Each one costs more than the last. Text: what it costs and the name of the level, such as: coins, speed",
               .fields = {{"price", 10, 0, 1000000, false, "Of the first level"},
                          {"times", 1.5f, 1, 100, false, "Times the price for the next one"},
                          {"most", 10, 1, 100000, true, "The highest level"},
                          {"reach", 2, .1f, 100, false, "Meters from the player"}},
               .make = makeBehaviour<Code>,
               .text = true});
}
