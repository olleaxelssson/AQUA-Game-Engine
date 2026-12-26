#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float cools, more;
    int most, channel, on = 0;
    std::string names;
    std::set<size_t> guarded;
    float now = 0, calm = 0;
    explicit Code(const Component& c)
        : cools(c.values.at("cools")), more(c.values.at("more")), most(int(c.values.at("most"))), channel(int(c.values.at("channel"))), names(c.text) {}
    void start() override {
        for (auto& one : splitNames(names))
            for (auto i : world->find(one))
                guarded.insert(i);
        if (guarded.empty())
            throw std::runtime_error("write the names of those that the player must not hurt");
        if (channel + most - 1 > 64)
            throw std::runtime_error("its last channel is above 64");
        now = std::min(float(most), world->kept("wanted"));
    }
    void hurt(size_t who, float amount, Vec3) override {
        if (amount > 0 && guarded.contains(who))
            now = std::min(float(most), now + more), calm = 0;
    }
    void update(float dt) override {
        if ((calm += dt) > cools)
            now = std::max(0.f, std::ceil(now) - 1), calm = 0;
        const int stars = int(std::ceil(now - .001f));
        for (; on < stars; on++)
            world->send(channel + on, true);
        for (; on > stars; on--)
            world->send(channel + on - 1, false);
        world->keep("wanted", float(stars));
    }
};
Script script({.name = "BountyWantedComponent",
               .help = "Stars for hurting the objects with the names in the text, such as Citizen, Guard. Each star turns one more channel on, for a SpawnerComponent of guards. {wanted} shows them",
               .fields = {{"more", .5f, .01f, 10, false, "Stars for one hit"},
                          {"cools", 20, .1f, 10000, false, "Seconds without a hit until one star goes away"},
                          {"most", 5, 1, 10, true, "The most stars"},
                          {"channel", 10, 1, 64, true, "The channel of the first star. The next stars have the channels after it"}},
               .make = makeBehaviour<Code>,
               .text = true, .names = true});
}
