#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float flash, reach;
    int rounds, channel;
    bool starts;
    std::vector<std::string> names;
    std::vector<size_t> all, order;
    size_t at = 0;
    float time = -1, lit = 0, wrong = 0;
    std::optional<size_t> shines;
    bool plays = false;
    std::minstd_rand random{std::random_device{}()};
    bool sent = false;
    explicit Code(const Component& c)
        : flash(c.values.at("flash")), reach(c.values.at("reach")), rounds(int(c.values.at("rounds"))), channel(int(c.values.at("channel"))), starts(c.values.at("starts") > 0), names(splitNames(c.text)) {}
    float any(float low, float high) {
        return low + (high - low) * float(random() % 10001) / 10000;
    }
    float away() const { return world->walker() ? length(world->middle() - world->position(self)) : 1e9f; }
    void sound() {
        if (!world->object(self).sound.file.empty())
            world->play(self);
    }
    void tell(bool now) {
        if (channel && now != sent)
            world->send(channel, sent = now);
    }
    void start() override {
        if (names.empty())
            throw std::runtime_error("write the names of the objects");
        for (auto& name : names)
            for (auto i : world->find(name))
                all.push_back(i);
        if (all.size() < 2)
            throw std::runtime_error("it needs two or more objects with these names");
    }
    void next() { order.push_back(all[std::min(all.size() - 1, size_t(any(0, float(all.size()))))]), at = 0, time = -.8f, plays = true; }
    void update(float dt) override {
        if (sent)
            return;
        wrong -= dt, lit -= dt;
        if (wrong > 0)
            for (auto i : all)
                world->tint(i, {{1, .15f, .1f}, .6f, .6f});
        if (lit > 0 && shines)
            world->tint(*shines, {{1, .95f, .5f}, .8f, 3});
        if (order.empty()) {
            if (wrong <= 0 && (!starts || away() < reach * 1.5f))
                next();
            return;
        }
        if (plays) {
            time += dt;
            if (time < 0)
                return;
            if (at >= order.size())
                return void((plays = false, at = 0));
            if (time < flash)
                shines = order[at], lit = .05f;
            if (time > flash * 1.4f)
                time = 0, at++;
            return;
        }
        std::optional<size_t> near;
        float least = reach;
        for (auto i : all)
            if (const float far = world->walker() ? length(world->position(i) - world->middle()) : 1e9f; far < least)
                near = i, least = far;
        if (!near || !world->use(Act::Use, "Press", least))
            return;
        shines = near, lit = .3f, sound();
        if (*near != order[at])
            return void((order.clear(), wrong = 1.2f));
        if (++at < order.size())
            return;
        if (int(order.size()) >= rounds)
            tell(true);
        else
            next();
    }
    std::vector<float> save() const override { return {float(sent)}; }
    void load(const std::vector<float>& v) override { tell(v.at(0) > 0); }
};
Script script({.name = "SimonSaysComponent",
               .help = "Some objects shine one after another, and the player presses them in the same order with E. Each round is one longer. Text: their names",
               .fields = {{"rounds", 4, 1, 50, true, "How many rounds"},
                          {"flash", .5f, .1f, 10, false, "Seconds that one shines"},
                          {"reach", 2.5f, .1f, 100, false, "Meters from the player"},
                          {"starts", 1, 0, 1, true, "It begins when the player comes near this object. Else at once"},
                          {"channel", 1, 0, 64, true, "On when all rounds were right"}},
               .make = makeBehaviour<Code>,
               .text = true});
}
