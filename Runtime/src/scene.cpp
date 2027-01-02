#include <bx/math.h>
#include <engine/runtime.hpp>
#include <engine/log.hpp>
#include <engine/studio.hpp>
#include <engine/component.hpp>
#include <engine/flat.hpp>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <random>
#include <set>
#include <sstream>
#include <unordered_set>
#include <algorithm>
#include <cmath>
#include <stdexcept>
namespace engine {
Matrix Transform::matrix() const {
    Matrix result;
    bx::mtxSRT(result.m, scale.x, scale.y, scale.z, rotation.x, rotation.y, rotation.z, position.x,
               position.y, position.z);
    return result;
}
Transform decompose(const Matrix& matrix) {
    float p[16];
    std::copy(std::begin(matrix.m), std::end(matrix.m), p);
    auto length = [&](int i) { return std::sqrt(p[i] * p[i] + p[i + 1] * p[i + 1] + p[i + 2] * p[i + 2]); };
    Vec3 scale{length(0), length(4), length(8)};
    for (int row = 0; row < 3; row++) {
        float s = (&scale.x)[row];
        if (s > 1e-12f)
            for (int c = 0; c < 3; c++)
                p[row * 4 + c] /= s;
    }
    float det = p[0] * (p[5] * p[10] - p[6] * p[9]) - p[1] * (p[4] * p[10] - p[6] * p[8]) +
                p[2] * (p[4] * p[9] - p[5] * p[8]);
    if (det < 0) // shortcut: mirroring is dropped because Level requires positive scale.
        for (int c = 0; c < 3; c++)
            p[c] = -p[c];
    Transform t;
    t.position = {p[12], p[13], p[14]};
    t.scale = scale;
    t.rotation = {std::atan2(p[9], p[10]), std::asin(std::clamp(-p[8], -1.f, 1.f)), std::atan2(p[4], p[0])};
    return t;
}
bool Scene::alive(Entity e) const {
    return e.index < slots.size() && slots[e.index].active && slots[e.index].generation == e.generation;
}
const Scene::Slot& Scene::checked(Entity e) const {
    if (!alive(e))
        throw std::out_of_range("Stale scene entity");
    return slots[e.index];
}
Node& Scene::get(Entity e) {
    checked(e);
    return slots[e.index].node;
}
const Node& Scene::get(Entity e) const { return checked(e).node; }
Entity Scene::create(Node node) {
    uint32_t i = uint32_t(slots.size());
    if (freeList.empty())
        slots.emplace_back();
    else {
        i = freeList.back();
        freeList.pop_back();
    }
    Slot& s = slots[i];
    s.node = node;
    s.parent = {};
    s.active = true;
    return {i, s.generation};
}
bool Scene::erase(Entity e) {
    if (!alive(e))
        return false;
    // Children become roots and keep their local transforms.
    for (auto& s : slots)
        if (s.active && s.parent == e)
            s.parent = {};
    auto& dead = slots[e.index];
    dead.active = false;
    if (++dead.generation != 0)
        freeList.push_back(e.index);
    return true;
}
bool Scene::reparent(Entity child, Entity parent) {
    if (!alive(child) || (parent != Entity{} && !alive(parent)))
        return false;
    for (Entity p = parent; p != Entity{}; p = checked(p).parent)
        if (p == child)
            return false;
    slots[child.index].parent = parent;
    return true;
}
Matrix Scene::world(Entity e) const {
    Matrix result = checked(e).node.local.matrix();
    for (Entity p = checked(e).parent; p != Entity{}; p = checked(p).parent) {
        Matrix next;
        bx::mtxMul(next.m, result.m, checked(p).node.local.matrix().m);
        result = next;
    }
    return result;
}
void Scene::enqueue(Renderer& r) const {
    for (uint32_t i = 0; i < slots.size(); ++i) {
        const auto& s = slots[i];
        if (!s.active || !s.node.visible || !s.node.surface)
            continue;
        Entity p = s.parent;
        while (p != Entity{} && checked(p).node.visible)
            p = checked(p).parent;
        if (p == Entity{})
            r.enqueue(*s.node.surface, world({i, s.generation}));
    }
}
namespace {
Matrix mul(const Matrix& a, const Matrix& b) {
    Matrix r;
    bx::mtxMul(r.m, a.m, b.m);
    return r;
}
Matrix inverse(const Matrix& a) {
    Matrix r;
    bx::mtxInverse(r.m, a.m);
    return r;
}
// Local transform that puts an object at world under parent (or at the root when parent is -1).
Transform localFor(const Matrix& world, int parent, const std::vector<Matrix>& poses) {
    return decompose(parent < 0 ? world : mul(world, inverse(poses[parent])));
}
} // namespace
void mapPlants(Object& o, const std::function<int(int)>& fn) {
    if (!o.terrain || o.terrain->kinds.empty())
        return;
    auto next = std::make_shared<Terrain>(*o.terrain);
    next->remap(fn);
    o.terrain = std::move(next);
}
std::vector<Matrix> placeObjects(const std::vector<Object>& objects, const std::function<std::optional<Matrix>(size_t)>& body) {
    std::vector<Matrix> out;
    placeObjects(objects, out, body);
    return out;
}
void placeObjects(const std::vector<Object>& objects, std::vector<Matrix>& out, const std::function<std::optional<Matrix>(size_t)>& body) {
    ENGINE_PROFILE("Place objects");
    out.resize(objects.size());
    if (!body)
        inParts(objects.size(), [&](size_t from, size_t to) {
            for (size_t i = from; i < to; i++)
                out[i] = objects[i].transform.matrix();
        });
    for (size_t i = 0; i < objects.size(); i++) {
        auto& o = objects[i];
        if (auto pose = body ? body(i) : std::nullopt)
            out[i] = *pose;
        else if (body || o.parent >= 0)
            out[i] = o.parent < 0 ? o.transform.matrix() : mul(body ? o.transform.matrix() : out[i], out.at(o.parent));
    }
}
void mapReferences(Object& o, const std::function<int(int)>& fn) {
    if (o.parent >= 0)
        o.parent = fn(o.parent);
    for (auto& j : o.joints)
        if (j.to >= 0)
            j.to = fn(j.to);
    mapPlants(o, fn);
}
int appendObjects(Level& level, std::vector<Object> objects) {
    int first = int(level.objects.size());
    for (auto& o : objects) {
        mapReferences(o, [&](int k) { return k + first; });
        level.objects.push_back(std::move(o));
    }
    return first;
}
void giveIds(Level& level) {
    static std::mt19937_64 random{(uint64_t(std::random_device{}()) << 32) ^ std::random_device{}() ^ uint64_t(std::chrono::steady_clock::now().time_since_epoch().count())};
    std::unordered_set<uint64_t> used;
    for (auto& o : level.objects)
        while (!o.id || !used.insert(o.id).second)
            o.id = random();
}
// Gives each name in the text to fn, and puts what it returns in its place. Spaces and a count such as "Tree x3" or "8 Shop" stay.
template <class Fn> static std::string eachName(const std::string& text, const std::string& old, Fn fn) {
    std::string out;
    for (size_t at = 0; at <= text.size();) {
        const size_t end = std::min(text.find_first_of(",\n=", at), text.size());
        const auto one = text.substr(at, end - at);
        size_t from = one.find_first_not_of(" \r"), to = one.find_last_not_of(" \r") + 1;
        auto is = [&] { return from < to && one.compare(from, to - from, old) == 0; };
        if (from != one.npos && !is()) {
            const auto digits = [&](size_t a, size_t b) { return a < b && one.find_first_not_of("0123456789.", a) >= b; };
            if (const auto x = one.rfind(" x", to); x != one.npos && x > from && digits(x + 2, to))
                to = one.find_last_not_of(' ', x) + 1;
            else if (const auto gap = one.find(' ', from); gap < to && digits(from, gap))
                from = one.find_first_not_of(' ', gap);
        }
        out += from != one.npos ? one.substr(0, from) + fn(one.substr(from, to - from)) + one.substr(to) : one;
        if (end < text.size())
            out += text[end];
        at = end + 1;
    }
    return out;
}
size_t followName(Level& level, size_t object, const std::string& old) {
    const auto name = level.objects.at(object).name;
    if (old.empty() || name.empty() || name == old || std::ranges::any_of(level.objects, [&](auto& o) { return o.name == old; }))
        return 0;
    size_t changed = 0;
    for (auto& o : level.objects)
        for (auto& c : o.components) {
            const auto* type = findComponent(c.type);
            if (!type)
                continue;
            const auto before = c;
            if (type->names)
                c.text = eachName(c.text, old, [&](const std::string& one) { return one == old ? name : one; });
            for (auto& f : type->fields)
                if (auto it = c.words.find(f.name); f.kind == ComponentType::Field::Kind::Object && it != c.words.end() && it->second == old)
                    it->second = name;
            changed += !(c == before);
        }
    return changed;
}
std::vector<std::string> linkedNames(const Component& c) {
    std::vector<std::string> out;
    const auto* type = findComponent(c.type);
    if (!type)
        return out;
    if (type->names) {
        const auto middle = c.text.find('='); // Before it: a price, such as "wood 2 = Wall".
        eachName(middle == c.text.npos ? c.text : c.text.substr(middle + 1), "", [&](const std::string& one) { return out.push_back(one), one; });
        if (c.type == "HandReach" && out.size() > 1) // The second is a bone.
            out.resize(1);
    }
    for (auto& f : type->fields)
        if (auto it = c.words.find(f.name); f.kind == ComponentType::Field::Kind::Object && it != c.words.end() && !it->second.empty())
            out.push_back(it->second);
    return out;
}
std::vector<std::filesystem::path> filesNaming(const Level& level, const std::string& name) {
    std::set<std::filesystem::path> files, found;
    for (auto& o : level.objects)
        for (auto& c : o.components)
            if (const auto ext = std::filesystem::path(c.file).extension(); ext == ".brain" || ext == ".story" || ext == ".sequence" || ext == ".anim")
                files.insert(c.file);
    std::ostringstream quoted;
    quoted << std::quoted(name);
    for (auto& file : files) {
        std::ifstream f(file, std::ios::binary);
        const std::string text{std::istreambuf_iterator<char>(f), {}};
        if (text.find(quoted.str()) != text.npos)
            found.insert(file);
    }
    return {found.begin(), found.end()};
}
// Without the objects that move with a listed ancestor already.
std::vector<int> topmost(const Level& level, const std::vector<int>& objects) {
    std::set<int> listed(objects.begin(), objects.end());
    std::vector<int> tops;
    for (int i : listed) {
        int p = level.objects.at(i).parent;
        while (p >= 0 && !listed.contains(p))
            p = level.objects[p].parent;
        if (p < 0)
            tops.push_back(i);
    }
    return tops;
}
std::vector<int> reparentObjects(Level& level, const std::vector<int>& objects, int parent) {
    auto tops = topmost(level, objects);
    for (int p = parent; p >= 0; p = level.objects.at(p).parent)
        if (std::binary_search(tops.begin(), tops.end(), p))
            throw std::runtime_error("An object cannot be inside itself: " + level.objects[p].name);
    auto poses = level.matrices();
    for (int i : tops)
        if (parent >= 0 && level.objects[i].body != Body::None)
            throw std::runtime_error("A physics body cannot have a parent. Set its body to None first: " + level.objects[i].name);
    for (int i : tops) {
        auto& o = level.objects[i];
        if (o.parent == parent)
            continue;
        o.transform = localFor(poses[i], parent, poses);
        o.transform.scale = allowedScale(o, o.transform.scale);
        o.parent = parent;
    }
    return orderObjects(level);
}
std::vector<int> orderObjects(Level& level) {
    std::vector<int> index(level.objects.size(), -1);
    std::vector<Object> ordered;
    for (int i = 0; i < int(index.size()); i++) {
        std::vector<int> chain;
        for (int k = i; k >= 0 && index[k] < 0; k = level.objects[k].parent)
            chain.push_back(k);
        for (; !chain.empty(); chain.pop_back()) {
            index[chain.back()] = int(ordered.size());
            ordered.push_back(level.objects[chain.back()]);
        }
    }
    for (auto& o : ordered)
        mapReferences(o, [&](int k) { return index[k]; });
    level.objects = std::move(ordered);
    return index;
}
Vec3 allowedScale(const Object& o, Vec3 s) {
    const bool body = o.body != Body::None;
    // A single nonphysical bake can span many terrain tiles.
    const auto* room = !body && !o.cast ? findComponent(o, "RoomLight") : nullptr;
    const float limit = body ? 1000.f : room && room->file.ends_with(".aqualight") ? 1e6f : 1e4f;
    auto clamp = [&](float v) { return std::clamp(v, body ? .05f : 1e-4f, limit); };
    s = {clamp(s.x), clamp(s.y), clamp(s.z)};
    if (body && o.model == "@sphere")
        s.y = s.z = s.x;
    return s;
}
void transformObjects(Level& level, const std::vector<int>& objects, const Matrix& delta) {
    auto poses = level.matrices();
    for (int i : topmost(level, objects)) {
        auto& o = level.objects[i];
        auto t = localFor(mul(poses[i], delta), o.parent, poses);
        t.scale = allowedScale(o, t.scale);
        o.transform = t;
    }
}
void removeObjects(Level& level, const std::vector<int>& objects) {
    std::set<int> removed(objects.begin(), objects.end());
    auto poses = level.matrices();
    std::vector<int> index(level.objects.size(), -1);
    std::vector<Object> kept;
    for (int i = 0; i < int(level.objects.size()); i++) {
        if (removed.contains(i))
            continue;
        auto o = level.objects[i];
        int p = o.parent;
        while (p >= 0 && removed.contains(p))
            p = level.objects[p].parent;
        if (p != o.parent)
            o.transform = localFor(poses[i], p, poses);
        o.parent = p < 0 ? -1 : index[p];
        index[i] = int(kept.size());
        kept.push_back(std::move(o));
    }
    for (auto& o : kept) {
        std::erase_if(o.joints, [&](auto& j) { return j.to >= 0 && index[j.to] < 0; });
        for (auto& j : o.joints)
            if (j.to >= 0)
                j.to = index[j.to];
        mapPlants(o, [&](int k) { return index[k]; });
    }
    level.objects = std::move(kept);
}
int removeInvalidJoints(Level& level) {
    size_t removed = 0;
    for (auto& o : level.objects)
        removed += std::erase_if(o.joints, [&](auto& j) {
            return o.body != Body::Dynamic ||
                   (j.to >= 0 && (level.objects.at(j.to).body == Body::None || level.objects[j.to].trigger));
        });
    return int(removed);
}
std::vector<int> familyOf(const Level& level, int root) {
    std::vector<int> all{root};
    for (int i = root + 1; i < int(level.objects.size()); i++) // Parents come first.
        if (std::binary_search(all.begin(), all.end(), level.objects[size_t(i)].parent))
            all.push_back(i);
    return all;
}
std::vector<MemoryUse> memoryOf(const Level& level) {
    std::vector<MemoryUse> out{{"Level", "Objects", level.objects.capacity() * sizeof(Object), false}};
    std::set<const Terrain*> seen;
    for (auto& o : level.objects) {
        for (auto& c : o.components) { // About.
            out[0].bytes += sizeof(Component) + c.type.capacity() + c.text.capacity() + c.file.capacity();
            for (auto& [name, value] : c.values)
                out[0].bytes += sizeof(std::pair<const std::string, float>) + 32;
        }
        if (auto* t = o.terrain.get(); t && seen.insert(t).second)
            out.push_back({"Terrain", o.name, t->heights.size() * sizeof(float) + t->weights.size() * 4 + t->holes.size() + t->plants.capacity() * sizeof(Terrain::Plant), false});
    }
    return out;
}
std::vector<int> duplicateObjects(Level& level, const std::vector<int>& objects) {
    std::set<int> listed(objects.begin(), objects.end());
    std::vector<int> copyOf(level.objects.size(), -1), copies;
    for (int i : listed) {
        auto o = level.objects.at(i);
        o.name += " copy", o.id = 0;
        copyOf[i] = int(level.objects.size());
        copies.push_back(copyOf[i]);
        level.objects.push_back(std::move(o));
    }
    for (int c : copies) // What is copied together stays together.
        mapReferences(level.objects[c], [&](int k) { return copyOf[k] >= 0 ? copyOf[k] : k; });
    return copies;
}
// From Overload, OvTools::Utils::String::GenerateUnique (OvTools/Utils/String.cpp), MIT, (c) 2020 Overload Tech.
// See Docs/Borrowed-code.md.
static std::string uniqueName(const std::string& source, const std::unordered_set<std::string>& taken) {
    auto stem = source;
    size_t counter = 1;
    if (const auto open = source.rfind(" ("); open != source.npos && source.ends_with(')')) {
        const auto between = source.substr(open + 2, source.size() - open - 3);
        if (!between.empty() && between.size() < 9 && between.find_first_not_of("0123456789") == between.npos)
            counter = std::stoul(between), stem = source.substr(0, open);
    }
    auto result = stem;
    while (taken.contains(result))
        result = std::format("{} ({})", stem, counter++);
    return result;
}
void nameCopies(Level& level, const std::vector<int>& copies) {
    std::unordered_set<std::string> taken;
    for (int i = 0; i < (copies.empty() ? 0 : copies.front()); i++)
        taken.insert(level.objects[size_t(i)].name);
    for (int i : copies) {
        auto& name = level.objects.at(size_t(i)).name;
        const auto from = name.substr(0, name.size() - std::string_view(" copy").size()); // A copy of a copy counts on.
        const bool again = from.ends_with(" copy") || (from.ends_with(')') && from.find(" copy (") != from.npos);
        taken.insert(name = uniqueName(again ? from : name, taken));
    }
}
} // namespace engine
