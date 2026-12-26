#include <engine/component.hpp>
#include <engine/math.hpp>
#include <format>
using namespace engine;
namespace {
struct Code : Behaviour {
    float grid, reach;
    int channel, copies;
    std::string words;
    std::vector<size_t> pieces;
    Deal deal;
    bool wasDown = true, wasTurn = true;
    int turn = 0;
    Particles frame;
    explicit Code(const Component& c) : grid(c.values.at("grid")), reach(c.values.at("reach")), channel(int(c.values.at("channel"))), copies(int(c.values.at("copies"))), words(c.text) { frame.glow = 1; }
    void start() override {
        if (world->plane() != Plane::None)
            throw std::runtime_error("it is for 3D levels");
        const auto middle = words.find('=');
        const auto names = splitNames(middle == words.npos ? words : words.substr(middle + 1));
        if (names.size() != 1)
            throw std::runtime_error("write the name of the pieces, or: wood 2 = Wall");
        if (middle != words.npos)
            deal.costs = Deal::list(words.substr(0, middle));
        pieces = world->find(names[0]);
        for (auto i : pieces)
            if (world->object(i).body == Body::Dynamic || world->object(i).components.empty() || world->object(i).parent >= 0)
                throw std::runtime_error("each " + names[0] + " needs a script, such as HealthComponent with This object, a body that is not Dynamic, and no parent");
        if (pieces.empty())
            throw std::runtime_error("no object is named " + names[0]);
        for (auto i : pieces)
            world->show(i, false);
        for (int k = int(pieces.size()); k < copies; k++)
            world->copy(pieces[0]);
    }
    void made(size_t object) override { pieces.push_back(object); }
    void update(float) override {
        frame.all.clear();
        const bool down = world->held(Act::Attack), press = !std::exchange(wasDown, down) && down;
        const bool key = world->held(Act::Reload), turns = !std::exchange(wasTurn, key) && key;
        if (!world->walker() || world->riding() || (channel && !world->on(channel)))
            return;
        const auto piece = std::find_if(pieces.begin(), pieces.end(), [&](size_t i) { return world->hidden().contains(i); });
        if (piece == pieces.end())
            return world->hint("No pieces left", 0);
        if (turns)
            turn = (turn + 1) % 4;
        const auto from = world->middle() + Vec3{0, .6f, 0};
        const auto hit = world->physics().raycast(from, world->aim(), reach);
        if (!hit)
            return;
        auto size = world->object(*piece).transform.scale;
        if (turn % 2)
            std::swap(size.x, size.z);
        const auto snap = [&](float v) { return (std::floor(v / grid) + .5f) * grid; };
        const auto by = hit->point + hit->normal * .02f;
        const float base = hit->normal.y > .5f ? hit->point.y : std::floor((by.y + .02f) / grid) * grid;
        Vec3 at{snap(by.x), base + size.y / 2, snap(by.z)};
        if (std::find(pieces.begin(), pieces.end(), hit->object) != pieces.end() && world->physics().box(hit->object)) {
            const auto middle = world->position(hit->object);
            const auto box = world->physics().box(hit->object);
            for (auto axis : {&Vec3::x, &Vec3::y, &Vec3::z})
                if (std::abs(hit->normal.*axis) > .7f)
                    at.*axis = middle.*axis + std::copysign(std::abs(box->axes[0].*axis) + std::abs(box->axes[1].*axis) + std::abs(box->axes[2].*axis) + size.*axis / 2, hit->normal.*axis);
                else if (axis != &Vec3::y)
                    at.*axis = middle.*axis + std::round((hit->point.*axis - middle.*axis) / grid) * grid;
        }
        const auto inside = [&](Vec3 p, float more) { return std::abs(p.x - at.x) < size.x / 2 + more && std::abs(p.y - at.y) < size.y / 2 + more && std::abs(p.z - at.z) < size.z / 2 + more; };
        bool free = !inside(world->middle(), .3f) && !inside(world->walker()->feet() + Vec3{0, .3f, 0}, .3f);
        const float gap = .1f;
        const Vec3 core{std::max(size.x - gap, .02f), std::max(size.y - gap, .02f), std::max(size.z - gap, .02f)};
        free = free && !world->physics().filled(at, core, hit->normal.y > .5f ? hit->object : SIZE_MAX);
        const auto missing = deal.missing(*world);
        const bool good = free && missing.empty();
        const Color color = good ? Color{.4f, 1, .5f} : Color{1, .3f, .25f};
        for (int axis = 0; axis < 3; axis++)
            for (int k = 0; k < 4; k++) {
                const float a = k & 1 ? .5f : -.5f, b = k & 2 ? .5f : -.5f;
                const auto corner = [&](float c) { return at + (axis == 0 ? Vec3{c * size.x, a * size.y, b * size.z} : axis == 1 ? Vec3{a * size.x, c * size.y, b * size.z} : Vec3{a * size.x, b * size.y, c * size.z}); };
                addLine(frame, corner(-.5f), corner(.5f), color, .04f);
            }
        if (!missing.empty())
            return world->hint("You need " + Deal::say(missing), 1);
        world->hint(Act::Attack, free ? "Build" + (deal.costs.empty() ? "" : " for " + Deal::say(deal.costs)) : "No room here", 1);
        if (!press || !good)
            return;
        deal.make(*world);
        world->move(*piece, at, {0, float(turn) * pi / 2, 0}), world->show(*piece, true);
        if (!world->object(self).sound.file.empty())
            world->play(self);
    }
    const Particles* particles() override { return &frame; }
};
Script script({.name = "GridPlacementComponent",
               .help = "The player builds with the hidden objects that have the name in the text, on a grid. The left mouse button places one, and R turns it. Text: Wall, or with a price: wood 2 = Wall",
               .fields = {{"grid", 1, .05f, 100, false, "Meters from one place to the next"},
                          {"reach", 8, 1, 200, false, "Meters"},
                          {"channel", 0, 0, 64, true, "Only while this channel is on. 0: always"},
                          {"copies", 0, 0, 2000, true, "Makes copies until there are this many. 0: only those in the level"}},
               .make = makeBehaviour<Code>,
               .text = true, .names = true});
}
