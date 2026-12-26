#include <engine/component.hpp>
#include <engine/flat.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    enum Who { Player, Enemy, Channel } who;
    float speed, every, sees, ahead, damage, spread, reload, kick, charge, held = 0, force = 1, left = 0, loading = 0;
    int count, magazine, spare, channel, copies, loaded;
    std::string name;
    std::vector<size_t> bullets;
    std::minstd_rand random;
    Particles shots;
    float shine = 0;
    explicit Code(const Component& c)
        : who(Who(int(c.values.at("who")))), speed(c.values.at("speed")), every(c.values.at("every")), sees(c.values.at("sees")), ahead(c.values.at("ahead")), damage(c.values.at("damage")),
          spread(c.values.at("spread") * pi / 180), reload(c.values.at("reload")), kick(c.values.at("kick") * pi / 180), charge(c.values.at("charge")), count(int(c.values.at("count"))), magazine(int(c.values.at("magazine"))),
          spare(int(c.values.at("spare"))), channel(int(c.values.at("channel"))), copies(int(c.values.at("copies"))), loaded(magazine), name(c.text) {
        shots.glow = 3;
    }
    void made(size_t object) override { bullets.push_back(object); }
    void start() override {
        random.seed(unsigned(self + 1));
        if (!name.empty())
            for (auto i : world->find(name))
                if (findComponent(world->object(i), "ProjectileComponent") && world->object(i).body == Body::Dynamic)
                    bullets.push_back(i);
        if (bullets.empty() && !name.empty())
            throw std::runtime_error("no dynamic object with a ProjectileComponent is named " + name);
        for (int k = int(bullets.size()); k < copies && !bullets.empty(); k++)
            world->copy(bullets[0]);
        if (who == Channel && !channel)
            throw std::runtime_error("choose a channel");
        if (who == Player && magazine && spare && !world->kept().contains("spare"))
            world->keep("spare", float(spare));
        tell();
    }
    void tell() {
        if (who == Player && magazine)
            world->keep("ammo", float(loaded));
    }
    bool more() const { return who != Player || !spare || world->kept("spare") > 0; }
    void fill() {
        int add = magazine - loaded;
        if (who == Player && spare)
            add = std::min(add, int(world->kept("spare"))), world->keep("spare", world->kept("spare") - float(add));
        loaded += add, tell();
    }
    Vec3 off(Vec3 way) {
        auto part = [&] { return float(random() % 2001) / 1000 - 1; };
        const auto side = world->plane() == Plane::None ? unit(cross({0, 1, 0}, way), {1, 0, 0}) : Vec3{-way.y, way.x, 0};
        const auto up = world->plane() == Plane::None ? cross(way, side) : Vec3{};
        return unit(way + (side * part() + up * part()) * std::tan(spread / 2));
    }
    void ray(Vec3 from, Vec3 way) {
        float far = sees;
        auto hit = world->physics().raycast(from, way, sees, 0xffff, self);
        if (hit)
            far = hit->distance;
        bool body = false;
        if (who != Player && world->walker()) {
            auto to = world->middle() - from;
            const float along = dot(to, way);
            if (along > 0 && along < far && length(to - way * along) < .5f)
                body = true, far = along, world->hurt(player, damage, from);
        }
        if (hit && !body) {
            world->hurt(hit->object, damage * force, from);
            if (auto& o = world->object(hit->object); o.body == Body::Dynamic)
                world->physics().impulse(hit->object, way * std::min(damage * .1f, 5 * o.mass));
        }
        const int steps = std::clamp(int(far * 2), 2, 60);
        for (int i = 1; i <= steps; i++)
            shots.all.push_back({from + way * (far * float(i) / float(steps)), {}, Color{1, .85f, .4f}, .5f, i == steps ? .25f : .05f, 0});
        shine = .06f;
    }
    void update(float dt) override {
        left -= dt;
        if ((shine -= dt) <= 0)
            shots.all.clear();
        if (world->hidden().contains(self))
            return;
        if (loading > 0) {
            if ((loading -= dt) <= 0)
                fill();
            return;
        }
        if (magazine && loaded < magazine && more() && (loaded <= 0 || (who == Player && world->held(Act::Reload)))) {
            loading = std::max(reload, dt);
            return;
        }
        if (left > 0 || (channel && !world->on(channel)))
            return;
        Vec3 from = world->position(self), way;
        if (who == Channel) {
            const auto pose = world->pose(self);
            const int axis = world->plane() == Plane::None ? 8 : 0;
            way = unit(Vec3{pose.m[axis], pose.m[axis + 1], pose.m[axis + 2]});
        } else if (!world->walker())
            return;
        else if (who == Player) {
            const bool down = world->held(Act::Attack);
            force = 1;
            if (charge > 0) {
                if (down) {
                    held = std::min(charge, held + dt);
                    return world->bar(world->middle() + Vec3{0, 1.2f, 0}, held / charge, {1, .8f, .3f});
                }
                if (held <= 0)
                    return;
                force = 1 + 2 * std::exchange(held, 0.f) / charge;
            } else if (!down)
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
        if (magazine && loaded <= 0) {
            if (who == Player)
                world->hint("No ammunition", 0);
            return;
        }
        bool fired = bullets.empty();
        for (int k = 0; k < count; k++) {
            const auto to = spread > 0 ? off(way) : way;
            if (bullets.empty()) {
                ray(from, to);
                continue;
            }
            const auto ready = std::find_if(bullets.begin(), bullets.end(), [&](size_t i) { return world->hidden().contains(i); });
            if (ready == bullets.end())
                break;
            fired = true;
            world->set(*ready, "ProjectileComponent", "mine", who == Player);
            world->bring(*ready, from + to * ahead, to * (speed * force));
            const auto turn = Quat::between({0, 0, 1}, to);
            world->physics().pose(*ready, {from + to * ahead, {turn.x, turn.y, turn.z, turn.w}, to * (speed * force), {}});
        }
        if (!fired)
            return;
        left = every;
        if (magazine)
            loaded--, tell();
        if (who == Player && kick > 0)
            world->turn((float(random() % 2001) / 1000 - 1) * kick * .4f, kick);
        if (!world->object(self).sound.file.empty())
            world->play(self);
    }
    const Particles* particles() override { return &shots; }
    std::vector<float> save() const override { return {float(loaded)}; }
    void inspect(Values& v) override { v("loaded", loaded); }
    void load(const std::vector<float>& v) override {
        if (!v.empty())
            loaded = std::min(int(v[0]), magazine), tell();
    }
};
Script script({.name = "WeaponComponent",
               .help = "A weapon. Text: the name that all its bullets have. Each needs a dynamic body and ProjectileComponent. More of them: more can fly at once. Without text it hits at once, without bullets",
               .fields = {{"who", 0, 0, 2, true, "Player: the left mouse button. Enemy: at the player it sees. Channel: along its blue axis, while the channel is on", "Player\0Enemy\0Channel\0"},
                          {"speed", 25, .1f, 200, false, "Of a bullet, in meters per second"},
                          {"every", .3f, .02f, 600, false, "Seconds between two shots"},
                          {"sees", 20, .1f, 1000, false, "Meters. An enemy does not fire farther, and a shot without a bullet ends there"},
                          {"ahead", 1, 0, 100, false, "Meters in front where the bullet begins"},
                          {"channel", 0, 0, 64, true, "Only while this channel is on. 0: always"},
                          {"damage", 20, 0, 100000, false, "Without bullets. Else each ProjectileComponent has its own"},
                          {"spread", 0, 0, 90, false, "Degrees that the shots go apart"},
                          {"count", 1, 1, 50, true, "Bullets in one shot, such as 8 for a shotgun"},
                          {"magazine", 0, 0, 10000, true, "Shots until it must reload. {ammo} shows them. 0: without an end"},
                          {"reload", 1.5f, 0, 60, false, "Seconds. The player can press R"},
                          {"spare", 0, 0, 100000, true, "More shots at the start. {spare} shows them, and a PickupComponent named spare gives more. 0: without an end"},
                          {"kick", 0, 0, 45, false, "Degrees that the view jumps up"},
                          {"charge", 0, 0, 60, false, "Seconds to hold the button for the strongest shot: three times the speed, or the damage without bullets. 0: it fires at once"},
                          {"copies", 0, 0, 2000, true, "Makes more bullets until there are this many. 0: only those in the level"}},
               .make = makeBehaviour<Code>,
               .text = true, .names = true});
}
