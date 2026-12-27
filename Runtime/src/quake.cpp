#include <cmath>
#include <engine/flat.hpp>
#include <engine/handshape.hpp>
#include <engine/math.hpp>
#include <format>
#include <numeric>
#include <sstream>
#include "internal.hpp"
// Maps of Quake and of the free editor TrenchBroom: .map. A brush is all that is behind each of its planes.
namespace engine {
namespace {
constexpr float unitsInMeter = 32, close_ = .002f;
struct Side {
    Vec3 normal; // Out of the brush.
    float far_ = 0; // Along the normal, from the middle of the world.
    std::string picture;
    float distance(Vec3 p) const { return dot(p, normal) - far_; }
};
using Brush = std::vector<Side>;
struct Thing {
    std::map<std::string, std::string> values;
    std::vector<Brush> brushes;
    std::string of(const std::string& key) const {
        const auto it = values.find(key);
        return it == values.end() ? std::string() : it->second;
    }
    std::vector<float> numbers(const std::string& key) const {
        std::istringstream in(of(key));
        in.imbue(std::locale::classic());
        std::vector<float> out;
        for (float v; out.size() < 8 && in >> v && std::abs(v) < 1e6f;)
            out.push_back(v);
        return out;
    }
};
// From Hork, ConvexHull::FromPlane and ConvexHull::Clip, MIT, (c) 2017-2025 Alexander Samusev. See Docs/Borrowed-code.md.
std::vector<Vec3> fromPlane(const Side& plane) {
    constexpr float extents = 2048;
    const Vec3 right = unit(cross(plane.normal, std::abs(plane.normal.y) > .7f ? Vec3{1, 0, 0} : Vec3{0, 1, 0})), up = cross(plane.normal, right), p = plane.normal * plane.far_;
    return {p + (up - right) * extents, p - (up + right) * extents, p + (right - up) * extents, p + (up + right) * extents};
}
std::vector<Vec3> clip(const std::vector<Vec3>& points, const Side& plane) { // What is behind it stays.
    constexpr float epsilon = .001f;
    const size_t count = points.size();
    std::vector<float> distances(count + 1);
    std::vector<int> sides(count + 1);
    int front = 0, back = 0;
    for (size_t i = 0; i < count; i++) {
        const float dist = distances[i] = -plane.distance(points[i]);
        sides[i] = dist > epsilon ? 1 : dist < -epsilon ? -1 : 0;
        front += sides[i] > 0, back += sides[i] < 0;
    }
    if (!front)
        return {};
    if (!back)
        return points;
    sides[count] = sides[0], distances[count] = distances[0];
    std::vector<Vec3> out;
    for (size_t i = 0; i < count; i++) {
        const Vec3 p = points[i];
        if (sides[i] >= 0)
            out.push_back(p);
        if (!sides[i] || !sides[i + 1] || sides[i + 1] == sides[i])
            continue;
        out.push_back(p + (points[(i + 1) % count] - p) * (distances[i] / (distances[i] - distances[i + 1])));
    }
    return out;
}
// From Hork, ConvexHullVerticesFromPlanes2, the same license. The faces keep their number, and those without a corner are empty.
HandShape shapeOf(const Brush& brush) {
    HandShape out;
    for (size_t i = 0; i < brush.size(); i++) {
        auto hull = fromPlane(brush[i]);
        for (size_t k = 0; k < brush.size() && !hull.empty(); k++)
            if (k != i)
                hull = clip(hull, brush[k]);
        HandShape::Face face{.part = int(i)};
        for (auto& p : hull) {
            auto t = std::ranges::find_if(out.points, [&](auto& q) { return length(q - p) < close_; });
            if (t == out.points.end())
                t = out.points.insert(t, p);
            const int corner = int(t - out.points.begin());
            if (std::ranges::find(face.corners, corner) == face.corners.end())
                face.corners.push_back(corner);
        }
        if (face.corners.size() > 2)
            out.faces.push_back(std::move(face));
    }
    return out;
}
class Reader {
    std::string_view all;
    size_t at = 0;

