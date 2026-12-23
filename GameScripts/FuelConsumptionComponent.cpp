#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float most, seconds, part = 0;
    int channel;
    bool on = false;
    std::string name;
    explicit Code(const Component& c) : most(c.values.at("most")), seconds(c.values.at("seconds")), channel(int(c.values.at("channel"))), name(c.text.empty() ? "fuel" : c.text) {}
    void start() override {
        if (world->kept(name, -1) < 0)
            world->keep(name, most);
    }
    void update(float dt) override {
        float left = std::min(most, world->kept(name));
        if (world->riding() == self)
            part += most / seconds * std::min(1.f, length(world->stick())) * dt;
        const float whole = std::trunc(part);
        part -= whole, left = std::max(0.f, left - whole);
        world->keep(name, left);
        if ((left > 0) != on)
            world->send(channel, on = left > 0);
        if (!on && world->riding() == self)
            world->hint("No " + name, 0);
    }
};
Script script({.name = "FuelConsumptionComponent",
               .help = "What the motor of this object uses while the player drives it. Give WheeledVehicleComponent, BoatHullComponent, AircraftControlComponent or SpaceshipComponent the same channel. Text: the name of the number, such as fuel. A PickupComponent with that name fills it",
               .fields = {{"most", 100, 1, 100000, false, "Full"},
                          {"seconds", 120, 1, 100000, false, "Until it is empty, with full gas"},
                          {"channel", 1, 1, 64, true, "On while there is some"}},
               .make = makeBehaviour<Code>,
               .text = true});
}
