#include <engine/component.hpp>
#include <engine/flat.hpp>
#include <engine/math.hpp>
#include <engine/studio.hpp>
#include <format>
using namespace engine;
namespace {
struct Code : Behaviour {
    float speed, reach, at = -1, late = -1; // at, late: meters that the player and the companion have climbed. -1: they do not climb.
    int during, done;
    bool line, paid = false, sent = false;
    std::string words;
    size_t end = 0;
    Deal deal;
    Vec3 path[3];
    std::vector<size_t> friends, after; // after: those of them that come along now.
    Particles rope;
    explicit Code(const Component& c)
        : speed(c.values.at("speed")), reach(c.values.at("reach")), during(int(c.values.at("during"))), done(int(c.values.at("done"))), line(c.values.at("line") > 0), words(c.text) {}
    void start() override {
        if (world->plane() != Plane::None)
            throw std::runtime_error("it is for 3D levels");
        const auto middle = words.find('=');
        if (middle != words.npos)
            deal.costs = Deal::list(words.substr(0, middle));
        std::vector<size_t> ends;
        for (auto& one : Deal::list(middle == words.npos ? words : words.substr(middle + 1)))
            if (auto found = world->find(one.first); !found.empty())
                ends.push_back(found[0]);
            else
                deal.gives.push_back(one);
        if (ends.size() != 1 || ends[0] == self)
            throw std::runtime_error("write the name of the object at the other end, or: pitons 1 = Ledge");
        end = ends[0];
        for (size_t i = 0; i < world->size(); i++)
            if (findComponent(world->object(i), "CompanionFollowComponent"))
                friends.push_back(i);
        const Vec3 a = world->position(self), b = world->position(end), way = flat(b - a);
        path[0] = a, path[2] = b;
        // Along a wall: up and then over its edge. Over a gap: straight.
        path[1] = length(way) > 2.5f ? mix(a, b, .5f) : b.y > a.y ? Vec3{a.x, b.y, a.z} : Vec3{b.x, a.y, b.z};
        if (!line)
            return;
        const Vec3 up{0, length(way) > 2.5f ? 2.f : .05f, 0};
        addLine(rope, a + up, path[1] + up, {.62f, .55f, .42f}, .05f, 1), addLine(rope, path[1] + up, b + up, {.62f, .55f, .42f}, .05f, 1);
    }
    float all() const { return length(path[1] - path[0]) + length(path[2] - path[1]); }
    Vec3 point(float far) const {
        const float one = length(path[1] - path[0]), two = length(path[2] - path[1]);
        return far < one ? mix(path[0], path[1], far / one) : two > 0 ? mix(path[1], path[2], std::min(1.f, (far - one) / two)) : path[2];
    }
    void follow(float dt) {
        late += speed * dt;
        const bool there = late >= all();
        const auto way = flat(path[2] - path[0]);
        for (size_t i : after) {
            world->pace(i, 0); // It does not walk now.
            world->move(i, point(late), {0, -std::atan2(way.x, way.z), 0});
            for (auto& clip : world->clips(i))
                if (clip == "Climb")
                    world->cover(i, clip, .2f);
        }
        if (there)
            late = -1;
    }
    void update(float dt) override {
        if (late >= 0)
            follow(dt);
        const auto* walker = world->walker();
        if (!walker || world->hidden().contains(self)) {
            at = -1;
            return;
        }
        if (at < 0) {
            const float far = length(world->position(self) - walker->feet());
            if (far > reach || world->riding())
                return;
            if (const auto missing = paid ? Deal::List{} : deal.missing(*world); !missing.empty())
                return world->hint("It needs " + Deal::say(missing), far);
            const float up = path[2].y - path[0].y;
            if (world->use(Act::Use, up > .8f ? "Climb" : up < -.8f ? "Climb down" : "Cross", far)) {
                at = 0;
                if (!paid)
                    deal.make(*world), paid = true;
                if (during)
                    world->send(during, sent = true);
                if (!world->object(self).sound.file.empty())
                    world->play(self);
            }
            return;
        }
        at += speed * dt;
        world->place(point(at));
        if (at < all())
            return;
        at = -1, after = friends;
        std::erase_if(after, [&](size_t i) { // Not who waits at the other end.
            const Vec3 p = world->position(i);
            return world->hidden().contains(i) || length(p - path[2]) < length(p - path[0]);
        });
        late = after.empty() ? -1.f : 0.f;
        world->launch(0);
        if (std::exchange(sent, false))
            world->send(during, false);
        if (done)
            world->send(done, true);
    }
    const Particles* particles() override { return line ? &rope : nullptr; }
    void inspect(Values& v) override { v("at", at), v("late", late), v("paid", paid), v("sent", sent); }
    void load(const std::vector<float>& v) override {
        Behaviour::load(v);
        if (sent)
            world->send(during, true);
    }
};
Script script({.name = "ClimbLineComponent",
               .help = "A place to climb: with E, the player goes from here to the object with the name in the text, up or down a wall or over a gap. Objects with CompanionFollowComponent come after. With a price that "
                       "is paid once, and what it gives: pitons 1 = Ledge, or pitons 1 = tally 1, Ledge. Put both objects at the height of the feet. For the way back, give the other one this component too",
               .fields = {{"speed", 1.6f, .1f, 50, false, "Meters per second"},
                          {"reach", 1.2f, .1f, 50, false, "Meters from the feet of the player"},
                          {"line", 1, 0, 1, true, "A rope shows the way"},
                          {"during", 0, 0, 64, true, "This channel is on while the player climbs, such as for a Clip. 0: none"},
                          {"done", 0, 0, 64, true, "This channel goes on when the player is there. 0: none"}},
               .make = makeBehaviour<Code>,
               .text = true});
}
