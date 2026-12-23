#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float height, least, most, out, points;
    std::string name;
    float time = 0, up = 0;
    bool shows = false;
    Vec3 home;
    std::minstd_rand random{std::random_device{}()};
    explicit Code(const Component& c)
        : height(c.values.at("height")), least(c.values.at("least")), most(c.values.at("most")), out(c.values.at("out")), points(c.values.at("points")), name(c.text) {}
    float any(float low, float high) {
        return low + (high - low) * float(random() % 10001) / 10000;
    }
    void sound() {
        if (!world->object(self).sound.file.empty())
            world->play(self);
    }
    void start() override {
        if (name.empty())
            throw std::runtime_error("write the name of the number");
        home = world->object(self).transform.position, time = any(std::min(least, most), std::max(least, most));
    }
    void hurt(size_t who, float amount, Vec3) override {
        if (who == self && amount > 0 && shows)
            shows = false, time = any(std::min(least, most), std::max(least, most)), world->keep(name, world->kept(name) + points), sound();
    }
    void update(float dt) override {
        if ((time -= dt) <= 0)
            shows = !shows, time = shows ? out : any(std::min(least, most), std::max(least, most));
        up += ((shows ? 1 : 0) - up) * approach(14, dt);
        world->move(self, home + Vec3{0, height * (up - 1), 0}, world->object(self).transform.rotation);
    }
};
Script script({.name = "WhackAMoleComponent",
               .help = "Comes out of the ground at some moments and goes in again. A hit while it is out gives points. Text: the name of the number, such as score",
               .fields = {{"height", 1, .05f, 100, false, "Meters that it comes up"},
                          {"least", 1, .05f, 600, false, "Seconds that it stays down, at the least"},
                          {"most", 4, .05f, 600, false, "Seconds that it stays down, at the most"},
                          {"out", 1.2f, .1f, 600, false, "Seconds that it stays out"},
                          {"points", 1, -1000, 1000000, false, "For a hit"}},
               .needs = ComponentType::Needs::Still,
               .make = makeBehaviour<Code>,
               .text = true});
}
