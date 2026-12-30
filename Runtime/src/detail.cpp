#include "internal.hpp"
#include "occlusion.hpp"
#include <engine/math.hpp>
#include <meshoptimizer.h>
namespace engine {
DetailPick pickDetail(const std::vector<DetailStep>& steps, float size, float band) {
    float low = 0, high = INFINITY; // Of the next change. It begins after the one before it has ended.
    for (int step = 0; step < int(steps.size()); step++) {
        high = std::min(low > 0 ? low : INFINITY, steps[step].below * (1 + band)), low = steps[step].below * (1 - band);
        if (size > low)
            return {step, size < high ? (high - size) / (high - low) : 0};
    }
    return {int(steps.size())};
}
DetailedMesh withDetail(std::vector<LitVertex> mesh, std::span<const Vec3> follow) {
    DetailedMesh out{std::move(mesh), {}, {}, {}};
    auto full = uint32_t(out.vertices.size());
    out.levels.push_back({0, full, 0});
    if (full < 128 * 3) // Too small to gain from fewer triangles.
        return out;
    if (follow.empty())
        out.solid = solidBoxes(out.vertices);
    // Tangents are left out: they differ for each triangle and would keep every edge apart.
    constexpr size_t shared = offsetof(LitVertex, tangent);
    const meshopt_Stream streams[]{{out.vertices.data(), shared, sizeof(LitVertex)}, {out.vertices.data()->color.data(), sizeof(LitVertex::color), sizeof(LitVertex)}, {follow.data(), sizeof(Vec3), sizeof(Vec3)}};
    std::vector<unsigned> index(full);
    std::vector<LitVertex> points(meshopt_generateVertexRemapMulti(index.data(), nullptr, full, full, streams, follow.empty() ? 2 : 3));
    std::vector<uint32_t> from(points.size());
    for (uint32_t i = 0; i < full; i++)
        points[index[i]] = out.vertices[i], from[index[i]] = i;
    float lo[2]{INFINITY, INFINITY}, hi[2]{-INFINITY, -INFINITY};
    for (auto& p : points) {
        lo[0] = std::min(lo[0], p.u), hi[0] = std::max(hi[0], p.u);
        lo[1] = std::min(lo[1], p.v), hi[1] = std::max(hi[1], p.v);
    }
    // How much a wrong normal or texture position counts against a wrong shape. A repeating texture has larger
    // coordinates, so they are measured against their range.
    const float weights[] = {.2f, .2f, .2f, .2f / std::max(hi[0] - lo[0], .001f), .2f / std::max(hi[1] - lo[1], .001f), .2f, .2f, .2f, .5f, .5f, .5f};
    struct Extra { // What meshoptimizer weighs besides the position.
        Vec3 normal;
        float u, v;
        float color[3];
        Vec3 follow;
    };
    std::vector<Extra> extras;
    for (size_t i = 0; i < points.size(); i++)
        extras.push_back({points[i].normal, points[i].u, points[i].v, {points[i].color[0] / 255.f, points[i].color[1] / 255.f, points[i].color[2] / 255.f}, follow.empty() ? Vec3{} : follow[from[i]]});
    float error = 0;
    while (index.size() >= 128 * 3 && out.levels.size() < 8) {
        std::vector<unsigned> fewer(index.size());
        float added = 0;
        fewer.resize(meshopt_simplifyWithAttributes(fewer.data(), index.data(), index.size(), &points[0].pos.x, points.size(), sizeof(LitVertex),
                                                    &extras[0].normal.x, sizeof(Extra), weights, follow.empty() ? 8 : 11, nullptr, index.size() / 6 * 3, FLT_MAX,
                                                    meshopt_SimplifyErrorAbsolute | meshopt_SimplifyPermissive | meshopt_SimplifyPrune, &added));
        if (fewer.empty() || fewer.size() > index.size() * 4 / 5)
            break;
        error += added; // Each level starts from the one before.
        index = std::move(fewer);
        out.levels.push_back({uint32_t(out.vertices.size()), uint32_t(index.size()), error});
        for (auto i : index)
            out.vertices.push_back(points[i]), out.from.push_back(from[i]);
    }
    return out;
}
DetailedMesh withFewerLeaves(std::vector<LitVertex> mesh) { // After Cook and others, "Stochastic Simplification of Aggregate Detail", 2007.
    DetailedMesh out{std::move(mesh), {}, {}, {}};
    const auto full = uint32_t(out.vertices.size());
    out.levels.push_back({0, full, 0});
    std::vector<unsigned> index(full);
    const meshopt_Stream place{out.vertices.data(), sizeof(Vec3), sizeof(LitVertex)};
    const auto points = meshopt_generateVertexRemapMulti(index.data(), nullptr, full, full, &place, 1);
    std::vector<uint32_t> up(points); // What belongs together: corners that touch.
    for (uint32_t i = 0; i < points; i++)
        up[i] = i;
    auto top = [&](uint32_t i) {
        while (up[i] != i)
            i = up[i] = up[up[i]];
        return i;
    };
    for (uint32_t i = 0; i < full; i += 3)
        up[top(index[i + 1])] = top(index[i]), up[top(index[i + 2])] = top(index[i]);
    struct Leaf {
        std::vector<uint32_t> triangles;
        Vec3 low{INFINITY, INFINITY, INFINITY}, high{-INFINITY, -INFINITY, -INFINITY};
        uint32_t order = 0;
    };
    std::vector<int> which(points, -1);
    std::vector<Leaf> leaves;
    for (uint32_t i = 0; i < full; i += 3) {
        auto& n = which[top(index[i])];
        if (n < 0)
            n = int(leaves.size()), leaves.emplace_back(), leaves.back().order = uint32_t(n) * 2654435769u; // Those that stay lie evenly among those that were made one after the other.
        auto& leaf = leaves[size_t(n)];
        leaf.triangles.push_back(i);
        for (uint32_t k = i; k < i + 3; k++) {
            const auto p = out.vertices[k].pos;
            leaf.low = {std::min(leaf.low.x, p.x), std::min(leaf.low.y, p.y), std::min(leaf.low.z, p.z)}, leaf.high = {std::max(leaf.high.x, p.x), std::max(leaf.high.y, p.y), std::max(leaf.high.z, p.z)};
        }
    }
    float size = 0;
    for (auto& l : leaves)
        size += length(l.high - l.low) / float(leaves.size());
    std::ranges::sort(leaves, {}, &Leaf::order);
    for (size_t left = leaves.size() / 2, level = 1; left >= 48 && level < 6; left /= 2, level++) {
        const auto first = uint32_t(out.vertices.size());
        const float larger = std::min(std::sqrt(float(leaves.size()) / float(left)), 2.6f);
        for (size_t l = 0; l < left; l++) {
            const auto middle = (leaves[l].low + leaves[l].high) * .5f;
            for (auto i : leaves[l].triangles)
                for (uint32_t k = i; k < i + 3; k++) {
                    auto v = out.vertices[k];
                    v.pos = middle + (v.pos - middle) * larger;
                    out.vertices.push_back(v), out.from.push_back(k);
                }
        }
        // shortcut: how wrong it looks is estimated from the size of the leaves, measure it if a plant changes where one sees it.
        out.levels.push_back({first, uint32_t(out.vertices.size()) - first, size * .024f * float(1 << level) / 2});
    }
    return out;
}
} // namespace engine
