#include <engine/component.hpp>
#include <engine/math.hpp>
#include <ctime>
using namespace engine;
namespace {
struct Code : Behaviour {
    int kind, axis;
    Vec3 home;
    explicit Code(const Component& c) : kind(int(c.values.at("kind"))), axis(int(c.values.at("axis"))) {}
    void start() override { home = world->object(self).transform.rotation; }
    void update(float) override {
        float hour = world->air().hour;
        if (hour < 0) {
            const auto now = std::time(nullptr);
            const auto* real = std::localtime(&now);
            hour = float(real->tm_hour) + float(real->tm_min) / 60 + float(real->tm_sec) / 3600;
        }
        const float turns = kind == 0 ? hour / 12 : kind == 1 ? hour : hour * 60, a = -(turns - std::floor(turns)) * 2 * pi;
        world->move(self, world->object(self).transform.position, home + Vec3{axis == 0 ? a : 0, axis == 1 ? a : 0, axis == 2 ? a : 0});
    }
};
Script script({"ClockHandComponent",
               "A hand of a clock. It shows the hour of the Day in the level, or the real time when there is no Day",
               {{"kind", 0, 0, 2, true, "Which hand it is", "Hours\0Minutes\0Seconds\0"},
                {"axis", 2, 0, 2, true, "The axis that it turns around", "X\0Y\0Z\0"}},
               ComponentType::Needs::Still,
               makeBehaviour<Code>});
}
