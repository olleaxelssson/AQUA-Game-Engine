#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    struct Dot {
        Vec3 at;
        float age;
    };
    float seconds, size;
    int channel;
    Color color;
    std::vector<Dot> dots;
    std::optional<Vec3> last;
    Particles line;
    explicit Code(const Component& c)
        : seconds(c.values.at("seconds")), size(c.values.at("size")), channel(int(c.values.at("channel"))), color{c.values.at("red"), c.values.at("green"), c.values.at("blue")} {
        line.glow = c.values.at("glow");
    }
    void update(float dt) override {
        std::erase_if(dots, [&](Dot& d) { return (d.age += dt) > seconds; });
        if (world->hidden().contains(self) || (channel && !world->on(channel))) {
            last.reset();
            return;
        }
        const auto at = world->position(self);
        const float step = size * .35f, far = last ? length(at - *last) : 0;
        if (last && far > 5)
            last.reset();
        if (last && far > step) {
            const int count = std::min(int(far / step), 40);
            for (int i = 1; i <= count && dots.size() < 600; i++)
                dots.push_back({mix(*last, at, float(i) / float(count)), 0});
            last = at;
        }
        if (!last)
            last = at;
    }
    const Particles* particles() override {
        line.all.clear();
        for (auto& d : dots)
            line.all.push_back({d.at, {}, color, .7f * (1 - d.age / seconds), size * (1 - .7f * d.age / seconds), 0});
        return &line;
    }
};
Script script({"TrailRendererComponent",
               "A glowing line behind an object that moves: a sword, a bullet or a car",
               {{"seconds", .5f, .05f, 60, false, "Until it fades away"},
                {"size", .2f, .01f, 20, false, "Meters across"},
                {"glow", 3, 0, 100, false, "0: like smoke"},
                {"red", .4f, 0, 1, false, "Color"},
                {"green", .8f, 0, 1, false, "Color"},
                {"blue", 1, 0, 1, false, "Color"},
                {"channel", 0, 0, 64, true, "Only while this channel is on. 0: always"}},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
}
