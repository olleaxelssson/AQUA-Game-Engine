#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float wide, deep, gap, slope;
    int seed;
    std::string names;
    explicit Code(const Component& c)
        : wide(c.values.at("wide")), deep(c.values.at("deep")), gap(c.values.at("gap")), slope(std::cos(c.values.at("slope") * pi / 180)), seed(int(c.values.at("seed"))), names(c.text) {}
    void start() override {
        if (names.empty())
            throw std::runtime_error("write the names of the objects, such as Tree, Rock");
        std::minstd_rand random(seed ? unsigned(seed) : std::random_device{}());
        random.discard(5);
        auto part = [&] { return float(random() % 20001) / 10000 - 1; };
        const auto middle = world->position(self);
        std::vector<size_t> all;
        for (auto& one : splitNames(names))
            for (auto i : world->find(one))
                if (i != self)
                    all.push_back(i);
        for (auto i : all)
            if (world->object(i).body == Body::Fixed && world->object(i).components.empty())
                throw std::runtime_error("each " + world->object(i).name + " with a Static body needs a script, so that it can move");
        std::vector<Vec3> used;
        for (auto i : all)
            world->show(i, false);
        for (auto i : all)
            for (int k = 0; k < 60; k++) {
                auto at = middle + (world->plane() == Plane::Above ? Vec3{part() * wide / 2, part() * deep / 2, 0} : Vec3{part() * wide / 2, 0, world->plane() == Plane::None ? part() * deep / 2 : 0});
                if (std::any_of(used.begin(), used.end(), [&](Vec3 u) { return length(world->ground(u - at)) < gap; }))
                    continue;
                if (world->plane() != Plane::Above) {
                    const auto floor = world->physics().raycast(at, {0, -1, 0}, 1000);
                    if (!floor || floor->normal.y < slope)
                        continue;
                    at = floor->point + Vec3{0, footOf(world->object(i)), 0};
                }
                used.push_back(at), world->bring(i, at);
                if (world->plane() == Plane::None && world->object(i).body != Body::Dynamic)
                    world->move(i, at, {0, part() * pi, 0});
                break;
            }
        world->keep("placed", float(used.size()));
    }
};
Script script({.name = "FoliageScatterComponent",
               .help = "When play starts, it puts the objects with the names in the text at random places on the ground below it. Text: Tree, Rock, Chest",
               .fields = {{"wide", 20, .1f, 100000, false, "Meters along X"},
                          {"deep", 20, .1f, 100000, false, "Meters along Z, or along Y from above"},
                          {"gap", 1.5f, 0, 1000, false, "Meters between two"},
                          {"slope", 35, 1, 90, false, "Not on ground that is steeper, in degrees"},
                          {"seed", 1, 0, 1000000, true, "Each number gives other places. 0: other places each time"}},
               .make = makeBehaviour<Code>,
               .text = true});
}
