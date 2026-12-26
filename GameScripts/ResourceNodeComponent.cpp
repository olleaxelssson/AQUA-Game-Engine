#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float back, gone = 0;
    int amount, holds, left;
    std::string name;
    explicit Code(const Component& c) : back(c.values.at("back")), amount(int(c.values.at("amount"))), holds(int(c.values.at("holds"))), left(holds), name(c.text) {}
    void start() override {
        if (name.empty())
            throw std::runtime_error("write what it gives, such as wood");
        world->keep(name, world->kept(name));
    }
    void hurt(size_t who, float amount_, Vec3) override {
        if (who != self || amount_ <= 0 || left <= 0)
            return;
        left--, world->keep(name, world->kept(name) + float(amount));
        if (!world->object(self).sound.file.empty())
            world->play(self);
        if (left <= 0)
            gone = back, world->show(self, false);
    }
    void update(float dt) override {
        if (left <= 0 && back > 0 && (gone -= dt) <= 0)
            left = holds, world->show(self, true);
    }
    std::vector<float> save() const override { return {float(left), gone}; }
    void inspect(Values& v) override { v("left", left), v("gone", gone); }
    void load(const std::vector<float>& v) override {
        left = int(v.at(0)), gone = v.at(1);
        if (left <= 0)
            world->show(self, false);
    }
};
Script script({.name = "ResourceNodeComponent",
               .help = "A tree or a rock: each hit of MeleeComboComponent or WeaponComponent gives some of what the text says, such as wood, until it is empty",
               .fields = {{"amount", 1, 1, 100000, true, "For each hit"},
                          {"holds", 5, 1, 100000, true, "Hits until it is empty"},
                          {"back", 30, 0, 100000, false, "Seconds until it is there again. 0: never"}},
               .needs = ComponentType::Needs::Solid,
               .make = makeBehaviour<Code>,
               .text = true});
}
