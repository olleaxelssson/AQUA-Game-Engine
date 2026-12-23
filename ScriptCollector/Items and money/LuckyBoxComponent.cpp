#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float again, reach;
    std::string words;
    float left = 0, wait = 0;
    bool open = false;
    std::string got;
    std::minstd_rand random{std::random_device{}()};
    explicit Code(const Component& c) : again(c.values.at("again")), reach(c.values.at("reach")), words(c.text) {}
    float any(float low, float high) {
        return low + (high - low) * float(random() % 10001) / 10000;
    }
    float away() const { return world->walker() ? length(world->middle() - world->position(self)) : 1e9f; }
    void sound() {
        if (!world->object(self).sound.file.empty())
            world->play(self);
    }
    void start() override {
        if (words.empty())
            throw std::runtime_error("write the words");
    }
    void update(float dt) override {
        wait -= dt;
        if (left > 0)
            left -= dt, world->label(world->position(self) + Vec3{0, 1.3f, 0}, got, {1, .88f, .45f}, 26);
        const float far = away();
        if (open && (again <= 0 || wait > 0))
            return;
        open = false;
        if (far > reach || !world->use(Act::Use, "Open", far))
            return;
        const auto all = splitNames(words, '|');
        got = all[std::min(all.size() - 1, size_t(any(0, float(all.size()))))];
        for (auto& [name, amount] : Deal::list(got))
            world->keep(name, world->kept(name) + amount);
        open = true, wait = again, left = 2.5f, sound();
    }
    std::vector<float> save() const override { return {float(open), wait}; }
    void load(const std::vector<float>& v) override { open = v.at(0) > 0, wait = v.at(1); }
};
Script script({.name = "LuckyBoxComponent",
               .help = "The player opens it with E and gets one of some things by chance. Text: the things, such as: coins 5 | coins 50 | key 1",
               .fields = {{"again", 0, 0, 100000, false, "Seconds until it is full again. 0: never"},
                          {"reach", 2, .1f, 100, false, "Meters from the player"}},
               .make = makeBehaviour<Code>,
               .text = true});
}
