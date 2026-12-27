// Binary FBX 7.1 to 7.7 as a GLB in memory: gltf.cpp then reads it like any other. Written from the notes of the Blender developers
// (code.blender.org, "FBX binary file format specification", 2013). Meshes, materials, pictures, bones and clips. Not the text form, no
// shapes (morph targets), cameras or lamps.
#include "internal.hpp"
#include <engine/log.hpp>
#include <tinyexr/deps/miniz/miniz.h>
#include <algorithm>
#include <array>
#include <cstring>
#include <format>
#include <functional>
#include <map>
#include <set>
namespace engine {
namespace {
using V3 = std::array<double, 3>;
using M3 = std::array<V3, 3>; // Rows.
V3 operator+(const V3& a, const V3& b) { return {a[0] + b[0], a[1] + b[1], a[2] + b[2]}; }
V3 operator-(const V3& a, const V3& b) { return {a[0] - b[0], a[1] - b[1], a[2] - b[2]}; }
V3 scaled(const V3& a, const V3& b) { return {a[0] * b[0], a[1] * b[1], a[2] * b[2]}; }
double along(const V3& a, const V3& b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
V3 across(const V3& a, const V3& b) { return {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]}; }
V3 operator*(const M3& m, const V3& v) { return {along(m[0], v), along(m[1], v), along(m[2], v)}; }
M3 turnedOver(const M3& m) {
    M3 out;
    for (int r = 0; r < 3; r++)
        for (int c = 0; c < 3; c++)
            out[r][c] = m[c][r];
    return out;
}
M3 operator*(const M3& a, const M3& b) {
    const M3 t = turnedOver(b);
    M3 out;
    for (int r = 0; r < 3; r++)
        for (int c = 0; c < 3; c++)
            out[r][c] = along(a[r], t[c]);
    return out;
}
M3 turn(const V3& degrees, int order) { // order: which axis comes first, as FBX counts them.
    static constexpr int axes[][3] = {{0, 1, 2}, {0, 2, 1}, {1, 2, 0}, {1, 0, 2}, {2, 0, 1}, {2, 1, 0}};
    M3 out{{{1, 0, 0}, {0, 1, 0}, {0, 0, 1}}};
    for (int axis : axes[order >= 0 && order < 6 ? order : 0]) {
        const double a = degrees[size_t(axis)] * 3.14159265358979323846 / 180, s = std::sin(a), c = std::cos(a);
        const size_t u = size_t(axis + 1) % 3, v = size_t(axis + 2) % 3;
        M3 one{};
        one[size_t(axis)][size_t(axis)] = 1, one[u][u] = one[v][v] = c, one[u][v] = -s, one[v][u] = s;
        out = one * out;
    }
    return out;
}
std::array<double, 4> quaternion(const M3& m) {
    std::array<double, 4> q;
    if (const double sum = m[0][0] + m[1][1] + m[2][2]; sum > 0) {
        const double s = std::sqrt(sum + 1) * 2;
        q = {(m[2][1] - m[1][2]) / s, (m[0][2] - m[2][0]) / s, (m[1][0] - m[0][1]) / s, s / 4};
    } else {
        const size_t i = m[0][0] > m[1][1] && m[0][0] > m[2][2] ? 0 : m[1][1] > m[2][2] ? 1 : 2, j = (i + 1) % 3, k = (i + 2) % 3;
        const double s = std::sqrt(std::max(1 + m[i][i] - m[j][j] - m[k][k], 1e-12)) * 2;
        q[i] = s / 4, q[j] = (m[j][i] + m[i][j]) / s, q[k] = (m[k][i] + m[i][k]) / s, q[3] = (m[k][j] - m[j][k]) / s;
    }
    return q;
}
struct Value {
    char type = 0;
    double number = 0;
    int64_t whole = 0;
    std::string text;            // S and R.
    std::vector<double> numbers; // f and d.
    std::vector<int64_t> wholes; // i, l and b.
};
struct Node {
    std::string name;
    std::vector<Value> values;
    std::vector<Node> below;
    const Node* find(std::string_view n) const {
        auto it = std::ranges::find(below, n, &Node::name);
        return it == below.end() ? nullptr : &*it;
    }
    const std::vector<double>& numbers(std::string_view n) const {
        static const std::vector<double> none;
        auto* f = find(n);
        return f && !f->values.empty() ? f->values[0].numbers : none;
    }
    const std::vector<int64_t>& wholes(std::string_view n) const {
        static const std::vector<int64_t> none;
        auto* f = find(n);
        return f && !f->values.empty() ? f->values[0].wholes : none;
    }
    std::string text(std::string_view n) const {
        auto* f = find(n);
        return f && !f->values.empty() ? f->values[0].text : "";
    }
};
class Reader {
    const std::string& bytes;
    size_t at = 27;
    size_t arrays = 0; // Bytes that packed lists became.
    bool wide = false; // From 7.5 on, places in the file have 64 bits.
    [[noreturn]] static void bad() { throw std::runtime_error("the file is damaged"); }
    template <class T> T take() {
        T v;
        if (bytes.size() - at < sizeof(T))
            bad();
        std::memcpy(&v, bytes.data() + at, sizeof(T)), at += sizeof(T);
        return v;
    }
    std::string take(size_t n) {
        if (bytes.size() - at < n)
            bad();
        return bytes.substr(std::exchange(at, at + n), n);
    }
    template <class T> void list(Value& v) {
        const size_t count = take<uint32_t>(), packed = take<uint32_t>(), size = take<uint32_t>(), all = count * sizeof(T);
        if (packed > 1 || (arrays += all) > size_t(4) << 30)
            bad();
        std::string raw = take(size);
        if (packed) {
            if (all / 1100 > size) // More than Deflate can do.
                bad();
            std::string out(all + 1, '\0');
            mz_ulong got = mz_ulong(out.size());
            if (mz_uncompress(reinterpret_cast<uint8_t*>(out.data()), &got, reinterpret_cast<const uint8_t*>(raw.data()), mz_ulong(raw.size())) != MZ_OK || got != all)
                bad();
            raw = std::move(out);
        } else if (raw.size() != all)
            bad();
        auto fill = [&](auto& to) {
            to.resize(count);
            for (size_t i = 0; i < count; i++) {
                T one;
                std::memcpy(&one, raw.data() + i * sizeof(T), sizeof(T));
                if constexpr (std::is_floating_point_v<T>)
                    if (!std::isfinite(one))
                        bad();
                to[i] = one;
            }
        };
        if constexpr (std::is_floating_point_v<T>)
            fill(v.numbers);
        else
            fill(v.wholes);
    }
    Value value() {
        Value v;
        v.type = take<char>();
        switch (v.type) {
        case 'Y': v.number = double(v.whole = take<int16_t>()); break;
        case 'C':
        case 'B': v.number = double(v.whole = take<uint8_t>()); break;
        case 'I': v.number = double(v.whole = take<int32_t>()); break;
        case 'L': v.number = double(v.whole = take<int64_t>()); break;
        case 'F': v.number = take<float>(); break;
        case 'D': v.number = take<double>(); break;
        case 'S':
        case 'R': v.text = take(size_t(take<uint32_t>())); break;
        case 'f': list<float>(v); break;
        case 'd': list<double>(v); break;
        case 'i': list<int32_t>(v); break;
        case 'l': list<int64_t>(v); break;
        case 'b':
        case 'c': list<uint8_t>(v); break;
        default: bad();
        }
        if (!std::isfinite(v.number))
            bad();
        if (v.type == 'F' || v.type == 'D')
            v.whole = std::abs(v.number) < 1e15 ? int64_t(v.number) : 0;
        return v;
    }
    bool node(Node& out, int depth) { // False at the end of a list.
        if (depth > 32)
            bad();
        auto place = [&] { return wide ? take<uint64_t>() : take<uint32_t>(); };
        const uint64_t end = place(), count = place();
        place();
        out.name = take(size_t(take<uint8_t>()));
        if (!end)
            return false;
        if (end > bytes.size() || end < at || count > bytes.size() - at)
            bad();
        for (uint64_t i = 0; i < count; i++)
            out.values.push_back(value());
        while (at < end) {
            Node one;
            if (!node(one, depth + 1))
                break;
            out.below.push_back(std::move(one));
        }
        if (at != end)
            bad();
        return true;
    }

