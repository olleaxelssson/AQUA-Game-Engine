#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    int sides, dice, channel;
    std::string name;
    std::minstd_rand random{std::random_device{}()};
    bool was = false;
    explicit Code(const Component& c) : sides(int(c.values.at("sides"))), dice(int(c.values.at("dice"))), channel(int(c.values.at("channel"))), name(c.text) {}
    float any(float low, float high) {
        return low + (high - low) * float(random() % 10001) / 10000;
    }
    void sound() {
        if (!world->object(self).sound.file.empty())
            world->play(self);
    }
    bool went() {
        const bool now = world->on(channel);
        return now != std::exchange(was, now) && now;
    }
    void start() override {
        if (name.empty())
            throw std::runtime_error("write the name of the number");
        world->keep(name, world->kept(name));
    }
    void update(float) override {
        if (!went())
            return;
        int sum = 0;
        for (int i = 0; i < dice; i++)
            sum += 1 + std::min(sides - 1, int(any(0, float(sides))));
        world->keep(name, float(sum)), sound();
    }
};
Script script({.name = "DiceRollComponent",
               .help = "Throws a dice when a channel goes on, and keeps the number. Text: the name of the number, such as dice",
               .fields = {{"sides", 6, 2, 1000000, true, "How many sides"},
                          {"dice", 1, 1, 100, true, "How many of them"},
                          {"channel", 1, 1, 64, true, "When this channel goes on"}},
               .make = makeBehaviour<Code>,
               .text = true});
}
