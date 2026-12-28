#include "internal.hpp"
#include <algorithm>
#include <engine/component.hpp>
#include <engine/flat.hpp>
#include <engine/handshape.hpp>
#include <engine/math.hpp>
#include <list>
#include <mutex>
#include <numeric>
#include <sstream>
namespace engine {
namespace {
Vec3 through(Vec3 p, const Matrix& m) {
    const auto v = bx::mul(bx::Vec3{p.x, p.y, p.z}, m.m);
    return {v.x, v.y, v.z};
}
bool twice(std::vector<int> corners) {
    std::ranges::sort(corners);
    return std::ranges::adjacent_find(corners) != corners.end();
}
void trim(std::vector<int>& loop) { // Takes out the same corner twice in a row, and ways out and back.
    for (bool again = true; again && loop.size() > 1;) {
        again = false;
        for (size_t i = 0; i < loop.size() && loop.size() > 1; i++) {
            const size_t n = loop.size(), next = (i + 1) % n;
            if (loop[i] == loop[next])
                loop.erase(loop.begin() + ptrdiff_t(next)), again = true;
            else if (n > 2 && loop[i] == loop[(i + 2) % n])
                loop.erase(loop.begin() + ptrdiff_t(next)), again = true;
        }
    }
}
size_t before(size_t i, size_t n) { return (i + n - 1) % n; }
} // namespace
std::map<HandShape::Edge, std::pair<int, int>> HandShape::sides() const {
    std::map<Edge, std::pair<int, int>> out;
    for (size_t f = 0; f < faces.size(); f++)
        for (size_t i = 0, n = faces[f].corners.size(); i < n; i++)
            out[{faces[f].corners[i], faces[f].corners[(i + 1) % n]}] = {int(f), int(i)};
    return out;
}
std::string HandShape::problem() const {
    if (points.size() > most || faces.size() > most)
        return std::format("A shape by hand can have {} corners and faces at most", most);
    std::set<Edge> seen;
    std::vector<char> used(points.size());
    for (auto& f : faces) {
        const size_t n = f.corners.size();
        if (n < 3 || f.part < 0 || f.part > 63)
            return "A face needs three corners";
        for (int c : f.corners)
            if (c < 0 || size_t(c) >= points.size())
                return "A face has a corner that is not there";
            else
                used[size_t(c)] = 1;
        if (twice(f.corners))
            return "A face would touch itself";
        for (size_t i = 0; i < n; i++)
            if (!seen.insert({f.corners[i], f.corners[(i + 1) % n]}).second)
                return "More than two faces would meet at one edge";
    }
    if (std::ranges::count(used, 0))
        return "A corner has no face";
    for (auto& p : points)
        if (!(std::max({std::abs(p.x), std::abs(p.y), std::abs(p.z)}) <= 1e5f))
            return "A corner is too far away";
    return {};
}
template <typename Change> void HandShape::change(Change tool) {
    auto next = *this;
    tool(next);
    next.clean();
    if (next.faces.empty())
        throw std::runtime_error("Nothing would be left of the shape");
    if (const auto what = next.problem(); !what.empty())
        throw std::runtime_error("This does not fit here. " + what);
    *this = std::move(next);
}
void HandShape::clean() { // Corners without a face go.
    std::vector<int> to(points.size(), -1);
    for (auto& f : faces)
        for (int c : f.corners)
            to[size_t(c)] = 0;
    int count = 0;
    for (size_t i = 0; i < points.size(); i++)
        if (to[i] == 0)
            points[size_t(count)] = points[i], to[i] = count++;
    points.resize(size_t(count));
    for (auto& f : faces)
        for (int& c : f.corners)
            c = to[size_t(c)];
}
bool HandShape::closed() const {
    const auto all = sides();
    return std::ranges::all_of(all, [&](auto& s) { return all.contains({s.first.second, s.first.first}); });
}
std::set<HandShape::Edge> HandShape::edges() const {
    std::set<Edge> out;
    for (auto& f : faces)
        for (size_t i = 0, n = f.corners.size(); i < n; i++)
            out.insert(edge(f.corners[i], f.corners[(i + 1) % n]));
    return out;
}
std::set<int> HandShape::cornersOf(const std::set<int>& of) const {
    std::set<int> out;
    for (int f : of)
        out.insert(faces.at(size_t(f)).corners.begin(), faces.at(size_t(f)).corners.end());
    return out;
}
Vec3 HandShape::normal(size_t face) const {
    auto& c = faces.at(face).corners;
    Vec3 sum{};
    for (size_t i = 1; i + 1 < c.size(); i++)
        sum += cross(points[size_t(c[i])] - points[size_t(c[0])], points[size_t(c[i + 1])] - points[size_t(c[0])]);
    return unit(sum, {0, 1, 0});
}
float HandShape::volume() const {
    float sum = 0;
    for (auto& f : faces)
        for (size_t i = 1; i + 1 < f.corners.size(); i++)
            sum += dot(points[size_t(f.corners[0])], cross(points[size_t(f.corners[i])], points[size_t(f.corners[i + 1])])) / 6;
    return sum;
}
std::vector<std::array<int, 3>> HandShape::triangles(size_t face) const {
    auto left = faces.at(face).corners;
    const Vec3 up = normal(face);
    std::vector<std::array<int, 3>> out;
    auto at = [&](size_t i) { return points[size_t(left[i % left.size()])]; };
    while (left.size() > 3) { // The roundest corner that can go, so that corners on a straight side do not get lost.
        size_t best = 0;
        float score = -INFINITY;
        const size_t n = left.size();
        for (size_t i = 0; i < n; i++) {
            const Vec3 a = at(i + n - 1), b = at(i), c = at(i + 1);
            const float area = dot(cross(b - a, c - a), up);
            float now = area / std::max({dot(b - a, b - a), dot(c - b, c - b), dot(a - c, a - c), 1e-12f});
            for (size_t k = i + 2; k < i + n - 1 && now > 0; k++) {
                const Vec3 p = at(k);
                if (dot(cross(b - a, p - a), up) >= 0 && dot(cross(c - b, p - b), up) >= 0 && dot(cross(a - c, p - c), up) > 0)
                    now -= 100;
            }
            if (now > score)
                score = now, best = i;
        }
        out.push_back({left[before(best, n)], left[best], left[(best + 1) % n]});
        left.erase(left.begin() + ptrdiff_t(best));
    }
    out.push_back({left[0], left[1], left[2]});
    return out;
}
std::vector<LitVertex> HandShape::mesh(int part, const Matrix& pose, float tile) const {
    auto world = *this;
    Matrix rigid = pose;
    float size[3];
    for (int k = 0; k < 3; k++) {
        size[k] = std::max(length(Vec3{pose.m[4 * k], pose.m[4 * k + 1], pose.m[4 * k + 2]}), 1e-6f);
        for (int r = 0; r < 3; r++)
            rigid.m[4 * k + r] /= size[k];
    }
    for (auto& p : world.points)
        p = {p.x * size[0], p.y * size[1], p.z * size[2]};
    std::vector<Vec3> flat_(faces.size()), soft(points.size());
    for (size_t f = 0; f < faces.size(); f++) {
        flat_[f] = world.normal(f);
        if (faces[f].smooth) // By the angle at the corner, so that it does not matter how the faces are cut.
            for (size_t i = 0, n = faces[f].corners.size(); i < n; i++) {
                const Vec3 at = world.points[size_t(faces[f].corners[i])], a = unit(world.points[size_t(faces[f].corners[before(i, n)])] - at), b = unit(world.points[size_t(faces[f].corners[(i + 1) % n])] - at);
                soft[size_t(faces[f].corners[i])] += flat_[f] * std::acos(std::clamp(dot(a, b), -1.f, 1.f));
            }
    }
    const Vec3 zero = through({}, rigid);
    std::vector<LitVertex> out;
    for (size_t f = 0; f < faces.size(); f++) {
        if (part >= 0 && faces[f].part != part)
            continue;
        const Vec3 n = flat_[f], side = std::abs(n.y) > .99f ? Vec3{1, 0, 0} : unit(cross(n, {0, 1, 0})), down = cross(n, side);
        for (auto& t : world.triangles(f))
            for (int c : t) {
                const Vec3 p = world.points[size_t(c)];
                LitVertex v{};
                v.pos = through(p, rigid), v.normal = through(faces[f].smooth ? unit(soft[size_t(c)], n) : n, rigid) - zero;
                v.u = dot(p, side) / tile, v.v = dot(p, down) / tile; // Along the face, so that nothing is stretched.
                out.push_back(v);
            }
    }
    if (!out.empty())
        computeTangents(out);
    return out;
}
HandShape HandShape::scaled(Vec3 by) const {
    auto out = *this;
    for (auto& p : out.points)
        p = {p.x * by.x, p.y * by.y, p.z * by.z};
    return out;
}
// --- Text
std::string HandShape::text() const {
    std::string out;
    for (auto& p : points)
        out += std::format("p {} {} {} ", p.x, p.y, p.z);
    for (auto& f : faces) {
        out += std::format("f {} {} {} ", f.part, int(f.smooth), f.corners.size());
        for (int c : f.corners)
            out += std::format("{} ", c);
    }
    if (!out.empty())
        out.pop_back();
    return out;
}
HandShape HandShape::read(const std::string& text) {
    HandShape out;
    std::istringstream in(text);
    in.imbue(std::locale::classic());
    for (std::string what; in >> what;) {
        if (what == "p" && out.points.size() <= most) {
            Vec3 p;
            if (in >> p.x >> p.y >> p.z) {
                out.points.push_back(p);
                continue;
            }
        } else if (what == "f" && out.faces.size() <= most) {
            Face f;
            int smooth = 0;
            size_t n = 0;
            if (in >> f.part >> smooth >> n && n >= 3 && n <= 1000) {
                f.smooth = smooth != 0, f.corners.resize(n);
                for (int& c : f.corners)
                    in >> c;
                if (in) {
                    out.faces.push_back(std::move(f));
                    continue;
                }
            }
        }
        throw std::runtime_error("The shape by hand is damaged");
    }
    if (const auto what = out.problem(); !what.empty())
        throw std::runtime_error("The shape by hand is damaged. " + what);
    return out;
}
HandShape HandShape::from(const std::vector<LitVertex>& mesh) {
    if (mesh.size() > 3 * 5000)
        throw std::runtime_error("A model with more than 5,000 triangles cannot be changed by hand");
    HandShape out;
    std::map<std::array<int, 3>, int> known;
    float size = 0;
    for (auto& v : mesh)
        size = std::max({size, std::abs(v.pos.x), std::abs(v.pos.y), std::abs(v.pos.z)});
    const float grid = std::max(size, 1e-3f) * 1e-5f;
    std::vector<Vec3> up;
    for (size_t i = 0; i + 2 < mesh.size(); i += 3) {
        std::array<int, 3> t;
        for (size_t k = 0; k < 3; k++) {
            const Vec3 p = mesh[i + k].pos;
            const std::array key{int(std::lround(p.x / grid)), int(std::lround(p.y / grid)), int(std::lround(p.z / grid))};
            auto [it, fresh] = known.try_emplace(key, int(out.points.size()));
            if (fresh)
                out.points.push_back(p);
            t[k] = it->second;
        }
        const Vec3 a = out.points[size_t(t[0])], n = cross(out.points[size_t(t[1])] - a, out.points[size_t(t[2])] - a);
        if (t[0] == t[1] || t[1] == t[2] || t[0] == t[2] || !(length(n) > grid * grid))
            continue;
        if (dot(n, mesh[i].normal + mesh[i + 1].normal + mesh[i + 2].normal) < 0)
            std::swap(t[1], t[2]);
        out.faces.push_back({{t[0], t[1], t[2]}});
        out.faces.back().smooth = length(mesh[i].normal - mesh[i + 1].normal) + length(mesh[i].normal - mesh[i + 2].normal) > 1e-3f;
        up.push_back(out.normal(out.faces.size() - 1));
    }
    out.clean();
    if (out.faces.empty())
        throw std::runtime_error("There is no shape to change by hand");
    if (!out.problem().empty())
        throw std::runtime_error("This model cannot be changed by hand. " + out.problem());
    // Triangles beside each other in one plane.
    const auto sides = out.sides();
    std::vector<int> of(out.faces.size(), -1);
    std::vector<Face> merged;
    for (size_t f = 0; f < of.size(); f++) {
        if (of[f] >= 0)
            continue;
        std::vector<int> all{int(f)};
        const int id = of[f] = int(f);
        for (size_t i = 0; i < all.size(); i++)
            for (size_t k = 0; k < 3; k++) {
                auto& c = out.faces[size_t(all[i])].corners;
                auto beside = sides.find({c[(k + 1) % 3], c[k]});
                if (beside == sides.end())
                    continue;
                const auto g = size_t(beside->second.first);
                if (of[g] < 0 && dot(up[f], up[g]) > .99999f && out.faces[g].smooth == out.faces[f].smooth)
                    of[g] = id, all.push_back(int(g));
            }
        std::map<int, int> next; // Its rim.
        bool simple = true;
        size_t count = 0;
        for (int g : all)
            for (size_t k = 0; k < 3; k++) {
                auto& c = out.faces[size_t(g)].corners;
                auto beside = sides.find({c[(k + 1) % 3], c[k]});
                if (beside == sides.end() || of[size_t(beside->second.first)] != id)
                    simple &= next.try_emplace(c[k], c[(k + 1) % 3]).second, count++;
            }
        Face face{.smooth = out.faces[f].smooth};
        for (int at = next.empty() ? -1 : next.begin()->first; simple && at >= 0 && face.corners.size() < count;) {
            face.corners.push_back(at);
            const auto it = next.find(at);
            at = it == next.end() || it->second == next.begin()->first ? -1 : it->second;
        }
        if (simple && face.corners.size() == count && count >= 3)
            merged.push_back(std::move(face));
        else // It has a hole.
            for (int g : all)
                merged.push_back(out.faces[size_t(g)]);
    }
    auto whole = out;
    whole.faces = std::move(merged), whole.clean();
    return whole.problem().empty() ? whole : out;
}
int HandShape::part(const Object& o) {
    auto* c = o.components.empty() ? nullptr : findComponent(o, "HandShape");
    return c ? int(valueOf(*c, "part", 0)) : 0;
}
std::shared_ptr<const HandShape> HandShape::of(const Object& o) {
    auto* c = findComponent(o, "HandShape");
    const auto& key = c->text.empty() ? o.model : c->text;
    static std::mutex door;
    static std::list<std::pair<std::string, std::shared_ptr<const HandShape>>> kept;
    {
        std::lock_guard lock(door);
        for (auto it = kept.begin(); it != kept.end(); ++it)
            if (it->first == key) {
                kept.splice(kept.begin(), kept, it);
                return it->second;
            }
    }
    auto made = std::make_shared<const HandShape>(c->text.empty() ? from(readModel(o.model)) : read(c->text));
    if (!c->text.empty() || o.model.starts_with("@")) { // A file can change.
        std::lock_guard lock(door);
        kept.emplace_front(key, made);
        if (kept.size() > 64)
            kept.pop_back();
    }
    return made;
}
// --- Tools
void HandShape::move(const std::set<int>& which, const Matrix& by) {
    change([&](HandShape& s) {
        for (int p : which)
            s.points.at(size_t(p)) = through(s.points.at(size_t(p)), by);
    });
}
std::vector<HandShape::Fan> HandShape::fans(int point) const {
    const auto all = sides(); // shortcut: made for each corner. Keep it over a tool when shapes have thousands of faces.
    std::set<std::pair<int, int>> left;
    for (size_t f = 0; f < faces.size(); f++)
        for (size_t i = 0; i < faces[f].corners.size(); i++)
            if (faces[f].corners[i] == point)
                left.insert({int(f), int(i)});
    std::vector<Fan> out;
    auto corner = [&](std::pair<int, int> at, int step) {
        auto& c = faces[size_t(at.first)].corners;
        return c[(size_t(at.second) + c.size() + size_t(step)) % c.size()];
    };
    while (!left.empty()) {
        Fan fan;
        auto start = *left.begin();
        for (auto at = start;;) { // Back to a rim, if there is one: across the edge that goes out.
            const auto it = all.find({corner(at, 1), point});
            if (it == all.end()) {
                start = at;
                break;
            }
            at = {it->second.first, int((size_t(it->second.second) + 1) % faces[size_t(it->second.first)].corners.size())};
            if (at == start) {
                fan.closed = true;
                break;
            }
        }
        for (auto at = start; left.erase(at);) {
            fan.at.push_back(at);
            const auto it = all.find({point, corner(at, -1)});
            if (it == all.end())
                break;
            at = it->second;
        }
        out.push_back(std::move(fan));
    }
    return out;
}
std::map<std::pair<int, int>, int> HandShape::detach(const std::set<int>& which) {
    if (which.empty())
        throw std::runtime_error("Choose a face first");
    const auto all = sides();
    std::map<std::pair<int, int>, int> fresh; // Corner and face: the new corner.
    for (int p : cornersOf(which))
        for (auto& fan : fans(p)) { // Chosen faces that are beside each other here share a new corner.
            const size_t n = fan.at.size();
            auto in = [&](size_t i) { return which.contains(fan.at[i % n].first); };
            size_t start = 0;
            if (fan.closed)
                while (start < n && in(start + n - 1))
                    start++;
            for (size_t i = start % n, k = 0; k < n; k++, i = (i + 1) % n)
                if (in(i)) {
                    if (!(k > 0 && in(i + n - 1)))
                        points.push_back(points[size_t(p)]);
                    fresh[{p, fan.at[i].first}] = int(points.size()) - 1;
                }
        }
    std::vector<Face> around;
    for (int f : which) {
        auto& c = faces[size_t(f)].corners;
        for (size_t i = 0, n = c.size(); i < n; i++) {
            const int a = c[i], b = c[(i + 1) % n];
            const auto beside = all.find({b, a});
            if (beside == all.end() || !which.contains(beside->second.first))
                around.push_back({{a, b, fresh.at({b, f}), fresh.at({a, f})}, faces[size_t(f)].part});
        }
    }
    for (int f : which)
        for (int& c : faces[size_t(f)].corners)
            c = fresh.at({c, f});
    faces.insert(faces.end(), around.begin(), around.end());
    return fresh;
}
void HandShape::pullOut(const std::set<int>& which, float far_) {
    change([&](HandShape& s) {
        std::map<int, std::vector<Vec3>> ways;
        const auto fresh = s.detach(which);
        for (auto& [from, to] : fresh)
            ways[to].push_back(s.normal(size_t(from.second)));
        for (auto& [p, normals] : ways) {
            Vec3 sum{};
            for (auto n : normals)
                sum += n;
            sum = unit(sum, normals[0]);
            float lean = 0; // So that the faces go as far as they should, also around a bend.
            for (auto n : normals)
                lean += dot(sum, n) / float(normals.size());
            s.points[size_t(p)] += sum * (far_ / std::max(lean, .2f));
        }
    });
}
void HandShape::inset(const std::set<int>& which, float width) {
    if (!(width > 0))
        throw std::runtime_error("An inset needs a width over 0");
    change([&](HandShape& s) {
        const auto old = *this;
        const auto all = old.sides();
        const auto fresh = s.detach(which);
        std::map<int, Vec3> ways, rims; // Where a new corner goes for each meter. rims: the first direction inward.
        std::vector<std::array<int, 2>> rim;
        for (int f : which) {
            auto& c = old.faces[size_t(f)].corners;
            for (size_t i = 0, n = c.size(); i < n; i++) {
                const int a = c[i], b = c[(i + 1) % n];
                const auto beside = all.find({b, a});
                if (beside != all.end() && which.contains(beside->second.first))
                    continue;
                const Vec3 in = unit(cross(old.normal(size_t(f)), old.points[size_t(b)] - old.points[size_t(a)]), {});
                const int x = fresh.at({a, f}), y = fresh.at({b, f});
                rim.push_back({x, y});
                for (int p : {x, y})
                    if (auto [it, first] = rims.try_emplace(p, in); first)
                        ways[p] = in;
                    else
                        ways[p] = (it->second + in) * (1 / std::max(1 + dot(it->second, in), .1f));
            }
        }
        float most_ = width; // No side gets shorter than a twentieth of what it was.
        for (auto [a, b] : rim) {
            const Vec3 way = s.points[size_t(b)] - s.points[size_t(a)];
            const float far_ = length(way), closer = -dot(ways[b] - ways[a], unit(way));
            if (closer > 1e-4f)
                most_ = std::min(most_, .95f * far_ / closer);
        }
        for (auto& [p, way] : ways)
            s.points[size_t(p)] += way * most_;
    });
}
void HandShape::bevel(const std::set<Edge>& which, float width) {
    if (which.empty())
        throw std::runtime_error("Choose an edge first");
    if (!(width > 0))
        throw std::runtime_error("A bevel needs a width over 0");
    change([&](HandShape& s) {
        const auto all = sides();
        std::set<int> touched;
        for (auto& e : which) {
            if (!all.contains(e) || !all.contains({e.second, e.first}))
                throw std::runtime_error("Only an edge between two faces can have a bevel");
            touched.insert(e.first), touched.insert(e.second);
        }
        for (auto& [e, at] : all)
            if (touched.contains(e.first) || touched.contains(e.second))
                width = std::min(width, .45f * length(points[size_t(e.first)] - points[size_t(e.second)]));
        // Each face gets new corners in place of a touched one, and those of one fan make a face when there are three.
        std::map<std::pair<int, int>, std::vector<int>> instead; // By face and place in it, in the order of the face.
        std::vector<Face> caps;
        for (int p : touched)
            for (auto& fan : fans(p)) {
                const size_t n = fan.at.size();
                const Vec3 here = points[size_t(p)];
                auto corner = [&](size_t i, int step) {
                    auto& c = faces[size_t(fan.at[i % n].first)].corners;
                    return c[(size_t(fan.at[i % n].second) + c.size() + size_t(step)) % c.size()];
                };
                // Edge i goes out of face i of the fan, and edge i + 1 comes into it.
                const size_t count = fan.closed ? n : n + 1;
                auto end = [&](size_t i) { return i < n ? corner(i, 1) : corner(n - 1, -1); };
                std::vector<char> cut(count);
                for (size_t i = 0; i < count; i++)
                    cut[i] = which.contains(edge(p, end(i)));
                if (std::ranges::count(cut, 1) == 0)
                    continue;
                auto isCut = [&](size_t i) { return cut[i % count] != 0; };
                auto put = [&](Vec3 at) { return s.points.push_back(at), int(s.points.size()) - 1; };
                std::vector<int> onEdge(count, -1), own(n, -1), ring;
                for (size_t i = 0; i < count; i++) {
                    if (!cut[i]) {
                        const Vec3 way = unit(points[size_t(end(i))] - here);
                        float slide = 0, near_ = 0; // As far from the beveled edges beside it as the width.
                        for (size_t k : {i + count - 1, i + 1})
                            if ((fan.closed || (i > 0 && k == i + count - 1) || (k == i + 1 && k < count)) && isCut(k))
                                slide += width / std::max(length(cross(way, unit(points[size_t(end(k % count))] - here))), .45f), near_++;
                        ring.push_back(onEdge[i] = put(here + way * (near_ > 0 ? std::min(slide / near_, 2 * width) : width)));
                    }
                    if (i < n && isCut(i) && isCut(i + 1) && (fan.closed || i + 1 < count)) {
                        const Vec3 a = unit(points[size_t(end(i))] - here), b = unit(points[size_t(end((i + 1) % count))] - here), up = normal(size_t(fan.at[i].first));
                        const Vec3 in = unit(cross(up, a)); // Into the face from the edge that goes out.
                        const float sine = dot(cross(a, b), up), cosine = dot(a, b);
                        Vec3 way = in + a * (std::abs(sine) > .1f ? (1 + cosine) / sine : 0); // On both lines that lie inside by the width.
                        if (length(way) > 3)
                            way = unit(way) * 3.f;
                        ring.push_back(own[i] = put(here + way * width));
                    }
                }
                for (size_t i = 0; i < n; i++) {
                    auto& to = instead[fan.at[i]];
                    const size_t out = i, in = (i + 1) % count;
                    if (own[i] >= 0)
                        to = {own[i]};
                    else {
                        if (onEdge[in] >= 0)
                            to.push_back(onEdge[in]);
                        if (onEdge[out] >= 0)
                            to.push_back(onEdge[out]);
                    }
                }
                if (ring.size() >= 3)
                    caps.push_back({ring, faces[size_t(fan.at[0].first)].part});
            }
        auto at = [&](std::pair<int, int> where, bool last) { // The new corner of a face at the edge that goes out of the place (last), or comes in.
            auto it = instead.find(where);
            return it == instead.end() ? faces[size_t(where.first)].corners[size_t(where.second)] : last ? it->second.back() : it->second.front();
        };
        for (auto& e : which) {
            const auto one = all.at(e), other = all.at({e.second, e.first});
            auto next = [&](std::pair<int, int> w) { return std::pair{w.first, int((size_t(w.second) + 1) % faces[size_t(w.first)].corners.size())}; };
            Face face{{at(next(one), false), at(one, true), at(next(other), false), at(other, true)}, faces[size_t(one.first)].part};
            trim(face.corners);
            if (face.corners.size() >= 3)
                caps.push_back(std::move(face));
        }
        for (size_t f = 0; f < faces.size(); f++) {
            std::vector<int> corners;
            for (size_t i = 0; i < faces[f].corners.size(); i++)
                if (auto it = instead.find({int(f), int(i)}); it != instead.end())
                    corners.insert(corners.end(), it->second.begin(), it->second.end());
                else
                    corners.push_back(faces[f].corners[i]);
            s.faces[f].corners = std::move(corners);
        }
        s.faces.insert(s.faces.end(), caps.begin(), caps.end());
    });
}
std::set<HandShape::Edge> HandShape::cutRing(Edge start, float part) {
    std::set<Edge> made;
    if (!(part > 0 && part < 1))
        throw std::runtime_error("A ring is cut between 0 and 1 of the edge");
    change([&](HandShape& s) {
        const auto all = sides();
        if (!all.contains(start) && !all.contains({start.second, start.first}))
            throw std::runtime_error("Choose an edge first");
        std::map<Edge, int> middles;
        auto middle = [&](Edge e) {
            auto [it, fresh] = middles.try_emplace(edge(e.first, e.second), int(s.points.size()));
            if (fresh)
                s.points.push_back(mix(points[size_t(e.first)], points[size_t(e.second)], part));
        };
        std::vector<std::tuple<int, Edge, Edge>> crossed;
        std::set<int> seen;
        middle(start);
        for (Edge way : {start, Edge{start.second, start.first}}) { // To both sides.
            for (Edge now = way;;) {
                const auto it = all.find(now);
                if (it == all.end() || faces[size_t(it->second.first)].corners.size() != 4 || !seen.insert(it->second.first).second)
                    break;
                auto& c = faces[size_t(it->second.first)].corners;
                const auto i = size_t(it->second.second);
                const Edge far_{c[(i + 3) % 4], c[(i + 2) % 4]}; // Beside now, in the same direction.
                middle(way == start ? far_ : Edge{far_.second, far_.first});
                crossed.emplace_back(it->second.first, edge(now.first, now.second), edge(far_.first, far_.second));
                now = far_;
            }
        }
        if (crossed.empty())
            throw std::runtime_error("A ring goes across faces with four corners. There is none at this edge");
        for (auto& f : s.faces) {
            std::vector<int> corners;
            for (size_t i = 0, n = f.corners.size(); i < n; i++) {
                corners.push_back(f.corners[i]);
                if (auto it = middles.find(edge(f.corners[i], f.corners[(i + 1) % n])); it != middles.end())
                    corners.push_back(it->second);
            }
            f.corners = std::move(corners);
        }
        for (auto& [f, one, other] : crossed) {
            auto& c = s.faces[size_t(f)].corners;
            std::ranges::rotate(c, std::ranges::find(c, middles.at(one)));
            const auto end = std::ranges::find(c, middles.at(other));
            Face second = s.faces[size_t(f)];
            second.corners.assign(end, c.end()), second.corners.push_back(c.front());
            made.insert(edge(c.front(), *end));
            c.erase(end + 1, c.end());
            s.faces.push_back(std::move(second));
        }
    });
    return made; // Nothing lost its faces, so the numbers of the corners are the same.
}
// From Radium Engine, CatmullClarkSubdivider::subdivide, compute_midpoint and update_vertex, Apache License 2.0, (c) the Radium-Engine
// contributors. Changed: faces with corners in place of half edges, no OpenMP, no list of operations, and sharp edges, which follow
// the rule for the rim of a hole. See Docs/Borrowed-code.md.
void HandShape::subdivide(float sharp) {
    change([&](HandShape& s) {
        const auto old = s;
        const auto sides = old.sides();
        const size_t count = old.points.size();
        std::map<Edge, float> bends; // Degrees. Only of edges between two faces.
        for (auto& [e, one] : sides)
            if (const auto other = sides.find({e.second, e.first}); other != sides.end())
                bends[edge(e.first, e.second)] = std::acos(std::clamp(dot(old.normal(size_t(one.first)), old.normal(size_t(other->second.first))), -1.f, 1.f)) * 180 / pi;
        auto inner = [&](Edge e) { const auto it = bends.find(e); return it != bends.end() && it->second <= sharp; };
        // Compute face centroid
        std::vector<int> middles;
        for (auto& f : old.faces) {
            Vec3 centroid{};
            for (int c : f.corners)
                centroid += old.points[size_t(c)];
            middles.push_back(int(s.points.size()));
            s.points.push_back(centroid * (1 / float(f.corners.size())));
        }
        // Compute position for new (edge-) vertices
        std::map<Edge, int> halves;
        for (auto& e : old.edges()) {
            Vec3 pos = old.points[size_t(e.first)] + old.points[size_t(e.second)];
            // boundary edge: just average vertex positions
            // this yields the [1/2 1/2] mask
            if (!inner(e))
                pos = pos * .5f;
            else { // inner edge: add neighbouring Vertices to sum
                pos += s.points[size_t(middles[size_t(sides.at({e.first, e.second}).first)])];
                pos += s.points[size_t(middles[size_t(sides.at({e.second, e.first}).first)])];
                pos = pos * .25f;
            }
            halves[e] = int(s.points.size());
            s.points.push_back(pos);
        }
        // compute new positions for old vertices
        std::vector<Vec3> ends(count), rims(count), centers(count);
        std::vector<int> valences(count), open(count);
        for (auto& [e, half] : halves)
            for (auto [vh, other] : {e, Edge{e.second, e.first}}) {
                ends[size_t(vh)] += old.points[size_t(other)], valences[size_t(vh)]++;
                if (!inner(e))
                    rims[size_t(vh)] += s.points[size_t(half)], open[size_t(vh)]++;
            }
        for (size_t f = 0; f < old.faces.size(); f++)
            for (int c : old.faces[f].corners)
                centers[size_t(c)] += s.points[size_t(middles[f])];
        for (size_t vh = 0; vh < count; vh++) {
            if (open[vh] > 2 && sharp < 180) // Three sharp edges meet in a corner that stays where it is.
                continue;
            if (open[vh] > 1) {
                s.points[vh] = (old.points[vh] + rims[vh]) * (1 / float(1 + open[vh]));
                continue;
            }
            /* For each (non boundary) vertex V, introduce a new vertex whose
               position is F/n + 2E/n + (n-3)V/n where F is the average of
               the new face vertices of all faces adjacent to the old vertex
               V, E is the average of the midpoints of all edges incident
               on the old vertex V, and n is the number of edges incident on
               the vertex.
           */
            const float valence = float(valences[vh]), inv_v2 = 1 / (valence * valence);
            s.points[vh] = ends[vh] * inv_v2 + old.points[vh] * ((valence - 2) / valence) + centers[vh] * inv_v2;
        }
        // Split an n-gon into n quads by connecting each half of its sides to the middle
        s.faces.clear();
        for (size_t f = 0; f < old.faces.size(); f++) {
            auto& c = old.faces[f].corners;
            bool smooth = sharp >= 180 || old.faces[f].smooth; // Else one between sharp edges stays flat, such as the end of a cylinder.
            for (size_t i = 0, n = c.size(); i < n; i++)
                if (const auto it = bends.find(edge(c[i], c[(i + 1) % n])); it != bends.end())
                    smooth |= it->second > .5f && it->second <= sharp;
            for (size_t i = 0, n = c.size(); i < n; i++)
                s.faces.push_back({{c[i], halves.at(edge(c[i], c[(i + 1) % n])), middles[f], halves.at(edge(c[before(i, n)], c[i]))}, old.faces[f].part, smooth});
        }
    });
}
void HandShape::bridge(int a, int b) {
    change([&](HandShape& s) {
        if (a == b || size_t(std::max(a, b)) >= faces.size() || std::min(a, b) < 0)
            throw std::runtime_error("Choose two faces first");
        const auto one = faces[size_t(a)], other = faces[size_t(b)];
        const size_t n = one.corners.size();
        if (n != other.corners.size())
            throw std::runtime_error("The two faces must have as many corners");
        size_t best = 0;
        float least = INFINITY;
        auto to = [&](size_t i, size_t turn) { return other.corners[(turn + 2 * n - i) % n]; };
        for (size_t turn = 0; turn < n; turn++) {
            float sum = 0;
            for (size_t i = 0; i < n; i++)
                sum += length(points[size_t(one.corners[i])] - points[size_t(to(i, turn))]);
            if (sum < least)
                least = sum, best = turn;
        }
        for (size_t i = 0; i < n; i++)
            s.faces.push_back({{one.corners[i], one.corners[(i + 1) % n], to(i + 1, best), to(i, best)}, one.part, one.smooth});
        s.faces.erase(s.faces.begin() + std::max(a, b)), s.faces.erase(s.faces.begin() + std::min(a, b));
    });
}
void HandShape::bridge(Edge a, Edge b) {
    change([&](HandShape& s) {
        const auto all = sides();
        auto open = [&](Edge e) { // As a face that is missing there would have it.
            const Edge back{e.second, e.first};
            if (all.contains(e) == all.contains(back))
                throw std::runtime_error("Both edges must be at a hole");
            return all.contains(e) ? back : e;
        };
        const auto x = open(a), y = open(b);
        Face f{{x.first, x.second, y.first, y.second}};
        trim(f.corners);
        s.faces.push_back(std::move(f));
    });
}
void HandShape::fill(const std::set<Edge>& holes) {
    change([&](HandShape& s) {
        const auto all = sides();
        std::multimap<int, int> next;
        for (auto& [e, at] : all)
            if (!all.contains({e.second, e.first}))
                next.emplace(e.second, e.first);
        size_t made = 0;
        for (auto e : holes) {
            if (all.contains(e))
                std::swap(e.first, e.second);
            auto it = next.find(e.first);
            while (it != next.end() && it->first == e.first && it->second != e.second)
                ++it;
            if (it == next.end() || it->first != e.first)
                continue; // Not at a hole, or it is filled now.
            Face f;
            while (it != next.end() && f.corners.size() <= next.size() + s.points.size()) {
                f.corners.push_back(it->first);
                const int to = it->second;
                next.erase(it);
                if (to == e.first)
                    break;
                it = next.find(to);
            }
            s.faces.push_back(std::move(f)), made++;
        }
        if (!made)
            throw std::runtime_error("Choose an edge at a hole first");
    });
}
void HandShape::join(const std::set<int>& which) {
    if (which.size() < 2)
        throw std::runtime_error("Choose two corners or more first");
    change([&](HandShape& s) {
        Vec3 middle{};
        for (int p : which)
            middle += points.at(size_t(p)) * (1.f / float(which.size()));
        const int to = *which.begin();
        s.points[size_t(to)] = middle;
        for (auto& f : s.faces) {
            for (int& c : f.corners)
                if (which.contains(c))
                    c = to;
            trim(f.corners);
        }
        std::erase_if(s.faces, [](auto& f) { return f.corners.size() < 3; });
        for (size_t a = 0; a < s.faces.size(); a++) // Two faces that lie on each other, back to back.
            for (size_t b = a + 1; b < s.faces.size(); b++) {
                auto back = s.faces[b].corners;
                std::ranges::reverse(back);
                auto at = std::ranges::find(back, s.faces[a].corners[0]);
                if (at == back.end())
                    continue;
                std::ranges::rotate(back, at);
                if (back != s.faces[a].corners)
                    continue;
                s.faces.erase(s.faces.begin() + ptrdiff_t(b)), s.faces.erase(s.faces.begin() + ptrdiff_t(a));
                a--;
                break;
            }
    });
}
void HandShape::remove(const std::set<int>& which) {
    if (which.empty())
        throw std::runtime_error("Choose a face first");
    change([&](HandShape& s) {
        int at = 0;
        std::erase_if(s.faces, [&](auto&) { return which.contains(at++); });
    });
}
void HandShape::dropStraight(const std::set<int>& which) { // Corners that only two faces have, on a straight side.
    for (int p : which) {
        std::vector<std::pair<size_t, size_t>> at;
        for (size_t f = 0; f < faces.size(); f++)
            for (size_t i = 0; i < faces[f].corners.size(); i++)
                if (faces[f].corners[i] == p)
                    at.push_back({f, i});
        if (at.size() != 2 || faces[at[0].first].corners.size() < 4 || faces[at[1].first].corners.size() < 4)
            continue;
        auto& c = faces[at[0].first].corners;
        const size_t n = c.size(), i = at[0].second;
        auto& d = faces[at[1].first].corners;
        const size_t m = d.size(), k = at[1].second;
        if (c[before(i, n)] != d[(k + 1) % m] || c[(i + 1) % n] != d[before(k, m)])
            continue;
        const Vec3 here = points[size_t(p)], a = unit(points[size_t(c[before(i, n)])] - here), b = unit(points[size_t(c[(i + 1) % n])] - here);
        if (dot(a, b) > -.9999f)
            continue;
        c.erase(c.begin() + ptrdiff_t(i)), d.erase(d.begin() + ptrdiff_t(k));
    }
}
void HandShape::removeEdges(const std::set<Edge>& which) {
    if (which.empty())
        throw std::runtime_error("Choose an edge first");
    change([&](HandShape& s) {
        std::set<int> ends;
        for (auto& e : which) {
            const auto all = s.sides();
            const auto a = all.find(e), b = all.find({e.second, e.first});
            if (a == all.end() && b == all.end())
                continue; // It went with another one.
            if (a == all.end() || b == all.end())
                throw std::runtime_error("There must be a face on both sides of the edge");
            const auto [f, i] = a->second;
            const auto [g, k] = b->second;
            if (f == g)
                throw std::runtime_error("There must be two faces beside the edge");
            auto one = s.faces[size_t(f)].corners, two = s.faces[size_t(g)].corners;
            std::ranges::rotate(one, one.begin() + (size_t(i) + 1) % one.size()); // From the second corner of the edge around to the first.
            std::ranges::rotate(two, two.begin() + (size_t(k) + 1) % two.size());
            one.insert(one.end(), two.begin() + 1, two.end() - 1);
            trim(one);
            s.faces[size_t(f)].corners = std::move(one);
            s.faces.erase(s.faces.begin() + g);
            ends.insert(e.first), ends.insert(e.second);
        }
        s.dropStraight(ends);
    });
}
void HandShape::removePoints(const std::set<int>& which) {
    if (which.empty())
        throw std::runtime_error("Choose a corner first");
    change([&](HandShape& s) {
        for (int p : which)
            for (auto fan = s.fans(p); !fan.empty(); fan = s.fans(p)) {
                auto& around = fan.front();
                const size_t n = around.at.size();
                if (n == 1 || (n == 2 && around.closed)) { // Only a bend in a side.
                    for (auto [f, i] : around.at)
                        s.faces[size_t(f)].corners.erase(s.faces[size_t(f)].corners.begin() + i);
                    continue;
                }
                std::vector<int> loop;
                std::vector<int> gone;
                for (size_t i = 0; i < n; i++) {
                    auto c = s.faces[size_t(around.at[i].first)].corners;
                    std::ranges::rotate(c, c.begin() + around.at[i].second);
                    loop.insert(loop.end(), c.begin() + 1, c.end());
                    gone.push_back(around.at[i].first);
                }
                trim(loop);
                Face whole{loop, s.faces[size_t(gone[0])].part, s.faces[size_t(gone[0])].smooth};
                std::ranges::sort(gone, std::greater{});
                for (int f : gone)
                    s.faces.erase(s.faces.begin() + f);
                s.faces.push_back(std::move(whole));
            }
        std::erase_if(s.faces, [](auto& f) { return f.corners.size() < 3; });
    });
}
} // namespace engine
