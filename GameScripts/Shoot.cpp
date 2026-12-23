#include <engine/component.hpp>
#include <engine/flat.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    enum Who { Player, Enemy, Channel } who;
    float speed, every, sees, ahead, left = 0;
    int channel;
    std::string name;
    std::vector<size_t> bullets; // The same ones fly again and again.
    explicit Code(const Component& c)
        : who(Who(int(c.values.at("who")))), speed(c.values.at("speed")), every(c.values.at("every")), sees(c.values.at("sees")), ahead(c.values.at("ahead")), channel(int(c.values.at("channel"))), name(c.text) {}
    void start() override {
        for (auto i : world->find(name))
            if (findComponent(world->object(i), "Bullet") && world->object(i).body == Body::Dynamic)
                bullets.push_back(i);
        if (bullets.empty())
            throw std::runtime_error(name.empty() ? "write the name of its bullets" : "no dynamic object with a Bullet is named " + name);
        if (who == Channel && !channel)
            throw std::runtime_error("choose a channel");
    }
    void update(float dt) override {
        left -= dt;
        if (left > 0 || world->hidden().contains(self) || (channel && !world->on(channel)))
            return;
        Vec3 from = world->position(self), way;
        if (who == Channel) { // Along its blue axis. In 2D: to its right.
            const auto pose = world->pose(self);
            const int axis = world->plane() == Plane::None ? 8 : 0;
            way = unit(Vec3{pose.m[axis], pose.m[axis + 1], pose.m[axis + 2]});
        } else if (!world->walker())
            return;
        else if (who == Player) {
            if (!world->held(Act::Attack))
                return;
            way = world->aim(), from = world->middle() + Vec3{0, world->plane() == Plane::None ? .5f : 0.f, 0};
        } else {
            way = world->middle() - from;
            const float far = length(way);
            if (far > sees || far < .01f)
                return;
            way = unit(way);
            if (auto wall = world->physics().raycast(from, way, far, 0xffff, self); wall && world->object(wall->object).body == Body::Fixed)
                return;
        }
        const auto ready = std::find_if(bullets.begin(), bullets.end(), [&](size_t i) { return world->hidden().contains(i); });
        if (ready == bullets.end()) // All of them fly.
            return;
        left = every;
        world->show(*ready, true);
        const auto turn = Quat::between({0, 0, 1}, way);
        world->physics().pose(*ready, {from + way * ahead, {turn.x, turn.y, turn.z, turn.w}, way * speed, {}});
        if (!world->object(self).sound.file.empty())
            world->play(self);
    }
};
Script script({.name = "Shoot",
               .help = "Fires bullets. Text: the name that all its bullets have. Each needs a dynamic body and Bullet. More of them: more can fly at once",
               .fields = {{"who", 0, 0, 2, true, "Player: the left mouse button. Enemy: at the player it sees. Channel: along its blue axis, while the channel is on", "Player\0Enemy\0Channel\0"},
                          {"speed", 25, .1f, 200, false, "Meters per second"},
                          {"every", .3f, .02f, 600, false, "Seconds between two bullets"},
                          {"sees", 20, .1f, 1000, false, "Enemy: meters. Farther away it does not fire"},
                          {"ahead", 1, 0, 100, false, "Meters in front where the bullet begins"},
                          {"channel", 0, 0, 64, true, "Only while this channel is on. 0: always"}},
               .make = makeBehaviour<Code>,
               .text = true});
} // namespace