  public:
    explicit Reader(const std::string& b) : bytes(b) {}
    Node read() {
        if (bytes.size() < 27 || std::memcmp(bytes.data(), "Kaydara FBX Binary  \0\x1a\0", 23)) {
            if (bytes.substr(0, 4096).find("FBXHeaderExtension") != bytes.npos)
                throw std::runtime_error("it is the text form of FBX. Save it as binary FBX");
            throw std::runtime_error("it is not an FBX file");
        }
        uint32_t version;
        std::memcpy(&version, bytes.data() + 23, 4);
        if (version < 7100 || version >= 7800)
            throw std::runtime_error(std::format("it has version {}.{} of FBX. Versions 7.1 to 7.7 can be read", version / 1000, version % 1000 / 100));
        wide = version >= 7500;
        Node all;
        for (Node one; at < bytes.size() && node(one, 0); one = {})
            all.below.push_back(std::move(one));
        return all;
    }
};
struct Curve {
    std::vector<double> times, values;       // Seconds.
    std::vector<std::array<double, 2>> ways; // After each key: how it leaves, and how it comes to the next one. Per second.
    std::vector<int64_t> kinds;
    double at(double t) const {
        if (t <= times.front())
            return values.front();
        if (t >= times.back())
            return values.back();
        const size_t i = size_t(std::ranges::upper_bound(times, t) - times.begin()) - 1;
        const double wide = times[i + 1] - times[i], a = values[i], b = values[i + 1];
        const auto kind = kinds[i];
        if (wide <= 0)
            return b;
        if (kind & 2)
            return kind & 0x100 ? b : a;
        const double u = (t - times[i]) / wide;
        if (!(kind & 8))
            return a + (b - a) * u;
        const double u2 = u * u, u3 = u2 * u; // shortcut: the weight of a handle counts as normal.
        return (2 * u3 - 3 * u2 + 1) * a + (u3 - 2 * u2 + u) * ways[i][0] * wide + (3 * u2 - 2 * u3) * b + (u3 - u2) * ways[i][1] * wide;
    }
};
class Converter {
    struct Thing {
        const Node* node;
        std::string name, kind; // "Mesh", "LimbNode", "Skin"...
    };
    struct Link {
        int64_t other;
        std::string field;
    };
    std::filesystem::path file;
    Node all;
    std::map<int64_t, Thing> things;
    std::map<int64_t, std::vector<Link>> below, above; // By the order in the file.
    std::map<std::string, const Node*> usual;          // The values that the file does not repeat.
    std::array<size_t, 3> axis{0, 1, 2};               // From the axes of the file to X right, Y up and Z ahead.
    V3 sign{1, 1, 1};
    double unit = .01;
    bool mirrored = false;
    std::string bin, nodes, meshes, materials, images, textures, views, accessors, skins, clips;
    size_t accessorCount = 0, viewCount = 0, imageCount = 0, textureCount = 0, materialCount = 0, meshCount = 0, skinCount = 0;
    std::map<int64_t, int> nodeOf, materialOf;
    std::map<int64_t, int> textureOf;
    std::vector<int64_t> order; // Of the nodes.

