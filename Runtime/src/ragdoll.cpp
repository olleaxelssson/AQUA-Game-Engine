// The components for the body of an imported character: Ragdoll, BoneFollow, FootPlant, HeadLook,
// HandReach, SpringBone, Lips and RootMotion. Also
// Shatter, whose pieces are bodies in the same way.
#include <algorithm>
#include <bx/math.h>
#include <engine/animation.hpp>
#include <engine/flat.hpp>
#include <engine/log.hpp>
#include <engine/studio.hpp>
#include <engine/surface.hpp>
#include "internal.hpp"
namespace engine {
namespace {
Matrix times(const Matrix& a, const Matrix& b) {
    Matrix out;
    bx::mtxMul(out.m, a.m, b.m);
    return out;
}
Matrix inverse(const Matrix& m) {
    Matrix out;
    bx::mtxInverse(out.m, m.m);
    return out;
}
Vec3 along(const Matrix& m, Vec3 v) {
    auto p = bx::mul(bx::Vec3{v.x, v.y, v.z}, m.m);
    return {p.x, p.y, p.z};
}
struct Fall : Behaviour {
    int channel;
    bool byTouch, touched = false;
    Ragdoll::Settings how;
    std::shared_ptr<const Rig> rig;
    size_t holder = 0; // The object whose clips move the mesh.
    size_t mesh = 0; // The first object with its skin. All of them hang in the same place.
    std::vector<Ragdoll::Bone> bones; // In the rig's scene, at rest.
    std::vector<size_t> from;         // The node of each.
    std::vector<int> owner;           // The bone that each node follows.
    std::vector<Matrix> apart;        // From the nodes to their bones, when the fall begins.
    std::unique_ptr<Ragdoll> body;
    std::vector<size_t> off; // Objects whose own bodies are out of the way.
    float rise, rising = 0;  // Seconds, and those that are left.
    std::vector<Matrix> last; // How it lay.
    Vec3 before;
    explicit Fall(const Component& c) : channel(int(c.values.at("channel"))), byTouch(c.values.at("touch") > 0), rise(c.values.at("rise")) {
        how.mass = c.values.at("mass"), how.stiffness = c.values.at("stiffness");
        how.bend = c.values.at("bend") * pi / 180, how.twist = c.values.at("twist") * pi / 180;
    }
    bool inside(size_t i) const {
        for (int k = int(i); k >= 0; k = world->object(size_t(k)).parent)
            if (size_t(k) == self)
                return true;
        return false;
    }
    void start() override {
        before = world->position(self);
        std::vector<Matrix> rest;
        std::vector<std::vector<Vec3>> skin;
        std::vector<LitVertex> posed;
        for (size_t i = self; i < world->size(); i++) {
            auto& model = world->object(i).model;
            if (!isRigModel(model) || !inside(i))
                continue;
            if (!rig)
                rig = Rig::load(model), rest = rig->solve(), skin.resize(rest.size()), mesh = i;
            auto part = RigSkin::load(model);
            if (part.nodes.empty() || *std::max_element(part.nodes.begin(), part.nodes.end()) >= rest.size())
                throw std::runtime_error("The meshes below it are from different files");
            deform(part, rest, posed);
            for (size_t v = 0; v < posed.size(); v++) {
                auto k = std::max_element(part.weights[v].begin(), part.weights[v].end()) - part.weights[v].begin();
                skin[part.nodes[part.joints[v][k]]].push_back(posed[v].pos);
            }
        }
        if (!rig)
            throw std::runtime_error("It needs an imported character with bones, here or below");
        auto size = [](const std::vector<Vec3>& points) {
            Vec3 lo = points.front(), hi = lo;
            for (auto& p : points)
                lo = {std::min(lo.x, p.x), std::min(lo.y, p.y), std::min(lo.z, p.z)}, hi = {std::max(hi.x, p.x), std::max(hi.y, p.y), std::max(hi.z, p.z)};
            return length(hi - lo);
        };
        std::vector<Vec3> all;
        for (auto& s : skin)
            all.insert(all.end(), s.begin(), s.end());
        if (all.empty())
            throw std::runtime_error("The character has no skin");
        // Small parts, such as fingers, are one with the bone above them.
        const float least = size(all) * .06f;
        owner.assign(rest.size(), -1);
        for (auto node : rig->order) {
            const int above = rig->parents[node] < 0 ? -1 : owner[rig->parents[node]];
            const bool own = skin[node].size() >= 4 && size(skin[node]) >= least && bones.size() < 64;
            if (own) {
                owner[node] = int(bones.size());
                bones.push_back({bones.empty() ? -1 : std::max(above, 0), {rest[node].m[12], rest[node].m[13], rest[node].m[14]}, skin[node], {}});
                from.push_back(node);
            } else {
                owner[node] = above;
                if (above >= 0)
                    bones[above].points.insert(bones[above].points.end(), skin[node].begin(), skin[node].end());
            }
        }
        for (auto& c : world->object(self).components)
            if (c.type == "BoneLimit")
                if (auto it = std::find(rig->names.begin(), rig->names.end(), c.text); it != rig->names.end()) {
                    const size_t node = size_t(it - rig->names.begin());
                    if (owner[node] < 0 || from[size_t(owner[node])] != node)
                        warn("components", "{}: the bone {} is too small for its own limit", world->object(self).name, c.text);
                    else
                        bones[size_t(owner[node])].bend = valueOf(c, "bend", 20) * pi / 180, bones[size_t(owner[node])].twist = valueOf(c, "twist", 10) * pi / 180;
                }
        releaseImports();
        if (bones.empty())
            throw std::runtime_error("The character has no bones with skin");
        for (auto& o : owner)
            o = std::max(o, 0);
        // Each corner of the triangles once: the hulls are made faster.
        for (auto& b : bones) {
            auto order = [](Vec3 a, Vec3 c) { return std::tie(a.x, a.y, a.z) < std::tie(c.x, c.y, c.z); };
            std::sort(b.points.begin(), b.points.end(), order);
            b.points.erase(std::unique(b.points.begin(), b.points.end()), b.points.end());
        }
    }
    void fall(Vec3 velocity) {
        const auto scene = world->pose(mesh);
        Motion motion;
        holder = self;
        for (int k = int(mesh); k >= 0; k = world->object(size_t(k)).parent) // As Animations::shown: the nearest one moves the mesh.
            if (auto it = world->motions().find(size_t(k)); it != world->motions().end() && it->second.moves()) {
                motion = it->second, holder = size_t(k);
                break;
            }
        if (rising <= 0) // Else it falls from where it is on its way up.
            motion.nodes.clear();
        auto rest = rig->solve(), now = rig->solve(motion);
        auto placed = bones;
        std::vector<Matrix> ways;
        for (size_t i = 0; i < placed.size(); i++) {
            auto& b = placed[i];
            const auto was = times(rest[from[i]], scene), is = times(now[from[i]], scene);
            b.at = along(scene, b.at);
            for (auto& p : b.points)
                p = along(scene, p);
            // Only the turn: the joint of a body stays where the node is.
            auto turn = pose({}, Quat{});
            auto delta = decompose(times(inverse(was), is));
            Transform t;
            t.rotation = delta.rotation;
            turn = t.matrix();
            const Vec3 at = along(turn, b.at);
            turn.m[12] = is.m[12] - at.x, turn.m[13] = is.m[13] - at.y, turn.m[14] = is.m[14] - at.z;
            ways.push_back(b.now = turn);
        }
        apart.resize(now.size());
        for (size_t n = 0; n < now.size(); n++)
            apart[n] = times(times(now[n], scene), inverse(ways[owner[n]]));
        for (size_t i = self; i < world->size(); i++)
            if (world->object(i).body != Body::None && inside(i))
                world->physics().enable(i, false), off.push_back(i);
        auto settings = how;
        settings.velocity = velocity;
        body = std::make_unique<Ragdoll>(world->physics(), self, placed, settings);
    }
    void update(float dt) override {
        const auto at = world->position(self);
        const auto velocity = (at - before) * (1 / dt);
        before = at;
        const bool down = touched || (channel ? world->on(channel) : !byTouch);
        if (down && !body)
            fall(velocity);
        if (!down && body) {
            body.reset();
            rising = rise;
            if (rise <= 0)
                world->hold(holder, {});
            for (auto i : off)
                world->physics().enable(i, true);
            off.clear();
        }
        if (!body) {
            if (rising > 0) {
                rising -= dt;
                const float part = std::max(0.f, rising / rise);
                world->hold(holder, part > 0 ? last : std::vector<Matrix>{}, part * part * (3 - 2 * part));
            }
            return;
        }
        rising = 0;
        const auto back = inverse(world->pose(mesh));
        auto ways = body->now();
        auto nodes = apart;
        for (size_t n = 0; n < nodes.size(); n++)
            nodes[n] = times(times(nodes[n], ways[owner[n]]), back);
        world->hold(holder, last = std::move(nodes));
    }
    void touch(size_t other, bool begin) override {
        if (byTouch && begin && (other == player || world->object(other).body == Body::Dynamic))
            touched = true;
    }
};
struct BoneFollow : Behaviour { // A sword in a hand. It stays where the level has it, seen from the bone at rest.
    std::string bone;
    std::shared_ptr<const Rig> rig;
    size_t mesh = 0, node = 0; // mesh: an object with the skin, which has the place of the bones.
    Matrix own, before, after; // Its place in the level, and from there to the bone and back.
    explicit BoneFollow(const Component& c) : bone(c.text) {}
    void start() override {
        int root = int(self), top = root;
        while (!rig && (root = world->object(size_t(root)).parent) >= 0) // The nearest one above it that has a character.
            for (size_t i = size_t(root); i < world->size() && !rig; i++)
                for (int k = int(i); k >= root && !rig && isRigModel(world->object(i).model); k = world->object(size_t(k)).parent)
                    if (k == root)
                        rig = Rig::load(world->object(i).model), mesh = i, top = root;
        if (!rig)
            throw std::runtime_error("Put the object below a character with bones");
        node = size_t(std::find(rig->names.begin(), rig->names.end(), bone) - rig->names.begin());
        if (bone.empty() || node >= rig->names.size())
            throw std::runtime_error(bone.empty() ? "Choose the bone" : "no bone " + bone);
        auto place = [&](int k) { // Seen from the character.
            Matrix m = Transform{}.matrix();
            for (; k != top; k = world->object(size_t(k)).parent)
                m = times(m, world->object(size_t(k)).transform.matrix());
            return m;
        };
        after = times(place(int(mesh)), inverse(place(world->object(self).parent)));
        before = times(inverse(after), inverse(rig->solve()[node]));
        own = world->object(self).transform.matrix();
    }
    void posed() override {
        static const Motion still;
        const Motion* motion = &still;
        for (int k = int(mesh); k >= 0 && motion == &still; k = world->object(size_t(k)).parent) // As Animations::shown: the nearest one moves the mesh.
            if (auto it = world->motions().find(size_t(k)); it != world->motions().end() && it->second.moves())
                motion = &it->second;
        const auto now = decompose(times(times(own, before), times(rig->solve(*motion)[node], after)));
        world->move(self, now.position, now.rotation);
    }
    std::vector<float> save() const override { return {own.m, own.m + 16}; }
    void load(const std::vector<float>& v) override {
        if (v.size() == 16)
            std::copy(v.begin(), v.end(), own.m);
    }
};
struct Limbs : Behaviour { // What the components below share.
    std::shared_ptr<const Rig> rig;
    size_t mesh = 0; // The first object with the skin, here or below.
    void start() override {
        for (size_t i = self; i < world->size() && !rig; i++)
            for (int k = int(i); k >= int(self) && !rig && isRigModel(world->object(i).model); k = world->object(size_t(k)).parent)
                if (size_t(k) == self)
                    rig = Rig::load(world->object(i).model), mesh = i;
        if (!rig)
            throw std::runtime_error("It needs an imported character with bones, here or below");
    }
    size_t holder() const { // As Animations::shown: the nearest motion moves the mesh.
        for (int k = int(mesh); k >= 0; k = world->object(size_t(k)).parent)
            if (auto it = world->motions().find(size_t(k)); it != world->motions().end() && it->second.moves())
                return size_t(k);
        return self;
    }
    // The bone with this name, or the first one that has the word in its name.
    size_t find(const std::string& name, std::string_view word) const {
        for (auto i : rig->order)
            if (name.empty() ? has(i, word) : rig->names[i] == name)
                return i;
        throw std::runtime_error(name.empty() ? "Choose the bone" : "no bone " + name);
    }
    bool has(size_t node, std::string_view word) const {
        auto name = rig->names[node];
        std::ranges::transform(name, name.begin(), [](unsigned char c) { return char(std::tolower(c)); });
        return name.find(word) != name.npos;
    }
};
struct FootPlant : Limbs {
    float reach;
    struct Foot {
        size_t node;
        float rise = 0;
        Vec3 normal{0, 1, 0};
    };
    std::vector<Foot> feet;
    explicit FootPlant(const Component& c) : reach(c.values.at("reach")) {}
    void start() override {
        Limbs::start();
        std::vector<char> below(rig->names.size());
        for (auto i : rig->order) {
            const int shin = rig->parents[i];
            below[i] = shin >= 0 && (below[size_t(shin)] || has(size_t(shin), "foot"));
            if (!below[i] && has(i, "foot") && shin >= 0 && rig->parents[size_t(shin)] >= 0)
                feet.push_back({i});
        }
        if (feet.empty())
            throw std::runtime_error("The character has no bones with foot in their name");
    }
    void update(float dt) override {
        const auto scene = world->pose(mesh), back = inverse(scene);
        auto& motion = world->limbs(holder());
        const auto nodes = rig->solve(motion);
        auto* walker = world->walkerOf(self);
        const float tall = length(Vec3{scene.m[4], scene.m[5], scene.m[6]}), smooth = std::min(1.f, dt * 12);
        for (auto& f : feet) {
            const Vec3 at = along(scene, {nodes[f.node].m[12], nodes[f.node].m[13], nodes[f.node].m[14]});
            float rise = 0;
            Vec3 normal{0, 1, 0};
            if (motion.nodes.empty() && (!walker || walker->grounded()))
                if (auto hit = world->physics().raycast({at.x, scene.m[13] + reach, at.z}, {0, -1, 0}, 2 * reach, 0xffff, self); hit && hit->normal.y > .6f && hit->distance > 0)
                    rise = hit->point.y - scene.m[13], normal = hit->normal;
            f.rise = mix(f.rise, rise, smooth), f.normal = unit(mix(f.normal, normal, smooth), {0, 1, 0});
        }
        if (std::ranges::any_of(feet, [](auto& f) { return std::abs(f.rise) > .001f || f.normal.y < .9999f; }))
            for (auto& f : feet)
                motion.plants.push_back({f.node, f.rise / tall, unit(along(back, f.normal) - along(back, {}), {0, 1, 0})});
    }
};
struct HeadLook : Limbs {
    float distance, most, speed, yaw = 0, pitch = 0;
    std::string bone;
    size_t head = 0;
    explicit HeadLook(const Component& c) : distance(c.values.at("distance")), most(c.values.at("angle") * pi / 180), speed(c.values.at("speed")), bone(c.text) {}
    void start() override { Limbs::start(), head = find(bone, "head"); }
    void update(float dt) override {
        const auto scene = world->pose(mesh), back = inverse(scene), own = world->pose(self);
        auto axis = [&](int k) { return unit(Vec3{own.m[k], own.m[k + 1], own.m[k + 2]}); };
        const Vec3 right = axis(0), up = axis(4), ahead = axis(8);
        auto& motion = world->limbs(holder());
        std::optional<Vec3> way;
        if (world->walkerOf(self))
            way = world->aim();
        else if (auto* who = world->walker()) {
            const auto node = rig->solve(motion)[head];
            const Vec3 to = who->feet() + Vec3{0, who->height() * .9f, 0} - along(scene, {node.m[12], node.m[13], node.m[14]});
            if (length(to) < distance && length(to) > .1f)
                way = unit(to);
        }
        float turn = 0, tilt = 0;
        if (way && motion.nodes.empty()) {
            turn = std::atan2(dot(*way, right), dot(*way, ahead)), tilt = std::asin(std::clamp(dot(*way, up), -1.f, 1.f));
            if (std::abs(turn) > most + .6f) // It is behind: it looks ahead again.
                turn = tilt = 0;
            turn = std::clamp(turn, -most, most), tilt = std::clamp(tilt, -most * .6f, most * .6f);
        }
        const float part = std::min(1.f, dt * speed);
        yaw = mix(yaw, turn, part), pitch = mix(pitch, tilt, part);
        if (std::abs(yaw) + std::abs(pitch) < .001f)
            return;
        const Vec3 to = (right * std::sin(yaw) + ahead * std::cos(yaw)) * std::cos(pitch) + up * std::sin(pitch), middle = along(back, {});
        motion.turns.push_back({head, Quat::between(unit(along(back, ahead) - middle), unit(along(back, to) - middle))});
    }
};
struct HandReach : Limbs {
    bool left;
    int channel;
    float distance, fade, part = 0;
    std::string target;
    size_t hand = 0, goal = 0;
    explicit HandReach(const Component& c) : left(c.values.at("hand") > 0), channel(int(c.values.at("channel"))), distance(c.values.at("distance")), fade(c.values.at("fade")), target(c.text) {}
    void start() override {
        Limbs::start();
        const auto words = splitNames(target);
        const auto found = words.empty() ? std::vector<size_t>{} : world->find(words[0]);
        if (found.empty())
            throw std::runtime_error("Write the name of the object that the hand reaches for");
        goal = found[0];
        if (words.size() > 1)
            hand = find(words[1], "");
        else {
            auto side = [&](size_t i) {
                auto name = rig->names[i];
                std::ranges::transform(name, name.begin(), [](unsigned char c) { return char(std::tolower(c)); });
                const std::string word = left ? "left" : "right", one(1, word[0]);
                return name.find(word) != name.npos || name.starts_with(one + "_") || name.starts_with(one + ".") || name.ends_with("_" + one) || name.ends_with("." + one);
            };
            const auto it = std::ranges::find_if(rig->order, [&](size_t i) { return has(i, "hand") && side(i); });
            if (it == rig->order.end())
                throw std::runtime_error("The character has no bone for that hand. Write it after the object, with a comma");
            hand = *it;
        }
        if (const int fore = rig->parents[hand]; fore < 0 || rig->parents[size_t(fore)] < 0)
            throw std::runtime_error("The hand needs two bones above it");
    }
    void update(float dt) override {
        const auto scene = world->pose(mesh);
        auto& motion = world->limbs(holder());
        const auto nodes = rig->solve(motion);
        const auto& arm = nodes[size_t(rig->parents[size_t(rig->parents[hand])])];
        const Vec3 to = world->position(goal);
        const bool wants = (!channel || world->on(channel)) && !world->hidden().contains(goal) && length(to - along(scene, {arm.m[12], arm.m[13], arm.m[14]})) < distance;
        part = fade > 0 ? std::clamp(part + (wants ? dt : -dt) / fade, 0.f, 1.f) : wants;
        if (part > 0)
            motion.reaches.push_back({hand, along(inverse(scene), to), ease(part)});
    }
    std::vector<float> save() const override { return {part}; }
    void load(const std::vector<float>& v) override { part = v.at(0); }
};
struct SpringBone : Limbs { // Each bone has a weight at its end that wants to stay where it is (Verlet).
    float stiff, drag, gravity, limit;
    bool around;
    std::string text;
    struct Link {
        size_t node;
        Vec3 tail; // Seen from the bone.
        Vec3 now{}, before{};
        std::vector<float> room{}; // For each capsule: its radius, or less when the tail is inside it at rest.
    };
    std::vector<Link> links;
    struct Capsule { // Around the skin of a bone that does not swing, seen from the bone.
        size_t node;
        Vec3 base, tip;
    };
    std::vector<Capsule> body;
    bool began = false;
    explicit SpringBone(const Component& c) : stiff(c.values.at("stiffness")), drag(c.values.at("drag")), gravity(c.values.at("gravity")), limit(c.values.at("limit") * pi / 180), around(c.values.at("body") > 0), text(c.text) {}
    static Vec3 nearest(Vec3 a, Vec3 b, Vec3 p) {
        const float whole = dot(b - a, b - a);
        return whole > 1e-10f ? a + (b - a) * std::clamp(dot(p - a, b - a) / whole, 0.f, 1.f) : a;
    }
    void findBody(const std::vector<Matrix>& rest, const std::vector<char>& inside) {
        std::vector<std::vector<Vec3>> skin(rest.size());
        std::vector<LitVertex> posed;
        for (size_t i = self; i < world->size(); i++)
            for (int k = int(i); k >= int(self) && isRigModel(world->object(i).model); k = world->object(size_t(k)).parent)
                if (size_t(k) == self) {
                    const auto part = RigSkin::load(world->object(i).model);
                    if (part.nodes.empty() || std::ranges::max(part.nodes) >= rest.size())
                        break;
                    deform(part, rest, posed);
                    for (size_t v = 0; v < posed.size(); v++)
                        skin[part.nodes[part.joints[v][size_t(std::ranges::max_element(part.weights[v]) - part.weights[v].begin())]]].push_back(posed[v].pos);
                }
        for (size_t n = 0; n < rest.size(); n++) {
            auto& points = skin[n];
            if (inside[n] || points.size() < 8)
                continue;
            Vec3 middle{}, low = points[0], high = low;
            for (auto& v : points)
                middle += v * (1 / float(points.size())), low = {std::min(low.x, v.x), std::min(low.y, v.y), std::min(low.z, v.z)}, high = {std::max(high.x, v.x), std::max(high.y, v.y), std::max(high.z, v.z)};
            const Vec3 size = high - low, joint{rest[n].m[12], rest[n].m[13], rest[n].m[14]};
            const Vec3 longest = size.x > size.y && size.x > size.z ? Vec3{1, 0, 0} : size.y > size.z ? Vec3{0, 1, 0} : Vec3{0, 0, 1};
            const Vec3 way = length(middle - joint) > length(size) / 5 ? unit(middle - joint) : longest;
            float from = 0, to = 0, radius = 0;
            for (auto& v : points) {
                const float at = dot(v - middle, way);
                from = std::min(from, at), to = std::max(to, at), radius += length(v - middle - way * at) / float(points.size());
            }
            from = std::min(from + radius, 0.f), to = std::max(to - radius, 0.f);
            const Vec3 base = middle + way * from, tip = middle + way * to;
            const auto back = inverse(rest[n]);
            body.push_back({n, along(back, base), along(back, tip)});
            for (auto& l : links) {
                const Vec3 tail = along(rest[l.node], l.tail);
                l.room.push_back(std::min(radius, length(tail - nearest(base, tip, tail))));
            }
        }
    }
    void start() override {
        Limbs::start();
        const auto rest = rig->solve();
        std::vector<char> inside(rest.size());
        std::vector<size_t> child(rest.size(), SIZE_MAX);
        const auto names = splitNames(text);
        for (auto& name : names)
            inside[find(name, "")] = true;
        auto place = [&](size_t i) { return Vec3{rest[i].m[12], rest[i].m[13], rest[i].m[14]}; };
        for (auto i : rig->order)
            if (const int p = rig->parents[i]; p >= 0) {
                inside[i] |= inside[size_t(p)];
                if (child[size_t(p)] == SIZE_MAX && length(place(i) - place(size_t(p))) > 1e-4f)
                    child[size_t(p)] = i;
            }
        for (auto i : rig->order) {
            const int p = rig->parents[i];
            if (!inside[i] || p < 0)
                continue;
            const Vec3 tail = child[i] != SIZE_MAX ? place(child[i]) : place(i) + (place(i) - place(size_t(p)));
            if (length(tail - place(i)) > 1e-4f)
                links.push_back({i, along(inverse(rest[i]), tail)});
        }
        if (links.empty())
            throw std::runtime_error("Write the first bone of the hair or the tail. With commas for more of them");
        if (around)
            findBody(rest, inside);
    }
    void update(float dt) override {
        const auto scene = world->pose(mesh), back = inverse(scene);
        auto& motion = world->limbs(holder());
        if (!motion.nodes.empty())
            return void(began = false);
        auto nodes = rig->solve(motion);
        const float large = length(Vec3{scene.m[4], scene.m[5], scene.m[6]});
        const float pull = 1 - std::exp(-stiff * dt), keep = std::exp(-drag * dt);
        for (auto& l : links) {
            const Vec3 root{nodes[l.node].m[12], nodes[l.node].m[13], nodes[l.node].m[14]}, tail = along(nodes[l.node], l.tail);
            const Vec3 from = along(scene, root), wanted = along(scene, tail);
            const float whole = length(wanted - from);
            if (!began || length(l.now - wanted) > 4 * whole + 1) // It jumped.
                l.now = l.before = wanted;
            Vec3 next = l.now + (l.now - l.before) * keep + Vec3{0, -gravity * dt * dt, 0};
            next = mix(next, wanted, pull);
            // From Wicked Engine, Scene::UpdateSpringsTopDownRecursive (the limit of the angle and the push out of colliders) and
            // Sphere::intersects(Capsule), MIT, Copyright (c) 2026 Turanszki Janos. Changed: the capsules come from the skin of the body
            // and not from components, and a bone keeps the place that it has at rest. See Docs/Borrowed-code.md.
            const Vec3 boneAxis = unit(wanted - from);
            auto constrain = [&](Vec3& pos_tail) {
                Vec3 dir = unit(pos_tail - from, boneAxis);
                const float cos_limit = std::cos(limit), cos_angle = std::clamp(dot(boneAxis, dir), -1.f, 1.f);
                if (limit > 0 && cos_angle < cos_limit) {
                    const Vec3 fallback = std::abs(boneAxis.y) < .99f ? Vec3{0, 1, 0} : Vec3{1, 0, 0};
                    const Vec3 perp = unit(dir - boneAxis * cos_angle, unit(cross(boneAxis, fallback)));
                    dir = unit(boneAxis * cos_limit + perp * std::sin(limit));
                }
                pos_tail = from + dir * whole;
            };
            constrain(next);
            for (size_t c = 0; c < body.size(); c++) {
                const Vec3 A = along(scene, along(nodes[body[c].node], body[c].base)), B = along(scene, along(nodes[body[c].node], body[c].tip));
                const Vec3 D = next - nearest(A, B, next);
                const float dist = length(D) - l.room[c] * large;
                if (dist < 0) {
                    next = next - unit(D, {0, 1, 0}) * dist;
                    constrain(next);
                }
            }
            l.before = l.now, l.now = next;
            const auto by = Quat::between(unit(tail - root), unit(along(back, next) - root));
            swing(*rig, nodes, l.node, by), motion.turns.push_back({l.node, by});
        }
        began = true;
    }
};
struct Lips : Limbs {
    std::string shape;
    float strength, smooth, open = 0;
    explicit Lips(const Component& c) : shape(c.text), strength(c.values.at("strength")), smooth(c.values.at("smooth")) {}
    void start() override {
        Limbs::start();
        for (auto word : {"mouthopen", "jawopen", "mouth_open", "jaw_open", "open", "aa", "mouth", "talk"})
            for (auto& node : rig->shapes)
                for (auto& name : node) {
                    auto small = name;
                    std::ranges::transform(small, small.begin(), [](unsigned char c) { return char(std::tolower(c)); });
                    if (shape.empty() && small.find(word) != small.npos)
                        shape = name;
                }
        if (shape.empty())
            throw std::runtime_error("Choose the shape that opens the mouth");
        world->shape(self, shape, 0, 0); // Throws for an unknown one.
    }
    void update(float dt) override {
        open = mix(open, std::min(1.f, world->voice(self) * 5 * strength), smooth > 0 ? 1 - std::exp(-dt / smooth) : 1);
        if (open > .005f)
            world->shape(self, shape, open);
    }
};
struct RootMotion : Limbs {
    std::string bone;
    size_t root = 0;
    explicit RootMotion(const Component& c) : bone(c.text) {}
    void start() override {
        Limbs::start();
        if (world->object(self).body == Body::Dynamic)
            throw std::runtime_error("A Dynamic body moves by itself. Use Fixed or None.");
        if (!bone.empty()) {
            root = find(bone, "");
            return;
        }
        for (auto i : rig->order)
            for (auto& c : rig->clips)
                for (auto& t : c.tracks)
                    if (t.node == i && t.part == Rig::Part::Move) {
                        root = i;
                        return;
                    }
        throw std::runtime_error("No clip of the character moves a bone");
    }
    void update(float dt) override {
        const size_t from = holder();
        auto& motion = world->limbs(from);
        motion.pinned = root;
        if (world->acts(self)) // The cutscene moves it.
            return;
        const auto scene = world->pose(mesh);
        auto way = along(scene, rig->travel(motion, root, dt)) - along(scene, {});
        way.y = 0;
        if (world->walkerOf(self)) {
            world->carry(way * (1 / dt));
            return;
        }
        auto& o = world->object(self);
        if (o.parent >= 0) {
            const auto back = inverse(world->pose(size_t(o.parent)));
            way = along(back, way) - along(back, {});
        }
        world->move(self, o.transform.position + way, o.transform.rotation);
    }
};
// A closed shape with flat sides.
struct Piece {
    struct Side {
        Vec3 normal;
        std::vector<Vec3> points; // Around it.
    };
    std::vector<Side> sides;
    void cut(Vec3 n, float d) { // Keeps where dot(n, p) < d.
        constexpr float thin = 1e-5f;
        bool out = false;
        for (auto& s : sides)
            for (auto& p : s.points)
                out |= dot(n, p) > d + thin;
        if (!out)
            return;
        std::vector<Vec3> rim;
        for (auto& s : sides) {
            std::vector<Vec3> kept;
            for (size_t i = 0; i < s.points.size(); i++) {
                const Vec3 a = s.points[i], b = s.points[(i + 1) % s.points.size()];
                const float u = dot(n, a) - d, v = dot(n, b) - d;
                if (u <= thin)
                    kept.push_back(a);
                if (std::abs(u) <= thin)
                    rim.push_back(a);
                else if ((u > thin && v < -thin) || (u < -thin && v > thin))
                    kept.push_back(mix(a, b, u / (u - v))), rim.push_back(kept.back());
            }
            s.points = std::move(kept);
        }
        std::erase_if(sides, [](auto& s) { return s.points.size() < 3; });
        if (rim.size() < 3)
            return;
        Vec3 middle{};
        for (auto& p : rim)
            middle += p * (1.f / float(rim.size()));
        const Vec3 x = unit(cross(n, std::abs(n.y) < .9f ? Vec3{0, 1, 0} : Vec3{1, 0, 0})), y = cross(n, x);
        auto angle = [&](Vec3 p) { return std::atan2(dot(p - middle, y), dot(p - middle, x)); };
        std::ranges::sort(rim, {}, angle);
        Side cap{n, {}};
        for (auto& p : rim)
            if (cap.points.empty() || (length(p - cap.points.back()) > 1e-4f && length(p - cap.points.front()) > 1e-4f))
                cap.points.push_back(p);
        if (cap.points.size() > 2)
            sides.push_back(std::move(cap));
    }
};
struct Shatter : Behaviour {
    size_t count;
    int again; // How many times a piece can break.
    float hit, burst, seconds, hollow, time = 0;
    int channel;
    std::optional<Piece> inside; // What is empty in it.
    enum { Whole, Broken, Gone } state = Whole;
    std::vector<Piece> pieces; // Seen from the object, but as large as it is.
    std::vector<Vec3> middles;
    std::vector<int> broken;    // How many times each has broken.
    std::vector<Vec3> flying;   // How fast each was in the last step.
    Vec3 low, high;
    std::unique_ptr<Ragdoll> bodies;
    std::vector<LitVertex> own, shown;
    std::vector<size_t> from; // The first corner of each piece in own.
    explicit Shatter(const Component& c) : count(size_t(c.values.at("pieces"))), again(int(c.values.at("again"))), hit(c.values.at("hit")), burst(c.values.at("burst")), seconds(c.values.at("seconds")), hollow(c.values.at("hollow")), channel(int(c.values.at("channel"))) {}
    void start() override {
        auto& o = world->object(self);
        if (o.body == Body::None || o.trigger || o.model.empty() || o.terrain || world->plane() != Plane::None)
            throw std::runtime_error("It is for an object with a model and a body, in a 3D level");
        const auto m = world->pose(self);
        const Vec3 size{length(Vec3{m.m[0], m.m[1], m.m[2]}), length(Vec3{m.m[4], m.m[5], m.m[6]}), length(Vec3{m.m[8], m.m[9], m.m[10]})};
        auto corners = readModel(o.model);
        low = high = {corners[0].pos.x * size.x, corners[0].pos.y * size.y, corners[0].pos.z * size.z};
        for (auto& v : corners) {
            auto& p = v.pos;
            p = {p.x * size.x, p.y * size.y, p.z * size.z};
            low = {std::min(low.x, p.x), std::min(low.y, p.y), std::min(low.z, p.z)}, high = {std::max(high.x, p.x), std::max(high.y, p.y), std::max(high.z, p.z)};
        }
        const Vec3 half = (high - low) * .5f + Vec3{.005f, .005f, .005f}, center = (low + high) * .5f;
        Piece whole;
        for (int axis = 0; axis < 3; axis++)
            for (float s : {-1.f, 1.f}) {
                Vec3 n{}, u{}, v{};
                float *e[]{&n.x, &n.y, &n.z}, *f[]{&u.x, &u.y, &u.z}, *g[]{&v.x, &v.y, &v.z};
                const float h[]{half.x, half.y, half.z};
                const int b = (axis + 1) % 3, c = (axis + 2) % 3;
                *e[axis] = s, *f[b] = h[b], *g[c] = h[c];
                const Vec3 at = center + n * h[axis];
                whole.sides.push_back({n, {at + u + v, at + u - v, at - u - v, at - u + v}});
            }
        // The sides of the model that have all of it behind them. A hollow model is filled.
        std::vector<Vec3> done;
        for (size_t i = 0; i + 2 < corners.size() && done.size() < 200; i += 3) {
            Vec3 n = cross(corners[i + 1].pos - corners[i].pos, corners[i + 2].pos - corners[i].pos);
            if (length(n) < 1e-9f)
                continue;
            n = unit(n);
            if (dot(n, corners[i].pos - center) < 0)
                n = n * -1;
            if (std::ranges::any_of(done, [&](Vec3 d) { return dot(d, n) > .985f; }))
                continue;
            float d = -INFINITY;
            for (auto& v : corners)
                d = std::max(d, dot(n, v.pos));
            whole.cut(n, d), done.push_back(n);
        }
        if (hollow > 0) {
            auto less = whole;
            for (auto& s : whole.sides)
                less.cut(s.normal, dot(s.normal, s.points[0]) - hollow);
            if (less.sides.size() > 3)
                inside = std::move(less);
        }
        for (auto& [piece, middle] : shards(whole, count, unsigned(self) + 1))
            pieces.push_back(std::move(piece)), middles.push_back(middle), broken.push_back(0);
        if (pieces.size() < 2)
            throw std::runtime_error("The model has no space inside for pieces");
        skin();
    }
    // Each shard is what is nearest to one of some points by chance (Voronoi). With its middle.
    std::vector<std::pair<Piece, Vec3>> shards(const Piece& whole, size_t count, unsigned seed) const {
        Vec3 from = whole.sides[0].points[0], to = from;
        for (auto& s : whole.sides)
            for (auto& p : s.points)
                from = {std::min(from.x, p.x), std::min(from.y, p.y), std::min(from.z, p.z)}, to = {std::max(to.x, p.x), std::max(to.y, p.y), std::max(to.z, p.z)};
        std::minstd_rand random(seed);
        auto part = [&] { return std::uniform_real_distribution<float>(0, 1)(random); };
        std::vector<Vec3> points;
        for (int tries = 0; points.size() < count && tries < 4000; tries++) {
            const Vec3 p{mix(from.x, to.x, part()), mix(from.y, to.y, part()), mix(from.z, to.z, part())};
            auto in = [&](const Piece& of) { return std::ranges::all_of(of.sides, [&](auto& s) { return dot(s.normal, p - s.points[0]) < 0; }); };
            if (in(whole) && !(inside && in(*inside)))
                points.push_back(p);
        }
        std::vector<std::pair<Piece, Vec3>> out;
        for (auto& p : points) {
            auto piece = whole;
            for (auto& q : points)
                if (&p != &q)
                    piece.cut(unit(q - p), dot(unit(q - p), (p + q) * .5f));
            Vec3 middle{};
            float n = 0;
            for (auto& s : piece.sides)
                for (auto& c : s.points)
                    middle += c, n++;
            if (piece.sides.size() >= 4)
                out.push_back({std::move(piece), middle * (1 / n)});
        }
        return out;
    }
    void skin() { // The triangles of all pieces.
        own.clear(), from.clear();
        const Vec3 full = high - low;
        auto part01 = [](float v, float whole) { return whole > 1e-5f ? v / whole : 0; };
        std::vector<LitVertex> hole;
        auto add = [&](const Piece& piece, std::vector<LitVertex>& to) {
            for (auto& s : piece.sides)
                for (size_t i = 1; i + 1 < s.points.size(); i++) {
                    auto a = s.points[0], b = s.points[i], c = s.points[i + 1];
                    if (dot(cross(b - a, c - a), s.normal) < 0)
                        std::swap(b, c);
                    for (auto p : {a, b, c}) {
                        LitVertex v{};
                        v.pos = p, v.normal = s.normal;
                        const Vec3 q = p - low, n{std::abs(s.normal.x), std::abs(s.normal.y), std::abs(s.normal.z)}; // The texture as on a box.
                        const float x = part01(q.x, full.x), y = part01(q.y, full.y), z = part01(q.z, full.z);
                        v.u = n.x > n.y && n.x > n.z ? z : x, v.v = n.y >= n.x && n.y >= n.z ? z : 1 - y;
                        to.push_back(v);
                    }
                }
        };
        if (inside)
            add(*inside, hole);
        for (auto& piece : pieces) {
            from.push_back(own.size());
            std::vector<LitVertex> mesh;
            add(piece, mesh);
            if (inside)
                cutHole(mesh, hole);
            own.insert(own.end(), mesh.begin(), mesh.end());
        }
        from.push_back(own.size());
        computeTangents(own);
    }
    void smash() {
        if (state != Whole)
            return;
        state = Broken, time = 0;
        auto now = world->pose(self);
        for (int k : {0, 4, 8}) {
            const auto axis = unit(Vec3{now.m[k], now.m[k + 1], now.m[k + 2]});
            now.m[k] = axis.x, now.m[k + 1] = axis.y, now.m[k + 2] = axis.z;
        }
        std::vector<Ragdoll::Bone> parts;
        const Vec3 middle = (low + high) * .5f, before = world->object(self).body == Body::Dynamic ? world->physics().velocity(self) : Vec3{};
        for (size_t i = 0; i < pieces.size(); i++)
            parts.push_back(bone(i, now, before + (along(now, unit(middles[i] - middle, {0, 1, 0})) - along(now, {})) * burst));
        world->physics().enable(self, false);
        release(parts);
        sound();
    }
    Ragdoll::Bone bone(size_t i, const Matrix& now, Vec3 speed) const {
        Ragdoll::Bone b{-1, middles[i], {}, now};
        if (inside) { // Without the empty part, so that things can fall into a pot that broke.
            Vec3 sum{};
            for (size_t k = from[i]; k < from[i + 1]; k++)
                b.points.push_back(own[k].pos), sum += own[k].pos;
            b.at = sum * (1 / std::max(1.f, float(b.points.size())));
        } else
            for (auto& s : pieces[i].sides)
                b.points.insert(b.points.end(), s.points.begin(), s.points.end());
        b.push = speed;
        return b;
    }
    void release(const std::vector<Ragdoll::Bone>& parts) {
        auto& o = world->object(self);
        const Vec3 full = high - low;
        Ragdoll::Settings how;
        how.mass = o.body == Body::Dynamic ? o.mass : std::max(.1f, full.x * full.y * full.z * 800); // As heavy as wood.
        bodies.reset(), bodies = std::make_unique<Ragdoll>(world->physics(), self, parts, how);
        flying.clear();
        for (auto& b : parts)
            flying.push_back(b.push);
    }
    void split() { // Those that something stopped or pushed as fast as `hit`, in the last step.
        constexpr size_t most = 64; // Of a Ragdoll.
        const auto motion = bodies->motion();
        std::vector<size_t> hits;
        for (size_t i = 0; i < pieces.size(); i++) {
            if (broken[i] < again && length(motion[i].first - flying[i]) >= hit && pieces.size() + 3 * (hits.size() + 1) <= most)
                hits.push_back(i);
            flying[i] = motion[i].first;
        }
        if (hits.empty())
            return;
        const auto now = bodies->now();
        struct Way {
            size_t of;
            Vec3 speed;
        };
        std::vector<Way> ways;
        std::vector<Ragdoll::Bone> parts;
        decltype(pieces) old;
        decltype(middles) at;
        decltype(broken) times;
        old.swap(pieces), at.swap(middles), times.swap(broken);
        for (size_t i = 0; i < old.size(); i++) {
            std::vector<std::pair<Piece, Vec3>> small;
            if (std::ranges::binary_search(hits, i))
                small = shards(old[i], 4, unsigned(self + 31 * i) + 7);
            const bool splits = small.size() > 1;
            if (!splits)
                small = {{old[i], at[i]}};
            for (auto& [piece, middle] : small) {
                pieces.push_back(piece), middles.push_back(middle), broken.push_back(times[i] + splits);
                const Vec3 out = splits ? (along(now[i], unit(middle - at[i], {0, 1, 0})) - along(now[i], {})) * (burst * .5f) : Vec3{};
                ways.push_back({i, motion[i].first + out});
            }
        }
        skin();
        for (size_t k = 0; k < ways.size(); k++)
            parts.push_back(bone(k, now[ways[k].of], ways[k].speed)), parts.back().spin = motion[ways[k].of].second;
        release(parts);
        sound();
    }
    void gone() { state = Gone, bodies.reset(), world->show(self, false); }
    bool wanted = false;
    void update(float dt) override {
        if (wanted || (channel && world->on(channel)))
            wanted = false, smash();
        if (state == Broken && again && hit > 0)
            split();
        if (state == Broken && seconds > 0 && (time += dt) > seconds)
            gone();
    }
    void touch(size_t, bool begin) override { wanted |= state == Whole && begin && hit > 0 && world->impact() >= hit; } // Not now: the physics tells of its contacts.
    void hurt(size_t who, float amount, Vec3) override { wanted |= state == Whole && who == self && amount > 0 && !findComponent(world->object(self), "Health"); }
    const std::vector<LitVertex>* mesh() override {
        if (state != Broken)
            return nullptr;
        shown = own;
        const auto now = bodies->now();
        for (size_t i = 0; i < pieces.size(); i++)
            for (size_t k = from[i]; k < from[i + 1]; k++) {
                auto& v = shown[k];
                const Vec3 zero = along(now[i], {}), t = along(now[i], {v.tangent[0], v.tangent[1], v.tangent[2]}) - zero;
                v.pos = along(now[i], v.pos), v.normal = along(now[i], v.normal) - zero;
                v.tangent[0] = t.x, v.tangent[1] = t.y, v.tangent[2] = t.z;
            }
        return &shown;
    }
    std::vector<float> save() const override { return {float(state != Whole)}; }
    void load(const std::vector<float>& v) override { // Pieces do not come back.
        if (v.at(0) > 0)
            gone();
    }
};
} // namespace
std::vector<ComponentType> bodyTypes() {
    using Needs = ComponentType::Needs;
    return {
        {"FootPlant",
         "The feet of an imported character stand on stairs and slopes: the legs bend, and the hips go down. It finds the bones with foot in their name.",
         {{"reach", .45f, .05f, 2, false, "Meters up and down that a foot looks for the ground"}},
         Needs::Nothing,
         makeBehaviour<FootPlant>},
        {"HeadLook",
         "The head of an imported character looks at the player. On the character of the player, it looks where the player looks. The text is the bone; without it, the first with head in its name.",
         {{"distance", 8, 0, 1000, false, "Meters to the player from where it looks"}, {"angle", 70, 0, 120, false, "Degrees that it can turn to a side"}, {"speed", 5, .1f, 50, false, "How fast it turns"}},
         Needs::Nothing,
         makeBehaviour<HeadLook>,
         "",
         true},
        {"HandReach",
         "A hand of an imported character goes to an object, such as a door handle, a ladder or a cup. The text is the name of that object. After a comma one can write the bone, else it is the one with hand and the side in its name.",
         {{"hand", 0, 0, 1, true, "", "Right\0Left\0"},
          {"distance", 1, .05f, 100, false, "Meters from the shoulder. Farther away the hand goes back"},
          {"channel", 0, 0, 64, true, "0: always. Else while this channel is on"},
          {"fade", .3f, 0, 10, false, "Seconds there and back"}},
         Needs::Nothing,
         makeBehaviour<HandReach>,
         "",
         true, false, false, true},
        {"SpringBone",
         "Hair, a tail or a cape of an imported character swings after its moves. The text is the first bone of it: those below it swing too. Write commas between more of them.",
         {{"stiffness", 6, 0, 200, false, "How fast it goes back to its shape"}, {"drag", 3, 0, 60, false, "How fast it stops to swing"}, {"gravity", 4, 0, 60, false, "How much it hangs"},
          {"body", 1, 0, 1, true, "It goes around the body and not through it"}, {"limit", 0, 0, 180, false, "Degrees that a bone can turn away from its shape. 0: all"}},
         Needs::Nothing,
         makeBehaviour<SpringBone>,
         "",
         true},
        {"Lips",
         "The mouth of an imported character opens with the sounds of this object. The text is the shape of the open mouth; without it, one with open or mouth in its name.",
         {{"strength", 1, 0, 20, false, "How wide. A quiet recording needs more"}, {"smooth", .04f, 0, 1, false, "Seconds"}},
         Needs::Nothing,
         makeBehaviour<Lips>,
         "",
         true},
        {"RootMotion",
         "A clip that goes forward moves the object itself, so that the feet do not slide. With an Avatar it moves the player. Else nothing stops it: walls neither. The text is the bone that goes; without it, the first that a clip moves.",
         {},
         Needs::Nothing,
         makeBehaviour<RootMotion>,
         "",
         true},
        {"Shatter",
         "Breaks into pieces that fall and roll. By a hit, by damage when it has no Health, or by a channel. A model that is not convex breaks as if it was filled.",
         {{"pieces", 14, 2, 40, true, "How many"},
          {"hit", 5, 0, 100, false, "Meters per second at which something must hit it. 0: hits do nothing."},
          {"channel", 0, 0, 64, true, "0: none. Else it breaks when this channel is on."},
          {"again", 0, 0, 3, true, "Times that a piece breaks into four when it hits something as fast as hit. At most 64 pieces in all"},
          {"hollow", 0, 0, 100, false, "Meters that its walls are thick, for a pot or a barrel. 0: it is full"},
          {"burst", 1, 0, 50, false, "Meters per second that the pieces fly apart"},
          {"seconds", 10, 0, 600, false, "Until the pieces go away. 0: they stay."}},
         Needs::Solid,
         makeBehaviour<Shatter>},
    };
}
std::unique_ptr<Behaviour> makeBoneFollow(const Component& c) { return std::make_unique<BoneFollow>(c); }
std::unique_ptr<Behaviour> makeRagdoll(const Component& c) { return std::make_unique<Fall>(c); }
} // namespace engine
