// Cuts a model into convex parts, for bodies that move. After the idea of CoACD (Wei and others, 2022): cut where the shape differs
// most from its hull, until the difference is small. The measure here is the volume, on a grid that also takes open meshes.
#include "internal.hpp"
#include <engine/math.hpp>
#include <Jolt/Jolt.h>
#include <Jolt/Core/Memory.h>
#include <Jolt/Geometry/ConvexHullBuilder.h>
#include <array>
#include <bit>
#include <format>
#include <mutex>
#include <optional>
#include <sstream>
namespace engine {
namespace {
using Cell = std::array<int, 3>;
JPH::Vec3 j(Vec3 v) { return {v.x, v.y, v.z}; }
struct Hull {
    double volume = 0;
    std::vector<Vec3> corners;
};
// No value when the points are flat.
std::optional<Hull> hullOf(const std::vector<Vec3>& points, int most, float exact, bool corners) {
    JPH::Array<JPH::Vec3> all;
    all.reserve(points.size());
    for (auto& p : points)
        all.push_back(j(p));
    if (all.size() < 4)
        return {};
    using Result = JPH::ConvexHullBuilder::EResult;
    std::optional<JPH::ConvexHullBuilder> made;
    const char* error = nullptr;
    auto build = [&](int corners, float off) {
        made.emplace(all);
        const auto result = made->Initialize(corners, off, error);
        return result == Result::Success || result == Result::MaxVerticesReached;
    };
    if (!build(most, exact) && !build(most, exact * .1f)) // Rough steps can go wrong where many points are in one plane.
        return {};
    auto& builder = *made;
    JPH::Vec3 middle;
    float volume = 0;
    builder.GetCenterOfMassAndVolume(middle, volume);
    if (!(volume > 0))
        return {};
    Hull out{volume, {}};
    if (corners) {
        std::set<int> used;
        for (auto* face : builder.GetFaces())
            if (!face->mRemoved)
                for (auto* e = face->mFirstEdge; used.insert(e->mStartIdx), e->mNextEdge != face->mFirstEdge;)
                    e = e->mNextEdge;
        for (int i : used)
            out.corners.push_back(points[size_t(i)]);
    }
    return out;
}
class Cutter {
    static constexpr int fine = 64; // Cells along the longest side.
    const std::vector<LitVertex>& mesh;
    Vec3 low{};
    float size = 1; // Of a cell.
    Cell count{};
    std::vector<uint8_t> solid;
    struct Piece {
        Cell from, to;
        double error = 0; // Of its hull, in cells.
    };
    double limit = 0;

  public:
    explicit Cutter(const std::vector<LitVertex>& m) : mesh(m) {
        Vec3 high = low = m.at(0).pos;
        for (auto& v : m)
            for (int a = 0; a < 3; a++)
                (&low.x)[a] = std::min((&low.x)[a], (&v.pos.x)[a]), (&high.x)[a] = std::max((&high.x)[a], (&v.pos.x)[a]);
        const auto wide = high - low;
        size = std::max({wide.x, wide.y, wide.z, 1e-6f}) / fine;
        for (int a = 0; a < 3; a++)
            count[size_t(a)] = std::clamp(int(std::ceil((&wide.x)[a] / size - .001f)), 1, fine);
        fill();
    }
    std::vector<std::vector<Vec3>> cut(int most) {
        std::vector<Piece> done;
        Piece whole{{0, 0, 0}, count};
        shrink(whole);
        const double all = hullOf(pointsOf(whole), 64, .3f, false).value_or(Hull{1}).volume;
        limit = all * .004;
        std::vector<Piece> open{measured(whole)};
        while (!open.empty() && int(open.size() + done.size()) < most) { // The worst one first.
            const auto worst = std::ranges::max_element(open, {}, &Piece::error);
            const auto piece = *worst;
            open.erase(worst);
            const auto two = piece.error > limit ? split(piece) : std::nullopt;
            if (!two) {
                done.push_back(piece);
                continue;
            }
            for (auto& h : *two)
                open.push_back(h);
        }
        done.insert(done.end(), open.begin(), open.end());
        std::vector<std::vector<Vec3>> parts;
        for (auto& p : done)
            if (auto points = clipped(p); !points.empty())
                parts.push_back(std::move(points));
        join(parts);
        std::vector<std::vector<Vec3>> out;
        for (auto& p : parts) {
            auto hull = hullOf(p, 40, size * .05f, true);
            if (!hull || hull->volume < 1e-3 * size * size * size) { // A flat one gets some thickness.
                std::vector<Vec3> thick;
                for (auto& v : p)
                    for (int k = 0; k < 8; k++)
                        thick.push_back(v + Vec3{k & 1 ? .2f : -.2f, k & 2 ? .2f : -.2f, k & 4 ? .2f : -.2f} * size);
                hull = hullOf(thick, 40, size * .05f, true);
            }
            if (hull)
                out.push_back(std::move(hull->corners));
        }
        return out;
    }