    static void item(std::string& list, const std::string& one) { list += (list.empty() ? "" : ",") + one; }
    static std::string quoted(const std::string& s) {
        std::string out = "\"";
        for (char c : s)
            out += c == '"' || c == '\\' ? std::string("\\") + c : uint8_t(c) < 32 ? std::format("\\u{:04x}", int(c)) : std::string(1, c);
        return out + "\"";
    }
    size_t view(const void* data, size_t size) {
        item(views, std::format("{{\"buffer\":0,\"byteOffset\":{},\"byteLength\":{}}}", bin.size(), size));
        bin.append(static_cast<const char*>(data), size), bin.resize((bin.size() + 3) / 4 * 4);
        return viewCount++;
    }
    template <class T> size_t list(const std::vector<T>& v, size_t count, const char* type, int part = 5126) {
        item(accessors, std::format("{{\"bufferView\":{},\"componentType\":{},\"count\":{},\"type\":\"{}\"}}", view(v.data(), v.size() * sizeof(T)), part, count, type));
        return accessorCount++;
    }
    const Node* field(const Node& node, const std::string& name) const {
        if (auto* p = node.find("Properties70"))
            for (auto& one : p->below)
                if (one.values.size() > 4 && one.values[0].text == name)
                    return &one;
        if (auto it = usual.find(node.name); it != usual.end())
            for (auto& one : it->second->below)
                if (one.values.size() > 4 && one.values[0].text == name)
                    return &one;
        return nullptr;
    }
    double number(const Node& node, const std::string& name, double other) const {
        auto* f = field(node, name);
        return f ? f->values[4].number : other;
    }
    V3 three(const Node& node, const std::string& name, V3 other) const {
        auto* f = field(node, name);
        return f && f->values.size() > 6 ? V3{f->values[4].number, f->values[5].number, f->values[6].number} : other;
    }
    std::vector<int64_t> parts(int64_t of, std::string_view name, std::string_view kind = {}) const {
        std::vector<int64_t> out;
        if (auto it = below.find(of); it != below.end())
            for (auto& l : it->second)
                if (auto t = things.find(l.other); t != things.end() && t->second.node->name == name && (kind.empty() || t->second.kind == kind))
                    out.push_back(l.other);
        return out;
    }
    V3 placed(const V3& v) const { return {v[axis[0]] * sign[0], v[axis[1]] * sign[1], v[axis[2]] * sign[2]}; }
    M3 placed(const M3& m) const {
        M3 out;
        for (size_t r = 0; r < 3; r++)
            for (size_t c = 0; c < 3; c++)
                out[r][c] = m[axis[r]][axis[c]] * sign[r] * sign[c];
        return out;
    }
    struct Pose {
        V3 move, size;
        std::array<double, 4> turn;
    };
    struct Rest { // What of a model does not change in a clip.
        V3 move, turns, size, before, after, turnOffset, turnPivot, sizeOffset, sizePivot;
        int order;
        bool pivots() const {
            for (auto* v : {&turnPivot, &sizeOffset, &sizePivot})
                if (along(*v, *v) > 0)
                    return true;
            return false;
        }
    };
    Rest restOf(const Node& n) const {
        Rest r;
        const V3 none{};
        r.move = three(n, "Lcl Translation", none), r.turns = three(n, "Lcl Rotation", none), r.size = three(n, "Lcl Scaling", {1, 1, 1});
        const bool active = number(n, "RotationActive", 0) != 0; // Else the file says to ignore these.
        r.before = active ? three(n, "PreRotation", none) : none, r.after = active ? three(n, "PostRotation", none) : none, r.order = active ? int(number(n, "RotationOrder", 0)) : 0;
        r.turnOffset = three(n, "RotationOffset", none), r.turnPivot = three(n, "RotationPivot", none), r.sizeOffset = three(n, "ScalingOffset", none), r.sizePivot = three(n, "ScalingPivot", none);
        return r;
    }
    Pose poseOf(const Rest& r, const V3& move, const V3& turns, const V3& size) const {
        const M3 q = turn(r.before, 0) * turn(turns, r.order) * turnedOver(turn(r.after, 0));
        const V3 t = move + r.turnOffset + r.turnPivot + q * (r.sizeOffset + r.sizePivot - r.turnPivot - scaled(size, r.sizePivot));
        const V3 at = placed(t);
        return {{at[0] * unit, at[1] * unit, at[2] * unit}, {size[axis[0]], size[axis[1]], size[axis[2]]}, quaternion(placed(q))};
    }
    int texture(int64_t id) { // -1: its picture is not there.
        if (auto it = textureOf.find(id); it != textureOf.end())
            return it->second;
        auto& to = textureOf.emplace(id, -1).first->second;
        const auto& node = *things.at(id).node;
        std::string content, path = node.text("RelativeFilename"), whole = node.text("FileName");
        for (auto v : parts(id, "Video")) {
            auto& video = *things.at(v).node;
            content = video.text("Content");
            if (path.empty())
                path = video.text("RelativeFilename");
        }
        if (path.empty())
            path = whole;
        std::ranges::replace(path, '\\', '/'), std::ranges::replace(whole, '\\', '/');
        const auto name = std::filesystem::u8path(path).filename();
        const auto called = name.stem().u8string();
        const std::string stem(called.begin(), called.end());
        if (!content.empty())
            item(images, std::format("{{\"bufferView\":{},\"mimeType\":\"image/png\",\"name\":{}}}", view(content.data(), content.size()), quoted(stem)));
        else {
            const auto folder = file.parent_path();
            auto own = file.stem();
            own += ".fbm";
            std::filesystem::path found;
            if (!name.empty())
                for (auto& p : {folder / std::filesystem::u8path(path), folder / name, folder / "textures" / name, folder / own / name, std::filesystem::u8path(whole)})
                    if (found.empty() && hasFile(p))
                        found = std::filesystem::absolute(p).lexically_normal();
            if (found.empty()) {
                warn("assets", "{}: the picture {} is not there", file.string(), path);
                return to;
            }
            std::string uri;
            for (auto c : found.generic_u8string())
                uri += std::isalnum(uint8_t(c)) || strchr("/._-:", char(c)) ? std::string(1, char(c)) : std::format("%{:02X}", uint8_t(c));
            item(images, std::format("{{\"uri\":\"{}\",\"name\":{}}}", uri, quoted(stem)));
        }
        item(textures, std::format("{{\"source\":{}}}", imageCount++));
        return to = int(textureCount++);
    }
    int material(int64_t id) {
        if (auto it = materialOf.find(id); it != materialOf.end())
            return it->second;
        const auto& m = *things.at(id).node;
        std::map<std::string, int> maps;
        if (auto it = below.find(id); it != below.end())
            for (auto& l : it->second)
                if (auto t = things.find(l.other); t != things.end() && t->second.node->name == "Texture")
                    if (const int n = texture(l.other); n >= 0)
                        maps.emplace(l.field, n);
        auto map = [&](std::initializer_list<const char*> names) {
            for (auto* n : names)
                if (auto it = maps.find(n); it != maps.end())
                    return it->second;
            return -1;
        };
        auto part = [](double v) { return std::clamp(v, 0., 1.); };
        const int color = map({"DiffuseColor", "Maya|baseColor", "3dsMax|Parameters|base_color_map"}), bumps = map({"NormalMap", "Bump"}), glow = map({"EmissiveColor", "EmissiveFactor"});
        const double lit = number(m, "DiffuseFactor", 1), strength = std::max(number(m, "EmissiveFactor", 1), 0.);
        V3 base = three(m, "DiffuseColor", {.8, .8, .8}), shine = three(m, "EmissiveColor", {});
        if (color >= 0) // The picture stands in the place of the color.
            base = {1, 1, 1};
        if (glow >= 0 && along(shine, shine) == 0)
            shine = {1, 1, 1};
        const double most = std::max({shine[0] * strength, shine[1] * strength, shine[2] * strength, 1.});
        std::string text = std::format("{{\"name\":{},\"pbrMetallicRoughness\":{{\"baseColorFactor\":[{},{},{},1],\"metallicFactor\":{},\"roughnessFactor\":{}", quoted(things.at(id).name), part(base[0] * lit), part(base[1] * lit), part(base[2] * lit),
                                       part(number(m, "ReflectionFactor", 0)), part(1 - std::sqrt(std::max(number(m, "Shininess", number(m, "ShininessExponent", 25)), 0.)) / 10)); // As Blender counts it, both ways.
        if (color >= 0)
            text += std::format(",\"baseColorTexture\":{{\"index\":{}}}", color);
        text += "}";
        if (bumps >= 0)
            text += std::format(",\"normalTexture\":{{\"index\":{},\"scale\":{}}}", bumps, std::clamp(number(m, "BumpFactor", 1), 0., 10.));
        if (glow >= 0)
            text += std::format(",\"emissiveTexture\":{{\"index\":{}}}", glow);
        text += std::format(",\"emissiveFactor\":[{},{},{}],\"extensions\":{{\"KHR_materials_emissive_strength\":{{\"emissiveStrength\":{}}}}}", part(shine[0] * strength / most), part(shine[1] * strength / most), part(shine[2] * strength / most), most);
        if (color >= 0 && (map({"TransparentColor", "TransparencyFactor"}) >= 0))
            text += ",\"alphaMode\":\"MASK\"";
        item(materials, text + "}");
        return materialOf[id] = int(materialCount++);
    }
    // The three corners of each triangle, as places in the polygon.
    static void split(const std::vector<V3>& p, std::vector<std::array<size_t, 3>>& out) {
        std::vector<size_t> left(p.size());
        for (size_t i = 0; i < left.size(); i++)
            left[i] = i;
        V3 up{};
        for (size_t i = 0; i < p.size(); i++)
            up = up + across(p[i] - p[0], p[(i + 1) % p.size()] - p[0]);
        while (left.size() > 3) { // Cuts off corners that have nothing else in them.
            size_t best = 1;
            for (size_t i = 0; i < left.size(); i++) {
                const size_t n = left.size(), k = (i + 1) % n; // From the second one: then a plain polygon becomes a fan.
                const auto &a = p[left[(k + n - 1) % n]], &b = p[left[k]], &c = p[left[(k + 1) % n]];
                if (along(across(b - a, c - b), up) <= 0)
                    continue;
                bool free = true;
                for (size_t o = 0; o < n && free; o++) {
                    if (o == k || o == (k + 1) % n || o == (k + n - 1) % n)
                        continue;
                    const auto& q = p[left[o]];
                    free = !(along(across(b - a, q - a), up) > 0 && along(across(c - b, q - b), up) > 0 && along(across(a - c, q - c), up) > 0);
                }
                if (free) {
                    best = k;
                    break;
                }
            }
            const size_t n = left.size();
            out.push_back({left[(best + n - 1) % n], left[best], left[(best + 1) % n]});
            left.erase(left.begin() + std::ptrdiff_t(best));
        }
        out.push_back({left[0], left[1], left[2]});
    }
    struct Layer { // One value for each corner, by one of the four ways to write it.
        const std::vector<double>* values = nullptr;
        const std::vector<int64_t>* order = nullptr;
        char by = 0; // c: corner, p: point, f: polygon, a: all the same.
        size_t wide = 3;
        bool read(size_t corner, size_t point, size_t polygon, double* out) const {
            if (!values)
                return false;
            size_t i = by == 'c' ? corner : by == 'p' ? point : by == 'f' ? polygon : 0;
            if (order) {
                if (i >= order->size() || (*order)[i] < 0)
                    return false;
                i = size_t((*order)[i]);
            }
            if (i >= values->size() / wide)
                return false;
            std::copy_n(values->data() + i * wide, wide, out);
            return true;
        }
    };
    static char wayOf(const Node& n) {
        const auto by = n.text("MappingInformationType");
        return by == "ByPolygonVertex" ? 'c' : by == "ByVertex" || by == "ByVertice" ? 'p' : by == "ByPolygon" ? 'f' : 'a';
    }
    static Layer layer(const Node& geometry, const char* element, const char* values, const char* order, size_t wide) {
        Layer out;
        auto* n = geometry.find(element);
        if (!n || n->numbers(values).empty())
            return out;
        out.values = &n->numbers(values), out.by = wayOf(*n), out.wide = wide;
        if (n->text("ReferenceInformationType") != "Direct" && !n->wholes(order).empty())
            out.order = &n->wholes(order);
        return out;
    }
    // Adds the mesh of a model, and gives what its node says about it.
    std::string mesh(int64_t model, int64_t id) {
        const auto& g = *things.at(id).node;
        const auto &points = g.numbers("Vertices"), none = std::vector<double>{};
        const auto& corners = g.wholes("PolygonVertexIndex");
        const size_t count = points.size() / 3;
        if (points.empty() || corners.empty())
            return "";
        if (corners.size() > 12'000'000)
            throw std::runtime_error("a mesh has too many corners");
        const auto& node = *things.at(model).node;
        const V3 move = three(node, "GeometricTranslation", {}), size = three(node, "GeometricScaling", {1, 1, 1});
        const M3 way = turn(three(node, "GeometricRotation", {}), 0);
        // The bones of each point.
        struct Hold {
            std::array<float, 4> much{};
            std::array<uint16_t, 4> joint{};
        };
        std::vector<Hold> holds;
        std::vector<int> joints;
        std::vector<float> binds;
        auto matrix = [&](const std::vector<double>& m) {
            M3 turns;
            for (size_t r = 0; r < 3; r++)
                for (size_t c = 0; c < 3; c++)
                    turns[r][c] = m[c * 4 + r];
            turns = placed(turns);
            const V3 at = placed(V3{m[12], m[13], m[14]});
            for (size_t c = 0; c < 4; c++)
                for (size_t r = 0; r < 4; r++)
                    binds.push_back(float(r == 3 ? c == 3 : c == 3 ? at[r] * unit : turns[r][c]));
        };
        for (auto skin : parts(id, "Deformer", "Skin"))
            for (auto cluster : parts(skin, "Deformer", "Cluster")) {
                const auto bones = parts(cluster, "Model");
                const auto& c = *things.at(cluster).node;
                const auto &on = c.wholes("Indexes"), nothing = std::vector<int64_t>{};
                const auto &much = c.numbers("Weights"), &bind = c.numbers("Transform");
                if (bones.empty() || !nodeOf.contains(bones[0]) || on.empty())
                    continue;
                if (on.size() != much.size() || bind.size() != 16 || joints.size() >= 65535)
                    throw std::runtime_error("the bones of " + things.at(model).name + " are damaged");
                holds.resize(count);
                const auto joint = uint16_t(joints.size());
                joints.push_back(nodeOf.at(bones[0])), matrix(bind);
                for (size_t i = 0; i < on.size(); i++) {
                    if (on[i] < 0 || size_t(on[i]) >= count)
                        throw std::runtime_error("the bones of " + things.at(model).name + " are damaged");
                    auto& h = holds[size_t(on[i])]; // The four that hold it the most.
                    const auto least = size_t(std::ranges::min_element(h.much) - h.much.begin());
                    if (float(much[i]) > h.much[least])
                        h.much[least] = float(much[i]), h.joint[least] = joint;
                }
            }
        if (!parts(id, "Deformer", "BlendShape").empty())
            warn("assets", "{}: shapes (morph targets) are not read from FBX: {}", file.string(), things.at(model).name);
        if (std::ranges::any_of(holds, [](auto& h) { return h.much == std::array<float, 4>{}; })) { // Those go with the mesh itself.
            const auto joint = uint16_t(joints.size());
            joints.push_back(nodeOf.at(model)), matrix({1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1});
            for (auto& h : holds)
                if (h.much == std::array<float, 4>{})
                    h.much[0] = 1, h.joint[0] = joint;
        }
        const auto normals = layer(g, "LayerElementNormal", "Normals", "NormalsIndex", 3), coords = layer(g, "LayerElementUV", "UV", "UVIndex", 2);
        const auto* slots = g.find("LayerElementMaterial");
        const auto on = parts(model, "Material");
        struct Part {
            std::vector<float> places, normals, coords, much;
            std::vector<uint16_t> joints;
        };
        std::map<size_t, Part> made; // By material.
        std::vector<V3> polygon;
        std::vector<std::array<size_t, 3>> triangles;
        for (size_t first = 0, number = 0, i = 0; i < corners.size(); i++) {
            if (corners[i] >= 0)
                continue;
            const size_t n = i + 1 - first;
            auto point = [&](size_t k) { return size_t(k == i ? ~corners[k] : corners[k]); };
            polygon.clear(), triangles.clear();
            for (size_t k = first; k <= i; k++) {
                if (point(k) >= count)
                    throw std::runtime_error("a corner of " + things.at(model).name + " has no place");
                polygon.push_back({points[point(k) * 3], points[point(k) * 3 + 1], points[point(k) * 3 + 2]});
            }
            if (n >= 3) {
                split(polygon, triangles);
                size_t slot = 0;
                if (slots && !slots->wholes("Materials").empty()) {
                    auto& list = slots->wholes("Materials");
                    const size_t k = wayOf(*slots) == 'f' ? number : 0;
                    slot = k < list.size() && list[k] >= 0 && size_t(list[k]) < std::max<size_t>(on.size(), 1) ? size_t(list[k]) : 0;
                }
                auto& to = made[slot];
                for (auto& t : triangles)
                    for (size_t c = 0; c < 3; c++) {
                        const size_t k = t[mirrored ? 2 - c : c], corner = first + k, p = point(corner);
                        const V3 at = placed(way * scaled(polygon[k], size) + move);
                        for (double v : at)
                            to.places.push_back(float(v * unit));
                        V3 up{};
                        if (normals.values) {
                            normals.read(corner, p, number, up.data());
                            for (size_t a = 0; a < 3; a++)
                                up[a] /= size[a] ? size[a] : 1;
                            up = placed(way * up);
                            const double l = std::sqrt(along(up, up));
                            for (double v : up)
                                to.normals.push_back(float(l > 1e-9 ? v / l : 0));
                        }
                        double uv[2]{};
                        if (coords.values) {
                            coords.read(corner, p, number, uv);
                            to.coords.push_back(float(uv[0])), to.coords.push_back(float(1 - uv[1]));
                        }
                        if (!holds.empty()) {
                            auto& h = holds[p];
                            to.much.insert(to.much.end(), h.much.begin(), h.much.end()), to.joints.insert(to.joints.end(), h.joint.begin(), h.joint.end());
                        }
                    }
            }
            first = i + 1, number++;
        }
        if (std::ranges::all_of(made, [](auto& m) { return m.second.places.empty(); }))
            return "";
        std::string primitives;
        for (auto& [slot, p] : made) {
            if (p.places.empty())
                continue;
            const size_t n = p.places.size() / 3;
            std::string text = std::format("{{\"attributes\":{{\"POSITION\":{}", list(p.places, n, "VEC3"));
            if (!p.normals.empty())
                text += std::format(",\"NORMAL\":{}", list(p.normals, n, "VEC3"));
            if (!p.coords.empty())
                text += std::format(",\"TEXCOORD_0\":{}", list(p.coords, n, "VEC2"));
            if (!p.much.empty())
                text += std::format(",\"WEIGHTS_0\":{},\"JOINTS_0\":{}", list(p.much, n, "VEC4"), list(p.joints, n, "VEC4", 5123));
            text += "}";
            if (slot < on.size())
                text += std::format(",\"material\":{}", material(on[slot]));
            item(primitives, text + "}");
        }
        item(meshes, std::format("{{\"name\":{},\"primitives\":[{}]}}", quoted(things.at(id).name), primitives));
        std::string out = std::format(",\"mesh\":{}", meshCount++);
        if (!joints.empty()) {
            std::string list_;
            for (int j : joints)
                item(list_, std::to_string(j));
            item(skins, std::format("{{\"inverseBindMatrices\":{},\"joints\":[{}]}}", list(binds, joints.size(), "MAT4"), list_));
            out += std::format(",\"skin\":{}", skinCount++);
        }
        return out;
    }
    Curve curve(const Node& n) const {
        Curve out;
        const auto &times = n.wholes("KeyTime"), &kinds = n.wholes("KeyAttrFlags"), &repeats = n.wholes("KeyAttrRefCount");
        const auto &values = n.numbers("KeyValueFloat"), &data = n.numbers("KeyAttrDataFloat");
        if (times.empty() || times.size() != values.size() || !std::ranges::is_sorted(times))
            throw std::runtime_error("the keys of a clip are damaged");
        for (auto t : times)
            out.times.push_back(double(t) / 46186158000.);
        out.values = values;
        for (size_t k = 0; k < repeats.size(); k++)
            for (int64_t i = 0; i < repeats[k] && out.kinds.size() < times.size(); i++)
                out.kinds.push_back(k < kinds.size() ? kinds[k] : 4), out.ways.push_back(k * 4 + 1 < data.size() ? std::array{data[k * 4], data[k * 4 + 1]} : std::array{0., 0.});
        out.kinds.resize(times.size(), 4), out.ways.resize(times.size());
        return out;
    }
    void clip(int64_t stack) {
        struct Moves {
            std::array<std::array<const Curve*, 3>, 3> by{}; // Of the place, the turn and the size.
        };
        std::map<int64_t, Moves> moves; // By model.
        std::map<int64_t, Curve> curves;
        double from = INFINITY, to = -INFINITY;
        const auto layers = parts(stack, "AnimationLayer");
        if (layers.size() > 1)
            warn("assets", "{}: only the lowest layer of clip {} counts", file.string(), things.at(stack).name);
        for (auto id : layers.empty() ? std::vector<int64_t>{} : parts(layers[0], "AnimationCurveNode")) {
            auto& up = above[id];
            auto target = std::ranges::find_if(up, [&](auto& l) { return l.field.starts_with("Lcl ") && nodeOf.contains(l.other); });
            if (target == up.end())
                continue;
            const size_t what = target->field == "Lcl Translation" ? 0 : target->field == "Lcl Rotation" ? 1 : 2;
            for (auto& l : below[id])
                if (auto t = things.find(l.other); t != things.end() && t->second.node->name == "AnimationCurve" && l.field.size() == 3 && l.field[2] >= 'X' && l.field[2] <= 'Z') {
                    auto& c = curves.try_emplace(l.other, curve(*t->second.node)).first->second;
                    moves[target->other].by[what][size_t(l.field[2] - 'X')] = &c;
                    from = std::min(from, c.times.front()), to = std::max(to, c.times.back());
                }
        }
        if (moves.empty())
            return;
        if (to - from > 3600 * 4)
            throw std::runtime_error("a clip is longer than 4 hours");
        std::string channels, samplers;
        size_t count = 0;
        std::map<std::vector<float>, size_t> kept; // Most bones have the same times.
        for (auto& [model, m] : moves) {
            const auto r = restOf(*things.at(model).node);
            std::set<double> times;
            for (auto& of : m.by)
                for (auto* c : of)
                    if (c)
                        times.insert(c->times.begin(), c->times.end());
            std::vector<double> all_;
            for (double t : times) { // Between two keys the angles do not turn on the shortest way, so it gets more keys.
                if (!all_.empty() && t - all_.back() < 1e-6)
                    continue;
                if (!all_.empty())
                    if (const int n = int(std::ceil((t - all_.back()) * 30 - .5)); n > 1)
                        for (double start = all_.back(), k = 1; k < n; k++)
                            all_.push_back(start + (t - start) * k / n);
                all_.push_back(t);
            }
            std::vector<float> places, turns, sizes, at;
            std::array<double, 4> last{0, 0, 0, 1};
            for (double t : all_) {
                auto now = [&](size_t what, V3 v) {
                    for (size_t k = 0; k < 3; k++)
                        if (auto* c = m.by[what][k])
                            v[k] = c->at(t);
                    return v;
                };
                auto p = poseOf(r, now(0, r.move), now(1, r.turns), now(2, r.size));
                if (p.turn[0] * last[0] + p.turn[1] * last[1] + p.turn[2] * last[2] + p.turn[3] * last[3] < 0)
                    for (double& v : p.turn)
                        v = -v;
                last = p.turn, at.push_back(float(t - from));
                for (double v : p.move)
                    places.push_back(float(v));
                for (double v : p.turn)
                    turns.push_back(float(v));
                for (double v : p.size)
                    sizes.push_back(float(v));
            }
            auto it = kept.find(at);
            if (it == kept.end())
                it = kept.emplace(at, list(at, at.size(), "SCALAR")).first;
            auto track = [&](const char* path, const std::vector<float>& v, const char* type) {
                item(samplers, std::format("{{\"input\":{},\"output\":{}}}", it->second, list(v, at.size(), type)));
                item(channels, std::format("{{\"sampler\":{},\"target\":{{\"node\":{},\"path\":\"{}\"}}}}", count++, nodeOf.at(model), path));
            };
            auto has = [&](size_t what) { return std::ranges::any_of(m.by[what], [](auto* c) { return c != nullptr; }); };
            if (has(0) || r.pivots())
                track("translation", places, "VEC3");
            if (has(1))
                track("rotation", turns, "VEC4");
            if (has(2))
                track("scale", sizes, "VEC3");
        }
        auto name = things.at(stack).name;
        if (const auto bar = name.rfind('|'); bar != name.npos && bar + 1 < name.size()) // Blender puts the name of the bones before it.
            name = name.substr(bar + 1);
        if (name == "mixamo.com" || name == "Take 001" || name.empty()) { // The same in every file.
            const auto stem = file.stem().u8string();
            name.assign(stem.begin(), stem.end());
        }
        item(clips, std::format("{{\"name\":{},\"channels\":[{}],\"samplers\":[{}]}}", quoted(name), channels, samplers));
    }

