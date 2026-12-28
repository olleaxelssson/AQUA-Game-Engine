#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float reach, glow, now = 0, wide, high;
    bool looks;
    std::string name;
    Color color{1, 1, 1};
    explicit Code(const Component& c)
        : reach(c.values.at("reach")), glow(c.values.at("glow")), wide(c.values.at("wide")), high(c.values.at("high")), looks(c.values.at("looks") > 0), name(c.text) {
        color.r = c.values.at("red"), color.g = c.values.at("green"), color.b = c.values.at("blue");
    }
    Physics::Box box() const { // Someone without a body has the box from the feet up.
        if (auto body = world->physics().box(self))
            return *body;
        return {world->position(self) + Vec3{0, high / 2, 0}, {Vec3{wide / 2, 0, 0}, {0, high / 2, 0}, {0, 0, wide / 2}}};
    }
    std::optional<float> along(const Pointer& p) const { // Meters to the box.
        const auto b = box();
        float in = 0, out = 1e6f;
        for (auto& axis : b.axes) {
            const float half = std::max(length(axis), .05f), at = dot(b.center - p.from, unit(axis)), way = dot(p.way, unit(axis));
            if (std::abs(way) < 1e-5f) {
                if (std::abs(at) > half)
                    return {};
                continue;
            }
            const float a = (at - half) / way, c = (at + half) / way;
            in = std::max(in, std::min(a, c)), out = std::min(out, std::max(a, c));
        }
        return in <= out ? std::optional(in) : std::nullopt;
    }
    void update(float dt) override {
        bool on = world->walker() && !world->hidden().contains(self);
        if (on && world->cursorShows()) {
            if (const auto& p = world->pointer())
                if (const auto far = along(*p)) // Not through a wall.
                    if (const auto wall = world->seen(p->from, p->way); !wall || wall->object == self || wall->distance > *far - .1f)
                        world->pick(self, *far);
            on = world->picked() == self || world->offered(Act::Use) == self;
            if (on && !name.empty()) {
                const auto b = box();
                float up = .25f;
                for (auto& axis : b.axes)
                    up += std::abs(axis.y);
                world->label(b.center + Vec3{0, up, 0}, name);
            }
        } else if (on) {
            const auto way = world->position(self) - world->middle();
            on = length(way) < reach && (!looks || world->plane() != Plane::None || dot(unit(way), world->aim()) > .8f);
        }
        now = std::clamp(now + (on ? dt : -dt) * 6, 0.f, 1.f);
        if (now > 0)
            world->tint(self, {color, now * .25f, now * glow});
    }
};
Script script({.name = "HighlightComponent",
               .help = "Shines while the player is near and looks at it: things to take, doors and levers. With a mouse pointer (ClickToWalkComponent) it shines and shows its name, the text, while the "
                       "pointer is on it, and a click goes there and uses it",
               .fields = {{"reach", 4, .1f, 1000, false, "Meters from the player"},
                          {"looks", 1, 0, 1, true, "Only when the player looks at it"},
                          {"glow", .35f, 0, 20, false, "How bright"},
                          {"red", 1, 0, 1, false, ""},
                          {"green", .85f, 0, 1, false, ""},
                          {"blue", .35f, 0, 1, false, ""},
                          {"wide", .7f, .05f, 100, false, "For the pointer, when the object has no body: meters"},
                          {"high", 1.8f, .05f, 100, false, "The same, from the feet up"}},
               .make = makeBehaviour<Code>,
               .text = true});
}