  private:
    uint8_t& at(int x, int y, int z) { return solid[size_t(x + count[0] * (y + count[1] * z))]; }
    int cellOf(float v, int a) const { return std::clamp(int((v - (&low.x)[a]) / size), 0, count[size_t(a)] - 1); }
    void fill() { // 0 air, 1 the surface or inside.
        solid.assign(size_t(count[0]) * size_t(count[1]) * size_t(count[2]), 0);
        for (size_t i = 0; i + 2 < mesh.size(); i += 3) {
            const Vec3 p[]{mesh[i].pos, mesh[i + 1].pos, mesh[i + 2].pos};
            // Where it crosses the lines through the middles of the cells, so that nothing leaks through.
            for (int a = 0; a < 3; a++) {
                const int b = (a + 1) % 3, c = (a + 2) % 3;
                float u[3], v[3], w[3];
                for (int k = 0; k < 3; k++)
                    u[k] = ((&p[k].x)[b] - (&low.x)[b]) / size - .5f, v[k] = ((&p[k].x)[c] - (&low.x)[c]) / size - .5f, w[k] = (&p[k].x)[a];
                const float area = (u[1] - u[0]) * (v[2] - v[0]) - (u[2] - u[0]) * (v[1] - v[0]);
                if (std::abs(area) < 1e-9f)
                    continue;
                for (int y = std::max(0, int(std::ceil(std::min({v[0], v[1], v[2]})))); y <= std::min(count[size_t(c)] - 1, int(std::max({v[0], v[1], v[2]}))); y++)
                    for (int x = std::max(0, int(std::ceil(std::min({u[0], u[1], u[2]})))); x <= std::min(count[size_t(b)] - 1, int(std::max({u[0], u[1], u[2]}))); x++) {
                        const float s = ((float(x) - u[0]) * (v[2] - v[0]) - (u[2] - u[0]) * (float(y) - v[0])) / area, t = ((u[1] - u[0]) * (float(y) - v[0]) - (float(x) - u[0]) * (v[1] - v[0])) / area;
                        if (s < -1e-4f || t < -1e-4f || s + t > 1.0001f)
                            continue;
                        Cell q{};
                        q[size_t(a)] = cellOf(w[0] + (w[1] - w[0]) * s + (w[2] - w[0]) * t, a), q[size_t(b)] = x, q[size_t(c)] = y;
                        at(q[0], q[1], q[2]) = 1;
                    }
            }
            const float longest = std::max({length(p[1] - p[0]), length(p[2] - p[1]), length(p[0] - p[2])}); // And thin things between the lines.
            const int n = std::clamp(int(longest / size * 2) + 1, 1, fine * 4);
            for (int s = 0; s <= n; s++)
                for (int t = 0; t <= n - s; t++) {
                    const auto q = p[0] + (p[1] - p[0]) * (float(s) / float(n)) + (p[2] - p[0]) * (float(t) / float(n));
                    at(cellOf(q.x, 0), cellOf(q.y, 1), cellOf(q.z, 2)) = 1;
                }
        }
        std::vector<Cell> next; // The air that has a way out.
        auto visit = [&](int x, int y, int z) {
            if (x >= 0 && y >= 0 && z >= 0 && x < count[0] && y < count[1] && z < count[2] && !at(x, y, z))
                at(x, y, z) = 2, next.push_back({x, y, z});
        };
        for (int z = 0; z < count[2]; z++)
            for (int y = 0; y < count[1]; y++)
                for (int x = 0; x < count[0]; x++)
                    if (!x || !y || !z || x == count[0] - 1 || y == count[1] - 1 || z == count[2] - 1)
                        visit(x, y, z);
        while (!next.empty()) {
            const auto [x, y, z] = next.back();
            next.pop_back();
            for (int d : {-1, 1})
                visit(x + d, y, z), visit(x, y + d, z), visit(x, y, z + d);
        }
        for (auto& s : solid)
            s = s != 2;
    }
    void shrink(Piece& p) { // To what is solid in it. Nothing: from is not below to.
        Cell low_ = p.to, high = p.from;
        for (int z = p.from[2]; z < p.to[2]; z++)
            for (int y = p.from[1]; y < p.to[1]; y++)
                for (int x = p.from[0]; x < p.to[0]; x++)
                    if (at(x, y, z))
                        low_ = {std::min(low_[0], x), std::min(low_[1], y), std::min(low_[2], z)}, high = {std::max(high[0], x + 1), std::max(high[1], y + 1), std::max(high[2], z + 1)};
        p.from = low_, p.to = high;
    }
    // The corners of the hull of each layer: far fewer than all cells.
    std::vector<Vec3> pointsOf(const Piece& p, double* cells = nullptr) {
        std::vector<Vec3> out;
        std::vector<std::array<int, 2>> ends, hull;
        for (int z = p.from[2]; z < p.to[2]; z++) {
            ends.clear();
            for (int y = p.from[1]; y < p.to[1]; y++) {
                int first = -1, last = -1;
                const auto* row = &at(0, y, z);
                for (int x = p.from[0]; x < p.to[0]; x++)
                    if (row[x]) {
                        if (first < 0)
                            first = x;
                        last = x;
                        if (cells)
                            *cells += 1;
                    }
                if (first >= 0)
                    for (int up : {0, 1})
                        ends.push_back({y + up, first}), ends.push_back({y + up, last + 1});
            }
            if (ends.empty())
                continue;
            std::ranges::sort(ends);
            hull.clear();
            for (int half = 0; half < 2; half++) { // Andrew's chain.
                const size_t base = hull.size();
                auto add = [&](std::array<int, 2> q) {
                    while (hull.size() >= base + 2) {
                        auto &a = hull[hull.size() - 2], &b = hull.back();
                        if ((b[0] - a[0]) * (q[1] - a[1]) - (b[1] - a[1]) * (q[0] - a[0]) > 0)
                            break;
                        hull.pop_back();
                    }
                    hull.push_back(q);
                };
                half ? std::for_each(ends.rbegin(), ends.rend(), add) : std::for_each(ends.begin(), ends.end(), add);
                hull.pop_back();
            }
            for (auto& [y, x] : hull)
                for (int up : {0, 1})
                    out.push_back({float(x), float(y), float(z + up)});
        }
        return out;
    }
    Piece measured(Piece p) {
        double cells = 0;
        const auto points = pointsOf(p, &cells);
        p.error = std::max(0., hullOf(points, 64, .3f, false).value_or(Hull{cells}).volume - cells);
        return p;
    }
    using Halves = std::array<Piece, 2>;
    std::optional<Halves> halves(const Piece& p, size_t a, int where) {
        if (where <= p.from[a] || where >= p.to[a])
            return {};
        Halves two{p, p};
        two[0].to[a] = two[1].from[a] = where;
        for (auto& h : two) {
            shrink(h);
            if (h.from[0] >= h.to[0])
                return {};
            h = measured(h);
        }
        return two;
    }
    std::optional<Halves> split(const Piece& p) {
        std::vector<Halves> good; // The best place, and the middles.
        double least = INFINITY;
        std::optional<Halves> best;
        auto test = [&](size_t a, int where) {
            const auto two = halves(p, a, where);
            if (!two || (*two)[0].error + (*two)[1].error >= least)
                return false;
            least = (*two)[0].error + (*two)[1].error, best = two;
            return true;
        };
        for (size_t a = 0; a < 3; a++) {
            const int step = std::max(1, (p.to[a] - p.from[a]) / 10);
            int close = -1;
            for (int where = p.from[a] + 1; where < p.to[a]; where += step)
                if (test(a, where))
                    close = where;
            for (int where = close - step + 1; close >= 0 && where < close + step; where++)
                test(a, where);
            if (const auto middle = halves(p, a, (p.from[a] + p.to[a]) / 2))
                good.push_back(*middle);
        }
        if (best)
            good.insert(good.begin(), *best);
        least = INFINITY;
        for (auto& two : good) { // With one more cut in each half: a ring gains nothing from its first one.
            double cost = 0;
            for (auto& h : two) {
                double less = h.error;
                for (size_t a = 0; a < 3 && h.error > limit; a++)
                    if (const auto next = halves(h, a, (h.from[a] + h.to[a]) / 2))
                        less = std::min(less, (*next)[0].error + (*next)[1].error);
                cost += less;
            }
            if (cost < least * .9) // The middle has to be clearly better.
                least = cost, best = two;
        }
        return best;
    }
    std::vector<Vec3> clipped(const Piece& p) const { // The triangles in its box.
        std::vector<Vec3> out, now, next;
        Vec3 from, to;
        for (int a = 0; a < 3; a++) // Up to the end of the model on the outside.
            (&from.x)[a] = (&low.x)[a] + (float(p.from[size_t(a)]) - (p.from[size_t(a)] ? 0 : .01f)) * size, (&to.x)[a] = (&low.x)[a] + (float(p.to[size_t(a)]) + (p.to[size_t(a)] < count[size_t(a)] ? 0 : .01f)) * size;
        for (size_t i = 0; i + 2 < mesh.size(); i += 3) {
            now = {mesh[i].pos, mesh[i + 1].pos, mesh[i + 2].pos};
            for (int a = 0; a < 3 && !now.empty(); a++)
                for (int sign : {-1, 1}) {
                    const float edge = sign < 0 ? -(&from.x)[a] : (&to.x)[a];
                    next.clear();
                    for (size_t k = 0; k < now.size(); k++) {
                        const auto u = now[k], v = now[(k + 1) % now.size()];
                        const float du = edge - float(sign) * (&u.x)[a], dv = edge - float(sign) * (&v.x)[a];
                        if (du >= 0)
                            next.push_back(u);
                        if ((du > 0 && dv < 0) || (du < 0 && dv > 0))
                            next.push_back(mix(u, v, du / (du - dv)));
                    }
                    std::swap(now, next);
                }
            out.insert(out.end(), now.begin(), now.end());
        }
        return out;
    }
    void join(std::vector<std::vector<Vec3>>& parts) { // Two that are as good as one.
        const double cell = double(size) * size * size;
        std::vector<double> volumes;
        for (auto& p : parts)
            volumes.push_back(hullOf(p, 64, size * .1f, false).value_or(Hull{}).volume);
        for (size_t a = 0; a < parts.size(); a++)
            for (size_t b = a + 1; b < parts.size();) {
                auto both = parts[a];
                both.insert(both.end(), parts[b].begin(), parts[b].end());
                const auto hull = hullOf(both, 64, size * .1f, false);
                if (hull && hull->volume - volumes[a] - volumes[b] < limit * cell * .5) {
                    parts[a] = std::move(both), volumes[a] += volumes[b]; // Not that of the hull: many small steps would add up.
                    parts.erase(parts.begin() + ptrdiff_t(b)), volumes.erase(volumes.begin() + ptrdiff_t(b));
                    b = a + 1;
                } else
                    b++;
            }
    }
};
uint64_t stampOf(const std::vector<LitVertex>& mesh) {
    uint64_t h = 14695981039346656037ull;
    for (auto& v : mesh)
        for (float f : {v.pos.x, v.pos.y, v.pos.z})
            h = (h ^ std::bit_cast<uint32_t>(f)) * 1099511628211ull;
    return h;
}
struct Known {
    uint64_t stamp;
    std::shared_ptr<const ConvexParts> parts;
};
std::mutex guard;
std::map<std::string, Known> known; // By model.
} // namespace
std::vector<std::vector<Vec3>> convexParts(const std::vector<LitVertex>& mesh, int most) {
    if (mesh.size() < 3)
        return {};
    JPH::RegisterDefaultAllocator(); // There can be no Physics yet.
    return Cutter(mesh).cut(std::clamp(most, 1, ConvexParts::highest));
}
std::filesystem::path partsFile(const std::string& model) {
    if (model.empty() || model[0] == '@')
        return {};
    const std::filesystem::path file = model.substr(0, fileEnd(model));
    auto name = file.filename().string() + model.substr(fileEnd(model)) + ".parts";
    std::ranges::replace(name, '#', '.');
    return file.parent_path() / ".parts" / name;
}
std::shared_ptr<const ConvexParts> partsOfModel(const std::string& model, int most) {
    const auto mesh = readModel(model);
    const auto stamp = stampOf(mesh);
    const auto file = partsFile(model);
    {
        std::lock_guard lock(guard);
        if (auto it = known.find(model); it != known.end() && it->second.stamp == stamp && (!most || it->second.parts->most == most))
            return it->second.parts;
    }
    auto out = std::make_shared<ConvexParts>();
    bool good = false;
    if (!file.empty() && hasFile(file))
        try { // Of an older model, or damaged: made again, with as many parts.
            std::istringstream in(readFile(file));
            std::string word;
            uint64_t was = 0;
            size_t count = 0;
            if (in >> word >> out->most >> was >> count && word == "PARTS1" && out->most >= 1 && out->most <= ConvexParts::highest && count <= size_t(out->most) && was == stamp && (!most || most == out->most)) {
                out->parts.resize(count);
                good = true;
                for (auto& p : out->parts) {
                    size_t n = 0;
                    good = good && in >> n && n >= 4 && n <= 256;
                    if (good)
                        p.resize(n);
                    for (auto& v : p)
                        good = good && in >> v.x >> v.y >> v.z && std::isfinite(v.x + v.y + v.z);
                }
            } else if (word != "PARTS1" || out->most < 1 || out->most > ConvexParts::highest)
                out->most = ConvexParts::normal;
        } catch (const std::exception&) {
            good = false;
        }
    if (!good) {
        if (most)
            out->most = std::clamp(most, 1, ConvexParts::highest);
        out->parts = convexParts(mesh, out->most);
        if (!file.empty())
            try {
                std::string text = std::format("PARTS1 {} {} {}\n", out->most, stamp, out->parts.size());
                for (auto& p : out->parts) {
                    text += std::to_string(p.size());
                    for (auto& v : p)
                        text += std::format(" {} {} {}", v.x, v.y, v.z);
                    text += "\n";
                }
                std::filesystem::create_directories(file.parent_path());
                writeFile(file, text);
            } catch (const std::exception&) { // A folder that cannot be written, or a pack: the next start makes them again.
            }
    }
    std::lock_guard lock(guard);
    known[model] = {stamp, out};
    return out;
}
} // namespace engine
