#include "internal.hpp"
#include <engine/explore.hpp>
#include <engine/log.hpp>
#include <engine/math.hpp>
#include <chrono>
#include <deque>
#include <format>
#include <iomanip>
#include <random>
#include <sstream>
#include <unordered_map>
namespace engine {
const std::array<const char*, size_t(Finding::Kind::Count)> findingNames{"Stuck", "Fell out", "Not reached", "Error", "Slow"};
namespace {
bool isTarget(const Object& o) { return o.trigger && (!o.components.empty() || o.role != GameRole::None); }
// Keeps a map of cells where the player has stood, and the ways between them. It goes to the nearest cell with something that it
// has not tried, along ways that worked, and tries that: to walk, to jump, and to run and jump. After the idea of Go-Explore.
class Explorer {
    enum Mode { Walk, Jump, Leap, Modes };
    struct Way {
        int to;
        Mode mode;
        int failed = 0;
    };
    struct Cell {
        Vec3 place;                              // Of the feet.
        std::array<std::array<bool, 8>, Modes> tried{};
        std::vector<Way> ways;
        bool leads = false; // To another level, or to the end.
    };
    const Level& level;
    const std::string& file;
    std::mt19937 dice;
    size_t most;
    size_t steps = 0;
    std::vector<Cell> cells;
    std::unordered_map<uint64_t, int> at;
    std::array<int, 8> order; // Of the directions.
    float size = 1;
    int directions = 8;
    std::optional<PlayWorld> world;
    PlayRecord record;
    Vec3 start{}, before{}, floor{};
    int cell = -1, first = -1;
    bool over = false, use = false;
    float yaw = 0;
    std::set<size_t> reached;
    uint64_t lines = 0;
    float slowest = 0, spent = 0;
    int measured = 0;
    size_t running = 0;

  public:
    Exploration out;
    Explorer(const Level& l, const std::string& f, unsigned seed, float seconds) : level(l), file(f), dice(seed), most(size_t(seconds * PlayRecord::rate)) {
        for (int i = 0; i < 8; i++)
            order[size_t(i)] = i;
        for (int i = 7; i > 0; i--) // Not std::shuffle, which differs between libraries.
            std::swap(order[size_t(i)], order[dice() % unsigned(i + 1)]);
        auto marks = level;
        const auto from = playerStart(marks);
        if (!from)
            throw std::runtime_error("The level needs an object with the name Player start");
        start = from->position, yaw = from->yaw;
        directions = level.plane == Plane::Side ? 2 : 8;
    }
    void run() {
        playByNumbers();
        for (int lives = 0; steps < most && lives < 5000 && !out.whole; lives++)
            live();
        for (auto& c : cells)
            out.places.push_back(c.place);
        out.seconds = float(steps) / PlayRecord::rate;
        const auto poses = level.matrices();
        for (size_t i = 0; i < level.objects.size(); i++)
            if (isTarget(level.objects[i]) && !reached.contains(i))
                out.found.push_back({Finding::Kind::Missed, {poses[i].m[12], poses[i].m[13], poses[i].m[14]}, level.objects[i].name, "No test player reached it"});
    }

