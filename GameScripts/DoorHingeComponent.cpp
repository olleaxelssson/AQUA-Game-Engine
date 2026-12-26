#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float near, turn, up, aside, seconds, part = 0;
    Transform home;
    Vec3 place;
    explicit Code(const Component& c)
        : near(c.values.at("near")), turn(c.values.at("turn") * pi / 180), up(c.values.at("up")), aside(c.values.at("aside")), seconds(c.values.at("seconds")) {}
    void start() override { home = world->object(self).transform, place = world->position(self); }
    void update(float dt) override {
        auto* walker = world->walker();
        const bool open = walker && length(world->ground(walker->feet() - place)) < near;
        part = std::clamp(part + (open ? dt : -dt) / seconds, 0.f, 1.f);
        auto right = Vec3{std::cos(home.rotation.y), 0, -std::sin(home.rotation.y)} * aside;
        world->move(self, home.position + (right + Vec3{0, up, 0}) * ease(part), home.rotation + Vec3{0, turn * ease(part), 0});
    }
    std::vector<float> save() const override { return {part}; }
    void inspect(Values& v) override { v("part", part); }
    void load(const std::vector<float>& v) override { part = v.at(0); }
};
Script script({"DoorHingeComponent",
               "Opens when the player comes near, and closes after",
               {{"near", 3, .1, 1000, false, "Meters from the player"},
                {"turn", 0, -360, 360, false, "Degrees to turn"},
                {"up", 2.5, -100, 100, false, "Meters to go up"},
                {"aside", 0, -100, 100, false, "Meters to go to its own right"},
                {"seconds", .6, .05, 60, false, "The time to open"}},
               ComponentType::Needs::Still,
               makeBehaviour<Code>});
}
