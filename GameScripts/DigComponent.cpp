#include <engine/component.hpp>
#include <engine/math.hpp>
#include <format>
using namespace engine;
namespace {
struct Code : Behaviour {
    float reach, radius, every, wait = 0;
    int material, channel;
    std::vector<std::string> names;
    Particles frame;
    explicit Code(const Component& c)
        : reach(c.values.at("reach")), radius(c.values.at("radius")), every(c.values.at("every")), material(int(c.values.at("material"))), channel(int(c.values.at("channel"))), names(splitNames(c.text)) {
        frame.glow = 1;
        names.resize(4);
    }
    void start() override {
        if (world->plane() != Plane::None)
            throw std::runtime_error("it is for 3D levels");
        for (auto& name : names)
            if (!name.empty())
                world->keep(name, world->kept(name));
    }
    void update(float dt) override {
        frame.all.clear();
        wait = std::max(0.f, wait - dt);
        if (!world->walker() || world->riding() || (channel && !world->on(channel)))
            return;
        const auto cell = world->cell(world->middle() + Vec3{0, .6f, 0}, world->aim(), reach);
        if (!cell)
            return;
        const float half = radius > 0 ? radius : cell->size / 2;
        const Vec3 middle = radius > 0 ? cell->point : cell->middle;
        for (int axis = 0; axis < 3; axis++)
            for (int k = 0; k < 4; k++) {
                const float a = k & 1 ? half : -half, b = k & 2 ? half : -half;
                const auto corner = [&](float c) { return middle + (axis == 0 ? Vec3{c, a, b} : axis == 1 ? Vec3{a, c, b} : Vec3{a, b, c}); };
                if (radius <= 0)
                    addLine(frame, corner(-half), corner(half), {1, 1, 1}, .02f, .5f);
            }
        const auto& name = names[size_t(material)];
        const bool free = name.empty() || world->kept(name) > 0;
        world->hint(Act::Attack, "Dig", 1);
        if (wait > 0)
            return;
        std::array<float, 4> some{};
        if (world->held(Act::Attack)) {
            some = world->dig(radius > 0 ? cell->point : cell->middle, radius);
            for (size_t k = 0; k < some.size(); k++)
                if (!names[k].empty() && some[k] > 0)
                    world->keep(names[k], world->kept(names[k]) + some[k]);
        } else if (world->held(Act::Aim) && free) {
            some = world->fill(radius > 0 ? cell->point : cell->beside, radius, material);
            if (!name.empty())
                world->keep(name, std::max(0.f, world->kept(name) - some[size_t(material)]));
        }
        if (some[0] + some[1] + some[2] + some[3] <= 0)
            return;
        wait = every;
        if (!world->object(self).sound.file.empty())
            world->play(self);
    }
    const Particles* particles() override { return &frame; }
};
Script script({.name = "DigComponent",
               .help = "The player digs in the ground of a Voxels: the left mouse button takes some away, the right one puts some there. Text: names for the four materials, such as earth, stone, gold. Then digging counts cubic meters, and building needs them",
               .fields = {{"radius", 1, 0, 20, false, "Meters. 0: one cell at a time, for blocks"},
                          {"reach", 5, 1, 200, false, "Meters"},
                          {"every", .2f, .02f, 60, false, "Seconds from one time to the next"},
                          {"material", 0, 0, 3, true, "What the right mouse button puts there", "Top\0Below the top\0Veins\0By hand\0"},
                          {"channel", 0, 0, 64, true, "Only while this channel is on. 0: always"}},
               .make = makeBehaviour<Code>,
               .text = true});
}
