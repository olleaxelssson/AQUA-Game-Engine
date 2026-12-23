#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float reach, height, size;
    std::string words;
    explicit Code(const Component& c) : reach(c.values.at("reach")), height(c.values.at("height")), size(c.values.at("size")), words(c.text) {}
    float away() const { return world->walker() ? length(world->middle() - world->position(self)) : 1e9f; }
    void start() override {
        if (words.empty())
            throw std::runtime_error("write the words");
    }
    void update(float) override {
        const float far = away();
        if (far > reach || world->hidden().contains(self))
            return;
        std::string text = words;
        for (size_t from = 0; (from = text.find('{', from)) != text.npos;) {
            const auto to = text.find('}', from);
            if (to == text.npos)
                break;
            const auto number = std::to_string(int(std::round(world->kept(text.substr(from + 1, to - from - 1)))));
            text.replace(from, to - from + 1, number), from += number.size();
        }
        world->label(world->position(self) + Vec3{0, world->object(self).transform.scale.y / 2 + height, 0}, text, {1, 1, 1}, size);
    }
};
Script script({.name = "PriceTagComponent",
               .help = "Words over this object while the player is near. {coins} in the text shows a kept number, such as: Sword, you have {coins}",
               .fields = {{"reach", 5, .1f, 1000, false, "Meters"},
                          {"height", .6f, -100, 100, false, "Meters over the object"},
                          {"size", 22, 4, 200, false, "Of the letters"}},
               .make = makeBehaviour<Code>,
               .text = true});
}
