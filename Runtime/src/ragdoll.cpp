// The Ragdoll component: makes bodies from the skin of an imported character, and gives their pose back to its bones.
#include <algorithm>
#include <bx/math.h>
#include <engine/animation.hpp>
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
    Vec3 before;
    explicit Fall(const Component& c) : channel(int(c.values.at("channel"))), byTouch(c.values.at("touch") > 0) {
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
            world->hold(holder, {});
            for (auto i : off)
                world->physics().enable(i, true);
            off.clear();
        }
        if (!body)
            return;
        const auto back = inverse(world->pose(mesh));
        auto ways = body->now();
        auto nodes = apart;
        for (size_t n = 0; n < nodes.size(); n++)
            nodes[n] = times(times(nodes[n], ways[owner[n]]), back);
        world->hold(holder, std::move(nodes));
    }
    void touch(size_t other, bool begin) override {
        if (byTouch && begin && (other == player || world->object(other).body == Body::Dynamic))
            touched = true;
    }
};
} // namespace
std::unique_ptr<Behaviour> makeRagdoll(const Component& c) { return std::make_unique<Fall>(c); }
} // namespace engine
