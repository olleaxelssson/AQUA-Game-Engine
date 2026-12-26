#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    enum State { Idle, Walk, Chase, Attack, Search } state = Idle;
    float walks, runs, sees, angle, radius, reach, damage, every, wait = 1, left = 0, lost = 0, leash, meet = 0;
    int channel;
    bool sent = false;
    std::string clip;
    Vec3 home, goal, seen;
    Legs legs;
    bool marks;
    std::minstd_rand random;
    explicit Code(const Component& c)
        : walks(c.values.at("walk")), runs(c.values.at("run")), sees(c.values.at("sees")), angle(c.values.at("angle") * pi / 360), radius(c.values.at("radius")), reach(c.values.at("reach")),
          damage(c.values.at("damage")), every(c.values.at("every")), channel(int(c.values.at("channel"))), leash(c.values.at("leash")), marks(c.values.at("marks") > 0), clip(c.text) {}
    void start() override {
        if (world->object(self).parent >= 0)
            throw std::runtime_error("it must have no parent");
        random.seed(unsigned(self + 1));
        goal = home = world->object(self).transform.position;
        legs.start(*world, self);
    }
    bool visible() const {
        if (!world->walker())
            return false;
        const auto from = world->position(self), way = world->middle() - from;
        const float far = length(way);
        if (far > sees * (state == Chase || state == Attack ? 1 : world->concealed()))
            return false;
        if (state <= Walk && far > 2) {
            const float turn = world->object(self).transform.rotation.y;
            if (world->plane() == Plane::None && dot(Vec3{-std::sin(turn), 0, std::cos(turn)}, unit(flat(way))) < std::cos(angle))
                return false;
        }
        auto wall = world->physics().raycast(from, way, far, 0xffff, self);
        return !wall || world->object(wall->object).body != Body::Fixed;
    }
    void tell(bool on) {
        if (channel && on != sent)
            world->send(channel, sent = on);
    }
    void hurt(size_t who, float amount, Vec3 from) override {
        if (who != self || amount <= 0 || state >= Chase)
            return;
        state = Search, seen = from, lost = 0;
        seen.y = world->object(self).transform.position.y;
    }
    void hear(Vec3 at, float) override {
        if (state >= Chase)
            return;
        state = Search, seen = at, lost = 0;
        seen.y = world->object(self).transform.position.y;
    }
    void update(float dt) override {
        if (world->hidden().contains(self)) {
            state = Idle, wait = 1;
            return tell(false);
        }
        left -= dt;
        const auto at = world->object(self).transform.position;
        const bool tired = leash > 0 && length(world->ground(at - home)) > leash;
        if (tired)
            meet = 3, state = Walk, goal = home, lost = 0;
        const bool sight = (meet -= dt) <= 0 && visible();
        if (sight) {
            seen = world->middle(), lost = 0;
            if (world->plane() == Plane::None)
                seen.y = at.y;
            const float far = length(world->middle() - world->position(self));
            state = far < reach ? Attack : Chase;
        } else if (state >= Chase)
            state = Search;
        tell(state >= Chase);
        if (marks && state >= Chase)
            world->label(world->position(self) + Vec3{0, world->object(self).transform.scale.y + .7f, 0}, state == Search ? "?" : "!", state == Search ? Color{1, .85f, .3f} : Color{1, .3f, .2f}, 34);
        switch (state) {
        case Idle:
            legs.rest(*world, self);
            if ((wait -= dt) <= 0) {
                const float turn = float(random() % 6283) / 1000, far = radius * std::sqrt(float(random() % 1001) / 1000);
                goal = home + (world->plane() == Plane::Above ? Vec3{std::cos(turn), std::sin(turn), 0} : Vec3{std::cos(turn), 0, world->plane() == Plane::None ? std::sin(turn) : 0}) * far;
                state = Walk, lost = 0;
            }
            break;
        case Walk:
            if (!legs.go(*world, self, goal, walks, dt) || (lost += dt) > 15)
                state = Idle, wait = 1 + float(random() % 200) / 100;
            break;
        case Chase:
            legs.go(*world, self, seen, runs, dt);
            break;
        case Attack: {
            auto t = world->object(self).transform;
            const auto way = world->middle() - at;
            if (world->plane() == Plane::None)
                t.rotation.y += wrap(-std::atan2(way.x, way.z) - t.rotation.y) * std::min(1.f, dt * 10);
            world->move(self, t.position, t.rotation);
            if (left <= 0) {
                left = every;
                world->hurt(player, damage, world->position(self));
            }
            break;
        }
        case Search:
            if (!legs.go(*world, self, seen, runs, dt))
                legs.rest(*world, self);
            if ((lost += dt) > 6)
                state = Walk, goal = home, lost = 0;
        }
        if (!clip.empty() && left > every - std::min(every, .6f))
            world->cover(self, clip, .1f, 1, false);
    }
    std::vector<float> save() const override { return {home.x, home.y, home.z}; }
    void inspect(Values& v) override { v("home", home); }
    void load(const std::vector<float>& v) override { goal = home = {v.at(0), v.at(1), v.at(2)}, state = Idle; }
};
Script script({.name = "EnemyAIComponent",
               .help = "Walks around, sees the player, chases, attacks, searches and goes home. It goes around walls when the level has Navigation. Add HealthComponent with This object. Text: the clip of its attack, or nothing",
               .fields = {{"walk", 1.5f, 0, 50, false, "Meters per second"},
                          {"run", 4, 0, 50, false, "Meters per second, to the player"},
                          {"sees", 14, .1f, 1000, false, "Meters"},
                          {"angle", 130, 1, 360, false, "Degrees that it sees from side to side"},
                          {"radius", 6, 0, 1000, false, "Meters that it walks around its start"},
                          {"reach", 1.6f, .1f, 100, false, "It attacks at this distance, in meters"},
                          {"damage", 10, 0, 100000, false, "Health that one attack takes. 0: for one that has WeaponComponent"},
                          {"every", 1, .05f, 60, false, "Seconds between two attacks"},
                          {"channel", 0, 0, 64, true, "On while it hunts the player, for music or an alarm. 0: none"},
                          {"leash", 0, 0, 10000, false, "It turns back this far from its start, in meters. 0: never"},
                          {"marks", 0, 0, 1, true, "A ? over it while it searches, and a ! while it hunts"}},
               .needs = ComponentType::Needs::Still,
               .make = makeBehaviour<Code>,
               .text = true,
               .walks = true});
}
