#include <engine/component.hpp>
#include <engine/flat.hpp>
#include <engine/interface.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float first, second, reach;
    int fight, phases[2];
    bool on = false, sent[2]{};
    std::string name;
    std::vector<Control> parts;
    explicit Code(const Component& c)
        : first(c.values.at("first") / 100), second(c.values.at("second") / 100), reach(c.values.at("reach")), fight(int(c.values.at("fight"))),
          phases{int(c.values.at("channel_1")), int(c.values.at("channel_2"))}, name(c.text.empty() ? "Boss" : c.text) {}
    void start() override {
        auto* life = findComponent(world->object(self), "HealthComponent");
        if (!life || !life->values.contains("who") || life->values.at("who") < 1)
            throw std::runtime_error("add HealthComponent before it, with This object");
        parts.push_back(part("Canvas", "", {{"order", 4}}));
        parts.push_back(part("Text", name, {{"anchor_y", 0}, {"y", 26}, {"width", 700}, {"height", 34}, {"size", 26}, {"align", 1}}));
        parts.push_back(part("Image", "", {{"anchor_y", 0}, {"y", 66}, {"width", 620}, {"height", 18}, {"red", .05f}, {"green", .05f}, {"blue", .07f}, {"opacity", .8f}, {"corner", 4}}));
        parts.push_back(part("Image", "", {{"anchor_y", 0}, {"y", 69}, {"width", 612}, {"height", 12}, {"red", .85f}, {"green", .18f}, {"blue", .15f}, {"corner", 3}}));
    }
    void tell(bool now) {
        if (now == on)
            return;
        on = now;
        if (fight)
            world->send(fight, on);
    }
    void update(float) override {
        if (world->hidden().contains(self))
            return tell(false);
        const bool close = world->walker() && length(world->middle() - world->position(self)) < reach * (on ? 1.5f : 1);
        tell(close);
        auto& life = findComponent(world->object(self), "HealthComponent")->values;
        const float most = life.contains("most") ? life.at("most") : findComponent("HealthComponent")->fields[1].value;
        const float now = life.contains("now") ? life.at("now") / most : 1, wide = std::max(1.f, 612 * now);
        parts[3].settings.values["width"] = wide, parts[3].settings.values["x"] = (wide - 612) / 2;
        const float when[]{first, second};
        for (int i = 0; i < 2; i++)
            if (phases[i] && !sent[i] && now <= when[i])
                world->send(phases[i], sent[i] = true);
    }
    std::vector<Control*> screen() override { return on ? pointers(parts) : std::vector<Control*>{}; }
    std::vector<float> save() const override { return {float(sent[0]), float(sent[1])}; }
    void load(const std::vector<float>& v) override {
        for (int i = 0; i < 2; i++)
            if (v.at(size_t(i)) > 0 && phases[i])
                world->send(phases[i], sent[i] = true);
    }
};
Script script({.name = "BossPhaseComponent",
               .help = "A big bar with the name in the text, and channels that go on as its health falls: new weapons, doors, music. Its HealthComponent is for This object",
               .fields = {{"reach", 25, 1, 10000, false, "Meters from which the fight begins"},
                          {"fight", 0, 0, 64, true, "On during the fight. 0: none"},
                          {"first", 66, 0, 100, false, "Percent of its health"},
                          {"channel_1", 0, 0, 64, true, "On from there. 0: none"},
                          {"second", 33, 0, 100, false, "Percent of its health"},
                          {"channel_2", 0, 0, 64, true, "On from there. 0: none"}},
               .make = makeBehaviour<Code>,
               .text = true});
}
