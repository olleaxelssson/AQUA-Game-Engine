#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float seconds, age = 0;
    explicit Code(const Component& c) : seconds(c.values.at("seconds")) {}
    void update(float dt) override {
        if (world->hidden().contains(self))
            age = 0;
        else if ((age += dt) > seconds)
            world->show(self, false);
    }
    std::vector<float> save() const override { return {age}; }
    void inspect(Values& v) override { v("age", age); }
    void load(const std::vector<float>& v) override { age = v.at(0); }
};
Script script({"LifetimeComponent",
               "Goes away after some time. A SpawnerComponent or LootDropComponent can bring it again",
               {{"seconds", 5, .05f, 36000, false, "How long it stays"}},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
}
