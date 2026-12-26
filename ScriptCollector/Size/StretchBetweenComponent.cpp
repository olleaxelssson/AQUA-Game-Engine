#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float thick;
    std::vector<std::string> names;
    size_t from = 0, to = 0;
    explicit Code(const Component& c) : thick(c.values.at("thick")), names(splitNames(c.text)) {}
    void start() override {
        if (world->object(self).parent >= 0)
            throw std::runtime_error("it must have no parent");
        if (world->plane() != Plane::None)
            throw std::runtime_error("it is for 3D levels");
        if (names.size() != 2)
            throw std::runtime_error("write two names, with a comma between them");
        for (auto* end : {&from, &to}) {
            const auto all = world->find(names[end == &from ? 0 : 1]);
            if (all.empty())
                throw std::runtime_error("no object is named " + names[end == &from ? 0 : 1]);
            *end = all[0];
        }
    }
    void update(float) override {
        const auto a = world->position(from), b = world->position(to), way = b - a;
        const float far = std::max(length(way), .001f);
        world->resize(self, {thick, thick, far});
        world->move(self, mix(a, b, .5f), {std::atan2(way.y, length(flat(way))), -yawOf(way), 0});
    }
};
Script script({.name = "StretchBetweenComponent",
               .help = "Reaches from one object to another: a rope, a pipe or a beam. Its blue axis gets long. Text: two names, such as Hook, Boat",
               .fields = {{"thick", .1f, .001f, 100, false, "Meters"}},
               .needs = ComponentType::Needs::Still,
               .make = makeBehaviour<Code>,
               .text = true, .names = true});
}
