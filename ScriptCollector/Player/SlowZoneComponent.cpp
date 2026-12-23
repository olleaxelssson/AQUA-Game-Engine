#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float speed, jump;
    bool inside = false;
    explicit Code(const Component& c) : speed(c.values.at("speed")), jump(c.values.at("jump")) {}
    void touch(size_t other, bool begin) override {
        if (other == player)
            inside = begin;
    }
    void update(float) override {
        if (inside)
            world->boost({speed, speed, jump, 1});
    }
};
Script script({"SlowZoneComponent",
               "The player is slow in this trigger: mud, deep snow, tall grass or a web",
               {{"speed", .4f, 0, 10, false, "Times the speed of the player"},
                {"jump", .5f, 0, 10, false, "Times the height of a jump"}},
               ComponentType::Needs::Solid,
               makeBehaviour<Code>});
}
