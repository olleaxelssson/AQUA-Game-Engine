#include <engine/component.hpp>
#include <engine/flat.hpp>
#include <engine/interface.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float gap, long_, reach, open = 0;
    std::vector<Control> parts;
    explicit Code(const Component& c) : gap(c.values.at("gap")), long_(c.values.at("size")), reach(c.values.at("reach")) {}
    void start() override {
        parts.push_back(part("Canvas", "", {{"order", 3}}));
        for (int i = 0; i < 4; i++)
            parts.push_back(part("Image", "", {{"anchor_x", .5f}, {"anchor_y", .5f}, {"width", i < 2 ? long_ : 2.f}, {"height", i < 2 ? 2.f : long_}}));
        parts.push_back(part("Image", "", {{"anchor_x", .5f}, {"anchor_y", .5f}, {"width", 3}, {"height", 3}}));
    }
    void update(float dt) override {
        auto* walker = world->walker();
        if (!walker)
            return;
        const float pace = length(world->way()) / std::max(world->stride().run, .1f);
        float want = std::min(pace, 1.f) * 12 + (walker->grounded() ? 0 : 14) - (world->held(Act::Aim) ? gap * .6f : 0);
        open += (want - open) * std::min(1.f, 10 * dt);
        if (world->held(Act::Attack))
            open = std::min(open + 60 * dt, 26.f);
        const float far = gap + open + long_ / 2;
        const Vec3 at[]{{-far, 0, 0}, {far, 0, 0}, {0, -far, 0}, {0, far, 0}, {}};
        const auto hit = world->plane() == Plane::None ? world->physics().raycast(world->middle() + Vec3{0, .6f, 0}, world->aim(), reach) : std::nullopt;
        const bool foe = hit && findComponent(world->object(hit->object), "HealthComponent");
        for (int i = 0; i < 5; i++) {
            auto& v = parts[size_t(i) + 1].settings.values;
            v["x"] = at[i].x, v["y"] = at[i].y, v["green"] = v["blue"] = foe ? .25f : 1.f;
        }
    }
    std::vector<Control*> screen() override { return pointers(parts); }
};
Script script({"CrosshairSpreadComponent",
               "A cross in the middle of the picture. It opens while the player moves or fires, and is red over something with HealthComponent",
               {{"gap", 6, 0, 200, false, "Units from the middle"},
                {"size", 10, 1, 200, false, "The length of a line"},
                {"reach", 60, 1, 10000, false, "Meters from which it gets red"}},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
}
