#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float height, least, most, side;
    float wait = 0;
    std::minstd_rand random{std::random_device{}()};
    explicit Code(const Component& c) : height(c.values.at("height")), least(c.values.at("least")), most(c.values.at("most")), side(c.values.at("side")) {}
    float any(float low, float high) {
        return low + (high - low) * float(random() % 10001) / 10000;
    }
    void sound() {
        if (!world->object(self).sound.file.empty())
            world->play(self);
    }
    void start() override {
        if (world->object(self).body != Body::Dynamic)
            throw std::runtime_error("give the object a Dynamic body");
        wait = any(std::min(least, most), std::max(least, most));
    }
    void update(float dt) override {
        if ((wait -= dt) > 0 || std::abs(world->physics().velocity(self).y) > .5f)
            return;
        wait = any(std::min(least, most), std::max(least, most)), sound();
        world->physics().impulse(self, world->ground(Vec3{any(-side, side), 0, any(-side, side)}) * world->object(self).mass + Vec3{0, std::sqrt(2 * 9.81f * height) * world->object(self).mass, 0});
    }
};
Script script({"PopcornHopComponent",
               "This dynamic object jumps up by chance: popcorn, a jumping bean or a frightened crate",
               {{"height", 1, .05f, 100, false, "Meters up"},
                {"least", .5f, .05f, 600, false, "Seconds between two, at the least"},
                {"most", 2, .05f, 600, false, "Seconds between two, at the most"},
                {"side", 1, 0, 100, false, "Meters per second to a side"}},
               ComponentType::Needs::Solid,
               makeBehaviour<Code>});
}
