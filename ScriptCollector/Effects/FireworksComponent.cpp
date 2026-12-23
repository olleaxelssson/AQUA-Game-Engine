#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float height, every, size, wide;
    int channel;
    float wait = 0;
    struct Star {
        Vec3 at, way;
        Color color;
        float left;
        bool rocket;
    };
    std::vector<Star> stars;
    Particles dots;
    std::minstd_rand random{std::random_device{}()};
    explicit Code(const Component& c)
        : height(c.values.at("height")), every(c.values.at("every")), size(c.values.at("size")), wide(c.values.at("wide")), channel(int(c.values.at("channel"))) {}
    float any(float low, float high) {
        return low + (high - low) * float(random() % 10001) / 10000;
    }
    bool on() const { return !channel || world->on(channel); }
    void sound() {
        if (!world->object(self).sound.file.empty())
            world->play(self);
    }
    void update(float dt) override {
        if (on() && (wait -= dt) <= 0) {
            wait = every * any(.6f, 1.4f);
            static const Color colors[]{{1, .35f, .3f}, {1, .85f, .35f}, {.4f, 1, .55f}, {.4f, .7f, 1}, {.95f, .5f, 1}};
            const float up = height * any(.75f, 1.1f);
            stars.push_back({world->position(self) + Vec3{any(-wide, wide) / 2, 0, any(-wide, wide) / 2}, {any(-.6f, .6f), up, any(-.6f, .6f)}, colors[size_t(any(0, 4.99f))], 1, true});
        }
        std::vector<Star> more;
        for (auto& s : stars) {
            s.at += s.way * dt, s.left -= dt;
            if (!s.rocket)
                s.way = s.way * (1 - approach(1.8f, dt)) + Vec3{0, -1.6f * dt, 0};
            else if (s.left <= 0) {
                sound();
                for (int i = 0; i < 90; i++) {
                    const float y = 1 - 2 * (float(i) + .5f) / 90, a = float(i) * 2.4f, r = std::sqrt(1 - y * y);
                    more.push_back({s.at, Vec3{std::cos(a) * r, y, std::sin(a) * r} * (size * any(.8f, 1)), s.color, any(1.2f, 1.6f), false});
                }
            }
        }
        stars.insert(stars.end(), more.begin(), more.end());
        std::erase_if(stars, [](auto& s) { return s.left <= 0; });
    }
    const Particles* particles() override {
        dots.glow = 6, dots.stretch = .04f, dots.all.clear();
        for (auto& s : stars)
            dots.all.push_back({s.at, s.way, s.color, std::min(1.f, s.left), s.rocket ? .12f : .09f, 0});
        return &dots;
    }
};
Script script({"FireworksComponent",
               "Rockets go up and burst into stars of one color",
               {{"height", 12, 1, 500, false, "Meters"},
                {"every", 1.5f, .1f, 600, false, "Seconds between two rockets"},
                {"size", 5, .5f, 200, false, "Meters across a burst"},
                {"wide", 6, 0, 500, false, "Meters of the place where they start"},
                {"channel", 0, 0, 64, true, "Only while this channel is on. 0: always"}},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
}
