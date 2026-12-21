#pragma once
// Geometry and textures made in code: boxes with texture coordinates, rough rock, smooth shapes from distance fields, stone.
#include <engine/math.hpp>
#include <engine/studio.hpp>
#include <array>
#include <execution>
#include <functional>
#include <map>
#include <numeric>
namespace ember {
using namespace engine;
using Vertices = std::vector<LitVertex>;
// Runs f(0) to f(n - 1) on all cores. Modelling at start-up takes too long on one.
inline void spread(int n, auto f) {
    std::vector<int> index(n);
    std::iota(index.begin(), index.end(), 0);
    std::for_each(std::execution::par, index.begin(), index.end(), f);
}
inline float hash(int x, int y, int z) {
    uint32_t h = uint32_t(x) * 374761393u + uint32_t(y) * 668265263u + uint32_t(z) * 2147483647u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return float((h ^ (h >> 16)) & 0xffffff) / 16777215.f;
}
// Smooth noise from 0 to 1. period > 0 repeats it for tiling textures.
inline float noise(float x, float y, float z, int period = 0) {
    int i = int(std::floor(x)), j = int(std::floor(y)), k = int(std::floor(z));
    float u = ease(x - i), v = ease(y - j), w = ease(z - k);
    auto at = [&](int a, int b, int c) {
        if (period)
            a = ((a % period) + period) % period, b = ((b % period) + period) % period;
        return hash(a, b, c);
    };
    auto layer = [&](int c) {
        return mix(mix(at(i, j, c), at(i + 1, j, c), u), mix(at(i, j + 1, c), at(i + 1, j + 1, c), u), v);
    };
    return mix(layer(k), layer(k + 1), w);
}
inline float fbm(Vec3 p, int octaves = 4) {
    float sum = 0, scale = .5f;
    for (int i = 0; i < octaves; i++, p = p * 2.03f, scale *= .5f)
        sum += noise(p.x, p.y, p.z) * scale;
    return sum;
}
inline float tiled(float u, float v, int period, int octaves, int seed) {
    float sum = 0, scale = .5f;
    for (int i = 0; i < octaves; i++, period *= 2, scale *= .5f)
        sum += noise(u * period, v * period, float(seed + i * 7) + .5f, period) * scale;
    return sum;
}
// One face corner by corner, textured in meters by the axis it faces most.
inline LitVertex vertex(Vec3 p, Vec3 n, float metersPerTile) {
    LitVertex v{p, n};
    float x = std::abs(n.x), y = std::abs(n.y), z = std::abs(n.z), k = 1 / metersPerTile;
    Vec3 t;
    if (y > x && y > z)
        v.u = p.x * k, v.v = p.z * k, t = {1, 0, 0};
    else if (x > z)
        v.u = p.z * k, v.v = -p.y * k, t = {0, 0, 1};
    else
        v.u = p.x * k, v.v = -p.y * k, t = {1, 0, 0};
    t = unit(t - n * dot(n, t));
    // The bitangent follows v: down on walls, +z on floors.
    Vec3 down = y > x && y > z ? Vec3{0, 0, 1} : Vec3{0, -1, 0};
    v.tangent[0] = t.x, v.tangent[1] = t.y, v.tangent[2] = t.z;
    v.tangent[3] = dot(cross(n, t), down) < 0 ? -1.f : 1.f;
    return v;
}
inline void quad(Vertices& out, Vec3 a, Vec3 b, Vec3 c, Vec3 d, Vec3 inside, float tile) {
    Vec3 n = unit(cross(c - a, d - b), {0, 1, 0});
    if (dot(n, (a + b + c + d) * .25f - inside) < 0)
        n = -n;
    for (Vec3 p : {a, b, c, a, c, d})
        out.push_back(vertex(p, n, tile));
}
inline void box(Vertices& out, Vec3 c, Vec3 size, float tile = 2, Quat q = {}) {
    Vec3 h = size * .5f;
    auto at = [&](float x, float y, float z) { return c + q.rotate({x * h.x, y * h.y, z * h.z}); };
    for (float s : {-1.f, 1.f}) {
        quad(out, at(s, -1, -1), at(s, 1, -1), at(s, 1, 1), at(s, -1, 1), c, tile);
        quad(out, at(-1, s, -1), at(1, s, -1), at(1, s, 1), at(-1, s, 1), c, tile);
        quad(out, at(-1, -1, s), at(1, -1, s), at(1, 1, s), at(-1, 1, s), c, tile);
    }
}
// A turned shape: radius and height pairs around a vertical axis.
inline void lathe(Vertices& out, Vec3 base, std::initializer_list<std::pair<float, float>> profile, int sides = 20, float tile = 2) {
    const std::pair<float, float>* last = nullptr;
    for (auto& now : profile) {
        if (last)
            for (int i = 0; i < sides; i++) {
                auto at = [&](std::pair<float, float> s, int k) {
                    float a = k * 2 * pi / sides;
                    return base + Vec3{std::cos(a) * s.first, s.second, std::sin(a) * s.first};
                };
                float dr = last->first - now.first, dy = now.second - last->second;
                auto normal = [&](int k) {
                    float a = k * 2 * pi / sides;
                    return unit(Vec3{std::cos(a) * dy, dr, std::sin(a) * dy}, {0, 1, 0});
                };
                std::pair<Vec3, Vec3> c[] = {{at(*last, i), normal(i)}, {at(*last, i + 1), normal(i + 1)}, {at(now, i + 1), normal(i + 1)}, {at(now, i), normal(i)}};
                for (int k : {0, 1, 2, 0, 2, 3}) {
                    auto v = vertex(c[k].first, c[k].second, tile);
                    bool next = k == 1 || k == 2;
                    v.u = (i + next) * 2 * pi * std::max(last->first, now.first) / sides / tile;
                    v.v = -c[k].first.y / tile;
                    out.push_back(v);
                }
            }
        last = &now;
    }
}
// Averages the normals of corners that meet, except across sharp edges.
inline void smooth(Vertices& v, float sharpest = .45f) {
    std::map<std::array<int, 3>, std::vector<Vec3>> met;
    auto key = [](Vec3 p) { return std::array{int(std::lround(p.x * 200)), int(std::lround(p.y * 200)), int(std::lround(p.z * 200))}; };
    std::vector<Vec3> area(v.size() / 3);
    for (size_t i = 0; i < area.size(); i++) {
        area[i] = cross(v[i * 3 + 1].pos - v[i * 3].pos, v[i * 3 + 2].pos - v[i * 3].pos);
        if (dot(area[i], v[i * 3].normal) < 0)
            area[i] = -area[i];
        for (int k = 0; k < 3; k++)
            met[key(v[i * 3 + k].pos)].push_back(area[i]);
    }
    for (size_t i = 0; i < v.size(); i++) {
        Vec3 own = unit(area[i / 3], v[i].normal), sum{};
        for (auto n : met[key(v[i].pos)])
            if (dot(unit(n), own) > sharpest)
                sum += n;
        v[i].normal = unit(sum, own);
    }
}
// A block of rock: a box with every point pushed by noise. The top stays level enough to walk on.
// Below `wild` it gets rougher and rougher: for cliffs under a path.
inline void rock(Vertices& out, Vec3 c, Vec3 size, float rough, float cell = .7f, float tile = 3, float wild = -1e6f) {
    Vec3 h = size * .5f;
    float top = c.y + h.y;
    auto push = [&](Vec3 p) {
        auto n = [&](float s) { return (fbm(p * .55f + Vec3{s, s * 1.7f, s * .6f}, 4) - .47f) * 2; };
        Vec3 d{n(3), n(11), n(23)};
        bool up = p.y > top - .01f;
        float more = 1 + std::clamp((wild - p.y) * .3f, 0.f, 3.5f);
        Vec3 big = p * .13f;
        d += Vec3{fbm(big, 3) - .44f, 0, fbm(big + Vec3{7, 7, 7}, 3) - .44f} * (more - 1);
        return p + Vec3{d.x, up ? d.y * .12f - .03f : d.y, d.z} * (rough * more);
    };
    Vertices v;
    for (int axis = 0; axis < 3; axis++) {
        float along[3] = {size.x, size.y, size.z};
        int a = (axis + 1) % 3, b = (axis + 2) % 3;
        int na = std::max(1, int(along[a] / cell)), nb = std::max(1, int(along[b] / cell));
        for (float s : {-1.f, 1.f})
            for (int i = 0; i < na; i++)
                for (int j = 0; j < nb; j++) {
                    auto at = [&](int x, int y) {
                        float p[3];
                        p[axis] = s * along[axis] / 2;
                        p[a] = (float(x) / na - .5f) * along[a];
                        p[b] = (float(y) / nb - .5f) * along[b];
                        return push(c + Vec3{p[0], p[1], p[2]});
                    };
                    float d[3]{};
                    d[axis] = s;
                    Vec3 mid = (at(i, j) + at(i + 1, j + 1)) * .5f;
                    quad(v, at(i, j), at(i + 1, j), at(i + 1, j + 1), at(i, j + 1), mid - Vec3{d[0], d[1], d[2]}, tile);
                }
    }
    smooth(v);
    out.insert(out.end(), v.begin(), v.end());
}
// The zero surface of a distance field (surface nets). Smooth normals come from the field.
inline Vertices surface(const std::function<float(Vec3)>& f, Vec3 lo, Vec3 hi, float cell) {
    int n[3] = {int((hi.x - lo.x) / cell) + 2, int((hi.y - lo.y) / cell) + 2, int((hi.z - lo.z) / cell) + 2};
    auto id = [&](int x, int y, int z) { return (size_t(z) * n[1] + y) * n[0] + x; };
    auto point = [&](int x, int y, int z) { return lo + Vec3{x * cell, y * cell, z * cell}; };
    std::vector<float> d(size_t(n[0]) * n[1] * n[2]);
    spread(n[2], [&](int z) {
        for (int y = 0; y < n[1]; y++)
            for (int x = 0; x < n[0]; x++)
                d[id(x, y, z)] = f(point(x, y, z));
    });
    std::vector<int> index(d.size(), -1);
    std::vector<LitVertex> points;
    for (int z = 0; z + 1 < n[2]; z++)
        for (int y = 0; y + 1 < n[1]; y++)
            for (int x = 0; x + 1 < n[0]; x++) {
                Vec3 sum{};
                int count = 0;
                for (int e = 0; e < 12; e++) {
                    int axis = e / 4, u = e & 1, v = e >> 1 & 1;
                    int a[3], b[3];
                    a[axis] = 0, b[axis] = 1;
                    a[(axis + 1) % 3] = b[(axis + 1) % 3] = u;
                    a[(axis + 2) % 3] = b[(axis + 2) % 3] = v;
                    float da = d[id(x + a[0], y + a[1], z + a[2])], db = d[id(x + b[0], y + b[1], z + b[2])];
                    if ((da < 0) == (db < 0))
                        continue;
                    sum += mix(point(x + a[0], y + a[1], z + a[2]), point(x + b[0], y + b[1], z + b[2]), da / (da - db));
                    count++;
                }
                if (!count)
                    continue;
                Vec3 p = sum * (1.f / count);
                float h = cell * .5f;
                Vec3 g{f(p + Vec3{h, 0, 0}) - f(p - Vec3{h, 0, 0}), f(p + Vec3{0, h, 0}) - f(p - Vec3{0, h, 0}), f(p + Vec3{0, 0, h}) - f(p - Vec3{0, 0, h})};
                index[id(x, y, z)] = int(points.size());
                points.push_back({p, unit(g, {0, 1, 0})});
            }
    Vertices out;
    for (int z = 1; z + 1 < n[2]; z++)
        for (int y = 1; y + 1 < n[1]; y++)
            for (int x = 1; x + 1 < n[0]; x++)
                for (int axis = 0; axis < 3; axis++) {
                    int s[3] = {x, y, z};
                    s[axis]++;
                    if ((d[id(x, y, z)] < 0) == (d[id(s[0], s[1], s[2])] < 0))
                        continue;
                    int q[4];
                    for (int k = 0; k < 4; k++) {
                        int c[3] = {x, y, z};
                        c[(axis + 1) % 3] -= k == 1 || k == 2;
                        c[(axis + 2) % 3] -= k >= 2;
                        q[k] = index[id(c[0], c[1], c[2])];
                    }
                    for (int k : {0, 1, 2, 0, 2, 3})
                        out.push_back(points.at(q[k]));
                }
    return out;
}
// A free-standing rock: a worn block with noise in it.
inline void boulder(Vertices& out, Vec3 c, Vec3 size, float tile, int detail = 11) {
    float s = std::max({size.x, size.y, size.z}), least = std::min({size.x, size.y, size.z});
    auto f = [&](Vec3 p) {
        Vec3 d{std::abs(p.x) - size.x * .3f, std::abs(p.y) - size.y * .36f, std::abs(p.z) - size.z * .3f};
        float box = length({std::max(d.x, 0.f), std::max(d.y, 0.f), std::max(d.z, 0.f)}) + std::min(std::max({d.x, d.y, d.z}), 0.f) - least * .16f;
        Vec3 n = p * (2.6f / least) + c * 1.7f;
        return box - (fbm(n, 4) - .45f) * least * .62f;
    };
    for (auto& v : surface(f, size * -.75f, size * .75f, s / detail))
        out.push_back(vertex(c + v.pos, v.normal, tile));
}
inline float blendMin(float a, float b, float k) {
    float h = std::max(k - std::abs(a - b), 0.f) / k;
    return std::min(a, b) - h * h * k * .25f;
}
inline float capsule(Vec3 p, Vec3 a, Vec3 b, float ra, float rb) {
    Vec3 d = b - a;
    float l = dot(d, d), t = l > 1e-9f ? std::clamp(dot(p - a, d) / l, 0.f, 1.f) : 0;
    return length(p - a - d * t) - mix(ra, rb, t);
}

struct Surface {
    Image color, normal;
};
// height and tone (0 to 1) at (u, v) become a colour image and its normal map.
inline Surface paintSurface(int size, float depth, const std::function<std::pair<float, float>(float, float)>& f) {
    std::vector<float> height(size_t(size) * size);
    Surface s{{size, size, std::vector<uint8_t>(size_t(size) * size * 4)}, {size, size, std::vector<uint8_t>(size_t(size) * size * 4)}};
    spread(size, [&](int y) {
        for (int x = 0; x < size; x++) {
            auto [h, tone] = f((x + .5f) / size, (y + .5f) / size);
            size_t i = size_t(y) * size + x;
            height[i] = h;
            uint8_t c = uint8_t(std::clamp(tone, 0.f, 1.f) * 255);
            for (int k = 0; k < 3; k++)
                s.color.pixels[i * 4 + k] = c;
            s.color.pixels[i * 4 + 3] = 255;
        }
    });
    for (int y = 0; y < size; y++)
        for (int x = 0; x < size; x++) {
            auto h = [&](int a, int b) { return height[size_t((b + size) % size) * size + (a + size) % size]; };
            Vec3 n = unit(Vec3{(h(x - 1, y) - h(x + 1, y)) * depth, (h(x, y - 1) - h(x, y + 1)) * depth, 1});
            size_t i = (size_t(y) * size + x) * 4;
            s.normal.pixels[i] = uint8_t(n.x * 127 + 128), s.normal.pixels[i + 1] = uint8_t(n.y * 127 + 128);
            s.normal.pixels[i + 2] = uint8_t(n.z * 127 + 128), s.normal.pixels[i + 3] = 255;
        }
    return s;
}
// Layered rock. Little contrast at large scale, so that repeats do not show.
inline Surface rockSurface() {
    return paintSurface(1024, 11, [](float u, float v) {
        float warp = tiled(u, v, 4, 3, 21), fine = tiled(u, v, 24, 5, 1);
        float ridge = 1 - std::abs(tiled(u + warp * .08f, v, 9, 4, 50) * 2 - .94f) * 2.2f;
        float bed = noise(u * 5 + warp * 2, (v + warp * .06f) * 40, 3.5f, 0);
        // Blend the bedding out at the seam, where its warp does not repeat.
        float seam = ease(std::min({u, 1 - u, v, 1 - v}) * 12);
        float h = fine * .5f + std::max(ridge, 0.f) * .32f + mix(.5f, bed, seam) * .16f;
        return std::pair{h, .36f + fine * .5f + std::max(ridge, 0.f) * .22f + mix(.5f, bed, seam) * .08f};
    });
}
// Dressed stone without joints, for columns and statues.
inline Surface plainSurface() {
    return paintSurface(512, 4, [](float u, float v) {
        float n = tiled(u, v, 10, 6, 77), pits = std::max(0.f, tiled(u, v, 40, 2, 12) - .5f);
        return std::pair{n * .7f - pits * 1.2f, .55f + n * .5f - pits * .7f};
    });
}
// Cut blocks in rows with worn edges. Each row has its own joints.
inline Surface blockSurface(int columns, int rows, bool staggered) {
    return paintSurface(1024, 9, [=](float u, float v) {
        float wear = tiled(u, v, 12, 4, 40);
        float y = v * rows;
        int row = int(y);
        float x = std::fmod(u * columns + (staggered ? hash(row, 3, 9) + (row % 2) * .5f : 0), float(columns));
        int column = int(x);
        // Move the joints between blocks for unequal lengths.
        auto joint = [&](int c) { return c + (staggered ? (hash((c + columns) % columns, row, 5) - .5f) * .5f : 0); };
        if (x < joint(column))
            column--;
        else if (x >= joint(column + 1))
            column++;
        float fy = y - row;
        float edge = std::min(std::min(x - joint(column), joint(column + 1) - x) / columns, std::min(fy, 1 - fy) / rows) - wear * .007f;
        float face = ease(edge * 130), tint = hash((column + columns) % columns, row, 7);
        float grain = tiled(u, v, 20, 6, 60);
        return std::pair{face * .32f + grain * .5f + tint * .05f, mix(.42f, .56f + tint * .2f, face) * (.62f + grain * .75f)};
    });
}
inline Surface woodSurface() {
    return paintSurface(256, 5, [](float u, float v) {
        float grain = noise(u * 32, v * 3, 5.5f, 32) * .5f + noise(u * 64, v * 4, 9.5f, 64) * .3f;
        float gap = ease(std::min(std::fmod(u * 4, 1.f), 1 - std::fmod(u * 4, 1.f)) * 14);
        return std::pair{gap * .5f + grain * .5f, (.45f + grain * .5f) * mix(.35f, 1, gap)};
    });
}
} // namespace ember
