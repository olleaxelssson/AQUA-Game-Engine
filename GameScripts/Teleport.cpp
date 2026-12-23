#include <engine/component.hpp>
#include <engine/flat.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    std::string name;
    size_t to = 0;
    bool back = false; // The other end is a Teleport too.
    explicit Code(const Component& c) : name(c.text) {}
    void start() override {
        auto found = world->find(name);
        std::erase(found, self);
        if (found.empty())
            throw std::runtime_error(name.empty() ? "write the name of the object where the player arrives" : "no other object is named " + name);
        to = found[0];
        back = findComponent(world->object(to), "Teleport");
    }
    void touch(size_t other, bool begin) override {
        if (other != player || !begin)
            return;
        if (world->kept("arrives") > 0) // From the other end: stay here.
            return world->keep("arrives", 0);
        auto at = world->position(to);
        if (auto box = world->object(to).trigger ? std::nullopt : world->physics().box(to); box && world->plane() != Plane::Above) // On top of it.
            at.y = box->center.y + std::abs(box->axes[0].y) + std::abs(box->axes[1].y) + std::abs(box->axes[2].y) + .02f;
        if (world->plane() != Plane::None)
            at.z = 0; // A picture can lie behind the player.
        world->keep("arrives", back);
        world->place(at);
        if (!world->object(self).sound.file.empty())
            world->play(self);
    }
};
Script script({.name = "Teleport",
               .help = "Takes the player who touches it to another object. Text: the name of that object. Two of them can lead to each other",
               .needs = ComponentType::Needs::Solid,
               .make = makeBehaviour<Code>,
               .text = true});
} // namespace
