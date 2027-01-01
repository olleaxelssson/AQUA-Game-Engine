#include <engine/log.hpp>
#include <engine/math.hpp>
#include <engine/world.hpp>
#include <algorithm>
#include <deque>
#include <numeric>
#include <set>
#include <span>
#include <unordered_map>
namespace engine {
namespace {
std::vector<Progress::Part::Row> rowsOf(const Level&);
struct Loaded { // Made by a job: the slow parts.
    Level level;
    Physics::Shapes shapes;
    SoundClips clips;
    std::vector<Progress::Part::Row> rows;
};
Loaded load(const std::string& file, Vec3 offset) {
    Loaded out{Level::load(file), {}, {}, {}};
    playerStart(out.level); // Hides the marks.
    for (auto& o : out.level.objects) {
        o.role = GameRole::None;
        if (std::erase_if(o.components, [](auto& c) { return c.type == "Region"; }))
            warn("world", "{}: a region cannot have regions of its own", file);
        if (o.parent < 0)
            o.transform.position = o.transform.position + offset;
    }
    out.shapes = Physics::shapes(out.level);
    out.clips = loadSounds(out.level);
    out.rows = rowsOf(out.level);
    return out;
}
} // namespace
namespace {
using Part = Progress::Part;
Part::Row rowOf(const Object& o) {
    Part::Row r{o.id, o.name, {}};
    for (auto& c : o.components)
        r.types.push_back(c.type);
    return r;
}
// For each of the rows `now`, the one of `was` that is the same object, or -1.
std::vector<int> matchRows(std::span<const Part::Row> was, std::span<const Part::Row> now) {
    std::vector<int> out(now.size(), -1);
    std::unordered_map<uint64_t, int> ids;
    std::unordered_map<std::string, std::deque<int>> names;
    for (size_t i = 0; i < was.size(); i++)
        if (was[i].id)
            ids.emplace(was[i].id, int(i));
    std::vector<char> used(was.size());
    for (size_t i = 0; i < now.size(); i++)
        if (auto it = ids.find(now[i].id); it != ids.end() && !used[size_t(it->second)])
            used[size_t(out[i] = it->second)] = 1;
    for (size_t i = 0; i < was.size(); i++)
        if (!used[i])
            names[was[i].name].push_back(int(i));
    for (size_t i = 0; i < now.size(); i++)
        if (auto it = names.find(now[i].name); out[i] < 0 && it != names.end())
            for (auto k = it->second.begin(); k != it->second.end(); ++k)
                if (!now[i].id || !was[size_t(*k)].id) { // Two ids that differ are two objects.
                    out[i] = *k, it->second.erase(k);
                    break;
                }
    return out;
}
void rebuild(Part& p, const std::vector<int>& from, std::vector<Part::Row> now) {
    Part out{.ground = p.ground, .file = p.file};
    std::vector<size_t> first{0}; // Of each old object: its first component.
    for (auto& r : p.rows)
        first.push_back(first.back() + r.types.size());
    auto& m = p.memory;
    out.memory.sent = m.sent;
    for (size_t i = 0; i < now.size(); i++) {
        const auto& types = now[i].types;
        if (from[i] < 0) {
            out.poses.emplace_back(), out.memory.fresh.insert(i);
            out.memory.saved.resize(out.memory.saved.size() + types.size());
            continue;
        }
        const auto k = size_t(from[i]);
        out.poses.push_back(p.poses[k]);
        if (auto it = m.moved.find(k); it != m.moved.end())
            out.memory.moved.emplace(i, it->second);
        if (auto it = m.clips.find(k); it != m.clips.end())
            out.memory.clips.emplace(i, it->second);
        if (m.hidden.contains(k))
            out.memory.hidden.insert(i);
        if (m.fresh.contains(k))
            out.memory.fresh.insert(i);
        const auto& old = p.rows[k].types;
        for (size_t c = 0; c < types.size(); c++) { // The second Light of now is the second Light of then.
            auto n = std::count(types.begin(), types.begin() + ptrdiff_t(c), types[c]);
            auto& values = out.memory.saved.emplace_back();
            for (size_t a = 0; a < old.size() && n >= 0; a++)
                if (old[a] == types[c] && n-- == 0 && first[k] + a < m.saved.size())
                    values = m.saved[first[k] + a];
        }
    }
    out.rows = std::move(now), p = std::move(out);
}
bool same(const std::vector<Part::Row>& a, const std::vector<Part::Row>& b) {
    return std::ranges::equal(a, b, [](auto& x, auto& y) { return x.id == y.id && x.name == y.name && x.types == y.types; });
}
std::vector<Part::Row> rowsOf(const Level& level) {
    std::vector<Part::Row> out;
    for (auto& o : level.objects)
        out.push_back(rowOf(o));
    return out;
}
} // namespace
Progress fit(const Level& level, Progress p) {
    auto now = rowsOf(level);
    const auto copied = std::accumulate(p.sizes.begin(), p.sizes.end(), size_t(0));
    if (p.own.rows.empty() || p.own.rows.size() != p.own.poses.size() || p.sizes.size() != p.copies.size() || copied > p.own.rows.size())
        return p;
    const std::span<const Part::Row> was(p.own.rows);
    const size_t own = was.size() - copied;
    if (same({was.begin(), was.begin() + ptrdiff_t(own)}, now))
        return p;
    auto from = matchRows(was.first(own), now);
    std::vector<int> copies;
    std::vector<size_t> sizes;
    for (size_t c = 0, at = own; c < p.copies.size(); at += p.sizes[c++]) {
        const auto root = std::ranges::find(from, p.copies[c]);
        if (root == from.end()) // What it is a copy of is gone.
            continue;
        copies.push_back(int(root - from.begin()));
        std::vector<Part::Row> rows; // As addCopy will make them.
        for (int i : familyOf(level, copies.back()))
            rows.push_back(now[size_t(i)]), rows.back().id = 0;
        const auto found = matchRows(was.subspan(at, p.sizes[c]), rows);
        sizes.push_back(rows.size());
        for (int f : found)
            from.push_back(f < 0 ? -1 : int(at) + f);
        now.insert(now.end(), rows.begin(), rows.end());
    }
    rebuild(p.own, from, std::move(now));
    p.copies = std::move(copies), p.sizes = std::move(sizes);
    return p;
}
bool hasRegions(const Level& level) {
    return std::any_of(level.objects.begin(), level.objects.end(), [](auto& o) {
        return std::any_of(o.components.begin(), o.components.end(), [](auto& c) { return c.type == "Region" && !c.file.empty(); });
    });
}
void placeBodies(Physics& physics, const Level& level, const std::vector<size_t>& at, const std::vector<Physics::Pose>& poses, const std::set<size_t>& fresh) {
    for (size_t i = 0; i < poses.size(); i++)
        if (auto& o = level.objects.at(at.at(i)); !fresh.contains(i) && (o.body == Body::Dynamic || (o.body == Body::Fixed && !o.components.empty())))
            physics.pose(at[i], poses[i]);
}
std::vector<int> addCopy(Level& level, int root) {
    auto from = familyOf(level, root);
    auto made = duplicateObjects(level, from);
    for (size_t k = 0; k < from.size(); k++)
        level.objects[size_t(made[k])].name = level.objects[size_t(from[k])].name;
    return made;
}
struct Regions::Data {
    Level& level;
    Physics& physics;
    Components& parts;
    Sounds& sounds;
    Jobs& jobs;
    struct Region {
        std::string file;
        size_t object;
        Vec3 at;
        float distance;
        std::future<Loaded> job;
        std::vector<size_t> slots; // By the object's index in its file. Empty: not loaded.
        bool failed = false;
        // From the last time it was loaded.
        std::pair<Vec3, Vec3> ground{{1, 0, 0}, {-1, 0, 0}}; // Low above high: over nothing.
        std::vector<Physics::Pose> poses;
        std::optional<Components::Memory> memory;
        std::vector<Part::Row> rows;
        Part part() const { return {poses, *memory, ground, file, rows}; }
    };
    std::vector<Region> regions;
    std::set<size_t> open, held; // open: slots without an object. held: bodies whose ground is not loaded.
    size_t waits = 0;
    size_t own = level.objects.size(); // Without the copies.
    struct Copy {
        int root; // Never a copy itself.
        std::vector<size_t> slots;
    };
    std::vector<Copy> copies;
    bool full = false;
    bool makeCopies() {
        bool made = false;
        for (auto& wish : parts.wishes()) {
            int root = int(wish.object);
            for (auto& c : copies)
                if (c.slots[0] == wish.object)
                    root = c.root;
            auto from = familyOf(level, root);
            const bool again = open.size() >= from.size(); // In the places of what is gone.
            if (!again && level.objects.size() + from.size() > maxObjects) {
                if (!std::exchange(full, true))
                    warn("world", "No more copies: a world can have {} objects at once", maxObjects);
                continue;
            }
            auto now = addCopy(level, root);
            std::vector<size_t> slots(now.begin(), now.end());
            if (again) {
                const int first = now[0];
                for (auto& slot : slots) // Rising, so that parents stay before their children.
                    slot = open.extract(open.begin()).value();
                for (size_t k = 0; k < slots.size(); k++) {
                    auto& o = level.objects[slots[k]] = std::move(level.objects[size_t(now[k])]);
                    mapReferences(o, [&](int i) { return i >= first ? int(slots[size_t(i - first)]) : i; });
                }
                level.objects.resize(size_t(first));
            }
            const auto shapes = physics.shapes(std::vector<size_t>(from.begin(), from.end()));
            const Components::Memory asleep{.hidden = {0}}; // So that nobody sees it, and no sound begins.
            physics.add(slots, level, &shapes);
            parts.add(slots, level, &asleep);
            for (size_t k = 0; k < slots.size(); k++)
                sounds.copy(size_t(from[k]), slots[k]);
            copies.push_back({root, slots});
            parts.made(wish, slots[0]);
            made = true;
        }
        return made;
    }
    void empty(const std::vector<size_t>& gone) {
        sounds.remove(gone);
        for (auto i : gone) {
            level.objects[i] = {.name = "(empty)", .model = ""};
            open.insert(i), held.erase(i);
        }
    }
    bool discard() { // The copies that scripts do not want any more.
        bool changed = false;
        for (auto object : parts.discarded())
            if (auto it = std::find_if(copies.begin(), copies.end(), [&](auto& c) { return c.slots[0] == object; }); it != copies.end()) {
                const auto gone = std::move(it->slots);
                copies.erase(it), sounds.leave(gone, parts), parts.remove(gone), empty(gone);
                changed = true, full = false;
            }
        return changed;
    }
    void shows(const Region& r, bool on) { // For Lighting, which draws the stand-in.
        for (auto& c : level.objects[r.object].components)
            if (c.type == "Region")
                c.values["loaded"] = on;
    }
    void enter(Region& r) {
        auto fresh = r.job.get();
        const size_t count = fresh.level.objects.size();
        if (count > open.size() + maxObjects - level.objects.size())
            throw std::runtime_error(std::format("a world can have {} objects at once", maxObjects));
        for (size_t i = 0; i < count; i++) // Rising, so that parents stay before their children.
            if (open.empty())
                r.slots.push_back(level.objects.size()), level.objects.emplace_back();
            else
                r.slots.push_back(open.extract(open.begin()).value());
        auto now = std::move(fresh.rows);
        for (size_t i = 0; i < count; i++) {
            auto& o = level.objects[r.slots[i]] = std::move(fresh.level.objects[i]);
            mapReferences(o, [&](int k) { return int(r.slots[size_t(k)]); });
        }
        if (r.memory && r.rows.size() == r.poses.size() && !same(r.rows, now)) {
            auto part = r.part();
            auto from = matchRows(part.rows, now);
            rebuild(part, from, std::move(now));
            r.poses = std::move(part.poses), r.memory = std::move(part.memory);
        }
        if (r.memory && r.poses.size() != count) // The file changed.
            r.memory.reset(), r.poses.clear();
        physics.add(r.slots, level, &fresh.shapes);
        placeBodies(physics, level, r.slots, r.poses, r.memory ? r.memory->fresh : std::set<size_t>{});
        parts.add(r.slots, level, r.memory ? &*r.memory : nullptr);
        sounds.add(r.slots, level, fresh.clips);
        r.ground = physics.ground(r.slots);
        shows(r, true);
        info("world", "Loaded {}: {} objects", r.file, count);
    }
    void leave(Region& r) {
        r.poses.clear(), r.rows.clear();
        for (auto i : r.slots)
            r.poses.push_back(physics.pose(i)), r.rows.push_back(rowOf(level.objects[i]));
        std::vector<size_t> gone = std::exchange(r.slots, {});
        shows(r, false);
        r.memory = parts.remove(gone);
        empty(gone);
        releaseImports();
        info("world", "Unloaded {}", r.file);
    }
    // Objects of other parts of the world that stand in a region must not fall when it goes.
    void hold() {
        auto over = [](const Region& r, Vec3 p) { return r.ground.first.x <= p.x && p.x <= r.ground.second.x && r.ground.first.z <= p.z && p.z <= r.ground.second.z; };
        for (size_t i = 0; i < level.objects.size(); i++) {
            if (level.objects[i].body != Body::Dynamic)
                continue;
            auto p = physics.position(i);
            bool here = false, away = false;
            for (auto& r : regions)
                if (over(r, p))
                    (r.slots.empty() ? away : here) = true;
            if (bool stop = away && !here; stop != held.contains(i) && !parts.hidden().contains(i)) {
                physics.enable(i, !stop);
                stop ? (void)held.insert(i) : (void)held.erase(i);
            }
        }
    }
};
Regions::Regions(Level& level, Physics& physics, Components& parts, Sounds& sounds, Jobs& jobs) : data(new Data{level, physics, parts, sounds, jobs}) {
    auto poses = level.matrices();
    auto* type = findComponent("Region");
    for (size_t i = 0; i < level.objects.size(); i++)
        for (auto& c : level.objects[i].components)
            if (c.type == "Region" && !c.file.empty()) {
                auto it = c.values.find("distance");
                auto& f = type->fields[0];
                auto& r = data->regions.emplace_back();
                r.file = c.file, r.object = i, r.at = {poses[i].m[12], poses[i].m[13], poses[i].m[14]};
                r.distance = std::clamp(it == c.values.end() ? f.value : it->second, f.low, f.high);
            }
}
Regions::~Regions() {
    for (auto& r : data->regions) // Jobs hold nothing of this, but their results use the physics library.
        if (r.job.valid())
            r.job.wait();
}
bool Regions::update(Vec3 at, bool wait) {
    ENGINE_PROFILE("Regions");
    auto& d = *data;
    bool copied = d.makeCopies(); // First: what they are made of can go now.
    copied |= d.discard();
    bool changed = false;
    for (auto& r : d.regions) {
        if (r.failed)
            continue;
        float away = length(flat(at - r.at));
        for (auto& o : d.parts.others()) // The nearest player counts.
            away = std::min(away, length(flat(o.middle - r.at)));
        if (!r.slots.empty()) {
            if (away > r.distance * 1.25f && !changed) // Later than it comes, so that a player at the edge does not load it again and again.
                d.leave(r), changed = true;
            continue;
        }
        // Prepare just outside the boundary. Keep the result private until the
        // normal activation distance so gameplay and stand-ins change together.
        const float lead = wait ? 0.f : std::min(16.f, r.distance * .2f);
        if (away <= r.distance + lead && !r.job.valid())
            r.job = d.jobs.run([file = r.file, at = r.at] { return load(file, at); });
        if (!r.job.valid())
            continue;
        const bool ready = r.job.wait_for(std::chrono::seconds(0)) == std::future_status::ready;
        if (away > r.distance) {
            if (ready && away > r.distance * 1.25f)
                r.job = {};
            continue;
        }
        const bool late = !ready && !wait && away < r.distance / 2; // The player could fall through the world.
        d.waits += late;
        if ((!ready && !late && !wait) || (changed && !wait && !late)) // One in each frame.
            continue;
        try {
            d.enter(r);
            changed = true;
        } catch (const std::exception& e) {
            r.failed = true;
            error("world", "Cannot load the region {}: {}", r.file, e.what());
        }
    }
    if (changed)
        d.hold();
    return changed || copied;
}
std::vector<Progress::Part> Regions::remember() const {
    std::vector<Progress::Part> out;
    for (auto& r : data->regions) {
        auto& part = out.emplace_back();
        if (r.slots.empty()) {
            if (r.memory)
                part = r.part();
            continue;
        }
        for (auto i : r.slots)
            part.poses.push_back(data->physics.pose(i)), part.rows.push_back(rowOf(data->level.objects[i]));
        part.memory = data->parts.memory(r.slots), part.ground = r.ground, part.file = r.file;
    }
    return out;
}
void Regions::restore(const std::vector<Progress::Part>& parts) {
    const bool named = std::ranges::all_of(parts, [](auto& p) { return p.poses.empty() || !p.rows.empty(); });
    if (parts.size() != data->regions.size() && !named)
        throw std::runtime_error("The progress is of another world");
    for (size_t k = 0; k < parts.size(); k++) {
        auto& p = parts[k];
        if (p.poses.empty())
            continue;
        auto r = data->regions.begin() + ptrdiff_t(std::min(k, data->regions.size())); // Its own place, when it still has the file.
        if (named && (r == data->regions.end() || r->file != p.file || r->memory))
            r = std::ranges::find_if(data->regions, [&](auto& one) { return one.file == p.file && !one.memory; });
        if (r == data->regions.end()) // The level does not have it any more.
            continue;
        r->poses = p.poses, r->memory = p.memory, r->ground = p.ground, r->rows = p.rows;
        data->parts.hold(p.memory);
    }
    data->hold();
}
std::pair<std::vector<int>, std::vector<size_t>> Regions::copies() const {
    std::pair<std::vector<int>, std::vector<size_t>> out;
    for (auto& c : data->copies)
        if (size_t(c.root) < data->own && !data->parts.leaving(c.slots[0]))
            out.first.push_back(c.root), out.second.insert(out.second.end(), c.slots.begin(), c.slots.end());
    return out;
}
std::vector<size_t> Regions::sizes() const {
    std::vector<size_t> out;
    for (auto& c : data->copies)
        if (size_t(c.root) < data->own && !data->parts.leaving(c.slots[0]))
            out.push_back(c.slots.size());
    return out;
}
void Regions::restoreCopies(const std::vector<int>& roots) {
    size_t next = data->level.objects.size();
    for (auto it = roots.rbegin(); it != roots.rend(); ++it) { // They are the last objects.
        Data::Copy c{*it, std::vector<size_t>(familyOf(data->level, *it).size())};
        next -= c.slots.size();
        std::iota(c.slots.begin(), c.slots.end(), next);
        data->copies.insert(data->copies.begin(), std::move(c));
    }
    data->own = next;
}
size_t Regions::loaded() const {
    return size_t(std::count_if(data->regions.begin(), data->regions.end(), [](auto& r) { return !r.slots.empty(); }));
}
size_t Regions::own() const { return data->own; }
size_t Regions::waits() const { return data->waits; }
Progress progressOf(const std::string& level, size_t own, const Physics& physics, Components& parts, const Regions* regions) {
    Progress p{.level = level};
    std::vector<size_t> all(regions ? regions->own() : own);
    std::iota(all.begin(), all.end(), size_t(0));
    if (regions) {
        auto [roots, made] = regions->copies();
        p.copies = std::move(roots), p.sizes = regions->sizes();
        all.insert(all.end(), made.begin(), made.end());
        p.regions = regions->remember();
    }
    for (auto i : all)
        p.own.poses.push_back(physics.pose(i)), p.own.rows.push_back(rowOf(parts.object(i)));
    p.own.memory = parts.memory(all);
    return p;
}
void addCopies(Level& level, const Progress& p) {
    for (int root : p.copies) {
        if (size_t(root) >= level.objects.size() || level.objects.size() >= maxObjects)
            throw std::runtime_error("The progress is of another level");
        addCopy(level, root);
    }
    if (p.own.poses.size() != level.objects.size())
        throw std::runtime_error("The progress is of another level");
}
void placeBodies(Physics& physics, const Level& level, const Progress& p) {
    std::vector<size_t> all(p.own.poses.size());
    std::iota(all.begin(), all.end(), size_t(0));
    placeBodies(physics, level, all, p.own.poses, p.own.memory.fresh);
}
} // namespace engine