  private:
    bool flat() const { return level.plane != Plane::None; }
    uint64_t keyOf(Vec3 p) const {
        const float high = level.plane == Plane::None ? 1.f : size;
        auto part = [](float v) { return uint64_t(int64_t(std::floor(v)) & 0x1fffff); };
        return part(p.x / size) | part((p.y + .3f) / high) << 21 | part(p.z / size) << 42;
    }
    Vec3 wayOf(int direction) const { // Along the ground.
        const float angle = float(direction) * 2 * pi / float(directions);
        const float a = std::sin(angle + (directions == 2 ? pi / 2 : 0)), b = std::cos(angle + (directions == 2 ? pi / 2 : 0));
        return level.plane == Plane::None ? Vec3{a, 0, b} : level.plane == Plane::Side ? Vec3{a, 0, 0} : Vec3{a, b, 0};
    }
    Vec3 along(Vec3 v) const { return level.plane == Plane::None ? engine::flat(v) : level.plane == Plane::Side ? Vec3{v.x, 0, 0} : Vec3{v.x, v.y, 0}; }
    bool stands() const { return level.plane == Plane::Above || world->body->grounded(); }
    void report(Finding::Kind kind, Vec3 where, std::string text) {
        for (auto& f : out.found)
            if (f.kind == kind && (kind == Finding::Kind::Error ? f.text == text : length(f.at - where) < (kind == Finding::Kind::Fell ? 5 : 3)))
                return;
        if (std::ranges::count(out.found, kind, &Finding::kind) >= 20)
            return;
        auto how = record;
        for (auto& [name, value] : world->parts.kept())
            if (!name.starts_with("setting."))
                how.kept[name] = value;
        out.found.push_back({kind, where, {}, std::move(text), std::move(how)});
    }
    void step(Vec3 way, bool fast = false, bool jump = false, bool hold = false) { // way: 0 to 1 long.
        PlayMoment m{.yaw = yaw};
        if (flat())
            m.side = way.x, m.ahead = level.plane == Plane::Above ? way.y : 0;
        else if (const float far_ = length(way); far_ > .001f)
            m.yaw = yaw = yawOf(way), m.ahead = std::min(1.f, far_);
        m.keys = uint16_t((fast ? PlayMoment::Run : 0) | (jump ? PlayMoment::Jump : 0) | (jump || hold ? PlayMoment::Hold | 1 << int(Act::Jump) : 0) | (std::exchange(use, false) ? 1 << int(Act::Use) : 0));
        before = world->body->feet();
        const auto began = std::chrono::steady_clock::now();
        world->step({.who = {m}});
        spent += std::chrono::duration<float, std::milli>(std::chrono::steady_clock::now() - began).count();
        steps++, record.add(m, world->body->feet());
        const auto feet = world->body->feet();
        if (++measured == int(PlayRecord::rate / 2)) {
            if (const float mean = spent / float(measured); mean > 2000.f / PlayRecord::rate && mean > slowest) {
                slowest = mean;
                std::erase_if(out.found, [](auto& f) { return f.kind == Finding::Kind::Slow; });
                report(Finding::Kind::Slow, feet, std::format("One step of the level takes {:.0f} ms, and it has {:.0f} ms", mean, 1000.f / PlayRecord::rate));
            }
            measured = 0, spent = 0;
        }
        const float low = world->flat ? world->flat->bottom + 1 : world->home.y - 55;
        if (before.y < low && feet.y > before.y + 10)
            report(Finding::Kind::Fell, floor, "From here the player falls out of the level");
        if (const auto now = logCount(); now != lines) {
            auto all = logHistory();
            for (size_t i = all.size() - std::min(all.size(), size_t(now - lines)); i < all.size(); i++)
                if (all[i].severity == Severity::Error)
                    report(Finding::Kind::Error, feet, all[i].channel + ": " + all[i].text);
            lines = logCount();
        }
        if (const auto now = world->parts.running(); now < running)
            report(Finding::Kind::Error, feet, "A component stopped"), running = now;
        over = world->parts.leaving() || world->parts.asked() != Components::Ask::None || record.moments.size() >= PlayRecord::most;
        if (stands())
            floor = feet, arrive(feet);
        for (auto i : world->body->touching())
            if (i < level.objects.size()) {
                reached.insert(i);
                if (cell >= 0 && (over || level.objects[i].role == GameRole::Finish))
                    cells[size_t(cell)].leads = true;
            }
    }
    void arrive(Vec3 feet) {
        const auto [it, fresh] = at.try_emplace(keyOf(feet), int(cells.size()));
        if (fresh) {
            cells.push_back({feet}), use = true;
            join(it->second);
        } else if (auto& c = cells[size_t(it->second)]; length(along(middle(feet) - feet)) < length(along(middle(c.place) - c.place)) - .1f)
            c.place = feet; // The middle of a cell is a safer place than its edge.
        cell = it->second;
    }
    Vec3 middle(Vec3 p) const {
        auto one = [&](float v) { return (std::floor(v / size) + .5f) * size; };
        return {one(p.x), level.plane == Plane::None ? p.y : one(p.y), one(p.z)};
    }
    // Ways to the cells beside it that nothing blocks, so that nobody has to walk each of them.
    void join(int n) {
        if (level.plane == Plane::Side)
            return;
        for (int d = 0; d < directions; d++) {
            const auto from = cells[size_t(n)].place;
            for (float up : {0.f, .5f, -.5f}) {
                const auto it = at.find(keyOf(from + wayOf(d) * (size * (d % 2 ? 1.414f : 1.f)) + Vec3{0, up, 0}));
                if (it == at.end() || it->second == n)
                    continue;
                const auto to = cells[size_t(it->second)].place;
                if (std::abs(to.y - from.y) > .4f || !clear(from, to))
                    continue;
                cells[size_t(n)].ways.push_back({it->second, Walk}), cells[size_t(n)].tried[Walk][size_t(d)] = true;
                cells[size_t(it->second)].ways.push_back({n, Walk}), cells[size_t(it->second)].tried[Walk][size_t((d + 4) % 8)] = true;
                break;
            }
        }
    }
    bool clear(Vec3 from, Vec3 to) const { // The width of a body, and ground all the way.
        const auto way = along(to - from);
        const float far_ = length(way);
        if (far_ < .05f)
            return true;
        const auto side = level.plane == Plane::None ? unit(Vec3{way.z, 0, -way.x}) * .28f : unit(Vec3{-way.y, way.x, 0}) * .28f;
        for (float s : {-1.f, 1.f})
            for (float up : {.45f, 1.5f})
                if (world->sim.raycast(from + side * s + Vec3{0, level.plane == Plane::None ? up : 0, 0}, to - from, far_ + .3f))
                    return false;
        return level.plane != Plane::None || world->sim.raycast(mix(from, to, .5f) + Vec3{0, .5f, 0}, {0, -1, 0}, 1);
    }
    std::optional<int> untried(int n, Mode mode) const {
        const auto& c = cells[size_t(n)];
        for (int d : order)
            if (d < directions && !c.tried[mode][size_t(d)] && (mode == Walk || (c.tried[mode - 1][size_t(d)])))
                return d;
        return {};
    }
    struct Plan {
        std::vector<Way> ways;
        int cell, direction;
    };
    std::optional<Plan> plan(Mode mode) const { // The nearest one.
        std::vector<std::pair<int, Way>> from(cells.size(), {-1, {}});
        std::deque<int> next{cell};
        from[size_t(cell)].first = cell;
        while (!next.empty()) {
            const int n = next.front();
            next.pop_front();
            if (auto d = untried(n, mode)) {
                Plan p{{}, n, *d};
                for (int k = n; k != cell; k = from[size_t(k)].first)
                    p.ways.push_back(from[size_t(k)].second);
                std::ranges::reverse(p.ways);
                return p;
            }
            for (auto& w : cells[size_t(n)].ways)
                if (from[size_t(w.to)].first < 0)
                    from[size_t(w.to)] = {n, w}, next.push_back(w.to);
        }
        return {};
    }
    std::set<int> around(int n) const { // Where one can go from there.
        std::set<int> out{n};
        std::deque<int> next{n};
        while (!next.empty()) {
            const int k = next.front();
            next.pop_front();
            for (auto& w : cells[size_t(k)].ways)
                if (out.insert(w.to).second)
                    next.push_back(w.to);
        }
        return out;
    }
    bool go(Vec3 to, Mode mode, float close) { // Straight.
        const auto stride = world->parts.stride();
        const float far_ = length(along(to - world->body->feet()));
        const size_t end = steps + size_t((far_ / std::max(1.f, stride.speed) * 1.5f + (mode == Walk ? .4f : 1.2f)) * PlayRecord::rate);
        bool jump = mode != Walk;
        while (steps < end && steps < most && !over) {
            const auto way = along(to - world->body->feet());
            if (length(way) < close && stands())
                return true;
            step(length(way) < .01f ? Vec3{} : unit(way) * std::min(1.f, .15f + length(way) * 2), mode == Leap, std::exchange(jump, false), mode != Walk);
        }
        return length(along(to - world->body->feet())) < close && stands();
    }
    void rest() { // Until it stands.
        for (int i = 0; i < int(PlayRecord::rate) * 6 && !over && steps < most && (!stands() || length(along(world->velocity)) > .1f); i++)
            step({});
    }
    void attempt(int n, int direction, Mode mode) {
        const auto way = wayOf(direction);
        cells[size_t(n)].tried[mode][size_t(direction)] = true;
        const auto from = world->body->feet();
        const float far_ = size * (direction % 2 && directions == 8 ? 1.414f : 1.f) * (mode == Leap ? 4.f : 1.f);
        const auto stride = world->parts.stride();
        const size_t end = steps + size_t((far_ / std::max(1.f, stride.speed) + (mode == Walk ? .25f : .6f)) * PlayRecord::rate);
        bool jump = mode != Walk, left = false;
        while (steps < end && steps < most && !over && !(left && stands())) {
            step(way, mode == Leap, std::exchange(jump, false), mode != Walk);
            left = cell != n && length(along(world->body->feet() - from)) > size * .5f && (mode == Walk || length(along(world->body->feet() - from)) > .3f);
        }
        rest();
        auto& c = cells[size_t(n)];
        const bool fell = length(along(world->body->feet() - from)) > far_ * 3 + 12;
        if (cell != n && !over && !fell) {
            if (std::ranges::none_of(c.ways, [&](auto& w) { return w.to == cell; }))
                c.ways.push_back({cell, mode});
            const auto to = cells[size_t(cell)].place;
            if (to.y > from.y - .5f || mode != Walk) // It goes there on foot. A jump over the same place shows nothing new, but over a drop it can.
                for (int k = mode + 1; k < Modes; k++)
                    c.tried[size_t(k)][size_t(direction)] = true;
        }
    }
    void live() {
        world.reset();
        world.emplace(level, start);
        record = {.level = file, .start = start, .yaw = yaw};
        running = world->parts.running(), over = false, cell = -1, floor = start, lines = logCount(), measured = 0, spent = 0;
        if (cells.empty() && level.plane == Plane::None) { // Larger cells for a large level.
            std::vector<size_t> all(level.objects.size());
            for (size_t i = 0; i < all.size(); i++)
                all[i] = i;
            const auto [low, high] = world->sim.ground(all);
            size = std::clamp(std::max(high.x - low.x, high.z - low.z) / 80, 1.f, 4.f);
        }
        for (int i = 0; i < 20; i++)
            step({});
        rest();
        if (cell < 0) {
            if (!over)
                report(Finding::Kind::Stuck, world->body->feet(), "The player never stands at the start"), out.whole = true;
            return;
        }
        if (first < 0)
            first = cell;
        while (steps < most && !over) {
            std::optional<Plan> p;
            Mode mode = Walk;
            for (int m = Walk; m < Modes && !p; m++)
                p = plan(mode = Mode(m));
            if (!p) {
                const auto here = around(cell);
                if (here.contains(first))
                    out.whole = true;
                else if (std::ranges::none_of(here, [&](int n) { return cells[size_t(n)].leads; }))
                    report(Finding::Kind::Stuck, world->body->feet(), std::format("No way out of here. The player can reach {} m2", int(float(here.size()) * size * size + .5f)));
                return;
            }
            bool good = true;
            int from = cell;
            for (auto& w : p->ways) {
                if (go(cells[size_t(w.to)].place, w.mode, .3f))
                    from = w.to;
                else if (rest(), cell == w.to)
                    from = w.to;
                else {
                    good = false; // The world changed, or it was luck.
                    std::erase_if(cells[size_t(from)].ways, [&](auto& k) { return k.to == w.to && ++k.failed > 2; });
                    break;
                }
            }
            if (!good || over)
                continue;
            if (!go(cells[size_t(p->cell)].place, Walk, .2f) && cell != p->cell && !over) { // It cannot stand there any more.
                cells[size_t(p->cell)].tried[mode][size_t(p->direction)] = true;
                continue;
            }
            if (!over)
                attempt(p->cell, p->direction, mode);
        }
    }
};
} // namespace
Exploration explore(const Level& level, const std::string& file, unsigned seed, float seconds) {
    Explorer e(level, file, seed, seconds);
    e.run();
    return std::move(e.out);
}
Exploration joined(const std::vector<Exploration>& all) {
    Exploration out;
    std::map<std::tuple<int, int, int>, Vec3> places;
    for (auto& e : all) {
        out.seconds += e.seconds, out.whole |= e.whole;
        for (auto p : e.places)
            places.try_emplace({int(std::floor(p.x)), int(std::floor(p.y)), int(std::floor(p.z))}, p);
        for (auto& f : e.found) {
            const bool missed = f.kind == Finding::Kind::Missed;
            auto same = [&](const Finding& g) { return g.kind == f.kind && (missed ? g.object == f.object && length(g.at - f.at) < .01f : f.kind == Finding::Kind::Error ? g.text == f.text : length(g.at - f.at) < 5); };
            if (std::ranges::any_of(out.found, same) || (missed && !std::ranges::all_of(all, [&](auto& other) { return std::ranges::any_of(other.found, same); })))
                continue;
            out.found.push_back(f);
        }
    }
    for (auto& [cell, p] : places)
        out.places.push_back(p);
    std::ranges::stable_sort(out.found, {}, &Finding::kind);
    return out;
}
void Exploration::save(const std::filesystem::path& file) const {
    std::ostringstream text;
    text << "explored 1 " << seconds << " " << whole << "\n";
    int n = 0;
    for (auto& f : found) {
        std::string play;
        if (f.how)
            play = std::format("{} {}.play", file.stem().string(), ++n), f.how->save(file.parent_path() / play);
        text << "found " << int(f.kind) << std::format(" {} {} {} ", f.at.x, f.at.y, f.at.z) << std::quoted(f.object) << " " << std::quoted(f.text) << " " << std::quoted(play) << "\n";
    }
    for (auto& p : places)
        text << std::format("at {} {} {}\n", p.x, p.y, p.z);
    writeFile(file, text.str());
}
Exploration Exploration::load(const std::filesystem::path& file) {
    auto fail = [&] { throw std::runtime_error("Not the result of test players: " + file.string()); };
    std::istringstream in(readFile(file));
    std::string word;
    int version = 0;
    Exploration out;
    if (!(in >> word >> version >> out.seconds >> out.whole) || word != "explored" || version != 1)
        fail();
    while (in >> word) {
        Vec3 p;
        if (word == "at" && in >> p.x >> p.y >> p.z) {
            out.places.push_back(p);
            continue;
        }
        int kind = 0;
        std::string object, text, play;
        if (word != "found" || !(in >> kind >> p.x >> p.y >> p.z >> std::quoted(object) >> std::quoted(text) >> std::quoted(play)) || kind < 0 || kind >= int(Finding::Kind::Count))
            fail();
        Finding f{Finding::Kind(kind), p, object, text, {}};
        if (!play.empty())
            f.how = PlayRecord::load(file.parent_path() / std::filesystem::path(play).filename());
        out.found.push_back(std::move(f));
    }
    return out;
}
} // namespace engine
