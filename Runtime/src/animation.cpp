#include <engine/studio.hpp>
#include <engine/animation.hpp>
#include <engine/log.hpp>
#include <bx/math.h>
#include <algorithm>
#include <fstream>
#include <iomanip>
#include <numeric>
#include <set>
#include <span>
#include <sstream>
#include <stdexcept>
namespace engine {
int Skeleton::find(const std::string& name) const {
    for (size_t i = 0; i < joints.size(); i++)
        if (joints[i].name == name)
            return int(i);
    throw std::runtime_error("No joint named " + name);
}
Pose blend(const Pose& a, const Pose& b, float t) {
    if (a.turns.size() != b.turns.size())
        throw std::invalid_argument("Poses of different skeletons");
    Pose out = a;
    for (size_t i = 0; i < out.turns.size(); i++)
        out.turns[i] = slerp(a.turns[i], b.turns[i], t);
    out.root = mix(a.root, b.root, t);
    return out;
}
WorldPose solve(const Skeleton& s, const Pose& pose, Vec3 position, Quat turn) {
    WorldPose out;
    for (size_t i = 0; i < s.joints.size(); i++) {
        auto& j = s.joints[i];
        Quat q = j.parent < 0 ? turn : out.turns[j.parent];
        Vec3 p = j.parent < 0 ? position : out.points[j.parent];
        out.points.push_back(p + q.rotate(j.offset + (j.parent < 0 ? pose.root : Vec3{})));
        out.turns.push_back(q * pose.turns[i]);
    }
    return out;
}
void reach(const Skeleton& s, Pose& pose, Vec3 position, Quat turn, int end, Vec3 target, Vec3 pole, float weight) {
    int middle = s.joints.at(end).parent, upper = middle < 0 ? -1 : s.joints[middle].parent;
    if (upper < 0)
        throw std::invalid_argument("reach needs two joints above the end");
    auto w = solve(s, pose, position, turn);
    Vec3 a = w.points[upper];
    float l1 = length(s.joints[middle].offset), l2 = length(s.joints[end].offset);
    Vec3 to = target - a;
    float d = std::clamp(length(to), std::abs(l1 - l2) + .001f, l1 + l2 - .001f);
    Vec3 along = unit(to, {0, -1, 0});
    Vec3 side = unit(pole - along * dot(pole, along), unit(cross(along, {.3f, .1f, .9f})));
    float cosine = std::clamp((l1 * l1 + d * d - l2 * l2) / (2 * l1 * d), -1.f, 1.f);
    Vec3 joint = a + along * (l1 * cosine) + side * (l1 * std::sqrt(1 - cosine * cosine));
    Quat above = s.joints[upper].parent < 0 ? turn : w.turns[s.joints[upper].parent];
    // Turn each bone the short way from where it points now, which keeps its twist.
    Quat q1 = unit(Quat::between(unit(w.points[middle] - a), unit(joint - a)) * w.turns[upper]);
    Quat q2 = unit(q1 * pose.turns[middle]);
    q2 = unit(Quat::between(unit(q2.rotate(s.joints[end].offset)), unit(a + along * d - joint)) * q2);
    pose.turns[upper] = slerp(pose.turns[upper], unit(above.inverse() * q1), weight);
    pose.turns[middle] = slerp(pose.turns[middle], unit(q1.inverse() * q2), weight);
}
Pose Clip::sample(const Skeleton& s, float time) const {
    Pose out = Pose::rest(s);
    time = loop ? time - std::floor(time / length) * length : std::clamp(time, 0.f, length);
    for (auto& [joint, keys] : tracks) {
        int n = int(keys.size()), i = 0;
        while (i < n && keys[i].time <= time)
            i++;
        // Four keys around the time. A loop continues past its ends.
        auto at = [&](int k) {
            if (!loop)
                return keys[std::clamp(k, 0, n - 1)];
            int turns = k < 0 ? -1 : k / n;
            Key key = keys[k - turns * n];
            key.time += turns * length;
            return key;
        };
        Key a = at(i - 1), b = at(i), before = i - 2 >= -n || !loop ? at(i - 2) : a, after = at(i + 1);
        Vec3 v = a.value;
        if (float span = b.time - a.time; span > 1e-5f) {
            float t = (time - a.time) / span, t2 = t * t, t3 = t2 * t;
            auto slope = [&](Key p, Key q) { return q.time - p.time > 1e-5f ? (q.value - p.value) * (span / (q.time - p.time)) : Vec3{}; };
            Vec3 m0 = slope(before, b), m1 = slope(a, after);
            if (!loop) { // Rest at the ends.
                m0 = i <= 1 ? Vec3{} : m0;
                m1 = i >= n - 1 ? Vec3{} : m1;
            }
            v = a.value * (2 * t3 - 3 * t2 + 1) + m0 * (t3 - 2 * t2 + t) + b.value * (3 * t2 - 2 * t3) + m1 * (t3 - t2);
        }
        if (joint == "root")
            out.root = v;
        else
            out.turns[s.find(joint)] = Quat::euler(v);
    }
    return out;
}
std::map<std::string, Clip> Clip::load(const std::filesystem::path& file) {
    return parse(readFile(file, true), file.string());
}
std::map<std::string, Clip> Clip::parse(const std::string& text, const std::string& file) {
    std::map<std::string, Clip> out;
    Clip* clip = nullptr;
    bool mirrored = false;
    float time = -1;
    int number = 0;
    auto fail = [&](const std::string& why) { throw std::runtime_error(file + " line " + std::to_string(number) + ": " + why); };
    auto finish = [&] {
        if (!clip)
            return;
        if (clip->tracks.empty())
            fail("Clip " + clip->name + " has no keys");
        if (mirrored) {
            auto first = clip->tracks;
            for (auto& [joint, keys] : first) {
                std::string other = joint;
                bool root = joint == "root";
                if (joint.starts_with("l_") || joint.starts_with("r_"))
                    other[0] = joint[0] == 'l' ? 'r' : 'l';
                for (auto& k : keys) {
                    Vec3 v = root ? Vec3{-k.value.x, k.value.y, k.value.z} : Vec3{k.value.x, -k.value.y, -k.value.z};
                    clip->tracks[other].push_back({k.time + clip->length / 2, v});
                }
            }
        }
    };
    std::istringstream lines(text);
    for (std::string line; std::getline(lines, line);) {
        number++;
        if (auto hash = line.find('#'); hash != line.npos)
            line.erase(hash);
        std::istringstream in(line);
        std::string word, extra;
        if (!(in >> word))
            continue;
        if (word == "clip") {
            finish();
            Clip next;
            if (!(in >> next.name >> next.length) || !(next.length > 0 && next.length < 600) || out.contains(next.name))
                fail("Expected clip, a new name and a length in seconds");
            mirrored = false;
            while (in >> extra)
                if (extra == "loop")
                    next.loop = true;
                else if (extra == "mirror")
                    mirrored = true;
                else
                    fail("Unexpected " + extra);
            clip = &(out[next.name] = next);
            time = -1;
        } else if (word == "key") {
            float t;
            if (!clip || !(in >> t) || !(t > time) || t > clip->length || t < 0 || (mirrored && t >= clip->length / 2))
                fail("Expected a later time inside the clip");
            time = t;
        } else {
            Vec3 v;
            if (!clip || time < 0 || !(in >> v.x >> v.y >> v.z) || in >> extra)
                fail("Expected a joint and three numbers after a key");
            clip->tracks[word].push_back({time, v});
        }
    }
    finish();
    return out;
}
void deform(const Skin& skin, const WorldPose& bind, const WorldPose& now, std::vector<LitVertex>& out) {
    size_t n = bind.turns.size();
    std::vector<Quat> turn(n);
    std::vector<Vec3> move(n);
    for (size_t j = 0; j < n; j++) {
        turn[j] = now.turns[j] * bind.turns[j].inverse();
        move[j] = now.points[j] - turn[j].rotate(bind.points[j]);
    }
    out = skin.vertices;
    for (size_t i = 0; i < out.size(); i++) {
        Vec3 p{}, normal{};
        for (int k = 0; k < 4; k++) {
            float w = skin.weights[i][k];
            if (w <= 0)
                continue;
            int j = skin.joints[i][k];
            p += (turn[j].rotate(out[i].pos) + move[j]) * w;
            normal += turn[j].rotate(out[i].normal) * w;
        }
        out[i].pos = p;
        out[i].normal = unit(normal, {0, 1, 0});
    }
}
const Rig::Clip* Rig::find(const std::string& name) const {
    for (auto& c : clips)
        if (c.name == name)
            return &c;
    return nullptr;
}
bool Rig::has(const std::string& shape) const {
    return std::any_of(shapes.begin(), shapes.end(), [&](auto& names) { return std::find(names.begin(), names.end(), shape) != names.end(); });
}
static Quat sample(const Rig::Track& t, float time) {
    size_t n = t.times.size(), b = size_t(std::upper_bound(t.times.begin(), t.times.end(), time) - t.times.begin());
    size_t a = b ? b - 1 : 0;
    b = std::min(b, n - 1);
    auto value = [&](size_t k) { return t.values[t.cubic ? k * 3 + 1 : k]; };
    float span = t.times[b] - t.times[a];
    if (a == b || t.step || span <= 0)
        return value(a);
    float s = (time - t.times[a]) / span;
    Quat p = value(a), q = value(b);
    if (!t.cubic)
        return t.part == Rig::Part::Turn ? slerp(p, q, s) : Quat{mix(p.x, q.x, s), mix(p.y, q.y, s), mix(p.z, q.z, s), 0};
    Quat out = t.values[a * 3 + 2], in = t.values[b * 3];
    float s2 = s * s, s3 = s2 * s, k0 = 2 * s3 - 3 * s2 + 1, k1 = (s3 - 2 * s2 + s) * span, k2 = 3 * s2 - 2 * s3, k3 = (s3 - s2) * span;
    auto axis = [&](float Quat::*m) { return p.*m * k0 + out.*m * k1 + q.*m * k2 + in.*m * k3; };
    return {axis(&Quat::x), axis(&Quat::y), axis(&Quat::z), axis(&Quat::w)};
}
Quat turnOf(const Matrix& m) {
    const Vec3 x = unit(Vec3{m.m[0], m.m[1], m.m[2]}), y = unit(Vec3{m.m[4], m.m[5], m.m[6]});
    const auto first = Quat::between({1, 0, 0}, x); // Then around x, until y fits.
    const auto from = first.rotate({0, 1, 0});
    return Quat::axis(x, std::atan2(dot(cross(from, y), x), dot(from, y))) * first;
}
static void mirror(Matrix& m) { // From glTF's right-handed space to ours, and back.
    for (int i : {2, 6, 8, 9, 11, 14})
        m.m[i] = -m.m[i];
}
static Vec3 placeOf(const Matrix& m) { return {m.m[12], m.m[13], m.m[14]}; }
Vec3 Rig::travel(const Motion& motion, size_t node, float seconds) const {
    Vec3 out{};
    bool first = true;
    for (auto& layer : motion.layers) {
        auto* clip = find(layer.clip);
        if (!clip)
            continue;
        const float length = clip->length > 0 ? clip->length : 1;
        auto part = [&](const Clip& c) { // All clips of a layer are at the same part of their round.
            for (auto& t : c.tracks)
                if (t.node == node && t.part == Part::Move) {
                    auto at = [&](float rounds) {
                        const float whole = layer.loop ? std::floor(rounds) : 0;
                        auto place = [&](float time) { auto v = sample(t, time); return Vec3{v.x, v.y, v.z}; };
                        const float full = &c == clip ? length : c.length;
                        return place((rounds - whole) * full) + (whole ? (place(full) - place(0)) * whole : Vec3{});
                    };
                    return at((layer.time + seconds * layer.speed) / length) - at(layer.time / length);
                }
            return Vec3{};
        };
        auto way = part(*clip);
        for (auto& a : layer.also)
            if (auto* c = find(a.clip); c && a.part > 0)
                way = mix(way, part(*c), std::min(a.part, 1.f));
        out = mix(out, way, first ? 1 : ease(layer.weight)), first = false;
    }
    for (int k = parents[node]; k >= 0; k = parents[k]) {
        auto& n = rest[size_t(k)];
        out = n.turn.rotate({out.x * n.scale.x, out.y * n.scale.y, out.z * n.scale.z});
    }
    return {out.x, out.y, -out.z};
}
void swing(const Rig& rig, std::vector<Matrix>& nodes, size_t node, Quat by, Vec3 move) {
    auto turn = pose({}, by, {1, 1, 1});
    const auto at = placeOf(nodes[node]), to = at + move - by.rotate(at);
    turn.m[12] = to.x, turn.m[13] = to.y, turn.m[14] = to.z;
    std::vector<char> below(nodes.size());
    for (auto i : rig.order)
        if (below[i] = i == node || (rig.parents[i] >= 0 && below[size_t(rig.parents[i])]); below[i]) {
            const auto old = nodes[i];
            bx::mtxMul(nodes[i].m, old.m, turn.m);
        }
}
std::vector<Matrix> Rig::solve(const Motion& motion, std::vector<Node>* blended) const {
    const bool held = motion.nodes.size() == rest.size();
    const bool whole = held && motion.held >= 1;
    if (whole && !blended)
        return motion.nodes;
    auto now = rest;
    auto cover = [](Node& a, const Node& b, float w) {
        a.move = mix(a.move, b.move, w), a.turn = slerp(a.turn, b.turn, w), a.scale = mix(a.scale, b.scale, w);
        for (size_t s = 0; s < a.shapes.size(); s++)
            a.shapes[s] = mix(a.shapes[s], b.shapes[s], w);
    };
    auto play = [&](const Motion::Layer& layer, float w, std::vector<Node> next, const std::string& bone = {}) {
        auto* clip = find(layer.clip);
        if (!clip)
            return false;
        auto whole = [](const Clip& c) { return c.length > 0 ? c.length : 1; };
        const float time = layer.loop ? layer.time - std::floor(layer.time / whole(*clip)) * whole(*clip) : layer.time;
        auto put = [&](const Clip& c, std::vector<Node>& to) {
            for (auto& t : c.tracks) {
                auto v = sample(t, &c == clip ? time : time / whole(*clip) * whole(c));
                auto& n = to[t.node];
                if (t.part == Part::Turn)
                    n.turn = unit(v);
                else if (t.part == Part::Shape)
                    n.shapes[t.shape] = v.x;
                else
                    (t.part == Part::Move ? n.move : n.scale) = {v.x, v.y, v.z};
            }
        };
        size_t covers = layer.also.size(); // Those before the last whole one do not show.
        while (covers && layer.also[covers - 1].part < 1)
            covers--;
        const auto before = layer.also.empty() ? std::vector<Node>{} : next;
        if (!covers)
            put(*clip, next);
        for (size_t k = covers ? covers - 1 : 0; k < layer.also.size(); k++)
            if (auto* c = find(layer.also[k].clip); c && layer.also[k].part > 0) {
                auto over = before;
                put(*c, over);
                for (size_t i = 0; i < next.size(); i++)
                    cover(next[i], over[i], std::min(layer.also[k].part, 1.f));
            }
        std::vector<char> inside(now.size(), bone.empty());
        for (auto i : order) {
            if (!inside[i])
                inside[i] = names[i] == bone || (parents[i] >= 0 && inside[parents[i]]);
            if (!inside[i])
                continue;
            cover(now[i], next[i], w);
        }
        return true;
    };
    bool first = true;
    for (auto& layer : motion.layers) // A bone without keys in the clip goes back to rest.
        if (play(layer, first ? 1 : ease(layer.weight), rest))
            first = false;
    for (auto& part : motion.parts) // Here it stays as it is.
        play(part.layer, ease(part.layer.weight), now, part.bone);
    if (blended)
        *blended = now;
    if (whole)
        return motion.nodes;
    if (held) // Each bone goes on from its turn in the one above it, so that limbs keep their length.
        for (const auto held = back(motion.nodes, now); auto i : order)
            now[i].move = mix(now[i].move, held[i].move, motion.held), now[i].turn = slerp(now[i].turn, held[i].turn, motion.held), now[i].scale = mix(now[i].scale, held[i].scale, motion.held);
    std::vector<Matrix> out(now.size());
    for (auto i : order) {
        auto local = engine::pose(now[i].move, now[i].turn, now[i].scale);
        if (parents[i] < 0)
            out[i] = local;
        else
            bx::mtxMul(out[i].m, local.m, out[parents[i]].m);
        if (motion.pinned == i) {
            auto still = engine::pose(rest[i].move, rest[i].turn, rest[i].scale);
            if (parents[i] >= 0) {
                const auto own = still;
                bx::mtxMul(still.m, own.m, out[parents[i]].m);
            }
            out[i].m[12] = still.m[12], out[i].m[14] = still.m[14];
        }
    }
    for (auto& m : out)
        mirror(m);
    const float free = held ? 1 - motion.held : 1;
    for (auto& t : motion.turns)
        swing(*this, out, t.node, slerp(Quat{}, t.by, free));
    float down = 0; // The hips go down until the lower foot reaches the ground.
    for (auto& p : motion.plants)
        down = std::min(down, p.rise * free);
    if (down < 0)
        for (auto& m : out)
            m.m[13] += down;
    auto bendTo = [&](size_t last, Vec3 goal, Vec3 hint) { return bend(out, size_t(parents[size_t(parents[last])]), size_t(parents[last]), placeOf(out[last]), goal, hint); };
    for (auto& p : motion.plants) {
        const auto turned = bendTo(p.foot, placeOf(out[p.foot]) + Vec3{0, p.rise * free - down, 0}, {0, 0, -1});
        swing(*this, out, p.foot, slerp(Quat{}, Quat::between({0, 1, 0}, p.normal), free) * turned.inverse()); // As the clip has it, but on the slope.
    }
    for (auto& r : motion.reaches)
        bendTo(r.hand, mix(placeOf(out[r.hand]), r.to, r.part * free), {0, 0, 1});
    return out;
}
std::vector<Matrix> Rig::place(const std::vector<Node>& nodes) const {
    std::vector<Matrix> out(nodes.size());
    for (auto i : order) {
        const auto local = engine::pose(nodes[i].move, nodes[i].turn, nodes[i].scale);
        if (parents[i] < 0)
            out[i] = local;
        else
            bx::mtxMul(out[i].m, local.m, out[size_t(parents[i])].m);
    }
    for (auto& m : out)
        mirror(m);
    return out;
}
std::vector<Rig::Node> Rig::back(const std::vector<Matrix>& places, std::vector<Node> nodes) const {
    for (auto i : order) {
        auto local = places[i];
        if (parents[i] >= 0) {
            Matrix above;
            bx::mtxInverse(above.m, places[size_t(parents[i])].m), bx::mtxMul(local.m, places[i].m, above.m);
        }
        mirror(local);
        const auto t = decompose(local);
        nodes[i].move = t.position, nodes[i].turn = turnOf(local), nodes[i].scale = t.scale;
    }
    return nodes;
}
Quat Rig::bend(std::vector<Matrix>& places, size_t upper, size_t lower, Vec3 end, Vec3 goal, Vec3 hint) const {
    const Vec3 a = placeOf(places[upper]), b = placeOf(places[lower]);
    const float long1 = length(b - a), long2 = length(end - b), far_ = std::clamp(length(goal - a), std::abs(long1 - long2) + .001f, long1 + long2 - .0001f);
    const Vec3 way = unit(goal - a, {0, -1, 0}), was = unit(end - a, {0, -1, 0});
    // The knee stays on its side.
    Vec3 side = b - a - was * dot(b - a, was);
    side = side + hint * (.02f * long1), side = unit(side - way * dot(side, way), hint);
    const float along = std::clamp((long1 * long1 + far_ * far_ - long2 * long2) / (2 * long1 * far_), -1.f, 1.f);
    const Vec3 knee = a + way * (long1 * along) + side * (long1 * std::sqrt(1 - along * along)), last = a + way * far_;
    const auto first = Quat::between(unit(b - a), unit(knee - a));
    swing(*this, places, upper, first);
    const auto second = Quat::between(unit(first.rotate(end - b)), unit(last - knee));
    swing(*this, places, lower, second);
    return second * first;
}
// "mixamorig:LeftArm", "Left_Arm" and "left arm" are one bone.
static std::string plainName(const std::string& name) {
    std::string out;
    for (unsigned char c : name.substr(name.rfind(':') + 1))
        if (std::isalnum(c))
            out += char(std::tolower(c));
    return out.starts_with("mixamorig") ? out.substr(9) : out;
}
// What a bone is, in a character from Mixamo, Unreal, Blender (Rigify), 3ds Max (Biped), VRM or AQUA: "l_shin" for LeftLeg, calf_l,
// DEF-shin.L, "Bip01 L Calf" and J_Bip_L_LowerLeg. Empty: not known.
static std::string boneRole(const std::string& name) {
    std::vector<std::string> words;
    char before = 0;
    for (char c : name.substr(name.rfind(':') + 1)) {
        const auto kind = [](char k) { return std::isdigit(static_cast<unsigned char>(k)) ? 1 : std::isalpha(static_cast<unsigned char>(k)) ? 2 : 0; };
        if (kind(c)) {
            if (words.empty() || kind(c) != kind(before) || (std::isupper(static_cast<unsigned char>(c)) && std::islower(static_cast<unsigned char>(before))))
                words.emplace_back();
            words.back() += char(std::tolower(static_cast<unsigned char>(c)));
        }
        before = c;
    }
    std::string side, word, number;
    static const std::set<std::string> prefixes{"mixamorig", "bip", "biped", "j", "def", "c", "bone", "jnt", "joint"};
    for (auto& w : words)
        if (w == "l" || w == "left")
            side = "l_";
        else if (w == "r" || w == "right")
            side = "r_";
        else if (std::isdigit(static_cast<unsigned char>(w[0])))
            number = word.empty() ? "" : std::to_string(std::atoi(w.c_str()));
        else if (!prefixes.contains(w))
            word += w;
    static const std::map<std::string, std::string> parts{
        {"hips", "hips"}, {"hip", "hips"}, {"pelvis", "hips"}, {"spine", "spine"}, {"chest", "spine"}, {"upperchest", "spine"}, {"torso", "spine"}, {"neck", "neck"}, {"head", "head"},
        {"shoulder", "shoulder"}, {"clavicle", "shoulder"}, {"collar", "shoulder"}, {"arm", "arm"}, {"upperarm", "arm"}, {"uparm", "arm"}, {"forearm", "fore"}, {"fore", "fore"}, {"lowerarm", "fore"},
        {"hand", "hand"}, {"wrist", "hand"}, {"thigh", "thigh"}, {"upleg", "thigh"}, {"upperleg", "thigh"}, {"shin", "shin"}, {"calf", "shin"}, {"leg", "shin"}, {"lowerleg", "shin"}, {"foot", "foot"},
        {"ankle", "foot"}, {"toe", "toe"}, {"toebase", "toe"}, {"toes", "toe"}, {"ball", "toe"}, {"thumb", "thumb"}, {"index", "index"}, {"middle", "middle"}, {"ring", "ring"}, {"pinky", "pinky"}, {"little", "pinky"}};
    if (word.starts_with("hand") && word.size() > 4)
        word = word.substr(4);
    const auto it = parts.find(word);
    if (it == parts.end())
        return {};
    static const std::set<std::string> middles{"hips", "spine", "neck", "head"}, fingers{"thumb", "index", "middle", "ring", "pinky"};
    if (middles.contains(it->second) != side.empty())
        return {};
    return side + it->second + (fingers.contains(it->second) ? number : "");
}
static Vec3 across(Vec3 v) { return {-v.x, v.y, v.z}; } // To the other side of a character.
std::vector<size_t> Rig::pairs() const {
    std::vector<size_t> out(names.size());
    std::iota(out.begin(), out.end(), size_t(0));
    std::map<std::string, std::vector<size_t>> roles;
    for (auto i : order)
        if (const auto role = boneRole(names[i]); role.starts_with("l_") || role.starts_with("r_"))
            roles[role].push_back(i);
    for (auto& [role, left] : roles)
        if (const auto it = roles.find("r_" + role.substr(2)); role[0] == 'l' && it != roles.end())
            for (size_t k = 0; k < std::min(left.size(), it->second.size()); k++)
                out[left[k]] = it->second[k], out[it->second[k]] = left[k];
    // The others by where they are: as in a mirror, and the bones above them are a pair too, or the same one.
    const auto at = place(rest);
    float size = 0;
    for (auto& m : at)
        size = std::max(size, length(placeOf(m) - placeOf(at[order[0]])));
    for (auto i : order) {
        if (out[i] != i || std::abs(placeOf(at[i]).x) < .01f * size)
            continue;
        const auto there = across(placeOf(at[i]));
        for (auto j : order)
            if (j != i && out[j] == j && (parents[i] < 0 ? parents[j] < 0 : parents[j] == int(out[size_t(parents[i])])) && length(placeOf(at[j]) - there) < .02f * size) {
                out[i] = j, out[j] = i;
                break;
            }
    }
    return out;
}
std::vector<Rig::Node> Rig::mirrored(const std::vector<Node>& nodes) const {
    const auto pair = pairs();
    auto turns = [&](const std::vector<Node>& from) { // In the world.
        std::vector<Quat> out(from.size());
        for (auto i : order)
            out[i] = parents[i] < 0 ? from[i].turn : unit(out[size_t(parents[i])] * from[i].turn);
        return out;
    };
    const auto still = turns(rest), were = turns(nodes);
    std::vector<Quat> now(nodes.size());
    auto out = nodes;
    for (auto i : order) {
        const auto j = pair[i];
        const auto by = were[j] * still[j].inverse();
        now[i] = unit(Quat{by.x, -by.y, -by.z, by.w} * still[i]);
        const auto above = parents[i] < 0 ? Quat{} : now[size_t(parents[i])], theirs = parents[j] < 0 ? Quat{} : were[size_t(parents[j])];
        out[i].turn = unit(above.inverse() * now[i]);
        out[i].move = rest[i].move + above.inverse().rotate(across(theirs.rotate(nodes[j].move - rest[j].move)));
        out[i].scale = nodes[j].scale;
    }
    return out;
}
// A bone turns in the world as the one of the other character does, seen from a rest where both hold their limbs the same way.
// With K = (rest of the other)^-1 * align * (own rest), own turn(t) = A * its turn(t) * K, and A does not change with the time.
std::vector<Rig::Clip> Rig::borrow(const Rig& from) const {
    std::map<std::string, size_t> known;
    for (auto i : from.order)
        known.try_emplace(plainName(from.names[i]), i);
    constexpr size_t none = SIZE_MAX;
    std::vector<size_t> other(names.size(), none), above(names.size(), none); // The bone of the other one, and the nearest one above that has one.
    size_t same = 0;
    std::set<size_t> taken;
    for (auto i : order)
        if (auto it = known.find(plainName(names[i])); it != known.end() && !it->first.empty() && taken.insert(it->second).second)
            other[i] = it->second, same++;
    { // Another way to name them, when that finds more. The first of its kind counts, and the parts of a back from the hips up.
        const auto plain = std::exchange(other, std::vector<size_t>(names.size(), none));
        const size_t before = std::exchange(same, 0);
        std::map<std::string, std::vector<size_t>> roles;
        for (auto i : from.order)
            if (const auto role = boneRole(from.names[i]); !role.empty())
                roles[role].push_back(i);
        std::map<std::string, size_t> used;
        for (auto i : order)
            if (const auto role = boneRole(names[i]); !role.empty())
                if (const auto k = used[role]++; k < (role == "spine" ? roles[role].size() : std::min<size_t>(roles[role].size(), 1)))
                    other[i] = roles[role][k], same++;
        if (same <= before)
            other = plain, same = before;
    }
    for (auto i : order) {
        if (parents[i] >= 0)
            above[i] = other[size_t(parents[i])] != none ? size_t(parents[i]) : above[size_t(parents[i])];
    }
    if (same < 3)
        throw std::runtime_error("The bones of the two characters have names that AQUA cannot match");
    struct World {
        std::vector<Quat> turns;
        std::vector<Matrix> places;
    };
    auto world = [](const Rig& r) {
        World w{std::vector<Quat>(r.rest.size()), std::vector<Matrix>(r.rest.size())};
        for (auto i : r.order) {
            const auto local = engine::pose(r.rest[i].move, r.rest[i].turn, r.rest[i].scale);
            const int p = r.parents[i];
            w.turns[i] = p < 0 ? r.rest[i].turn : unit(w.turns[size_t(p)] * r.rest[i].turn);
            if (p < 0)
                w.places[i] = local;
            else
                bx::mtxMul(w.places[i].m, local.m, w.places[size_t(p)].m);
        }
        return w;
    };
    const auto mine = world(*this), its = world(from);
    std::vector<Quat> align(names.size()), K(names.size()), A(names.size());
    std::vector<size_t> below(names.size(), none), many(names.size());
    for (auto i : order)
        if (other[i] != none && above[i] != none)
            below[above[i]] = i, many[above[i]]++;
    for (auto i : order) {
        if (other[i] == none)
            continue;
        if (many[i] == 1) // Arms down and arms out are the same afterwards.
            align[i] = Quat::between(unit(placeOf(mine.places[below[i]]) - placeOf(mine.places[i]), {0, 1, 0}), unit(placeOf(its.places[other[below[i]]]) - placeOf(its.places[other[i]]), {0, 1, 0}));
        else if (!many[i] && above[i] != none)
            align[i] = align[above[i]]; // A hand goes with its arm.
        K[i] = unit(its.turns[other[i]].inverse() * align[i] * mine.turns[i]);
        // From the last bone that both have to the parent, in each character.
        const Quat own = parents[i] < 0 ? Quat{} : above[i] == none ? mine.turns[size_t(parents[i])] : mine.turns[above[i]].inverse() * mine.turns[size_t(parents[i])];
        const int p = from.parents[other[i]];
        const Quat theirs = p < 0 ? Quat{} : above[i] == none ? its.turns[size_t(p)] : its.turns[other[above[i]]].inverse() * its.turns[size_t(p)];
        A[i] = unit(own.inverse() * (above[i] == none ? Quat{} : K[above[i]].inverse()) * theirs);
    }
    auto times = [](Quat a, Quat q, Quat b) { // Without unit(): also for the tangents of a curve.
        return a * q * b;
    };
    std::vector<Clip> out;
    for (auto& c : from.clips) {
        auto& to = out.emplace_back(Clip{c.name, c.length, {}});
        std::vector<char> turned(names.size());
        size_t hips = none; // The highest bone that goes somewhere. The others keep the lengths of this character.
        for (auto i : order)
            for (auto& t : c.tracks)
                if (hips == none && t.part == Part::Move && t.node == other[i] && std::ranges::any_of(t.values, [&](auto& q) { return length(Vec3{q.x, q.y, q.z} - Vec3{t.values[0].x, t.values[0].y, t.values[0].z}) > 1e-4f; }))
                    hips = i;
        for (size_t i = 0; i < names.size(); i++)
            for (auto& t : c.tracks) {
                if (other[i] == none || t.node != other[i])
                    continue;
                if (t.part == Part::Turn) {
                    auto& made = to.tracks.emplace_back(t);
                    made.node = i, turned[i] = true;
                    for (auto& q : made.values)
                        q = times(A[i], q, K[i]);
                } else if (t.part == Part::Move && i == hips) { // Longer legs go farther.
                    const Matrix still;
                    const auto &ours = parents[i] < 0 ? still : mine.places[size_t(parents[i])], &those = from.parents[t.node] < 0 ? still : its.places[size_t(from.parents[t.node])];
                    const float high = placeOf(its.places[t.node]).y, part = std::abs(high) > 1e-4f ? placeOf(mine.places[i]).y / high : 1;
                    Matrix back;
                    bx::mtxInverse(back.m, ours.m);
                    auto along = [](const Matrix& m, Vec3 v) { return Vec3{v.x * m.m[0] + v.y * m.m[4] + v.z * m.m[8], v.x * m.m[1] + v.y * m.m[5] + v.z * m.m[9], v.x * m.m[2] + v.y * m.m[6] + v.z * m.m[10]}; };
                    auto& made = to.tracks.emplace_back(t);
                    made.node = i;
                    for (size_t k = 0; k < made.values.size(); k++) {
                        auto& q = made.values[k];
                        const bool place = !t.cubic || k % 3 == 1; // Else a tangent.
                        const auto& home = from.rest[t.node].move;
                        const auto v = along(back, along(those, Vec3{q.x, q.y, q.z} - (place ? home : Vec3{})) * part) + (place ? rest[i].move : Vec3{});
                        q = {v.x, v.y, v.z, 0};
                    }
                }
            }
        for (size_t i = 0; i < names.size(); i++)
            if (other[i] != none && !turned[i])
                to.tracks.push_back({i, Part::Turn, true, false, {0}, {unit(times(A[i], from.rest[other[i]].turn, K[i]))}});
    }
    return out;
}
static std::string clipsText(const Rig& rig, const std::vector<Rig::Clip>& clips) {
    std::ostringstream f;
    f << std::setprecision(7) << "CLIPS2 " << clips.size() << "\n";
    for (auto& c : clips) {
        f << std::quoted(c.name) << " " << c.length << " " << c.tracks.size() << " " << c.byHand << "\n";
        for (auto& t : c.tracks) {
            f << std::quoted(rig.names[t.node]) << " " << int(t.part) << " " << t.step << " " << t.cubic << " " << t.times.size();
            for (float v : t.times)
                f << " " << v;
            for (auto& q : t.values)
                f << " " << q.x << " " << q.y << " " << q.z << " " << q.w;
            f << "\n";
        }
    }
    return f.str();
}
std::vector<Rig::Clip> readClips(const Rig& rig, const std::string& file) {
    std::istringstream f(readFile(file, true));
    std::string magic;
    size_t count = 0;
    auto fail = [&] { throw std::runtime_error("Invalid clips: " + file); };
    if (!(f >> magic >> count) || (magic != "CLIPS1" && magic != "CLIPS2") || count > 10000)
        fail();
    std::vector<Rig::Clip> out;
    while (out.size() < count) {
        auto& c = out.emplace_back();
        size_t tracks = 0;
        if (!(f >> std::quoted(c.name) >> c.length >> tracks) || (magic == "CLIPS2" && !(f >> c.byHand)) || !(c.length >= 0 && c.length < 1e6f) || tracks > 100000)
            fail();
        for (size_t k = 0; k < tracks; k++) {
            Rig::Track t{};
            std::string bone;
            int part = 0;
            size_t times = 0;
            if (!(f >> std::quoted(bone) >> part >> t.step >> t.cubic >> times) || part < 0 || part > 2 || !times || times > 1000000)
                fail();
            t.part = Rig::Part(part);
            for (float v; t.times.size() < times && f >> v;)
                t.times.push_back(v);
            for (Quat q; t.values.size() < times * (t.cubic ? 3 : 1) && f >> q.x >> q.y >> q.z >> q.w;)
                t.values.push_back(q);
            if (!f || !std::ranges::is_sorted(t.times))
                fail();
            if (const auto it = std::ranges::find(rig.names, bone); it != rig.names.end()) // Else the character changed.
                t.node = size_t(it - rig.names.begin()), c.tracks.push_back(std::move(t));
        }
    }
    return out;
}
size_t borrowClips(const std::string& character, const std::string& from) {
    const auto rig = Rig::load(character), other = Rig::load(from);
    const auto file = Rig::borrowedFile(character);
    auto kept = fileSize(file) ? readClips(*rig, file) : std::vector<Rig::Clip>{};
    const size_t own = rig->clips.size() - kept.size();
    if (other->clips.empty())
        throw std::runtime_error("That character has no clips");
    auto made = rig->borrow(*other);
    for (auto& c : made) {
        while (std::any_of(rig->clips.begin(), rig->clips.begin() + ptrdiff_t(own), [&](auto& o) { return o.name == c.name; }))
            c.name += "_2";
        std::erase_if(kept, [&](auto& k) { return k.name == c.name; });
    }
    const size_t count = made.size();
    kept.insert(kept.end(), std::make_move_iterator(made.begin()), std::make_move_iterator(made.end()));
    writeFile(file, clipsText(*rig, kept));
    releaseImports();
    return count;
}
static std::vector<Rig::Node> poseAt(const Rig& rig, const Rig::Clip& clip, float time) {
    auto out = rig.rest;
    for (auto& t : clip.tracks) {
        const auto v = sample(t, time);
        auto& n = out[t.node];
        if (t.part == Rig::Part::Turn)
            n.turn = unit(v);
        else if (t.part != Rig::Part::Shape)
            (t.part == Rig::Part::Move ? n.move : n.scale) = {v.x, v.y, v.z};
    }
    return out;
}
std::vector<Rig::Node> PoseClip::at(const Rig& rig, float time) const { return poseAt(rig, clip(rig), time); }
size_t PoseClip::set(float time, std::vector<Rig::Node> nodes) {
    auto it = std::ranges::find_if(keys, [&](auto& k) { return k.time > time - .005f; });
    if (it != keys.end() && it->time < time + .005f)
        it->nodes = std::move(nodes);
    else
        it = keys.insert(it, {time, std::move(nodes)});
    length = std::max(length, time);
    return size_t(it - keys.begin());
}
Rig::Clip PoseClip::clip(const Rig& rig) const {
    Rig::Clip out{name, length, {}, true};
    const size_t n = keys.size();
    for (size_t i = 0; i < rig.rest.size(); i++)
        for (auto part : {Rig::Part::Move, Rig::Part::Turn, Rig::Part::Scale}) {
            auto of = [&](const Rig::Node& node) {
                const auto& v = part == Rig::Part::Move ? node.move : node.scale;
                return part == Rig::Part::Turn ? node.turn : Quat{v.x, v.y, v.z, 0};
            };
            auto apart = [](Quat a, Quat b) { return std::max({std::abs(a.x - b.x), std::abs(a.y - b.y), std::abs(a.z - b.z), std::abs(a.w - b.w)}); };
            std::vector<Quat> v;
            float most = 0;
            for (auto& k : keys) {
                auto q = of(k.nodes[i]);
                const auto& before = v.empty() ? of(rig.rest[i]) : v.back();
                if (part == Rig::Part::Turn && q.x * before.x + q.y * before.y + q.z * before.z + q.w * before.w < 0)
                    q = {-q.x, -q.y, -q.z, -q.w};
                most = std::max(most, apart(q, of(rig.rest[i])) / (part == Rig::Part::Move ? std::max(engine::length(rig.rest[i].move), 1e-3f) : 1));
                v.push_back(q);
            }
            if (most < 1e-5f)
                continue;
            Rig::Track t{i, part, n < 2, n > 1, {}, {}};
            const bool round = n > 2 && keys.front().time == 0 && keys.back().time >= this->length - .005f && apart(v.front(), v.back()) < 1e-3f;
            for (size_t k = 0; k < n; k++) {
                t.times.push_back(keys[k].time);
                Quat slope{0, 0, 0, 0};
                const size_t before = k ? k - 1 : n - 2, after = k + 1 < n ? k + 1 : 1;
                if ((k && k + 1 < n) || round) { // Fritsch and Carlson: no way past a key.
                    const float wide0 = k ? keys[k].time - keys[k - 1].time : keys[n - 1].time - keys[n - 2].time, wide1 = k + 1 < n ? keys[k + 1].time - keys[k].time : keys[1].time;
                    for (auto m : {&Quat::x, &Quat::y, &Quat::z, &Quat::w}) {
                        const float a = (v[k].*m - v[before].*m) / wide0, b = (v[after].*m - v[k].*m) / wide1;
                        if (a * b > 0)
                            slope.*m = 3 * (wide0 + wide1) / ((2 * wide1 + wide0) / a + (wide1 + 2 * wide0) / b);
                    }
                }
                if (t.cubic)
                    t.values.push_back(slope), t.values.push_back(v[k]), t.values.push_back(slope);
                else
                    t.values.push_back(v[k]);
            }
            out.tracks.push_back(std::move(t));
        }
    if (out.tracks.empty()) // All of it at rest. The times must stay.
        out.tracks.push_back({rig.order[0], Rig::Part::Turn, true, false, {}, {}});
    if (auto& t = out.tracks[0]; t.times.empty())
        for (auto& k : keys)
            t.times.push_back(k.time), t.values.push_back(rig.rest[t.node].turn);
    return out;
}
PoseClip PoseClip::of(const Rig& rig, const Rig::Clip& clip) {
    PoseClip out{clip.name, std::max(clip.length, .05f), {}};
    if (clip.byHand) {
        for (float t : clip.tracks.at(0).times)
            out.keys.push_back({t, poseAt(rig, clip, t)});
        return out;
    }
    // Each bone, and two points beside it that show how it turns.
    float size = 0;
    const auto still = rig.place(rig.rest);
    for (auto& m : still)
        size = std::max(size, engine::length(placeOf(m) - placeOf(still[rig.order[0]])));
    auto points = [&](const std::vector<Rig::Node>& nodes) {
        std::vector<Vec3> all;
        for (auto& m : rig.place(nodes)) {
            all.push_back(placeOf(m));
            for (int k : {0, 4})
                all.push_back(placeOf(m) + unit(Vec3{m.m[k], m.m[k + 1], m.m[k + 2]}) * (.1f * size));
        }
        return all;
    };
    const int count = std::clamp(int(std::ceil(out.length * 60)), 2, 36000);
    auto time = [&](int k) { return out.length * float(k) / float(count); };
    std::vector<std::vector<Vec3>> right;
    for (int k = 0; k <= count; k++)
        right.push_back(points(poseAt(rig, clip, time(k))));
    std::set<int> chosen{0, count};
    auto keep = [&] {
        out.keys.clear();
        for (int k : chosen)
            out.keys.push_back({time(k), poseAt(rig, clip, time(k))});
        return out.clip(rig);
    };
    auto wrong = [&](const Rig::Clip& made, int from, int to) { // Where it is most wrong between them. -1: nowhere too much.
        float worst = .003f * size;
        int at = -1;
        for (int k = from + 1; k < to; k++) {
            const auto now = points(poseAt(rig, made, time(k)));
            for (size_t p = 0; p < now.size(); p++)
                if (const float off = engine::length(now[p] - right[size_t(k)][p]); off > worst)
                    worst = off, at = k;
        }
        return at;
    };
    for (bool more = true; more;) {
        const auto made = keep();
        more = false;
        for (auto it = chosen.begin(); std::next(it) != chosen.end(); ++it)
            if (const int at = wrong(made, *it, *std::next(it)); at >= 0)
                it = chosen.insert(at).first, more = true;
    }
    for (int k : std::vector(std::next(chosen.begin()), std::prev(chosen.end()))) { // Those that later ones made needless.
        auto it = chosen.erase(chosen.find(k));
        auto from = std::prev(it);
        if (from != chosen.begin())
            --from;
        if (std::next(it) != chosen.end())
            ++it;
        if (wrong(keep(), *from, *it) >= 0)
            chosen.insert(k);
    }
    keep();
    return out;
}
static std::vector<Rig::Clip> keptClips(const Rig& rig, const std::string& character) {
    const auto file = Rig::borrowedFile(character);
    return fileSize(file) ? readClips(rig, file) : std::vector<Rig::Clip>{};
}
void keepClip(const std::string& character, const PoseClip& clip, const std::string& was) {
    const auto rig = Rig::load(character);
    auto kept = keptClips(*rig, character);
    if (clip.name.empty() || std::ranges::any_of(clip.name, [](unsigned char c) { return std::isspace(c) || c == '"'; }))
        throw std::runtime_error("The name of a clip has no spaces");
    const auto own = std::span(rig->clips).first(rig->clips.size() - kept.size());
    if (std::ranges::any_of(own, [&](auto& c) { return c.name == clip.name; }))
        throw std::runtime_error("The model has a clip with the name " + clip.name);
    const auto before = was.empty() ? clip.name : was;
    if (before != clip.name && std::ranges::any_of(kept, [&](auto& c) { return c.name == clip.name; }))
        throw std::runtime_error("There is a clip with the name " + clip.name);
    auto it = std::ranges::find(kept, before, &Rig::Clip::name);
    (it == kept.end() ? kept.emplace_back() : *it) = clip.clip(*rig);
    writeFile(Rig::borrowedFile(character), clipsText(*rig, kept));
}
void dropClip(const std::string& character, const std::string& name) {
    const auto rig = Rig::load(character);
    auto kept = keptClips(*rig, character);
    if (!std::erase_if(kept, [&](auto& c) { return c.name == name; }))
        throw std::runtime_error("There is no such clip beside the model: " + name);
    if (kept.empty())
        std::filesystem::remove(Rig::borrowedFile(character));
    else
        writeFile(Rig::borrowedFile(character), clipsText(*rig, kept));
}
std::map<size_t, Vec3> boneEnds(const Rig& rig, const std::vector<RigSkin>& skins) {
    std::set<size_t> above;
    for (int p : rig.parents)
        above.insert(size_t(p));
    std::map<size_t, std::pair<Vec3, float>> sums;
    for (auto& skin : skins) {
        auto binds = skin.binds;
        for (auto& b : binds)
            mirror(b);
        for (size_t i = 0; i < skin.vertices.size(); i++)
            for (int k = 0; k < 4; k++)
                if (const size_t j = skin.joints[i][k]; skin.weights[i][k] > .5f && !above.contains(skin.nodes[j])) {
                    const float *m = binds[j].m, *p = &skin.vertices[i].pos.x;
                    auto& [sum, many] = sums[skin.nodes[j]];
                    sum += {p[0] * m[0] + p[1] * m[4] + p[2] * m[8] + m[12], p[0] * m[1] + p[1] * m[5] + p[2] * m[9] + m[13], p[0] * m[2] + p[1] * m[6] + p[2] * m[10] + m[14]}, many++;
                }
    }
    std::map<size_t, Vec3> out;
    for (auto& [bone, sum] : sums) // As far behind the middle of its skin as before it.
        out[bone] = sum.first * (2 / sum.second);
    return out;
}
static bool isEnd(const std::string& name) { // Of a limb.
    const auto role = boneRole(name);
    return role.ends_with("foot") || role.ends_with("hand");
}
Pull pullOf(const Rig& rig, const std::vector<size_t>& pairs, size_t bone) {
    const bool sides = std::ranges::any_of(rig.order, [&](size_t i) { return pairs[i] != i; }); // Else a snake or an arm: all of it can bend.
    auto side = [&](int i) { return i >= 0 && (!sides || pairs[size_t(i)] != size_t(i)); };
    const int first = rig.parents[bone], second = first < 0 ? -1 : rig.parents[size_t(first)];
    if (side(int(bone)) && side(first) && side(second) && (isEnd(rig.names[bone]) || boneRole(rig.names[bone]).empty()))
        return Pull::Bend;
    if (side(int(bone)) && side(first))
        return Pull::Turn;
    // The hips: the first one with more than one bone below it.
    for (auto i : rig.order)
        if (std::ranges::count(rig.parents, int(i)) > 1 && !rig.names[i].empty() && (pairs[i] == i) && std::ranges::any_of(rig.order, [&](size_t k) { return rig.parents[k] == int(i) && (!sides || pairs[k] != k); }))
            return i == bone ? Pull::Move : Pull::None;
    return Pull::None;
}
void pullBone(const Rig& rig, const std::vector<size_t>& pairs, std::vector<Matrix>& places, size_t bone, Vec3 to, const Vec3* end, bool feet) {
    auto at = [&](Vec3 v) {
        const auto& m = places[bone].m;
        return Vec3{v.x * m[0] + v.y * m[4] + v.z * m[8] + m[12], v.x * m[1] + v.y * m[5] + v.z * m[9] + m[13], v.x * m[2] + v.y * m[6] + v.z * m[10] + m[14]};
    };
    const int above = rig.parents[bone];
    if (end && above >= 0 && pullOf(rig, pairs, bone) != Pull::Move) { // The end of a hand: the arm goes with it.
        const auto role = boneRole(rig.names[bone]);
        if (pullOf(rig, pairs, bone) == Pull::None || !(role.empty() || role.ends_with("fore") || role.ends_with("shin")))
            swing(rig, places, bone, Quat::between(unit(at(*end) - placeOf(places[bone])), unit(to - placeOf(places[bone]))));
        else
            rig.bend(places, size_t(above), bone, at(*end), to, {0, 0, 1});
        return;
    }
    const Vec3 was = placeOf(places[bone]);
    switch (pullOf(rig, pairs, bone)) {
    case Pull::Bend: {
        const auto turned = rig.bend(places, size_t(rig.parents[size_t(above)]), size_t(above), was, to, {0, 0, boneRole(rig.names[bone]).ends_with("foot") ? -1.f : 1.f});
        swing(rig, places, bone, turned.inverse());
        break;
    }
    case Pull::Turn: {
        const auto by = Quat::between(unit(was - placeOf(places[size_t(above)])), unit(to - placeOf(places[size_t(above)])));
        swing(rig, places, size_t(above), by), swing(rig, places, bone, by.inverse());
        break;
    }
    case Pull::Move: {
        std::vector<std::pair<size_t, Vec3>> stay;
        for (auto i : rig.order)
            if (feet && boneRole(rig.names[i]).ends_with("_foot") && pullOf(rig, pairs, i) == Pull::Bend)
                stay.push_back({i, placeOf(places[i])});
        swing(rig, places, bone, {}, to - was);
        for (auto& [foot, place] : stay)
            pullBone(rig, pairs, places, foot, place);
        break;
    }
    case Pull::None:
        break;
    }
}
std::vector<Vec3> boneCenters(const RigSkin& skin) {
    std::vector<Vec3> at;
    for (auto& bind : skin.binds) {
        Matrix m;
        bx::mtxInverse(m.m, bind.m);
        at.push_back({m.m[12], m.m[13], -m.m[14]}); // The vertices have their Z mirrored.
    }
    std::vector<Vec3> out(skin.vertices.size());
    for (size_t i = 0; i < out.size(); i++)
        for (int k = 0; k < 4; k++)
            out[i] += at[skin.joints[i][k]] * skin.weights[i][k];
    return out;
}
std::vector<Matrix> skinBones(const RigSkin& skin, const std::vector<Matrix>& nodes) {
    std::vector<Matrix> bones(skin.nodes.size());
    for (size_t j = 0; j < bones.size(); j++) {
        auto bind = skin.binds[j];
        mirror(bind);
        bx::mtxMul(bones[j].m, bind.m, nodes[skin.nodes[j]].m);
    }
    return bones;
}
void deform(const RigSkin& skin, const std::vector<Matrix>& nodes, std::vector<LitVertex>& out, const std::vector<float>& shapes) {
    const auto bones = skinBones(skin, nodes);
    out = skin.vertices;
    for (size_t s = 0; s < std::min(shapes.size(), skin.shapes.size()); s++)
        if (float w = shapes[s]; w != 0)
            for (auto& m : skin.shapes[s])
                out[m.vertex].pos += m.pos * w, out[m.vertex].normal += m.normal * w;
    for (size_t i = 0; i < out.size(); i++) {
        float m[15]{};
        for (int k = 0; k < 4; k++)
            if (float w = skin.weights[i][k]; w != 0)
                for (int e = 0; e < 15; e++)
                    m[e] += bones[skin.joints[i][k]].m[e] * w;
        auto turn = [&](Vec3 v) {
            return Vec3{v.x * m[0] + v.y * m[4] + v.z * m[8], v.x * m[1] + v.y * m[5] + v.z * m[9], v.x * m[2] + v.y * m[6] + v.z * m[10]};
        };
        auto& v = out[i];
        v.pos = turn(v.pos) + Vec3{m[12], m[13], m[14]};
        const Vec3 x{m[0], m[1], m[2]}, y{m[4], m[5], m[6]}, z{m[8], m[9], m[10]}, a = cross(y, z); // Also right for a bone with uneven scale.
        v.normal = unit((a * v.normal.x + cross(z, x) * v.normal.y + cross(x, y) * v.normal.z) * (dot(x, a) < 0 ? -1.f : 1.f), {0, 1, 0});
        auto t = unit(turn({v.tangent[0], v.tangent[1], v.tangent[2]}), {1, 0, 0});
        v.tangent[0] = t.x, v.tangent[1] = t.y, v.tangent[2] = t.z;
    }
}
struct Animations::Data {
    std::map<std::string, std::shared_ptr<const Rig>> rigs; // By file. Null after an error.
    std::map<std::string, RigSkin> skins;                   // By model.
    std::set<std::string> sent;                             // Skins that the GPU has. After a change of the file, new Animations send it again.
    std::vector<LitVertex> posed;
};
Animations::Animations() : data(new Data) {}
Animations::~Animations() = default;
std::optional<Level> Animations::shown(Lighting& gpu, const Level& level, const std::map<size_t, Motion>& motions, const std::set<size_t>& hidden, const std::map<size_t, Components::Tint>& tints) {
    if (motions.empty() && hidden.empty() && tints.empty())
        return {};
    std::optional<Level> out = level;
    static_cast<void>(dress(gpu, *out, motions, hidden, tints));
    return out;
}
void Animations::Worn::undress(Level& level) {
    for (auto& [i, o] : was)
        level.objects[i] = std::move(o);
    level.hole = hole;
    was.clear();
}
Animations::Worn Animations::dress(Lighting& gpu, Level& shown, const std::map<size_t, Motion>& motions, const std::set<size_t>& hidden, const std::map<size_t, Components::Tint>& tints) {
    Worn out{.was = {}, .hole = shown.hole};
    if (motions.empty() && hidden.empty() && tints.empty())
        return out;
    ENGINE_PROFILE("Animate");
    std::set<size_t> kept;
    auto keep = [&](size_t i) { // Before its first change.
        if (kept.insert(i).second)
            out.was.emplace_back(i, shown.objects[i]);
    };
    for (auto i : hidden)
        if (shown.objects[i].visible)
            keep(i), shown.objects[i].visible = false;
    if (!tints.empty())
        for (size_t i = 0; i < shown.objects.size(); i++) {
            auto& m = shown.objects[i].material;
            float Material::*const dials[]{&Material::dial1, &Material::dial2, &Material::dial3, &Material::dial4};
            bool painted = false, set[4]{}; // The nearest one wins.
            float open = 0;
            for (int k = int(i); k >= 0; k = shown.objects[k].parent)
                if (auto it = tints.find(size_t(k)); it != tints.end()) {
                    keep(i);
                    auto& t = it->second;
                    if (t.paints && !std::exchange(painted, true))
                        m.color = mix(m.color, t.color, t.part), m.emissive = m.emissive + t.color * t.glow;
                    open = std::max(open, t.open);
                    if (t.hole.radius > 0)
                        shown.hole = t.hole, shown.objects[i].open = -1;
                    for (size_t n = 0; n < 4; n++)
                        if (t.dials[n] && !std::exchange(set[n], true))
                            m.*dials[n] = *t.dials[n];
                }
            if (open > 0)
                shown.objects[i].open = open;
        }
    bool loaded = false;
    struct Posed {
        std::vector<Matrix> nodes;
        std::vector<Rig::Node> blended;
    };
    std::map<std::pair<size_t, const Rig*>, Posed> poses;
    for (size_t i = 0; i < shown.objects.size(); i++) {
        auto& o = shown.objects[i];
        if (!isRigModel(o.model))
            continue;
        bool visible = true;
        static const Motion still;
        size_t mover = SIZE_MAX;
        const Motion* motion = &still;
        std::map<std::string, Motion::Shape> shapes;
        for (int k = int(i); k >= 0; k = shown.objects[k].parent) { // The nearest motion wins.
            visible &= shown.objects[k].visible;
            auto it = motions.find(size_t(k));
            if (it == motions.end())
                continue;
            if (motion == &still && it->second.moves())
                motion = &it->second, mover = size_t(k);
            shapes.insert(it->second.shapes.begin(), it->second.shapes.end());
        }
        if (!visible || (motion == &still && shapes.empty()))
            continue;
        auto file = o.model.substr(0, o.model.rfind('#'));
        auto [rig, fresh] = data->rigs.try_emplace(file);
        try {
            if (fresh)
                loaded = true, rig->second = Rig::load(file);
            if (!rig->second)
                continue;
            if (!data->skins.contains(o.model))
                loaded = true, data->skins[o.model] = RigSkin::load(o.model);
        } catch (const std::exception& e) {
            rig->second = nullptr;
            error("animation", "{} does not move. {}", o.name, e.what());
            continue;
        }
        auto& skin = data->skins.at(o.model);
        if (skin.vertices.empty())
            continue;
        auto [pose, unsolved] = poses.try_emplace({mover, rig->second.get()});
        if (unsolved)
            pose->second.nodes = rig->second->solve(*motion, &pose->second.blended);
        auto amounts = pose->second.blended.at(skin.node).shapes;
        auto& names = rig->second->shapes.at(skin.node);
        for (size_t s = 0; s < names.size(); s++)
            if (auto it = shapes.find(names[s]); it != shapes.end())
                amounts[s] = mix(amounts[s], it->second.value, it->second.weight);
        auto key = "@pose " + std::to_string(i) + " " + o.model;
        if (skin.nodes.size() > Lighting::mostBones || skin.shapes.size() > Lighting::mostShapes) {
            deform(skin, pose->second.nodes, data->posed, amounts);
            gpu.updateMesh(key, data->posed);
        } else {
            if (data->sent.insert(o.model).second || !gpu.hasSkin(o.model))
                gpu.setSkin(o.model, skin);
            gpu.poseMesh(key, o.model, skinBones(skin, pose->second.nodes), amounts);
        }
        keep(i), o.model = key;
        o.impostor = false;
    }
    if (loaded)
        releaseImports();
    return out;
}
} // namespace engine
