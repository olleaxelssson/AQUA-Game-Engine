#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    bool least;
    std::vector<std::string> names;
    explicit Code(const Component& c) : least(c.values.at("least") > 0), names(splitNames(c.text)) {}
    void start() override {
        if (names.empty())
            throw std::runtime_error("write the names of the objects");
        if (names.size() != 2)
            throw std::runtime_error("write two names, with a comma between them");
    }
    void update(float) override {
        const float now = world->kept(names[0]), best = world->kept(names[1], least ? 1e9f : now);
        if (now != 0 || !least)
            world->keep(names[1], least ? std::min(best, now) : std::max(best, now));
    }
};
Script script({.name = "BestNumberComponent",
               .help = "Keeps the best that another number ever was: a high score or the longest jump. Text: the number and the name for the best one, such as score, best",
               .fields = {{"least", 0, 0, 1, true, "The smallest is the best, as for a time"}},
               .make = makeBehaviour<Code>,
               .text = true});
}
