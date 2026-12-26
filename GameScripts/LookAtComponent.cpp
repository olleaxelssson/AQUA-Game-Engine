#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float sees, speed;
    std::string target;
    explicit Code(const Component& c)
        : sees(c.values.at("sees")), speed(c.values.at("speed") * pi / 180), target(c.words.at("target")) {}
    void start() override {
        if (world->object(self).parent >= 0)
            throw std::runtime_error("it must have no parent");
    }
    void update(float dt) override {
        auto* walker = world->walker();
        const auto things = target.empty() ? std::vector<size_t>{} : world->find(target);
        if (target.empty() ? !walker : things.empty())
            return;
        auto t = world->object(self).transform;
        const bool deep = world->plane() == Plane::None;
        auto way = (target.empty() ? walker->feet() : world->position(things.front())) - t.position;
        way = deep ? flat(way) : Vec3{way.x, way.y, 0};
        if (length(way) > sees || length(way) < .01f)
            return;
        auto& angle = deep ? t.rotation.y : t.rotation.z;
        angle += std::clamp(wrap(-(deep ? std::atan2(way.x, way.z) : std::atan2(way.y, way.x)) - angle), -speed * dt, speed * dt);
        world->move(self, t.position, t.rotation);
    }
};
Script script({"LookAtComponent",
               "Turns to the player who comes near, or to another object",
               {{"sees", 20, .1, 10000, false, "Meters: farther away it does not turn"},
                {"speed", 180, 1, 3600, false, "Degrees per second"},
                ComponentType::Field::object("target", "None: the player")},
               ComponentType::Needs::Still,
               makeBehaviour<Code>});
}
