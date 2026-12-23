#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    static constexpr float step = .1f;
    int channel;
    std::vector<Vec3> best, now;
    float time = 0, foot = 0;
    bool runs = false;
    explicit Code(const Component& c) : channel(int(c.values.at("channel"))) {}
    void start() override {
        if (world->object(self).parent >= 0)
            throw std::runtime_error("it must have no parent");
        foot = footOf(world->object(self));
        world->show(self, false);
    }
    void update(float dt) override {
        auto* walker = world->walker();
        const bool on = world->on(channel) && walker;
        if (on && !runs)
            now.clear(), time = 0;
        if (!on && runs && walker && now.size() > 5 && (best.empty() || now.size() < best.size()))
            best = now, world->keep("best", std::round(time * 10) / 10);
        if (runs != on)
            world->show(self, on && !best.empty());
        runs = on;
        if (!on)
            return;
        time += dt;
        while (float(now.size()) * step <= time && now.size() < 36000)
            now.push_back(walker->feet());
        if (best.empty())
            return;
        const float at = time / step;
        const size_t i = std::min(size_t(at), best.size() - 1), next = std::min(i + 1, best.size() - 1);
        const auto way = best[next] - best[i];
        auto turn = world->object(self).transform.rotation;
        if (world->plane() == Plane::None && length(flat(way)) > .02f)
            turn.y = -std::atan2(way.x, way.z);
        world->move(self, mix(best[i], best[next], std::min(1.f, at - float(i))) + Vec3{0, world->plane() == Plane::Above ? 0 : foot, 0}, turn);
    }
    std::vector<float> save() const override {
        std::vector<float> out;
        for (auto& p : best)
            out.insert(out.end(), {p.x, p.y, p.z});
        return out;
    }
    void load(const std::vector<float>& v) override {
        for (size_t i = 0; i + 2 < v.size(); i += 3)
            best.push_back({v[i], v[i + 1], v[i + 2]});
    }
};
Script script({"GhostReplayComponent",
               "Runs the best race of the player again, next to the player. {best} shows the seconds. Give it no body",
               {{"channel", 1, 1, 64, true, "On while the race runs"}},
               ComponentType::Needs::Still,
               makeBehaviour<Code>});
}
