#include <engine/component.hpp>
#include <engine/merge.hpp>
#include <engine/terrain.hpp>
#include <algorithm>
#include <fstream>
#include <ranges>
#include <sstream>
#include <unordered_map>
namespace engine {
namespace {
// An object that names others by id, so it means the same in every version.
struct Item {
    Object o;
    uint64_t parent = 0;
    std::vector<uint64_t> joints, plants; // 0: none.
};
bool same(const Color& a, const Color& b) { return a.r == b.r && a.g == b.g && a.b == b.b; }
bool same(const Light& a, const Light& b) {
    return a.type == b.type && a.position == b.position && a.direction == b.direction && same(a.color, b.color) && a.intensity == b.intensity && a.range == b.range && a.inner == b.inner &&
           a.outer == b.outer && a.shadows == b.shadows && a.channel == b.channel;
}
bool same(const std::vector<Light>& a, const std::vector<Light>& b) {
    return std::ranges::equal(a, b, [](auto& x, auto& y) { return same(x, y); });
}
using Ground = std::pair<std::shared_ptr<const Terrain>, std::vector<uint64_t>>;
bool same(const Ground& a, const Ground& b) {
    if (a.first == b.first || !a.first || !b.first)
        return a.first == b.first && a.second == b.second;
    auto &x = *a.first, &y = *b.first;
    auto kinds = x.kinds;
    for (size_t k = 0; k < kinds.size() && k < y.kinds.size(); k++)
        kinds[k].object = y.kinds[k].object;
    return a.second == b.second && x.cells == y.cells && x.size == y.size && x.heights == y.heights && x.weights == y.weights && x.holes == y.holes && x.layers == y.layers && x.blend == y.blend && x.cover == y.cover &&
           x.plants == y.plants && kinds == y.kinds;
}
template <class T> bool same(const T& a, const T& b) { return a == b; }

// Calls fn(name, value of each) for every field, with the same field of all objects at once.
template <class Fn, class... I> void fields(Fn fn, I&... i) {
    fn("name", i.o.name...);
    fn("model", i.o.model...);
    fn("position", i.o.transform.position...);
    fn("rotation", i.o.transform.rotation...);
    fn("scale", i.o.transform.scale...);
    fn("parent", i.parent...);
    fn("material file", i.o.materialFile...);
    fn("color", i.o.material.color...);
    fn("texture", i.o.material.texture...);
    fn("metallic", i.o.material.metallic...);
    fn("roughness", i.o.material.roughness...);
    fn("surface map", i.o.material.surface...);
    fn("normal map", i.o.material.normal...);
    fn("occlusion map", i.o.material.occlusion...);
    fn("emission map", i.o.material.emission...);
    fn("own surface", i.o.material.graph...);
    fn("glow", i.o.material.emissive...);
    fn("normal scale", i.o.material.normalScale...);
    fn("occlusion strength", i.o.material.occlusionStrength...);
    for (auto& v : materialValues)
        fn(v.label, i.o.material.*v.value...);
    fn("physics file", i.o.physicsFile...);
    fn("friction", i.o.friction...);
    fn("bounce", i.o.bounce...);
    fn("prefab", i.o.prefab...);
    fn("body", i.o.body...);
    fn("mass", i.o.mass...);
    fn("trigger", i.o.trigger...);
    fn("layer", i.o.layer...);
    fn("collides", i.o.collides...);
    fn("collider", i.o.collider...);
    fn("collider shape", i.o.customShape...);
    fn("more colliders", i.o.colliders...);
    fn("sound", i.o.sound...);
    fn("visible", i.o.visible...);
    fn("shadow", i.o.cast...);
    fn("impostor", i.o.impostor...);
    fn("impostor from above", i.o.impostorAbove...);
    fn("details", i.o.details...);
    fn("detail band", i.o.detailBand...);
    fn("role", i.o.role...);
    fn("drive speed", i.o.driveSpeed...);
    fn("response", i.o.response...);
    fn("travel", i.o.travel...);
    fn("period", i.o.period...);
    fn("phase", i.o.phase...);
    fn("duration", i.o.duration...);
    fn("boost", i.o.boost...);
    fn("penalty", i.o.penalty...);
}
template <class Fn, class... L> void sceneFields(Fn fn, L&... l) {
    fn("sun", l.sun...);
    fn("sunlight", l.sunlight...);
    fn("sun color", l.sunColor...);
    fn("shadows", l.shadows...);
    fn("shadow distance", l.shadowDistance...);
    fn("lights", l.lights...);
    fn("environment", l.environment...);
    fn("turn", l.turn...);
    fn("zenith", l.zenith...);
    fn("horizon", l.horizon...);
    fn("ground", l.ground...);
    fn("ambient", l.ambient...);
    fn("plane", l.plane...);
    fn("picture", l.look...);
}
std::vector<Item> itemsOf(const Level& level) {
    Level all = level;
    giveIds(all);
    auto idOf = [&](int i) { return i < 0 ? 0 : all.objects.at(size_t(i)).id; };
    std::vector<Item> out;
    out.reserve(all.objects.size());
    for (auto& o : all.objects) {
        Item item{o, idOf(o.parent), {}, {}};
        for (auto& j : item.o.joints)
            item.joints.push_back(idOf(j.to)), j.to = -1;
        if (o.terrain)
            for (auto& k : o.terrain->kinds)
                item.plants.push_back(idOf(k.object));
        out.push_back(std::move(item));
    }
    return out;
}
void build(Level& level, std::vector<Item> items) {
    std::unordered_map<uint64_t, int> at;
    for (size_t i = 0; i < items.size(); i++)
        at[items[i].o.id] = int(i);
    auto find = [&](uint64_t id) {
        auto it = at.find(id);
        return id && it != at.end() ? it->second : -1;
    };
    level.objects.clear();
    for (auto& item : items) {
        auto o = std::move(item.o);
        o.parent = find(item.parent);
        for (size_t k = o.joints.size(); k--;)
            if (item.joints[k] && (o.joints[k].to = find(item.joints[k])) < 0) // To an object that went away.
                o.joints.erase(o.joints.begin() + ptrdiff_t(k));
        if (o.terrain && !o.terrain->kinds.empty()) {
            size_t k = 0;
            auto next = std::make_shared<Terrain>(*o.terrain);
            next->remap([&](int) { return find(item.plants[k++]); });
            o.terrain = std::move(next);
        }
        level.objects.push_back(std::move(o));
    }
    // Two moves can make a circle of parents: A into B here, and B into A there.
    for (size_t i = 0; i < level.objects.size(); i++) {
        size_t steps = 0;
        for (int p = level.objects[i].parent; p >= 0 && steps <= level.objects.size(); p = level.objects[size_t(p)].parent)
            steps++;
        if (steps > level.objects.size())
            level.objects[i].parent = -1;
    }
    orderObjects(level);
    for (auto& o : level.objects) // An object of the other version is a part of the instance that it is in here.
        if (o.parts && o.prefab.empty())
            for (int p = o.parent; p >= 0; p = level.objects[size_t(p)].parent)
                if (auto& root = level.objects[size_t(p)]; !root.prefab.empty()) {
                    if (root.parts && size_t(o.part) < root.parts->objects.size())
                        o.parts = root.parts;
                    break;
                }
    removeInvalidJoints(level);
}
// The place of each component among those of its type, since an object can have two of the same.
std::vector<std::pair<std::string, int>> keysOf(const std::vector<Component>& list) {
    std::vector<std::pair<std::string, int>> out;
    for (auto& c : list)
        out.emplace_back(c.type, int(std::ranges::count_if(out, [&](auto& k) { return k.first == c.type; })));
    return out;
}
const Component* componentAt(const std::vector<Component>& list, const std::pair<std::string, int>& key) {
    const auto keys = keysOf(list);
    const auto it = std::ranges::find(keys, key);
    return it == keys.end() ? nullptr : &list[size_t(it - keys.begin())];
}
// Calls fn for the values, words, text and file of components as optional strings or numbers.
std::vector<std::string> componentFields(const Component& a, const Component& b) {
    std::vector<std::string> out;
    auto maps = [&](auto& x, auto& y) {
        for (auto& [key, value] : x)
            if (auto it = y.find(key); it == y.end() || it->second != value)
                out.push_back(a.type + " " + key);
        for (auto& [key, value] : y)
            if (!x.contains(key))
                out.push_back(a.type + " " + key);
    };
    maps(a.values, b.values), maps(a.words, b.words);
    if (a.text != b.text)
        out.push_back(a.type + " text");
    if (a.file != b.file)
        out.push_back(a.type + " file");
    return out;
}
std::vector<std::string> differences(const Item& a, const Item& b) {
    std::vector<std::string> out;
    fields([&](const char* name, auto& x, auto& y) {
        if (!same(x, y))
            out.push_back(name);
    }, a, b);
    if (!same(Ground{a.o.terrain, a.plants}, Ground{b.o.terrain, b.plants}))
        out.push_back("terrain");
    if (a.o.joints != b.o.joints || a.joints != b.joints)
        out.push_back("joints");
    const auto before = keysOf(a.o.components), after = keysOf(b.o.components);
    for (auto& key : before)
        if (auto* c = componentAt(b.o.components, key))
            for (auto& f : componentFields(*componentAt(a.o.components, key), *c))
                out.push_back(f);
        else
            out.push_back(key.first + " removed");
    for (auto& key : after)
        if (std::ranges::find(before, key) == before.end())
            out.push_back(key.first + " added");
    return out;
}
// Three versions of one value. True: both sides changed it, in another way.
template <class T> bool join(const T& base, T& ours, const T& theirs) {
    if (same(ours, theirs) || same(base, theirs))
        return false;
    if (same(base, ours)) {
        ours = theirs;
        return false;
    }
    return true;
}
template <class M> void joinMap(const M& base, M& ours, const M& theirs, auto clash) {
    std::set<std::string> keys;
    for (auto* m : {&base, static_cast<const M*>(&ours), &theirs})
        for (auto& [key, value] : *m)
            keys.insert(key);
    auto at = [](const M& m, const std::string& key) {
        auto it = m.find(key);
        return it == m.end() ? std::optional<typename M::mapped_type>{} : std::optional{it->second};
    };
    for (auto& key : keys) {
        auto mine = at(ours, key);
        if (join(at(base, key), mine, at(theirs, key)))
            clash(key);
        else if (mine)
            ours[key] = *mine;
        else
            ours.erase(key);
    }
}
void joinItems(const Item& base, Item& ours, const Item& theirs, auto clash) {
    fields([&](const char* name, auto& b, auto& o, auto& t) {
        if (join(b, o, t))
            clash(name);
    }, base, ours, theirs);
    Ground ground{ours.o.terrain, ours.plants};
    if (join(Ground{base.o.terrain, base.plants}, ground, Ground{theirs.o.terrain, theirs.plants}))
        clash("terrain");
    std::tie(ours.o.terrain, ours.plants) = ground;
    std::pair joints{ours.o.joints, ours.joints};
    if (join(std::pair{base.o.joints, base.joints}, joints, std::pair{theirs.o.joints, theirs.joints}))
        clash("joints");
    std::tie(ours.o.joints, ours.joints) = joints;
    ours.o.own |= theirs.o.own;
    std::vector<Component> list;
    auto take = [&](const std::pair<std::string, int>& key) {
        const auto *b = componentAt(base.o.components, key), *o = componentAt(ours.o.components, key), *t = componentAt(theirs.o.components, key);
        if (o && t) {
            auto next = *o;
            const Component none{key.first};
            const auto& from = b ? *b : none;
            auto at = [&](const std::string& field) { clash(key.first + " " + field); };
            joinMap(from.values, next.values, t->values, at), joinMap(from.words, next.words, t->words, at);
            if (join(from.text, next.text, t->text))
                at("text");
            if (join(from.file, next.file, t->file))
                at("file");
            list.push_back(std::move(next));
        } else if (const auto* one = o ? o : t; !b)
            list.push_back(*one);
        else if (!(*one == *b)) // One side removed it, and the other changed it.
            clash(key.first), list.push_back(*one);
    };
    const auto mine = keysOf(ours.o.components);
    for (auto& key : mine)
        take(key);
    for (auto& key : keysOf(theirs.o.components))
        if (std::ranges::find(mine, key) == mine.end())
            take(key);
    if (list.size() > 8)
        clash("components, of which 8 fit"), list.resize(8);
    ours.o.components = std::move(list);
}
std::unordered_map<uint64_t, const Item*> byId(const std::vector<Item>& items) {
    std::unordered_map<uint64_t, const Item*> out;
    for (auto& i : items)
        out[i.o.id] = &i;
    return out;
}
const Item* at(const std::unordered_map<uint64_t, const Item*>& all, uint64_t id) {
    auto it = all.find(id);
    return it == all.end() ? nullptr : it->second;
}
// After what stands before it in its own version.
void insertLike(std::vector<Item>& list, const std::vector<Item>& from, const Item& item) {
    size_t place = 0;
    for (auto* before = &item; before-- != from.data();)
        if (auto it = std::ranges::find_if(list, [&](auto& i) { return i.o.id == before->o.id; }); it != list.end()) {
            place = size_t(it - list.begin()) + 1;
            break;
        }
    list.insert(list.begin() + ptrdiff_t(place), item);
}
} // namespace
std::vector<LevelChange> compareLevels(const Level& from, const Level& to) {
    std::vector<LevelChange> out;
    LevelChange scene{LevelChange::Kind::Scene, 0, "Scene", {}};
    sceneFields([&](const char* name, auto& a, auto& b) {
        if (!same(a, b))
            scene.fields.push_back(name);
    }, from, to);
    if (!scene.fields.empty())
        out.push_back(std::move(scene));
    const auto a = itemsOf(from), b = itemsOf(to);
    const auto before = byId(a), after = byId(b);
    for (auto& i : b)
        if (auto* old = at(before, i.o.id)) {
            if (auto fields = differences(*old, i); !fields.empty())
                out.push_back({LevelChange::Kind::Changed, i.o.id, i.o.name, std::move(fields)});
        } else
            out.push_back({LevelChange::Kind::Added, i.o.id, i.o.name, {}});
    for (auto& i : a)
        if (!at(after, i.o.id))
            out.push_back({LevelChange::Kind::Removed, i.o.id, i.o.name, {}});
    return out;
}
MergedLevel mergeLevels(const Level& base, const Level& ours, const Level& theirs) {
    MergedLevel out;
    out.level = ours;
    sceneFields([&](const char* name, auto& b, auto& o, auto& t) {
        if (join(b, o, t))
            out.conflicts.push_back(std::string("Scene: ") + name);
    }, base, out.level, theirs);
    const auto was = itemsOf(base), mine = itemsOf(ours), other = itemsOf(theirs);
    const auto inBase = byId(was), inOurs = byId(mine), inTheirs = byId(other);
    std::vector<Item> list;
    for (auto& i : mine) {
        const auto *b = at(inBase, i.o.id), *t = at(inTheirs, i.o.id);
        if (t) {
            auto next = i;
            joinItems(b ? *b : Item{{.components = {}}}, next, *t, [&](const std::string& field) { out.conflicts.push_back(i.o.name + ": " + field); });
            list.push_back(std::move(next));
        } else if (!b)
            list.push_back(i);
        else if (!differences(*b, i).empty())
            out.conflicts.push_back(i.o.name + ": removed there and changed here, so it stays"), list.push_back(i);
    }
    for (auto& i : other)
        if (!at(inOurs, i.o.id)) {
            const auto* b = at(inBase, i.o.id);
            if (b && differences(*b, i).empty())
                continue;
            if (b)
                out.conflicts.push_back(i.o.name + ": removed here and changed there, so it stays");
            insertLike(list, other, i);
        }
    // What one side put into an object that the other one removed keeps that object.
    for (size_t k = 0; k < list.size(); k++)
        if (const auto up = list[k].parent; up && std::ranges::none_of(list, [&](auto& i) { return i.o.id == up; }))
            if (auto* parent = at(inBase, up)) {
                out.conflicts.push_back(parent->o.name + ": removed, but it stays because " + list[k].o.name + " is in it");
                list.push_back(*parent);
            }
    build(out.level, std::move(list));
    out.level.validate();
    return out;
}
void takeObject(Level& level, const Level& other, uint64_t id) {
    auto list = itemsOf(level);
    const auto from = itemsOf(other);
    auto to = std::ranges::find_if(list, [&](auto& i) { return i.o.id == id; });
    const auto source = std::ranges::find_if(from, [&](auto& i) { return i.o.id == id; });
    if (source == from.end()) {
        if (to == list.end())
            return;
        const auto up = to->parent;
        list.erase(to);
        for (auto& i : list)
            if (i.parent == id)
                i.parent = up;
    } else if (to != list.end())
        *to = *source;
    else
        insertLike(list, from, *source);
    auto next = level;
    build(next, std::move(list));
    next.validate();
    level = std::move(next);
}
std::vector<std::string> mergeFiles(const std::filesystem::path& base, const std::filesystem::path& ours, const std::filesystem::path& theirs, const std::filesystem::path& place) {
    namespace fs = std::filesystem;
    const auto folder = fs::absolute(place).parent_path();
    const auto name = [&](const char* end) { return folder / (place.filename().string() + end); };
    struct Copies {
        std::vector<fs::path> all;
        ~Copies() {
            std::error_code none;
            for (auto& f : all)
                fs::remove(f, none), fs::remove(f.string() + ".meta", none);
        }
    } copies;
    auto load = [&](const fs::path& from, const char* end) {
        if (!fs::file_size(from)) // Git gives an empty file when both sides added this one.
            return Level{};
        copies.all.push_back(name(end));
        fs::copy_file(from, copies.all.back(), fs::copy_options::overwrite_existing);
        return Level::load(copies.all.back(), true);
    };
    const auto result = mergeLevels(load(base, ".base~"), load(ours, ".ours~"), load(theirs, ".theirs~"));
    copies.all.push_back(name(".merged~"));
    result.level.save(copies.all.back());
    fs::copy_file(copies.all.back(), ours, fs::copy_options::overwrite_existing);
    return result.conflicts;
}
void mergeWithGit(const std::filesystem::path& folder, const std::filesystem::path& program) {
    namespace fs = std::filesystem;
    auto root = fs::absolute(folder);
    while (!fs::exists(root / ".git")) {
        if (!root.has_relative_path())
            throw std::runtime_error("This project is not in a Git repository");
        root = root.parent_path();
    }
    std::string text;
    if (std::ifstream f(root / ".gitattributes", std::ios::binary); f)
        text.assign(std::istreambuf_iterator<char>(f), {});
    for (std::string line : {"*.level merge=aqua", "*.prefab merge=aqua"})
        if (text.find(line) == text.npos) {
            if (!text.empty() && text.back() != '\n')
                text += '\n';
            text += line + "\n";
        }
    std::ofstream(root / ".gitattributes", std::ios::binary) << text;
    fs::path config = root / ".git";
    if (fs::is_regular_file(config)) // A linked worktree or a submodule: the settings are elsewhere.
        throw std::runtime_error("Do this in the main folder of the repository");
    config /= "config";
    std::string now;
    if (std::ifstream f(config, std::ios::binary); f)
        now.assign(std::istreambuf_iterator<char>(f), {});
    if (const auto old = now.find("[merge \"aqua\"]"); old != now.npos) { // Of a copy of AQUA in another place.
        const auto end = now.find("\n[", old);
        now.erase(old, end == now.npos ? now.npos : end + 1 - old);
    }
    if (!now.empty() && now.back() != '\n')
        now += '\n';
    now += "[merge \"aqua\"]\n\tname = AQUA levels\n\tdriver = '" + program.generic_string() + "' --merge %O %A %B %P\n";
    std::ofstream(config, std::ios::binary) << now;
}
} // namespace engine
