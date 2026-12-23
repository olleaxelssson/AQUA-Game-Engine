#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    std::vector<std::string> names;
    bool done = false;
    std::vector<size_t> all;
    std::minstd_rand random{std::random_device{}()};
    explicit Code(const Component& c) : names(splitNames(c.text)) {}
    float any(float low, float high) {
        return low + (high - low) * float(random() % 10001) / 10000;
    }
    void start() override {
        if (names.empty())
            throw std::runtime_error("write the names of the objects");
        for (auto& name : names)
            for (auto i : world->find(name))
                all.push_back(i);
        if (all.empty())
            throw std::runtime_error("no object has this name");
    }
    void update(float) override {
        if (done || !world->walker())
            return;
        done = true;
        const auto at = world->position(all[std::min(all.size() - 1, size_t(any(0, float(all.size()))))]);
        world->place(at), world->checkpoint(at);
    }
    std::vector<float> save() const override { return {float(done)}; }
    void load(const std::vector<float>& v) override { done = v.at(0) > 0; }
};
Script script({.name = "RandomStartComponent",
               .help = "The player begins at one of some objects, another one each time. Text: the names of those objects",
               .make = makeBehaviour<Code>,
               .text = true});
}
