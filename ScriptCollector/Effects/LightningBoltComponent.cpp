#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float every, bend, size, damage;
    int channel;
    Color color;
    std::string name;
    size_t target = 0;
    float wait = 0, rest = 0;
    Particles bolt;
    std::minstd_rand random{std::random_device{}()};
    explicit Code(const Component& c)
        : every(c.values.at("every")), bend(c.values.at("bend")), size(c.values.at("size")), damage(c.values.at("damage")), channel(int(c.values.at("channel"))), color{c.values.at("red"), c.values.at("green"), c.values.at("blue")}, name(c.text) {}
    float any(float low, float high) {
        return low + (high - low) * float(random() % 10001) / 10000;
    }
    bool on() const { return !channel || world->on(channel); }
    void sound() {
        if (!world->object(self).sound.file.empty())
            world->play(self);
    }
    void start() override {
        const auto all = world->find(name);
        if (all.empty())
            throw std::runtime_error(name.empty() ? "write the name of an object" : "no object is named " + name);
        target = all[0];
    }
    void update(float dt) override {
        rest -= dt;
        if (!on() || world->hidden().contains(target))
            return bolt.all.clear();
        const auto a = world->position(self), b = world->position(target);
        if (damage > 0 && rest <= 0 && world->walker()) {
            const auto way = b - a, to = world->middle() - a;
            const float part = std::clamp(dot(to, way) / std::max(dot(way, way), .001f), 0.f, 1.f);
            if (length(to - way * part) < .8f)
                rest = .5f, world->hurt(player, damage, a), sound();
        }
        if ((wait -= dt) > 0)
            return;
        wait = every, bolt.all.clear(), bolt.glow = 6;
        const int count = std::clamp(int(length(b - a) / .6f), 3, 40);
        auto last = a;
        for (int i = 1; i <= count; i++) {
            const auto next = i == count ? b : mix(a, b, float(i) / float(count)) + Vec3{any(-bend, bend), any(-bend, bend), any(-bend, bend)};
            addLine(bolt, last, next, color, size, .9f), last = next;
        }
    }
    const Particles* particles() override { return &bolt; }
};
Script script({.name = "LightningBoltComponent",
               .help = "Lightning jumps from this object to another one while a channel is on. Text: the name of that object",
               .fields = {{"every", .12f, .02f, 60, false, "Seconds until it looks different"},
                          {"bend", .35f, 0, 100, false, "Meters that it goes to the sides"},
                          {"size", .12f, .01f, 10, false, "Meters across"},
                          {"damage", 0, 0, 100000, false, "Health that it takes from the player who touches it, twice each second"},
                          {"red", .6f, 0, 1, false, "Color"},
                          {"green", .75f, 0, 1, false, "Color"},
                          {"blue", 1, 0, 1, false, "Color"},
                          {"channel", 0, 0, 64, true, "Only while this channel is on. 0: always"}},
               .make = makeBehaviour<Code>,
               .text = true});
}
