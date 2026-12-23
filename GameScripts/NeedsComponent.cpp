#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float most, seconds, back, damage, wait = 0, part = 0;
    int channel;
    std::string name;
    explicit Code(const Component& c)
        : most(c.values.at("most")), seconds(c.values.at("seconds")), back(c.values.at("back")), damage(c.values.at("damage")), channel(int(c.values.at("channel"))), name(c.text) {}
    void start() override {
        if (name.empty())
            throw std::runtime_error("write the name of the number, such as food or air");
        if (world->kept(name, -1) < 0)
            world->keep(name, most);
    }
    void update(float dt) override {
        if (!world->walker())
            return;
        float now = world->kept(name);
        if (!channel || world->on(channel))
            part -= most / seconds * dt;
        else if (back > 0)
            part += most / back * dt;
        const float whole = std::trunc(part);
        part -= whole;
        world->keep(name, now = std::clamp(now + whole, 0.f, most));
        if (now > 0 || (wait -= dt) > 0)
            return;
        wait = 1;
        if (damage > 0)
            world->hurt(player, damage, world->middle());
    }
};
Script script({.name = "NeedsComponent",
               .help = "A number that gets less, such as food, water or air under water. At 0 it hurts. Text: its name. A PickupComponent with that name gives more",
               .fields = {{"most", 100, 1, 100000, false, "Full"},
                          {"seconds", 120, 1, 1000000, false, "Until it is empty"},
                          {"back", 0, 0, 100000, false, "Seconds until it is full while the channel is off. 0: it stays"},
                          {"damage", 5, 0, 100000, false, "Health per second at 0"},
                          {"channel", 0, 0, 64, true, "It only gets less while this channel is on, for example a Switch in the water. 0: always"}},
               .make = makeBehaviour<Code>,
               .text = true});
}
