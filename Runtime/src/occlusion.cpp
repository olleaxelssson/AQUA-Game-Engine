#include "occlusion.hpp"
#include <algorithm>
#include <cmath>
namespace engine {
void Occlusion::begin(int w, int h, const Matrix& viewProjection, float near_) {
    width = w, height = h, across = (w + 7) / 8, down = (h + 7) / 8, vp = viewProjection, nearPlane = near_, any = false;
}
static void place(const Matrix& pose, const Matrix& vp, Vec3 p, double (&out)[3]) { // x, y and w of clip space.
    double world[3];
    for (int k = 0; k < 3; k++)
        world[k] = double(p.x) * pose.m[k] + double(p.y) * pose.m[4 + k] + double(p.z) * pose.m[8 + k] + pose.m[12 + k];
    for (int k = 0; k < 3; k++) {
        const int c = k == 2 ? 3 : k;
        out[k] = world[0] * vp.m[c] + world[1] * vp.m[4 + c] + world[2] * vp.m[8 + c] + vp.m[12 + c];
    }
}
void Occlusion::add(std::span<const LitVertex> v, const Matrix& pose) {
    if (!any) // Only a picture with something in it pays for the cells.
        parts.assign(size_t(across) * down, {}), full.assign(size_t(across) * down, 0), any = true;
    for (size_t t = 0; t + 2 < v.size(); t += 3) {
        double in[3][3];
        for (int k = 0; k < 3; k++)
            place(pose, vp, v[t + k].pos, in[k]);
        Point out[4];
        int n = 0;
        auto push = [&](const double (&p)[3]) { out[n++] = {(p[0] / p[2] + 1) / 2 * width, (1 - p[1] / p[2]) / 2 * height, 1 / p[2]}; };
        for (int k = 0; k < 3; k++) { // Cut it at the near plane.
            auto &a = in[k], &b = in[(k + 1) % 3];
            const bool front = a[2] >= nearPlane;
            if (front)
                push(a);
            if (front != (b[2] >= nearPlane)) {
                const double s = (nearPlane - a[2]) / (b[2] - a[2]);
                push({a[0] + (b[0] - a[0]) * s, a[1] + (b[1] - a[1]) * s, nearPlane});
            }
        }
        for (int k = 2; k < n; k++)
            triangle(out[0], out[k - 1], out[k]);
    }
}
std::vector<LitVertex> underTerrain(const Terrain& t) {
    constexpr int side = 32; // Every size of a field is a multiple of it.
    Terrain low(side, t.size);
    const int step = t.cells / side;
    auto at = [&](int x, int z) { return t.heights[size_t(z) * (t.cells + 1) + x]; };
    for (int z = 0; z <= side; z++)
        for (int x = 0; x <= side; x++)
            low.heights[size_t(z) * (side + 1) + x] = at(x * step, z * step);
    // Both split their squares along the same diagonal, so between the points of the field the two are never closer.
    std::vector<float> over(low.heights.size());
    for (int z = 0; z < side; z++)
        for (int x = 0; x < side; x++) {
            const size_t a = size_t(z) * (side + 1) + x, corners[2][3] = {{a, a + side + 1, a + side + 2}, {a, a + side + 2, a + 1}};
            bool open = false; // Something can be seen through a hole.
            for (int i = 0; i < step * step && !t.holes.empty(); i++)
                open |= t.hole(x * step + i % step, z * step + i / step);
            if (open && low.holes.empty())
                low.holes.assign(low.heights.size(), 0);
            if (open)
                low.holes[a] = 1;
            for (int half = 0; half < 2; half++) {
                auto& c = corners[half];
                const float h[3] = {low.heights[c[0]], low.heights[c[1]], low.heights[c[2]]};
                float most = 0;
                for (int i = 0; i <= step; i++)
                    for (int k = 0; k <= i; k++) { // k steps along one side and i along the other.
                        const float flat = h[0] + (half ? (h[2] - h[0]) * i + (h[1] - h[2]) * k : (h[1] - h[0]) * i + (h[2] - h[1]) * k) / step;
                        most = std::max(most, flat - (half ? at(x * step + i, z * step + k) : at(x * step + k, z * step + i)));
                    }
                for (auto i : c)
                    over[i] = std::max(over[i], most);
            }
        }
    for (size_t i = 0; i < over.size(); i++)
        low.heights[i] -= over[i] + .001f;
    return low.mesh();
}
void Occlusion::cover(size_t cell, uint64_t mask, float z) {
    auto& c = parts[cell];
    // Two layers, so that something small in front does not spoil a wall whose triangles meet in this cell.
    int into = 0;
    while (into < 2 && c.mask[into] && !(z < 2 * c.depth[into] && c.depth[into] < 2 * z))
        into++;
    if (into == 2)
        into = c.depth[0] < c.depth[1] ? 0 : 1;
    c.depth[into] = c.mask[into] ? std::min(c.depth[into], z) : z;
    c.mask[into] |= mask;
    if (c.mask[into] == ~0ull)
        full[cell] = std::max(full[cell], c.depth[into]), c.mask[into] = 0;
    else if ((c.mask[0] | c.mask[1]) == ~0ull)
        full[cell] = std::max(full[cell], std::min(c.depth[0], c.depth[1]));
}
void Occlusion::triangle(const Point& a, Point b, Point c) {
    double area = (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x);
    if (!(std::abs(area) > 1e-6)) // Also not a number.
        return;
    if (area < 0)
        std::swap(b, c), area = -area;
    const int x0 = int(std::clamp(std::floor(std::min({a.x, b.x, c.x}) / 8), 0., double(across))), x1 = int(std::clamp(std::ceil(std::max({a.x, b.x, c.x}) / 8), 0., double(across)));
    const int y0 = int(std::clamp(std::floor(std::min({a.y, b.y, c.y}) / 8), 0., double(down))), y1 = int(std::clamp(std::ceil(std::max({a.y, b.y, c.y}) / 8), 0., double(down)));
    if (x0 >= x1 || y0 >= y1)
        return;
    struct Edge {
        double x, y, c; // Inside: x * px + y * py + c >= 0.
    } edges[3];
    const Point* p[] = {&a, &b, &c, &a};
    for (int i = 0; i < 3; i++) {
        auto &s = *p[i], &e = *p[i + 1];
        edges[i] = {s.y - e.y, e.x - s.x, (e.y - s.y) * s.x - (e.x - s.x) * s.y};
    }
    const double zx = ((b.z - a.z) * (c.y - a.y) - (c.z - a.z) * (b.y - a.y)) / area, zy = ((c.z - a.z) * (b.x - a.x) - (b.z - a.z) * (c.x - a.x)) / area;
    const double least = std::min({a.z, b.z, c.z});
    // The outer pixels of a cell are 3.5 from its middle.
    const double slack = 3.5 * (std::abs(zx) + std::abs(zy));
    double reach[3], inverse[3];
    for (int i = 0; i < 3; i++)
        reach[i] = 3.5 * (std::abs(edges[i].x) + std::abs(edges[i].y)), inverse[i] = edges[i].x ? 1 / edges[i].x : 0;
    for (int y = y0; y < y1; y++) {
        const double cy = y * 8 + 4;
        double row[3], from = x0, to = x1 - 1, solidFrom = x0, solidTo = x1 - 1; // Cells that it touches, and that it fills.
        for (int i = 0; i < 3; i++) {
            row[i] = edges[i].y * cy + edges[i].c;
            const double touch = row[i] + reach[i], fill = row[i] - reach[i];
            if (edges[i].x > 0)
                from = std::max(from, (-touch * inverse[i] - 4) / 8), solidFrom = std::max(solidFrom, (-fill * inverse[i] - 4) / 8);
            else if (edges[i].x < 0)
                to = std::min(to, (-touch * inverse[i] - 4) / 8), solidTo = std::min(solidTo, (-fill * inverse[i] - 4) / 8);
            else {
                if (touch < 0)
                    to = -1;
                if (fill < 0)
                    solidTo = -1;
            }
        }
        if (from > to)
            continue;
        const float z0 = float(a.z + zx * (4 - a.x) + zy * (cy - a.y) - slack), step = float(zx * 8), low = float(least);
        float* line8 = &full[size_t(y) * across];
        const int first = int(std::ceil(from)), last = int(std::floor(to));
        const int solid = std::max(first, int(std::ceil(std::min(solidFrom, double(across))))), end = std::min(last, int(std::floor(std::max(solidTo, -1.))));
        for (int x = solid; x <= end; x++)
            line8[x] = std::max(line8[x], std::max(low, z0 + step * float(x)));
        for (int x = first; x <= last; x++) {
            if (x == solid && end >= solid) {
                x = end;
                continue;
            }
            const float z = std::max(low, z0 + step * float(x));
            if (z <= line8[x])
                continue;
            uint64_t mask = 0;
            for (int line = 0; line < 8; line++) { // The pixels between the edges.
                double left = 0, right = 7;
                for (int i = 0; i < 3; i++) {
                    const double at = row[i] + edges[i].y * (line - 3.5) + edges[i].x * (x * 8 + .5); // At the first pixel.
                    if (edges[i].x > 0)
                        left = std::max(left, -at * inverse[i]);
                    else if (edges[i].x < 0)
                        right = std::min(right, -at * inverse[i]);
                    else if (at < 0)
                        right = -1;
                }
                if (left <= right) {
                    const int l = int(std::ceil(left)), r = int(right);
                    if (l <= r)
                        mask |= uint64_t((0xff >> (7 - r)) & (0xff << l)) << (8 * line);
                }
            }
            if (mask)
                cover(size_t(y) * across + x, mask, z);
        }
    }
}
bool Occlusion::hides(Vec3 center, Vec3 extent, const Matrix& pose) const {
    if (!any)
        return false;
    double x0 = INFINITY, y0 = INFINITY, x1 = -INFINITY, y1 = -INFINITY, nearest = INFINITY;
    double m[3], axis[3][3], origin[3];
    place(pose, vp, center, m);
    if (m[2] < nearPlane)
        return false;
    // Most objects are in sight, and their middle shows it.
    const double mx = (m[0] / m[2] + 1) / 16 * width, my = (1 - m[1] / m[2]) / 16 * height;
    if (mx >= 0 && my >= 0 && mx < across && my < down && full[size_t(my) * across + size_t(mx)] <= float(1 / m[2]))
        return false;
    place(pose, vp, {}, origin);
    const Vec3 ways[] = {{extent.x, 0, 0}, {0, extent.y, 0}, {0, 0, extent.z}};
    for (int k = 0; k < 3; k++) {
        place(pose, vp, ways[k], axis[k]);
        for (int n = 0; n < 3; n++)
            axis[k][n] -= origin[n];
    }
    for (int i = 0; i < 8; i++) {
        double p[3];
        for (int n = 0; n < 3; n++)
            p[n] = m[n] + (i & 1 ? 1 : -1) * axis[0][n] + (i & 2 ? 1 : -1) * axis[1][n] + (i & 4 ? 1 : -1) * axis[2][n];
        if (p[2] < nearPlane)
            return false;
        const double x = (p[0] / p[2] + 1) / 2 * width, y = (1 - p[1] / p[2]) / 2 * height;
        x0 = std::min(x0, x), x1 = std::max(x1, x), y0 = std::min(y0, y), y1 = std::max(y1, y), nearest = std::min(nearest, p[2]);
    }
    // A pixel more on each side, because a GPU rounds the corners of triangles.
    const int left = int(std::clamp(std::floor((x0 - 1) / 8), 0., double(across))), right = int(std::clamp(std::ceil((x1 + 1) / 8), 0., double(across)));
    const int top = int(std::clamp(std::floor((y0 - 1) / 8), 0., double(down))), bottom = int(std::clamp(std::ceil((y1 + 1) / 8), 0., double(down)));
    if (left >= right || top >= bottom)
        return false;
    const float z = float(1.001 / nearest); // Not one that touches the surface in front.
    for (int y = top; y < bottom; y++)
        for (int x = left; x < right; x++)
            if (full[size_t(y) * across + x] <= z)
                return false;
    return true;
}
} // namespace engine
