#include "internal.hpp"
#include "occlusion.hpp"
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
    const meshopt_Stream streams[]{{out.vertices.data(), shared, sizeof(LitVertex)}, {follow.data(), sizeof(Vec3), sizeof(Vec3)}};
    std::vector<unsigned> index(full);
    std::vector<LitVertex> points(meshopt_generateVertexRemapMulti(index.data(), nullptr, full, full, streams, follow.empty() ? 1 : 2));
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
    const float weights[] = {.2f, .2f, .2f, .2f / std::max(hi[0] - lo[0], .001f), .2f / std::max(hi[1] - lo[1], .001f), .5f, .5f, .5f};
    struct Extra { // What meshoptimizer weighs besides the position.
        Vec3 normal;
        float u, v;
        Vec3 follow;
    };
    std::vector<Extra> extras;
    for (size_t i = 0; i < points.size(); i++)
        extras.push_back({points[i].normal, points[i].u, points[i].v, follow.empty() ? Vec3{} : follow[from[i]]});
    float error = 0;
    while (index.size() >= 128 * 3 && out.levels.size() < 8) {
        std::vector<unsigned> fewer(index.size());
        float added = 0;
        fewer.resize(meshopt_simplifyWithAttributes(fewer.data(), index.data(), index.size(), &points[0].pos.x, points.size(), sizeof(LitVertex),
                                                    &extras[0].normal.x, sizeof(Extra), weights, follow.empty() ? 5 : 8, nullptr, index.size() / 6 * 3, FLT_MAX,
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
} // namespace engine