  public:
    bool quoted = false;
    explicit Reader(std::string_view text) : all(text) {}
    std::string next() { // Empty at the end.
        while (true) {
            at = std::min(all.find_first_not_of(" \t\r\n", at), all.size());
            if (!all.substr(at).starts_with("//"))
                break;
            at = std::min(all.find('\n', at), all.size());
        }
        quoted = at < all.size() && all[at] == '"';
        const auto from = at + quoted;
        const auto end = std::min(quoted ? all.find('"', from) : all.find_first_of(" \t\r\n", from), all.size());
        at = std::min(end + quoted, all.size());
        return std::string(all.substr(from, end - from));
    }
    std::string need() {
        auto out = next();
        if (out.empty() && !quoted)
            throw std::runtime_error("The file is damaged: it ends too early");
        return out;
    }
    void expect(const char* what) {
        if (const auto got = need(); got != what)
            throw std::runtime_error(std::format("The file is damaged: it needs {} in place of {}", what, got.substr(0, 40)));
    }
    float number() {
        const auto text = need();
        std::istringstream in(text);
        in.imbue(std::locale::classic());
        float v = 0;
        if (!(in >> v) || !(std::abs(v) < 1e6f))
            throw std::runtime_error("The file is damaged: it needs a number in place of " + text.substr(0, 40));
        return v;
    }
    Vec3 place() { // Quake has Z up.
        const float x = number(), y = number(), z = number();
        return Vec3{x, z, y} * (1 / unitsInMeter);
    }
    Brush brush(bool& curved) { // From behind its {.
        Brush out;
        auto token = need();
        while (token != "}") {
            if (token != "(") { // A curved surface, or planes of Doom 3: a name and a block.
                curved = true;
                for (int depth = 1; depth; token = depth ? need() : token)
                    depth += (token == "{") - (token == "}");
                return {};
            }
            Vec3 p[3];
            for (int k = 0; k < 3; k++) {
                if (k)
                    expect("(");
                p[k] = place(), expect(")");
            }
            Side side;
            side.picture = need();
            const Vec3 n = cross(p[2] - p[1], p[0] - p[1]);
            side.normal = unit(n), side.far_ = dot(p[1], side.normal);
            // How the picture lies on it is not used: a HandShape has its own way.
            while ((token = need()) != "(" && token != "}")
                ;
            if (length(n) > 1e-7f && std::ranges::none_of(out, [&](auto& s) { return dot(s.normal, side.normal) > .99999f && std::abs(s.far_ - side.far_) < close_; }))
                out.push_back(std::move(side));
        }
        return out;
    }
};
std::string plainName(const std::string& picture) { // Without folders, in small letters.
    auto out = picture.substr(picture.find_last_of("/\\") + 1);
    std::ranges::transform(out, out.begin(), [](unsigned char c) { return char(std::tolower(c)); });
    return out;
}
bool isTool(const std::string& name) {
    return name == "clip" || name == "playerclip" || name == "skip" || name == "hint" || name == "hintskip" || name == "origin" || name == "trigger" || name == "nodraw" || name == "caulk";
}
} // namespace
TiledMap importQuake(const std::filesystem::path& file) {
    namespace fs = std::filesystem;
    const auto text = readFile(file, true);
    Reader read(text);
    std::vector<Thing> all(1); // The first one is the land. Groups and details of others belong to it.
    int curves = 0, broken = 0;
    for (std::string token; !(token = read.next()).empty();) {
        if (token != "{")
            throw std::runtime_error("This is not a map of Quake or TrenchBroom");
        Thing e;
        while ((token = read.need()) != "}" || read.quoted) {
            if (read.quoted)
                e.values[token] = read.need();
            else if (token == "{") {
                bool curved = false;
                auto brush = read.brush(curved);
                curves += curved;
                if (!curved)
                    e.brushes.push_back(std::move(brush));
            } else
                throw std::runtime_error("The file is damaged: it has an unknown part " + token.substr(0, 40));
        }
        const auto kind = e.of("classname");
        if (kind == "worldspawn" || kind.starts_with("func_group") || kind.starts_with("func_detail"))
            all[0].brushes.insert(all[0].brushes.end(), std::make_move_iterator(e.brushes.begin()), std::make_move_iterator(e.brushes.end()));
        else
            all.push_back(std::move(e));
    }
    TiledMap out;
    std::map<std::string, Material> materials;
    auto material = [&](const std::string& name) -> const Material& {
        const auto [it, made] = materials.try_emplace(name);
        auto& m = it->second;
        if (!made)
            return m;
        m.metallic = 0, m.roughness = 1;
        if (name.find("..") == name.npos && name.find(':') == name.npos)
            for (auto& folder : {file.parent_path(), file.parent_path() / "textures", file.parent_path().parent_path() / "textures"})
                for (auto type : {".png", ".jpg", ".tga"})
                    if (std::error_code ec; m.texture.empty() && !name.empty() && fs::is_regular_file(folder / (name + type), ec))
                        m.texture = (folder / (name + type)).string();
        if (m.texture.empty()) // One color for each name.
            m.color = std::array{0x9a9388u, 0xa8785au, 0x6f7f8cu, 0x7d8a5eu, 0xb8a27au, 0x8a6f86u, 0x5f8a84u, 0xa65f55u}[std::accumulate(name.begin(), name.end(), size_t(0), [](size_t n, char c) { return n * 31 + uint8_t(c); }) % 8];
        return m;
    };
    auto build = [&](const std::string& name, const std::vector<Brush>& brushes, Body body, bool visible) {
        HandShape whole;
        std::vector<std::string> parts;
        auto finish = [&] {
            if (whole.faces.empty())
                return;
            const auto bounds = [&] {
                Vec3 lo = whole.points[0], hi = lo;
                for (auto& p : whole.points)
                    lo = {std::min(lo.x, p.x), std::min(lo.y, p.y), std::min(lo.z, p.z)}, hi = {std::max(hi.x, p.x), std::max(hi.y, p.y), std::max(hi.z, p.z)};
                return (lo + hi) * .5f;
            }();
            for (auto& p : whole.points)
                p = p - bounds;
            const int parent = int(out.objects.size());
            for (size_t part = 0; part < parts.size(); part++) {
                Object o{.name = part ? parts[part].substr(0, 60) : name, .model = "@box", .parent = part ? parent : -1};
                o.material = material(parts[part]), o.visible = visible;
                o.components = {{.type = "HandShape", .values = {{"part", float(part)}}}};
                if (!part)
                    o.transform.position = bounds, o.body = body, o.components[0].values["tile"] = 2, o.components[0].text = whole.text();
                out.objects.push_back(std::move(o));
            }
            whole = {}, parts.clear();
        };
        for (auto& brush : brushes) {
            auto shape = shapeOf(brush);
            if (shape.faces.size() < 4 || !shape.problem().empty()) {
                broken++;
                continue;
            }
            std::set<std::string> added;
            for (auto& f : shape.faces)
                if (std::ranges::find(parts, brush[size_t(f.part)].picture) == parts.end())
                    added.insert(brush[size_t(f.part)].picture);
            if (whole.points.size() + shape.points.size() > HandShape::most || whole.faces.size() + shape.faces.size() > HandShape::most || parts.size() + added.size() > 64)
                finish();
            const int first = int(whole.points.size());
            whole.points.insert(whole.points.end(), shape.points.begin(), shape.points.end());
            for (auto& f : shape.faces) {
                const auto& picture = brush[size_t(f.part)].picture;
                auto it = std::ranges::find(parts, picture);
                if (it == parts.end())
                    it = parts.insert(it, picture);
                f.part = int(it - parts.begin());
                for (int& c : f.corners)
                    c += first;
                whole.faces.push_back(std::move(f));
            }
        }
        finish();
    };
    bool started = false;
    for (auto& e : all) {
        const auto kind = e.of("classname"), own = e.of("targetname");
        const auto name = (&e == &all[0] ? file.stem().string() : !own.empty() ? own : kind.empty() ? "Object" : kind).substr(0, 60);
        if (!e.brushes.empty() && kind.starts_with("trigger")) { // A place that something comes into.
            Vec3 lo{1e9f, 1e9f, 1e9f}, hi = lo * -1.f;
            for (auto& brush : e.brushes)
                for (auto& p : shapeOf(brush).points)
                    lo = {std::min(lo.x, p.x), std::min(lo.y, p.y), std::min(lo.z, p.z)}, hi = {std::max(hi.x, p.x), std::max(hi.y, p.y), std::max(hi.z, p.z)};
            if (lo.x < hi.x && lo.y < hi.y && lo.z < hi.z) {
                Object o{.name = name, .model = "@box", .body = Body::Fixed, .trigger = true};
                o.transform.position = (lo + hi) * .5f, o.transform.scale = hi - lo, o.visible = false;
                out.objects.push_back(std::move(o));
            }
            continue;
        }
        std::vector<Brush> seen, walls; // walls: they stop the player, and nobody sees them.
        for (auto& brush : e.brushes) {
            if (!std::ranges::all_of(brush, [](auto& s) { return isTool(plainName(s.picture)); }))
                seen.push_back(brush);
            else if (!brush.empty() && plainName(brush[0].picture).ends_with("clip"))
                walls.push_back(brush);
        }
        build(name, seen, kind == "func_illusionary" ? Body::None : Body::Fixed, true);
        build(name + " clip", walls, Body::Fixed, false);
        const auto at = e.numbers("origin");
        if (!e.brushes.empty() || at.size() != 3)
            continue;
        Object o{.name = name, .model = ""};
        o.transform.position = Vec3{at[0], at[2], at[1]} * (1 / unitsInMeter);
        const auto angle = e.numbers("angle");
        o.transform.rotation.y = (90 - (angle.empty() || angle[0] < 0 ? 0 : angle[0])) * pi / 180; // From the east against the clock, there.
        if (kind == "info_player_start" && !started)
            o.name = "Player start", o.transform.position.y -= 24 / unitsInMeter, started = true; // At its feet.
        if (kind.starts_with("light")) {
            const auto value = e.numbers("light");
            const float range = std::clamp((value.empty() || value[0] <= 0 ? 300 : value[0]) / unitsInMeter, .1f, 1000.f);
            auto color = e.numbers("_color");
            if (color.size() != 3)
                color = {1, 1, 1};
            if (std::ranges::max(color) > 1)
                for (float& c : color)
                    c /= 255;
            for (float& c : color)
                c = std::clamp(c, 0.f, 1.f);
            o.components = {{.type = "Lamp", .values = {{"range", range}, {"intensity", range * range / 5}, {"red", color[0]}, {"green", color[1]}, {"blue", color[2]}}}}; // Half as far, nearly 1.
        }
        out.objects.push_back(std::move(o));
    }
    if (out.objects.empty())
        throw std::runtime_error("The map is empty");
    if (curves)
        out.left += std::format(". {} curved or Doom 3 surfaces stayed out", curves);
    if (broken)
        out.left += std::format(". {} brushes are damaged and stayed out", broken);
    return out;
}
} // namespace engine
