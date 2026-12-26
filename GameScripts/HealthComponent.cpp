#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    bool mine;
    float most, heals, armor, shield, after, points, now, guard, calm = 0, seen = 0;
    int channel;
    bool bar, dead = false;
    std::string score;
    explicit Code(const Component& c)
        : mine(c.values.at("who") > 0), most(c.values.at("most")), heals(c.values.at("heals")), armor(c.values.at("armor") / 100), shield(c.values.at("shield")), after(c.values.at("after")),
          points(c.values.at("points")), now(most), guard(shield), channel(int(c.values.at("channel"))), bar(c.values.at("bar") > 0), score(c.text.empty() ? "score" : c.text) {}
    void tell() {
        if (!mine && shield > 0)
            world->keep("shield", std::round(guard));
        if (mine)
            world->set(self, "HealthComponent", "now", now);
    }
    void start() override {
        if (!mine && world->kept("health") <= 0)
            world->keep("health", most);
        tell();
    }
    void die() {
        now = 0, dead = true;
        world->show(self, false);
        if (points != 0)
            world->keep(score, world->kept(score) + points);
        if (channel)
            world->send(channel, true);
    }
    void hurt(size_t who, float amount, Vec3) override {
        if (who != (mine ? self : player) || dead)
            return;
        float life = mine ? now : world->kept("health");
        if (amount > 0) {
            calm = 0, seen = 4;
            const float held = std::min(guard, amount);
            guard -= held, amount = (amount - held) * (1 - armor);
            if (amount > 0 && mine && !world->object(self).sound.file.empty())
                world->play(self);
        }
        life = std::min(most, life - amount);
        mine ? void(now = life) : world->keep("health", life);
        tell();
        if (mine && now <= 0)
            die();
    }
    void update(float dt) override {
        if (mine && world->hidden().contains(self))
            return;
        if (dead) {
            dead = false, now = most, guard = shield, seen = 0;
            if (channel)
                world->send(channel, false);
        }
        calm += dt, seen -= dt;
        if (calm > after && guard < shield)
            guard = std::min(shield, guard + shield / 2 * dt), tell();
        if (mine) {
            now = std::min(most, now + heals * dt), tell();
            if (bar && seen > 0)
                world->bar(world->position(self) + Vec3{0, world->object(self).transform.scale.y + .3f, 0}, now / most, now > most * .35f ? Color{.3f, .85f, .4f} : Color{.95f, .3f, .2f});
            return;
        }
        float life = world->kept("health");
        if (life <= 0)
            world->sendBack(), world->keep("deaths", world->kept("deaths") + 1), life = most, guard = shield, tell();
        world->keep("health", std::min(most, life + heals * dt));
    }
    std::vector<float> save() const override { return {now, guard, float(dead)}; }
    void inspect(Values& v) override { v("now", now), v("guard", guard), v("dead", dead); }
    void load(const std::vector<float>& v) override {
        if (v.size() < 3)
            return;
        now = v[0], guard = v[1], dead = v[2] > 0, tell();
        if (dead && channel)
            world->send(channel, true);
    }
};
Script script({.name = "HealthComponent",
               .help = "Health of the player or of this object. At 0 the player goes back to the last Checkpoint, and an object goes away. A Text with {health} shows that of the player. Text: the number that gets the points, such as score or xp",
               .fields = {{"most", 100, 1, 100000, false, "The health at the start"},
                          {"heals", 0, 0, 100000, false, "Comes back each second"},
                          {"who", 0, 0, 1, true, "Whose health it is", "Player\0This object\0"},
                          {"armor", 0, 0, 100, false, "Percent of the damage that it stops"},
                          {"shield", 0, 0, 100000, false, "Taken before the health. {shield} shows it"},
                          {"after", 4, 0, 600, false, "Seconds without a hit until the shield comes back"},
                          {"bar", 1, 0, 1, true, "This object: a bar above it after a hit"},
                          {"points", 0, -100000, 100000, false, "This object: points when it goes away"},
                          {"channel", 0, 0, 64, true, "This object: on when it goes away. 0: none"}},
               .make = makeBehaviour<Code>,
               .text = true});
}