  public:
    Converter(const std::string& bytes, std::filesystem::path path) : file(std::move(path)), all(Reader(bytes).read()) {}
    std::string glb() {
        if (auto* d = all.find("Definitions"))
            for (auto& type : d->below)
                if (type.name == "ObjectType" && !type.values.empty())
                    if (auto* t = type.find("PropertyTemplate"))
                        if (auto* p = t->find("Properties70"))
                            usual[type.values[0].text] = p;
        if (auto* s = all.find("GlobalSettings")) {
            const char* names[]{"CoordAxis", "UpAxis", "FrontAxis"};
            std::array<size_t, 3> read{};
            V3 signs{};
            for (size_t k = 0; k < 3; k++)
                read[k] = size_t(std::clamp(number(*s, names[k], double(k)), 0., 2.)), signs[k] = number(*s, std::string(names[k]) + "Sign", 1) < 0 ? -1 : 1;
            if (read[0] != read[1] && read[1] != read[2] && read[0] != read[2])
                axis = read, sign = signs;
            unit = std::clamp(number(*s, "UnitScaleFactor", 1), 1e-6, 1e6) / 100;
        }
        const bool even = axis[1] == (axis[0] + 1) % 3;
        mirrored = (even ? 1 : -1) * sign[0] * sign[1] * sign[2] < 0;
        if (auto* objects = all.find("Objects"))
            for (auto& o : objects->below)
                if (o.values.size() >= 3) {
                    auto name = o.values[1].text;
                    if (const auto end = name.find('\0'); end != name.npos)
                        name.resize(end);
                    things[o.values[0].whole] = {&o, name, o.values[2].text};
                }
        if (auto* links = all.find("Connections"))
            for (auto& c : links->below)
                if (c.values.size() >= 3) {
                    const auto a = c.values[1].whole, b = c.values[2].whole;
                    const auto how = c.values.size() > 3 ? c.values[3].text : "";
                    below[b].push_back({a, how}), above[a].push_back({b, how});
                }
        // The models, each after the one above it.
        std::map<int64_t, std::vector<int64_t>> children;
        std::set<int64_t> held;
        for (auto& [id, t] : things)
            if (t.node->name == "Model")
                for (auto child : parts(id, "Model"))
                    if (child != id && held.insert(child).second)
                        children[id].push_back(child);
        std::vector<int64_t> tops;
        for (auto id : parts(0, "Model"))
            if (!held.contains(id) && std::ranges::find(tops, id) == tops.end())
                tops.push_back(id);
        for (auto id : tops)
            order.push_back(id);
        for (size_t i = 0; i < order.size(); i++) // A ring of models has no top, so it is never here.
            for (auto child : children[order[i]])
                order.push_back(child);
        if (order.empty())
            throw std::runtime_error("it has no objects");
        for (size_t i = 0; i < order.size(); i++)
            nodeOf[order[i]] = int(i);
        for (auto id : order) {
            const auto& t = things.at(id);
            const auto r = restOf(*t.node);
            const auto p = poseOf(r, r.move, r.turns, r.size);
            std::string text = std::format("{{\"name\":{},\"translation\":[{},{},{}],\"rotation\":[{},{},{},{}],\"scale\":[{},{},{}]", quoted(t.name), p.move[0], p.move[1], p.move[2], p.turn[0], p.turn[1], p.turn[2], p.turn[3], p.size[0], p.size[1], p.size[2]);
            if (auto g = parts(id, "Geometry", "Mesh"); !g.empty())
                text += mesh(id, g[0]);
            std::string list_;
            for (auto child : children[id])
                item(list_, std::to_string(nodeOf.at(child)));
            if (!list_.empty())
                text += ",\"children\":[" + list_ + "]";
            item(nodes, text + "}");
        }
        for (auto& [id, t] : things)
            if (t.node->name == "AnimationStack")
                clip(id);
        std::string json = "{\"asset\":{\"version\":\"2.0\",\"generator\":\"AQUA from FBX\"},\"extensionsUsed\":[\"KHR_materials_emissive_strength\"],\"scene\":0,\"scenes\":[{\"nodes\":[", roots;
        for (auto id : tops)
            item(roots, std::to_string(nodeOf.at(id)));
        json += roots + "]}],\"nodes\":[" + nodes + "]";
        for (auto& [name, list_] : {std::pair{"meshes", &meshes}, {"materials", &materials}, {"textures", &textures}, {"images", &images}, {"bufferViews", &views}, {"accessors", &accessors}, {"skins", &skins}, {"animations", &clips}})
            if (!list_->empty())
                json += std::format(",\"{}\":[{}]", name, *list_);
        if (!bin.empty())
            json += std::format(",\"buffers\":[{{\"byteLength\":{}}}]", bin.size());
        return glbOf(json + "}", bin);
    }
};
} // namespace
std::string glbOf(std::string json, const std::string& bin) {
    json.resize((json.size() + 3) / 4 * 4, ' ');
    if (json.size() + bin.size() > 0xfffffff0u - 28)
        throw std::runtime_error("it is too large");
    std::string out;
    auto put = [&](size_t v) {
        const auto n = uint32_t(v);
        out.append(reinterpret_cast<const char*>(&n), 4);
    };
    out += "glTF", put(2), put(28 + json.size() + bin.size());
    put(json.size()), out += "JSON", out += json;
    put(bin.size()), out.append("BIN\0", 4), out += bin;
    return out;
}
std::string glbFromFbx(const std::string& file) {
    ENGINE_PROFILE("Read FBX");
    try {
        return Converter(readFile(file), std::filesystem::path(file)).glb();
    } catch (const std::exception& e) {
        throw std::runtime_error("Cannot read " + file + ": " + e.what());
    }
}
} // namespace engine
