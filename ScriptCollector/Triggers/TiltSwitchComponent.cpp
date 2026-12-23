#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float angle;
    int channel;
    bool sent = false;
    explicit Code(const Component& c) : angle(c.values.at("angle")), channel(int(c.values.at("channel"))) {}
    void tell(bool now) {
        if (channel && now != sent)
            world->send(channel, sent = now);
    }
    void start() override {
        if (world->object(self).body != Body::Dynamic)
            throw std::runtime_error("give the object a Dynamic body");
    }
    void update(float) override {
        const auto q = world->physics().pose(self).rotation;
        tell(Quat{q[0], q[1], q[2], q[3]}.rotate({0, 1, 0}).y < std::cos(angle * pi / 180));
    }
};
Script script({"TiltSwitchComponent",
               "On when this dynamic object has fallen over: a vase, a statue or a bottle",
               {{"angle", 45, 1, 180, false, "Degrees that it leans"},
                {"channel", 1, 0, 64, true, "On while it leans that much"}},
               ComponentType::Needs::Solid,
               makeBehaviour<Code>});
}
