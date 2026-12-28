// Plays a story from a level to its end, as a person does: it reads what the screen says, clicks on the ground and on things, climbs
// and answers. It goes on into the next level. For levels with a fixed camera, ClickToWalkComponent and Navigation.
// StoryWalk <level> [--answers 1,2] [--visit Name,Name] [--stop Level] [--one] [--quiet]
// --one: only this level. --answers: which answer it gives to each question, from 1. --visit: things with a Press that it also uses, when it can go there.
#include <engine/math.hpp>
#include <engine/navigation.hpp>
#include <engine/playtest.hpp>
#include <engine/story.hpp>
#include <deque>
#include <format>
#include <iostream>
#include <ranges>
using namespace engine;
namespace {
struct Walk {
    Level level;
    PlayWorld w;
    double seconds = 0;
    int faults = 0;
    std::vector<int>& answers;
    bool quiet;
    std::string why; // The last walk stopped.
    Walk(Level l, const Transform& start, std::map<std::string, float> kept, std::vector<int>& answers_, bool quiet_) : level(std::move(l)), w(level, start.position), answers(answers_), quiet(quiet_) {
        for (auto& [name, value] : kept)
            w.parts.keep(name, value);
        w.body->place(w.home = w.sim.standing(start.position));
    }
    Vec3 feet() const { return w.body->feet(); }
    void say(const std::string& line) const {
        if (!quiet)
            std::cout << std::format("  {:6.1f} s  {}\n", seconds, line);
    }
    void fault(const std::string& line) { faults++, std::cout << std::format("  {:6.1f} s  FAULT {} (at {:.1f} {:.1f} {:.1f})\n", seconds, line, feet().x, feet().y, feet().z); }
    void step(int n = 1) {
        for (; n > 0 && !w.parts.leaving(); n--)
            w.step({.who = {led({}, w.parts)}}), seconds += FixedClock<>::step;
    }
    std::optional<Pointer> at(Vec3 to) const { // Nothing: it is not on the screen.
        const auto c = w.parts.eye();
        if (!c)
            return {};
        const auto ahead = unit(c->target - c->eye), right = unit(cross(c->up, ahead)), up = cross(ahead, right);
        const float x = dot(to - c->eye, right) / (c->ortho / 2 * 16 / 9), y = dot(to - c->eye, up) / (c->ortho / 2);
        if (std::abs(x) > .96f || std::abs(y) > .94f)
            return {};
        return pointAt(*c, x, y, 16.f / 9);
    }
    void click(Pointer p) {
        w.parts.point(p), step(2), p.held = true, w.parts.point(p), step(6), p.held = false, w.parts.point(p), step(2);
    }
    bool clicksOn(Vec3 to) const { // A click on this place of the ground goes there.
        const auto p = at(to);
        const auto hit = p ? w.parts.seen(p->from, p->way) : std::nullopt;
        return hit && hit->normal.y >= .6f && length(hit->point - to) < .5f; // A click on a wall goes to the ground before it.
    }
    static bool ends(const Route& r, Vec3 to, float radius = .6f) {
        return !r.points.empty() && length(flat(r.points.back().at - to)) <= radius && std::abs(r.points.back().at.y - to.y) < 1.2f;
    }
    Route route(Vec3 from, Vec3 to) const { return w.parts.navigation()->route(from, to); }
    bool walk(Vec3 to, float radius) { // Over the ground, with clicks.
        for (int clicks = 0; clicks < 14; clicks++) {
            if (w.parts.leaving() || (length(flat(to - feet())) <= radius && std::abs(to.y - feet().y) < 1.5f))
                return true;
            step(60); // The camera comes along.
            const auto way = route(feet(), to);
            std::vector<Vec3> all;
            for (int k = 0; k < 8; k++) // Beside the place, when something hides it.
                if (const Vec3 v = to + Vec3{std::cos(k * pi / 4), 0, std::sin(k * pi / 4)} * (radius * .7f); ends(route(feet(), v), v, .3f))
                    all.push_back(route(feet(), v).points.back().at);
            for (size_t i = 1; i < way.points.size(); i++) {
                const auto a = way.points[i - 1].at, b = way.points[i].at;
                for (float t = 0; t < 1; t += .4f / std::max(.4f, length(b - a)))
                    all.push_back(mix(a, b, t));
            }
            if (!way.points.empty())
                all.push_back(way.points.back().at);
            std::optional<Vec3> best;
            why = all.empty() ? "no route" : std::format("the route ends at {:.1f} {:.1f} {:.1f}", all.back().x, all.back().y, all.back().z);
            for (auto& v : all | std::views::reverse)
                if (!best && length(v - feet()) > .25f && clicksOn(v)) { // And no thing there that the click would use.
                    w.parts.point(at(v)), step(2);
                    if (auto thing = w.parts.picked())
                        why = "a click there would use " + w.parts.object(*thing).name;
                    else
                        best = v;
                }
            if (!best) {
                if (const auto p = at(to); !p)
                    why += ", and it is not on the screen";
                else if (const auto hit = w.parts.seen(p->from, p->way); hit && length(hit->point - to) > .5f)
                    why += std::format(", and {} at {:.1f} {:.1f} {:.1f} hides it", w.parts.object(hit->object).name, hit->point.x, hit->point.y, hit->point.z);
                return length(flat(to - feet())) <= radius;
            }
            if (std::getenv("WALK"))
                say(std::format("at {:.1f} {:.1f} {:.1f}, click {:.1f} {:.1f} {:.1f}", feet().x, feet().y, feet().z, best->x, best->y, best->z));
            click(*at(*best));
            auto was = feet();
            for (int still = 0, n = 0; still < 12 && n < 400; n++) { // Until it stands.
                step(6);
                still = length(feet() - was) < .01f ? still + 1 : 0, was = feet();
                if (w.parts.leaving() || length(flat(to - feet())) <= radius * .7f)
                    break;
            }
        }
        return w.parts.leaving() || length(flat(to - feet())) <= radius;
    }
    bool use(size_t thing) { // Click on it. The player goes there and uses it.
        const auto place = w.parts.position(thing);
        for (float up : {.0f, .4f, .9f, 1.4f, -.3f})
            if (auto p = at(place + Vec3{0, up, 0})) {
                w.parts.point(p), step(3);
                if (w.parts.picked() == thing)
                    return click(*p), true;
            }
        return false;
    }
    struct Climb {
        size_t object;
        Vec3 from, to;
        int done;
    };
    std::vector<Climb> climbs() const {
        std::vector<Climb> out;
        for (size_t i = 0; i < w.parts.size(); i++)
            if (auto* c = findComponent(w.parts.object(i), "ClimbLineComponent"); c && !w.parts.hidden().contains(i)) {
                auto words = c->text.substr(c->text.find('=') == std::string::npos ? 0 : c->text.find('=') + 1);
                for (auto& [name, n] : Deal::list(words))
                    if (auto end = w.parts.find(name); !end.empty())
                        out.push_back({i, w.parts.position(i), w.parts.position(end[0]), int(valueOf(*c, "done", 0))});
            }
        return out;
    }
    bool climb(const Climb& c) {
        if (!use(c.object)) { // Not on the screen from here.
            if (!walk(c.from, 1))
                return fault("cannot walk to the climb " + w.parts.object(c.object).name + ": " + why), false;
            step(60);
            if (!use(c.object))
                return fault("cannot click on the climb " + w.parts.object(c.object).name), false;
        }
        for (int n = 0; n < 40 * 120; n++) {
            step();
            if (length(flat(feet() - c.to)) < .5f && std::abs(feet().y - c.to.y) < .4f) {
                say("climbed " + w.parts.object(c.object).name + std::format(", pitons {:g}, tally {:g}", w.parts.kept("pitons"), w.parts.kept("tally")));
                return step(60), true;
            }
        }
        return fault("the climb " + w.parts.object(c.object).name + " does not get to its end"), false;
    }
    std::optional<std::vector<Climb>> plan(Vec3 to, float radius) const { // The climbs on the way there.
        const auto all = climbs();
        std::deque<std::pair<Vec3, std::vector<Climb>>> open{{feet(), {}}};
        std::set<size_t> been;
        while (!open.empty()) {
            auto [here, path] = open.front();
            open.pop_front();
            if (ends(route(here, to), to, radius))
                return path;
            for (auto& c : all)
                if (!been.contains(c.object) && ends(route(here, c.from), c.from, .9f)) {
                    been.insert(c.object);
                    auto next = path;
                    next.push_back(c), open.emplace_back(c.to, std::move(next));
                }
        }
        return {};
    }
    bool reach(Vec3 to, float radius, const std::string& name) {
        const auto dry = feet();
        for (int again = 0; again < 8; again++) {
            if (feet().y < std::min(dry.y, to.y) - 1) { // It fell: the way is not always there. Now it waits at the edge until it comes.
                walk(dry, 1);
                for (int n = 0; n < 300 && plan(to, radius); n++)
                    step(12);
                if (const auto part = route(feet(), to); !part.points.empty())
                    walk(part.points.back().at, .5f);
                for (int n = 0; n < 300 && !plan(to, radius); n++)
                    step(12);
            }
            const auto way = plan(to, radius);
            if (!way) {
                if (again < 7) { // It can open soon.
                    step(240);
                    continue;
                }
                return fault("no way to " + name), false;
            }
            if (way->empty()) {
                if (walk(to, radius))
                    return true;
                if (again > 5)
                    return fault("cannot walk to " + name + ": " + why), false;
                step(240);
            } else if (!climb(way->front()))
                return false;
        }
        return false;
    }
    bool press(size_t thing) {
        const auto& o = w.parts.object(thing);
        const auto near_ = valueOf(*findComponent(o, "Press"), "near", 2);
        const auto place = w.parts.position(thing) - Vec3{0, .5f, 0};
        const auto way = plan(place, near_ + .4f);
        if (!way || !way->empty() || !use(thing)) { // A climb comes first, or it is not on the screen from here.
            if (!reach(place, near_ + .4f, o.name))
                return false;
            step(90);
            if (!use(thing))
                return fault("cannot click on " + o.name), false;
        }
        return true;
    }
    // Until the story of this object has another step. False: it is stuck.
    bool one(const std::string& tale, const Story& story, int now) {
        const auto* n = story.find(now);
        const auto next = [&] { return w.parts.leaving() || int(w.parts.kept("story " + tale)) != now; };
        const auto wait = [&](float time) {
            for (int i = 0; i < int(time * 120) && !next(); i++)
                step();
            return next();
        };
        switch (n->kind) {
        case Story::Kind::Say:
        case Story::Kind::Choose: {
            const bool asks = n->kind == Story::Kind::Choose;
            size_t pick = 0;
            if (asks && !answers.empty())
                pick = size_t(answers.front() - 1), answers.erase(answers.begin());
            const auto words = asks ? n->ways[std::min(pick, n->ways.size() - 1)].text : "Continue";
            say((n->object.empty() ? "" : n->object + ": ") + n->text + (asks ? "  > " + words : ""));
            step(20);
            if (const auto who = w.parts.find(n->object); !who.empty() && findComponent(w.parts.object(who[0]), "CompanionFollowComponent"))
                if (const float far = length(w.parts.position(who[0]) - feet()); far > 12)
                    faults++, std::cout << std::format("  {:6.1f} s  FAULT {} talks from {:.0f} m away\n", seconds, n->object, far);
            for (auto& [i, c] : w.parts.controls())
                if (c->kind == Control::Kind::Button && c->settings.text == words) {
                    c->clicks++;
                    if (wait(3))
                        return true;
                    break;
                }
            return fault("no answer " + words), false;
        }
        case Story::Kind::Goal: {
            say("[" + n->text + "]");
            const auto to = w.parts.find(n->object);
            if (to.empty())
                return fault("no place " + n->object), false;
            if (!reach(w.parts.position(to[0]), n->value * .9f, n->object))
                return false;
            return wait(3) || (fault("is at " + n->object + " and nothing happens"), false);
        }
        case Story::Kind::Wait: {
            if (!n->text.empty())
                say("[" + n->text + "]");
            if (n->mode != 1)
                return wait(n->value + 60) || (fault("waits for ever"), false);
            const int channel = int(n->value);
            step(30);
            for (int tries = 0; tries < 4; tries++) {
                if (next())
                    return true;
                for (size_t i = 0; i < w.parts.size(); i++)
                    if (auto* c = findComponent(w.parts.object(i), "Press"); c && int(valueOf(*c, "channel", 1)) == channel && !w.parts.hidden().contains(i)) {
                        if (!press(i))
                            return false;
                        if (wait(12))
                            return say("used " + w.parts.object(i).name), true;
                    }
                for (auto& c : climbs())
                    if (c.done == channel) {
                        if (!reach(c.from, 1, w.parts.object(c.object).name) || !climb(c))
                            return false;
                        if (wait(3))
                            return true;
                    }
            }
            return wait(60) || (fault(std::format("nothing turns channel {} on: {}", channel, n->text)), false);
        }
        default: return wait(5) || (fault("a step that does not end"), false);
        }
    }
};
std::vector<std::string> names(const std::string& text) { return splitNames(text); }
} // namespace
int main(int count, char** args) try {
    std::filesystem::path file;
    std::vector<int> answers;
    std::vector<std::string> visit;
    std::string stop;
    std::map<std::string, float> kept;
    bool quiet = false, one = false;
    for (int i = 1; i < count; i++) {
        const std::string a = args[i];
        if (a == "--answers" && i + 1 < count) {
            for (auto& n : names(args[++i]))
                answers.push_back(std::max(1, std::stoi(n)));
        } else if (a == "--visit" && i + 1 < count)
            visit = names(args[++i]);
        else if (a == "--keep" && i + 1 < count) { // name number, name number
            for (auto& [name, n] : Deal::list(args[++i]))
                kept[name] = n;
        } else if (a == "--stop" && i + 1 < count)
            stop = args[++i];
        else if (a == "--one")
            one = true;
        else if (a == "--quiet")
            quiet = true;
        else
            file = a;
    }
    if (file.empty()) {
        std::cout << "StoryWalk <level> [--answers 1,2] [--visit Name,Name] [--keep pitons 2] [--stop Level] [--one] [--quiet]\n";
        return 2;
    }
    playByNumbers();
    double all = 0;
    for (;;) {
        std::cout << file.stem().string() << "\n" << std::flush;
        auto level = Level::load(file);
        const auto start = playerStart(level, 0);
        std::string tale;
        Story story;
        for (auto& o : level.objects)
            if (auto* c = findComponent(o, "Story"); c && tale.empty())
                tale = o.name, story = Story::load(c->file);
        if (!start || tale.empty()) {
            std::cout << "  It has no " << (start ? "story" : "Player start") << "\n";
            return 1;
        }
        Transform from;
        from.position = start->position;
        Walk walk(std::move(level), from, kept, answers, quiet);
        walk.step(10);
        while (!walk.w.parts.leaving()) {
            const int now = int(walk.w.parts.kept("story " + tale));
            if (!story.find(now))
                break; // It ended.
            if (story.find(now)->kind == Story::Kind::Goal || (story.find(now)->kind == Story::Kind::Wait && story.find(now)->mode == 1))
                for (auto it = (walk.step(3), visit.begin()); it != visit.end();) {
                    const auto i = walk.w.parts.find(*it);
                    if (i.empty() || !findComponent(walk.w.parts.object(i[0]), "Press") || walk.w.parts.hidden().contains(i[0]) || !walk.plan(walk.w.parts.position(i[0]) - Vec3{0, .5f, 0}, 2.2f)) {
                        ++it;
                        continue;
                    }
                    walk.say("visits " + *it), walk.press(i[0]), it = visit.erase(it);
                    const int channel = int(valueOf(*findComponent(walk.w.parts.object(i[0]), "Press"), "channel", 1));
                    for (int k = 0; k < 1200 && !walk.w.parts.on(channel); k++) // It walks there first.
                        walk.step();
                    walk.step(120);
                    for (int k = 0; k < 40; k++) // What somebody says there.
                        for (auto& [o, c] : walk.w.parts.controls())
                            if (c->kind == Control::Kind::Button && c->settings.text == "Continue") {
                                c->clicks++, walk.step(20);
                                break;
                            }
                }
            if (!walk.one(tale, story, int(walk.w.parts.kept("story " + tale)))) {
                std::cout << "  STUCK\n";
                return 1;
            }
        }
        all += walk.seconds;
        std::cout << std::format("  {:.0f} s, {} faults\n", walk.seconds, walk.faults) << std::flush;
        if (walk.faults)
            return 1;
        if (!walk.w.parts.leaving())
            break;
        file = walk.w.parts.leaving()->level, kept = walk.w.parts.kept();
        if (one || !std::filesystem::exists(file) || file.stem() == stop) {
            std::cout << "Next is " << file.stem().string() << "\n";
            break;
        }
        if (!findComponent(Level::load(file).objects.front(), "Story") && std::ranges::none_of(Level::load(file).objects, [](auto& o) { return findComponent(o, "Story") != nullptr; })) {
            std::cout << "The story ends in " << file.stem().string() << "\n";
            break;
        }
    }
    std::cout << std::format("The whole story: {:.1f} minutes without reading\n", all / 60);
    return 0;
} catch (const std::exception& e) {
    std::cout << "FAULT " << e.what() << "\n";
    return 1;
}
