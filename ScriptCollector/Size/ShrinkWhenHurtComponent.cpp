#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float hits, least;
    float taken = 0;
    Vec3 full;
    explicit Code(const Component& c) : hits(c.values.at("hits")), least(c.values.at("least")) {}
    void sound() {
        if (!world->object(self).sound.file.empty())
            world->play(self);
    }
    void start() override { full = world->object(self).transform.scale; }
    void hurt(size_t who, float amount, Vec3) override {
        if (who != self || taken >= hits)
            return;
        taken = std::max(0.f, taken + amount);
        world->resize(self, full * mix(1.f, least, std::min(1.f, taken / hits)));
        if (taken >= hits)
            sound(), world->show(self, false);
    }
    std::vector<float> save() const override { return {taken}; }
    void load(const std::vector<float>& v) override { taken = v.at(0); }
};
Script script({"ShrinkWhenHurtComponent",
               "Each hit makes it smaller. When it is small enough it goes away: ice, a slime or a shield",
               {{"hits", 100, .1f, 1000000, false, "The damage after which it is gone"},
                {"least", .3f, .01f, 1, false, "The part of its size just before that"}},
               ComponentType::Needs::Still,
               makeBehaviour<Code>});
}
