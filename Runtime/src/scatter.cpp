// Things that are placed by rules, see the component Scatter.
#include "internal.hpp"
#include <engine/component.hpp>
#include <engine/flat.hpp>
#include <engine/make.hpp>
#include <engine/math.hpp>
#include <bx/math.h>
#include <random>
#include <sstream>
#include <unordered_map>
namespace engine {
namespace {
struct Rules : Behaviour { // Its things are objects of the level, so it has nothing to do while the game plays.
    explicit Rules(const Component&) {}
};
struct Area { // Of a Scatter that keeps its place free.
    Matrix back;
    float wide, high, deep;
    bool holds(Vec3 p) const {
        const auto q = place(back, p);
        return std::abs(q.x) <= wide / 2 && std::abs(q.y) <= high / 2 && std::abs(q.z) <= deep / 2;
    }
    static Vec3 place(const Matrix& m, Vec3 p) {
        const auto v = bx::mul(bx::Vec3{p.x, p.y, p.z}, m.m);
        return {v.x, v.y, v.z};
    }
};
Area areaOf(const Matrix& pose, const Component& c) {
    Area a{{}, valueOf(c, "wide", 20), valueOf(c, "high", 20), valueOf(c, "deep", 20)};
    bx::mtxInverse(a.back.m, pose.m);
    return a;
}
bool below(const Level& level, size_t i, int root) {
    for (int k = level.objects[i].parent; k >= 0; k = level.objects[size_t(k)].parent)
        if (k == root)
            return true;
    return false;
}
} // namespace
size_t scatter(Level& level, int& area) {
    if (area < 0 || size_t(area) >= level.objects.size() || !findComponent(level.objects[size_t(area)], "Scatter"))
        throw std::runtime_error("Select an object with Scatter");
    const auto c = *findComponent(level.objects[size_t(area)], "Scatter");
    auto of = [&](const char* name, float otherwise) { return valueOf(c, name, otherwise); };
    if (of("kind", 0) > 0)
        throw std::runtime_error("This Scatter keeps its place free. Select one that places things.");
    Level next = level;
    std::vector<int> old;
    // Its copies are in it. One with a body has no parent, so its name begins with that of this object.
    const auto mark = next.objects[size_t(area)].name + ": ";
    std::vector<bool> made_(next.objects.size());
    for (size_t i = 0; i < next.objects.size(); i++) {
        auto& o = next.objects[i];
        made_[i] = o.parent == area || (o.parent >= 0 && made_[size_t(o.parent)]) || (o.parent < 0 && o.body != Body::None && o.name.starts_with(mark));
        if (made_[i])
            old.push_back(int(i));
    }
    // The things to copy: a name in each line, and how often it comes compared with the others.
    struct Source {
        std::string name;
        float share;
        size_t object = 0;
    };
    std::vector<Source> sources;
    float all = 0;
    std::istringstream lines(c.text);
    for (std::string line; std::getline(lines, line);) {
        while (!line.empty() && std::isspace(uint8_t(line.back())))
            line.pop_back();
        if (line.empty())
            continue;
        float share = 1;
        if (const auto cut = line.rfind(" x"); cut != line.npos) // Such as "Tree x3".
            if (char* end = nullptr; std::strtof(line.c_str() + cut + 2, &end) > 0 && !*end)
                share = std::strtof(line.c_str() + cut + 2, nullptr), line.resize(cut);
        auto it = std::ranges::find_if(next.objects, [&](auto& o) { return o.name == line && !std::ranges::binary_search(old, int(&o - next.objects.data())); });
        if (it == next.objects.end())
            throw std::runtime_error("There is no object with the name " + line);
        sources.push_back({line, share, size_t(it - next.objects.begin())}), all += share;
        if (sources.back().object == size_t(area) || below(next, size_t(area), int(sources.back().object)))
            throw std::runtime_error(line + " cannot be a copy: this Scatter is in it");
    }
    if (sources.empty())
        throw std::runtime_error("Write the names of the objects to copy, one in each line");
    // The ground is what stands still, without what this one made before and without the things themselves.
    Level ground = next;
    for (size_t i = 0; i < ground.objects.size(); i++)
        if (auto& o = ground.objects[i]; o.body != Body::Fixed || !o.visible || made_[i] || std::ranges::any_of(sources, [&](auto& s) { return s.object == i || below(next, i, int(s.object)); }))
            o.body = Body::None, o.joints.clear();
    for (auto& o : ground.objects)
        o.joints.clear();
    Physics physics(ground);
    const auto poses = next.matrices();
    const auto& pose = poses[size_t(area)];
    std::vector<Area> free;
    for (size_t i = 0; i < next.objects.size(); i++)
        if (auto* f = findComponent(next.objects[i], "Scatter"); f && valueOf(*f, "kind", 0) > 0)
            free.push_back(areaOf(poses[i], *f));
    const float wide = of("wide", 20), high = of("high", 20), deep = of("deep", 20), apart = of("apart", 1), clumps = of("clumps", 0), size = std::max(of("clump_size", 8), .1f);
    const float slope = std::cos(of("slope", 40) * pi / 180), low = of("lowest", -10000), top = of("highest", 10000), small = of("small", .8f), large = std::max(of("large", 1.2f), small);
    const auto seed = uint32_t(of("seed", 1));
    std::mt19937 random(seed);
    auto any = [&](float a, float b) { return a + (b - a) * float(random() & 0xffffff) / float(0x1000000); }; // Not std's distributions: they differ between compilers.
    const auto tries = size_t(std::ceil(of("density", 10) * wide * deep / 100));
    if (tries > 200000)
        throw std::runtime_error("That is too many. Lower density or the size.");
    std::unordered_map<uint64_t, std::vector<Vec3>> near_;
    const float cell = std::max(apart, .1f);
    auto key = [](int x, int z) { return uint64_t(uint32_t(x)) << 32 | uint32_t(z); };
    auto crowded = [&](Vec3 p) {
        const int x = int(std::floor(p.x / cell)), z = int(std::floor(p.z / cell));
        for (int i = -1; i <= 1; i++)
            for (int j = -1; j <= 1; j++)
                if (auto it = near_.find(key(x + i, z + j)); it != near_.end())
                    for (auto& q : it->second)
                        if (length(p - q) < apart)
                            return true;
        near_[key(x, z)].push_back(p);
        return false;
    };
    const Vec3 down = unit(-Vec3{pose.m[4], pose.m[5], pose.m[6]});
    Matrix back;
    bx::mtxInverse(back.m, pose.m);
    std::vector<std::pair<size_t, Transform>> made;
    size_t objects = next.objects.size() - old.size();
    for (size_t i = 0; i < tries; i++) {
        // Every number is taken for each try, so that a rule changes only what it is about.
        const float x = any(-.5f, .5f) * wide, z = any(-.5f, .5f) * deep, pick = any(0, all), scale = any(small, large), turn = any(-pi, pi) * of("turn", 1), chance = any(0, 1);
        const auto from = Area::place(pose, {x, high / 2, z});
        const auto hit = physics.raycast(from, down, high);
        if (!hit || hit->normal.y < slope || hit->point.y < low || hit->point.y > top)
            continue;
        if (clumps > 0) {
            const float there = noise(hit->point.x / size, hit->point.z / size, seed);
            if (chance > mix(1, std::clamp((there - .45f) * 5, 0.f, 1.f), clumps))
                continue;
        }
        if (std::ranges::any_of(free, [&](auto& f) { return f.holds(hit->point); }) || crowded(hit->point))
            continue;
        size_t k = 0;
        for (float sum = sources[0].share; k + 1 < sources.size() && pick >= sum;)
            sum += sources[++k].share;
        const auto& source = next.objects[sources[k].object];
        // Up is between the world's and that of the ground.
        const Vec3 up = unit(Vec3{0, 1, 0} * (1 - of("lean", 0)) + hit->normal * of("lean", 0));
        const Vec3 side = unit(cross(up, heading(turn)), {1, 0, 0}), ahead = cross(side, up);
        Matrix turned;
        const Vec3 ways[]{side, up, ahead};
        for (int a = 0; a < 3; a++)
            turned.m[a * 4] = ways[a].x, turned.m[a * 4 + 1] = ways[a].y, turned.m[a * 4 + 2] = ways[a].z;
        Matrix own, whole, local;
        Transform base = decompose(poses[sources[k].object]);
        const float foot = base.position.y - of("floor", 0); // The source stands on this height.
        base.position = {}, base.scale = base.scale * scale;
        bx::mtxMul(own.m, base.matrix().m, turned.m);
        const auto at = hit->point + up * ((foot - of("sink", 0)) * scale);
        own.m[12] = at.x, own.m[13] = at.y, own.m[14] = at.z;
        bx::mtxMul(local.m, own.m, back.m);
        size_t count = 1;
        for (size_t j = 0; j < next.objects.size(); j++)
            count += below(next, j, int(sources[k].object));
        if ((objects += count) > maxObjects)
            throw std::runtime_error(std::format("That makes more than {} objects. Lower density.", maxObjects));
        made.push_back({sources[k].object, decompose(source.body == Body::None ? local : own)});
    }
    std::vector<std::vector<Object>> copies; // Of each source, with all below it.
    for (auto& s : sources) {
        std::vector<Object> list;
        std::map<int, int> where{{int(s.object), 0}};
        list.push_back(next.objects[s.object]);
        for (bool more = true; more;) {
            more = false;
            for (size_t j = 0; j < next.objects.size(); j++)
                if (auto it = where.find(next.objects[j].parent); it != where.end() && !where.contains(int(j)))
                    where[int(j)] = int(list.size()), list.push_back(next.objects[j]), more = true;
        }
        for (auto& o : list)
            mapReferences(o, [&](int i) {
                auto it = where.find(i);
                return it == where.end() ? -1 : it->second;
            });
        list[0].parent = -1, list[0].visible = true;
        copies.push_back(std::move(list));
    }
    // Those from before go with all below them, from the end so that the numbers stay right.
    int now = area;
    for (int i : old)
        now -= i < area;
    removeObjects(next, old);
    for (auto& [object, t] : made) {
        auto list = copies[size_t(std::ranges::find(sources, object, &Source::object) - sources.begin())];
        list[0].transform = t;
        const int first = appendObjects(next, std::move(list));
        if (auto& o = next.objects[size_t(first)]; o.body == Body::None)
            o.parent = now;
        else
            o.name = mark + o.name;
    }
    next.validate();
    level = std::move(next), area = now;
    return made.size();
}
std::vector<ComponentType> scatterTypes() {
    return {{"Scatter",
             "Places copies of other objects on the ground by rules, such as trees, stones and grass. Write their names, one in each line, and Tree x3 for three times as many of it. They stand where a line from the top of the box down meets a Static body. They are in this object, and those with a body beside it with its name in front, such as Forest: Tree. Each time, new ones take their place",
             {{"kind", 0, 0, 1, true, "", "Places things\0Keeps this place free\0"},
              {"seed", 1, 0, 100000, true, "Another number places them in another way"},
              {"density", 10, .01f, 1000, false, "How many for 100 square meters, before the other rules"},
              {"apart", 1, 0, 100, false, "Meters between two of them, at least"},
              {"wide", 20, .1f, 10000, false, "Meters of the box"}, {"high", 20, .1f, 10000, false, "Meters of the box"}, {"deep", 20, .1f, 10000, false, "Meters of the box"},
              {"slope", 40, 0, 90, false, "Degrees: not on ground that is steeper"},
              {"lowest", -10000, -10000, 10000, false, "Meters: not on ground below this height"}, {"highest", 10000, -10000, 10000, false, "Meters: not on ground above this height"},
              {"small", .8f, .01f, 100, false, "The size of the smallest one, compared with the original"}, {"large", 1.2f, .01f, 100, false, "The size of the largest one"},
              {"turn", 1, 0, 1, false, "How much each one is turned. 0: all look the same way"},
              {"lean", 0, 0, 1, false, "0: they stand upright. 1: they lean with the ground, as stones do"},
              {"sink", 0, -100, 100, false, "Meters that they are in the ground"},
              {"floor", 0, -10000, 10000, false, "The height that the originals stand on"},
              {"clumps", 0, 0, 1, false, "0: everywhere the same. 1: in groups, with empty places between them"},
              {"clump_size", 8, .1f, 1000, false, "Meters of a group"}},
             ComponentType::Needs::Nothing, makeBehaviour<Rules>, "", true, false, false, true}};
}
} // namespace engine
