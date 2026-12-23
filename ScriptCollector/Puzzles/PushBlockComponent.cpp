#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float tile, seconds, press;
    float push = 0, part = 1;
    Vec3 from, to;
    explicit Code(const Component& c) : tile(c.values.at("tile")), seconds(c.values.at("seconds")), press(c.values.at("press")) {}
    void sound() {
        if (!world->object(self).sound.file.empty())
            world->play(self);
    }
    void start() override { from = to = world->object(self).transform.position; }
    void update(float dt) override {
        if (part < 1) {
            part = std::min(1.f, part + dt / seconds);
            return world->move(self, mix(from, to, part), world->object(self).transform.rotation);
        }
        const auto at = world->position(self), size = world->object(self).transform.scale;
        Vec3 way{};
        if (world->walker() && length(world->way()) > .3f) {
            const auto to_ = world->ground(at - world->middle());
            const bool above = world->plane() == Plane::Above;
            const float ahead = above ? to_.y : to_.z;
            way = std::abs(to_.x) > std::abs(ahead) ? Vec3{to_.x > 0 ? 1.f : -1.f, 0, 0} : above ? Vec3{0, ahead > 0 ? 1.f : -1.f, 0} : Vec3{0, 0, ahead > 0 ? 1.f : -1.f};
            const float half = std::abs(way.x) > 0 ? size.x / 2 : above ? size.y / 2 : size.z / 2;
            if (dot(to_, way) > half + .55f || dot(unit(world->way()), way) < .7f || length(to_ - way * dot(to_, way)) > half || std::abs(world->middle().y - at.y) > size.y / 2 + (above ? 1000 : .6f))
                way = {};
        }
        push = length(way) > 0 ? push + dt : 0;
        if (push < press || length(way) == 0)
            return;
        push = 0;
        const float half = std::abs(way.x) > 0 ? size.x / 2 : std::abs(way.y) > 0 ? size.y / 2 : size.z / 2;
        if (world->physics().raycast(at, way, half + tile * .9f, 0xffff, self))
            return;
        from = world->object(self).transform.position, to = from + way * tile, part = 0, sound();
    }
};
Script script({"PushBlockComponent",
               "The player walks against it and it moves by one tile, if the way is free. Give it a Static body",
               {{"tile", 1, .1f, 100, false, "Meters of one tile"},
                {"seconds", .35f, .02f, 60, false, "For one tile"},
                {"press", .25f, 0, 10, false, "Seconds that the player must push first"}},
               ComponentType::Needs::Still,
               makeBehaviour<Code>});
}
