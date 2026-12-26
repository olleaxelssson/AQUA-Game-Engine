// The players after the first, and objects that show another place: Monitor.
#include "internal.hpp"
#include <engine/brain.hpp>
#include <engine/component.hpp>
#include <engine/flat.hpp>
#include <engine/math.hpp>
namespace engine {
namespace {
struct SecondPlayer : Behaviour {
    float distance, height, damage, reach;
    int split;
    size_t number = 0; // Of the SecondPlayers before this one.
    std::optional<Character> body; // Of a scene that lives longer than this.
    std::optional<FlatPlayer> flatly;
    Vec3 velocity{}, home{};
    float yaw = 0, pitch = 0, wait = 0, lift = 0; // lift: from its feet to its place.
    bool jumped = true, hit = true;
    std::shared_ptr<Minds> minds;
    explicit SecondPlayer(const Component& c)
        : distance(c.values.at("distance")), height(c.values.at("height")), damage(c.values.at("damage")), reach(c.values.at("reach")), split(int(c.values.at("split"))) {}
    ~SecondPlayer() override {
        if (minds)
            minds->teams.erase(self);
    }
    void start() override {
        auto& o = world->object(self);
        if (o.body != Body::None || o.parent >= 0)
            throw std::runtime_error("it must have no body and no parent. The player has a body of its own.");
        for (size_t i = 0; i < self; i++)
            number += findComponent(world->object(i), "SecondPlayer") != nullptr;
        if (number >= Partners{}.size())
            throw std::runtime_error("four players are the most, the first one included");
        home = o.transform.position, yaw = -o.transform.rotation.y; // bx turns the other way.
        if (world->plane() != Plane::None)
            flatly.emplace(world->level()), flatly->enter(body, world->physics(), home);
        else {
            if (auto floor = world->physics().raycast(home, {0, -1, 0}, 1.5f, 0xffff, self))
                lift = floor->distance, home.y -= lift;
            body.emplace(world->physics(), home);
        }
        minds = world->minds();
        minds->teams.try_emplace(self, 1); // As the first player. A Team on the object wins.
    }
    bool pressed(Act act, bool& before) const {
        const bool now = world->partner(number).acts[size_t(act)];
        return !std::exchange(before, now) && now;
    }
    void update(float dt) override {
        if (!world->walker()) // Nobody plays: in AQUA, Play without walking.
            return;
        const auto moved = world->moved(number);
        const auto stride = world->stride();
        if (auto& at = world->checkpoint())
            home = *at;
        if (moved.back || world->hidden().contains(self))
            body->place(home), velocity = {};
        else if (moved.place)
            body->place(*moved.place), velocity = {};
        else if (moved.launch)
            velocity.y = flatly ? flatly->launch(*moved.launch) : stride.rise(*moved.launch);
        auto in = world->film() ? Partner{} : world->partner(number);
        yaw += in.turn * 2.6f * dt, pitch = std::clamp(pitch + in.tilt * 2 * dt, -1.45f, 1.45f);
        const bool jump = pressed(Act::Jump, jumped);
        const auto ahead = heading(yaw);
        Vec3 wish = ahead * in.ahead + Vec3{ahead.z, 0, -ahead.x} * in.side;
        if (length(wish) > 1)
            wish = unit(wish);
        velocity = flatly ? flatly->walk(*body, velocity, in.side, in.ahead, in.run, jump, in.acts[size_t(Act::Jump)], dt)
                          : walk(*body, velocity, wish * (in.run ? stride.run : stride.speed), jump, dt, stride);
        if (body->feet().y < (flatly ? flatly->bottom : home.y - 60)) // Fell out of the level.
            body->place(home), velocity = {};
        const auto& t = world->object(self).transform;
        auto turn = t.rotation;
        const auto way = flat(velocity);
        if (!flatly && length(way) > .2f)
            turn.y += wrap(-std::atan2(way.x, way.z) - turn.y) * std::min(1.f, dt * 10);
        world->move(self, body->feet() + Vec3{0, lift, 0}, turn);
        wait -= dt;
        if (pressed(Act::Attack, hit) && damage > 0 && wait <= 0)
            strike(ahead), wait = .4f;
        Camera eye;
        eye.eye = body->feet() + Vec3{0, height, 0};
        const auto look = ahead * std::cos(pitch) + Vec3{0, std::sin(pitch), 0};
        eye.target = eye.eye + look, eye.nearPlane = .05f, eye.fov = 70;
        const auto wall = world->physics().raycast(eye.eye, look * -1.f, distance + .25f);
        eye.eye = eye.eye - look * (wall ? std::max(.1f, wall->distance - .25f) : distance);
        world->other(Components::Second{number, self, &*body, body->feet() + Vec3{0, flatly ? 0 : .9f, 0}, eye, split});
    }
    void strike(Vec3 ahead) {
        const auto from = body->feet() + (flatly ? Vec3{} : Vec3{0, .9f, 0});
        for (auto& [i, far] : world->around(from, reach)) {
            const auto way = world->position(i) - from;
            if (i == self || (!flatly && dot(unit(flat(way), ahead), ahead) < .5f))
                continue;
            const bool lives = world->minds()->teams.contains(i) || std::ranges::any_of(world->object(i).components, [](auto& c) { return c.type.find("Health") != std::string::npos; });
            if (lives)
                return world->hurt(i, damage, from);
        }
    }
    std::vector<float> save() const override {
        const auto at = body->feet();
        return {at.x, at.y, at.z, yaw, home.x, home.y, home.z};
    }
    void load(const std::vector<float>& v) override {
        body->place({v.at(0), v.at(1), v.at(2)}), yaw = v.at(3), home = {v.at(4), v.at(5), v.at(6)};
    }
};
struct Frame { // The front of an object with a Monitor: its middle, its directions and half of its size.
    Vec3 middle, right, up, out;
    float wide, high;
    explicit Frame(const Matrix& m) {
        const Vec3 x{m.m[0], m.m[1], m.m[2]}, y{m.m[4], m.m[5], m.m[6]}, z{m.m[8], m.m[9], m.m[10]};
        out = unit(z), up = unit(y), right = cross(up, out); // right: of one who looks along `out`.
        wide = length(x) / 2, high = length(y) / 2, middle = Vec3{m.m[12], m.m[13], m.m[14]} + z * .5f + out * .003f;
    }
};
struct Monitor : Behaviour { // Components::screens gives its picture.
    bool mirror;
    int channel;
    std::vector<LitVertex> sheet;
    explicit Monitor(const Component& c) : mirror(c.values.at("kind") > 0), channel(int(c.values.at("channel"))) {}
    const std::vector<LitVertex>* mesh() override {
        if (channel && !world->on(channel))
            return nullptr;
        const Frame f(world->pose(self));
        sheet.clear();
        const float side = mirror ? 1.f : -1.f; // One who looks at a monitor looks against `out`.
        for (auto [x, y] : {std::pair{-1, -1}, {-1, 1}, {1, 1}, {-1, -1}, {1, 1}, {1, -1}}) {
            LitVertex v{};
            v.pos = f.middle + f.right * (f.wide * float(x)) + f.up * (f.high * float(y)), v.normal = f.out;
            v.u = .5f + side * float(x) * .5f, v.v = .5f - float(y) * .5f;
            sheet.push_back(v);
        }
        if (dot(cross(sheet[1].pos - sheet[0].pos, sheet[2].pos - sheet[0].pos), f.out) < 0)
            for (size_t i = 0; i < 6; i += 3)
                std::swap(sheet[i + 1], sheet[i + 2]);
        computeTangents(sheet);
        return &sheet;
    }
};
} // namespace
std::vector<Components::Screen> Components::screens(const Camera& from, float aspect) const {
    std::vector<std::pair<float, Screen>> found;
    if (plane() != Plane::None)
        return {};
    const auto ahead = unit(from.target - from.eye);
    const float cone = std::atan(std::tan(from.fov * pi / 360) * std::sqrt(1 + aspect * aspect));
    for (size_t i = 0; i < size(); i++) {
        auto& o = object(i);
        auto* c = o.components.empty() ? nullptr : findComponent(o, "Monitor");
        const int channel = c ? int(valueOf(*c, "channel", 0)) : 0;
        if (!c || hidden().contains(i) || (channel && !on(channel)))
            continue;
        const Frame f(pose(i));
        const auto way = f.middle - from.eye;
        const float away = length(way), before = -dot(way, f.out), size = std::hypot(f.wide, f.high);
        if (before < .05f || away > valueOf(*c, "reach", 30) || f.wide < .01f || f.high < .01f)
            continue; // Behind it, or too far away: it keeps its last picture.
        if (away > size && std::acos(std::clamp(dot(unit(way), ahead), -1.f, 1.f)) > cone + std::asin(size / away))
            continue;
        Screen s;
        s.image = Lighting::monitorImage + std::to_string(i);
        const float pixels = std::clamp(valueOf(*c, "pixels", 512), 64.f, 2048.f), most = std::max(f.wide, f.high);
        s.width = uint16_t(std::max(16.f, pixels * f.wide / most)), s.height = uint16_t(std::max(16.f, pixels * f.high / most));
        s.camera.clear = from.clear, s.camera.farPlane = from.farPlane;
        if (valueOf(*c, "kind", 0) > 0) { // From behind the mirror through it, as through a window.
            s.camera.eye = from.eye + f.out * (-2 * before), s.camera.target = s.camera.eye + f.out, s.camera.up = f.up;
            const auto window = f.middle - s.camera.eye;
            s.camera.fov = std::min(178.f, 2 * std::atan(f.high / before) * 180 / pi), s.camera.nearPlane = before * 1.002f + .004f; // Behind its own sheet.
            s.camera.shift[0] = -dot(window, f.right) / f.wide, s.camera.shift[1] = -dot(window, f.up) / f.high;
        } else {
            const auto named = c->text.empty() ? std::vector<size_t>{} : find(c->text);
            const size_t eye = named.empty() ? i : named.front();
            auto* lens = findComponent(object(eye), "Camera");
            const auto m = pose(eye);
            const Vec3 look = unit(Vec3{m.m[8], m.m[9], m.m[10]});
            s.camera.eye = Vec3{m.m[12], m.m[13], m.m[14]} + (!object(eye).model.empty() ? look * (length(Vec3{m.m[8], m.m[9], m.m[10]}) / 2 + .05f) : Vec3{});
            s.camera.target = s.camera.eye + look, s.camera.up = unit(Vec3{m.m[4], m.m[5], m.m[6]});
            s.camera.fov = lens ? std::clamp(valueOf(*lens, "angle", 58), 5.f, 150.f) : 58, s.camera.nearPlane = .05f;
        }
        found.push_back({away, std::move(s)});
    }
    std::ranges::sort(found, {}, [](auto& f) { return f.first; });
    std::vector<Screen> out;
    for (size_t i = 0; i < std::min<size_t>(found.size(), 3); i++) // Each one is a whole picture more.
        out.push_back(std::move(found[i].second));
    return out;
}
std::vector<Pane> divide(size_t players, bool down, uint16_t w, uint16_t h) {
    const uint16_t halfW = w / 2, halfH = h / 2, right = uint16_t(w - halfW), low = uint16_t(h - halfH);
    if (players < 2)
        return {{0, 0, w, h}};
    if (players == 2)
        return down ? std::vector<Pane>{{0, 0, w, halfH}, {0, low, w, halfH}} : std::vector<Pane>{{0, 0, halfW, h}, {right, 0, halfW, h}};
    const Pane a{0, 0, halfW, halfH}, b{right, 0, halfW, halfH}, c{0, low, halfW, halfH}, d{right, low, halfW, halfH};
    if (players == 3)
        return down ? std::vector<Pane>{{0, 0, w, halfH}, c, d} : std::vector<Pane>{{0, 0, halfW, h}, b, d};
    return {a, b, c, d};
}
std::vector<ComponentType> togetherTypes() {
    using Needs = ComponentType::Needs;
    return {
        {"SecondPlayer",
         "Another player at the same screen is this object. Up to three of them: the second, third and fourth player, in the order of the Hierarchy. The first player has the keys, and each controller is for one of the others. Without one: the arrow keys, right Shift to jump, Enter to use, right Ctrl to attack",
         {{"split", 0, 0, 2, true, "How the picture is divided. That of the second player counts. With four players, each has a quarter. A 2D level always has one picture", "Side by side\0One above the other\0Not divided\0"},
          {"distance", 3.5f, .5f, 50, false, "Meters from the camera to the player. Less near a wall"},
          {"height", 1.5f, 0, 20, false, "Meters above the feet where the camera looks"},
          {"damage", 10, 0, 100000, false, "Health that an attack takes from what is in front. 0: this player does not attack"},
          {"reach", 2, .1f, 100, false, "Meters of the attack"}},
         Needs::Nothing,
         makeBehaviour<SecondPlayer>},
        {"Monitor",
         "Shows what a camera sees, or a mirror, on the front of this object. That is where its blue axis goes. Each one that is in the picture costs a picture more, and at most the 3 nearest move",
         {{"kind", 0, 0, 1, true, "For a camera, write the name of the object below. It can have a Camera with On off, for its angle", "Of a camera\0Mirror\0"},
          {"pixels", 512, 64, 2048, true, "Of its longer side"},
          {"reach", 30, 1, 10000, false, "Meters. From farther away the picture stands still"},
          {"channel", 0, 0, 64, true, "Only while this channel is on. 0: always"}},
         Needs::Nothing,
         makeBehaviour<Monitor>,
         "",
         true},
    };
}
} // namespace engine
