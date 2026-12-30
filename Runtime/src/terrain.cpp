#include <engine/studio.hpp>
#include <engine/math.hpp>
#include <random>
#include <unordered_map>
namespace engine {
namespace {
constexpr float highest = 4000;
float hash(int x, int z, uint32_t seed) {
    uint32_t h = uint32_t(x) * 374761393u + uint32_t(z) * 668265263u + seed * 2246822519u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return float((h ^ (h >> 16)) & 0xffffff) / 0xffffff;
}
// From Hyperion, TerrainNoise.cpp and TerrainNoise.hpp, MIT, (c) The Hyperion Contributors. See Docs/Borrowed-code.md.
uint32_t mixed(uint32_t v) {
    v = (v ^ (v >> 16)) * 0x7FEB352Du;
    v = (v ^ (v >> 15)) * 0x846CA68Bu;
    return v ^ (v >> 16);
}
float simplex(uint32_t seed, float x, float y) { // -1 to 1.
    static constexpr float ways[8][2]{{1, 1}, {-1, 1}, {1, -1}, {-1, -1}, {1, 0}, {-1, 0}, {0, 1}, {0, -1}};
    constexpr float F = .36602540378443865f, G = .21132486540518713f; // (sqrt(3) - 1) / 2 and (3 - sqrt(3)) / 6
    const float s = (x + y) * F;
    const int i = int(std::floor(x + s)), j = int(std::floor(y + s));
    const float t = float(i + j) * G, x0 = x - (float(i) - t), y0 = y - (float(j) - t);
    const int right = x0 > y0;
    auto corner = [&](int a, int b, float dx, float dy) {
        const float near_ = .5f - dx * dx - dy * dy;
        if (near_ <= 0)
            return 0.f;
        const auto& way = ways[mixed(mixed(seed * 0x9E3779B9u + uint32_t(a) * 0x85EBCA6Bu) + uint32_t(b) * 0xC2B2AE35u) & 7];
        return near_ * near_ * near_ * near_ * (way[0] * dx + way[1] * dy);
    };
    return 70 * (corner(i, j, x0, y0) + corner(i + right, j + 1 - right, x0 - float(right) + G, y0 - float(1 - right) + G) + corner(i + 1, j + 1, x0 - 1 + 2 * G, y0 - 1 + 2 * G));
}
uint32_t octaveSeed(uint32_t seed, int octave, uint32_t salt) { return mixed(seed + (uint32_t(octave) + 1) * 0x9E3779B9u + salt * 0x85EBCA77u); }
float layered(uint32_t seed, float x, float y, int octaves) {
    float sum = 0, force = 1, f = 1, all = 0;
    for (int o = 0; o < octaves; o++, force *= .5f, f *= 2)
        sum += force * simplex(octaveSeed(seed, o, 0), x * f, y * f), all += force;
    return sum / std::max(all, 1e-6f);
}
float ridged(uint32_t seed, float x, float y, int octaves) { // Sharp where the noise goes through 0, and rough only near those lines.
    float sum = 0, force = 1, f = 1, all = 0, weight = 1;
    for (int o = 0; o < octaves; o++, force *= .4f, f *= 2.02f) {
        float signal = 1 - std::abs(simplex(octaveSeed(seed, o, 1), x * f, y * f));
        signal *= signal * weight;
        weight = std::clamp(signal * 2, 0.f, 1.f);
        sum += signal * force, all += force;
    }
    return sum / std::max(all, 1e-6f);
}
} // namespace
float noise(float x, float z, uint32_t seed) {
    float fx = std::floor(x), fz = std::floor(z);
    int i = int(fx), k = int(fz);
    float u = ease(x - fx), v = ease(z - fz);
    return mix(mix(hash(i, k, seed), hash(i + 1, k, seed), u), mix(hash(i, k + 1, seed), hash(i + 1, k + 1, seed), u), v);
}
static bool allowed(int cells) { return cells >= 32 && cells <= Terrain::mostCells && !(cells & (cells - 1)); }
Terrain::Terrain(int n, float meters) : cells(n), size(meters) {
    if (!allowed(n) || !(meters >= 8 && meters <= 4096))
        throw std::invalid_argument("Use 32, 64, 128, 256, 512, 1024 or 2048 cells and 8 to 4096 meters");
    heights.assign(size_t(n + 1) * (n + 1), 0);
    weights.assign(heights.size(), {255, 0, 0, 0});
    layers[0].color = {.13f, .19f, .06f};
    layers[1].color = {.23f, .15f, .08f};
    layers[2].color = {.24f, .23f, .22f};
    layers[3].color = {.55f, .44f, .27f};
}
void Terrain::validate(const Terrain* known) const {
    if (!allowed(cells) || !(size >= 8 && size <= 4096) ||
        heights.size() != size_t(cells + 1) * (cells + 1) || weights.size() != heights.size() || (!holes.empty() && holes.size() != heights.size()) || (!cover.empty() && cover.size() != heights.size()))
        throw std::runtime_error("Invalid terrain size");
    for (size_t k = 0; k < heights.parts(); k++)
        if (!(known && heights.shares(known->heights, k)) && !std::ranges::all_of(heights.part(k), [](float h) { return std::abs(h) <= highest; }))
            throw std::runtime_error("Terrain heights go from -4000 to 4000 meters");
    for (size_t k = 0; k < weights.parts(); k++)
        if (!(known && weights.shares(known->weights, k)) && !std::ranges::all_of(weights.part(k), [](auto& w) { return w[0] + w[1] + w[2] + w[3] == 255; }))
            throw std::runtime_error("Invalid terrain layers");
    for (auto& l : layers)
        if (!(l.tile >= .05f && l.tile <= 1000) || !(std::min({l.color.r, l.color.g, l.color.b}) >= 0) || !std::isfinite(l.color.r + l.color.g + l.color.b))
            throw std::runtime_error("Invalid terrain layer");
    if (!(blend >= 0 && blend <= 1))
        throw std::runtime_error("The layers of a terrain meet by height from 0 to 1");
    if (kinds.size() > mostKinds || plants.size() > mostPlants)
        throw std::runtime_error("A terrain has at most " + std::to_string(mostKinds) + " kinds of plants and " + std::to_string(mostPlants) + " plants");
    for (auto& k : kinds)
        if (k.object < 0 || !(k.spacing >= .05f && k.spacing <= 1000) || !(k.smallest >= .01f && k.smallest <= k.largest && k.largest <= 100) ||
            !(k.steep >= 0 && k.steep <= 100) || !(k.distance >= 1 && k.distance <= 10000) || !(k.trunk >= 0 && k.trunk <= 50) || !(k.sway >= 0 && k.sway <= .5f) ||
            !(k.canopy >= 0 && k.canopy <= 100) || !(k.density >= 0 && k.density <= 40) || !(k.clump >= .1f && k.clump <= 1000) || !(k.gather >= 0 && k.gather <= 1) || !(k.shade >= -1 && k.shade <= 1) ||
            !(k.lowest <= k.highest) || !std::isfinite(k.lowest + k.highest) || !std::ranges::all_of(k.layers, [](float v) { return v >= 0 && v <= 1; }) || (k.density > 0 && k.distance > 1000))
            throw std::runtime_error("Invalid kind of plant");
    for (auto& p : plants)
        if (p.kind < 0 || p.kind >= int(kinds.size()) || kinds[size_t(p.kind)].density > 0 || !(std::abs(p.x) <= size && std::abs(p.z) <= size) || !(p.size > 0 && p.size <= 100) || !std::isfinite(p.turn))
            throw std::runtime_error("Invalid plant");
}
std::pair<float, float> Terrain::extent() const {
    std::pair out{heights[0], heights[0]};
    for (size_t k = 0; k < heights.parts(); k++) {
        const auto [low, high] = std::ranges::minmax(heights.part(k));
        out = {std::min(out.first, low), std::max(out.second, high)};
    }
    return out;
}
Terrain Terrain::coarse(int most) const {
    if (cells <= most)
        return *this;
    Terrain out(most, size);
    out.layers = layers, out.blend = blend;
    if (!holes.empty())
        out.holes.assign(out.heights.size(), 0);
    const int step = cells / most;
    for (int z = 0; z <= most; z++)
        for (int x = 0; x <= most; x++) {
            const size_t to = size_t(z) * size_t(most + 1) + size_t(x), from = size_t(z * step) * size_t(cells + 1) + size_t(x * step);
            out.heights[to] = heights[from], out.weights[to] = weights[from];
            if (!holes.empty())
                out.holes[to] = holes[from];
        }
    return out;
}
size_t Terrain::plant(int kind, float x, float z, float radius, float tries, uint32_t seed) {
    if (kind < 0 || kind >= int(kinds.size()) || kinds[size_t(kind)].density > 0 || !(radius > 0) || !(tries > 0 && tries <= 100) || !std::isfinite(x + z + radius))
        throw std::invalid_argument("Invalid planting");
    auto& k = kinds[kind];
    // The part of the circle's square that is on the terrain.
    float half = size / 2, x0 = std::max(x - radius, -half), x1 = std::min(x + radius, half), z0 = std::max(z - radius, -half), z1 = std::min(z + radius, half);
    if (x0 >= x1 || z0 >= z1)
        return 0;
    // Plants near the circle, in squares of the spacing: only the squares around a place can hold one too close.
    std::unordered_map<int64_t, std::vector<std::pair<float, float>>> near;
    auto square = [&](float px, float pz, int dx = 0, int dz = 0) {
        return (int64_t(std::floor(px / k.spacing)) + dx) * 0x100000000ll + int64_t(std::floor(pz / k.spacing)) + dz;
    };
    for (auto& p : plants)
        if (p.kind == kind && p.x > x0 - k.spacing && p.x < x1 + k.spacing && p.z > z0 - k.spacing && p.z < z1 + k.spacing)
            near[square(p.x, p.z)].push_back({p.x, p.z});
    uint32_t state = seed * 2654435761u + 12345;
    auto random = [&] { // xorshift32: the low bits of a simple generator repeat.
        state ^= state << 13, state ^= state >> 17, state ^= state << 5;
        return float((state * 0x2545F491u) >> 8) / float(1 << 24);
    };
    state += !state;
    auto count = std::min(4e6, std::ceil(double(tries) * (x1 - x0) * (z1 - z0) / (double(k.spacing) * k.spacing)));
    float step = size / cells / 2;
    size_t before = plants.size();
    for (double i = 0; i < count && plants.size() < mostPlants; i++) {
        Plant p{mix(x0, x1, random()), mix(z0, z1, random()), random() * 2 * pi, mix(k.smallest, k.largest, random()), kind};
        if ((p.x - x) * (p.x - x) + (p.z - z) * (p.z - z) > radius * radius ||
            std::hypot(height(p.x + step, p.z) - height(p.x - step, p.z), height(p.x, p.z + step) - height(p.x, p.z - step)) > k.steep * 2 * step)
            continue;
        bool free = !hole(int((p.x + half) / step / 2), int((p.z + half) / step / 2));
        for (int dz = -1; dz <= 1 && free; dz++)
            for (int dx = -1; dx <= 1 && free; dx++)
                if (auto it = near.find(square(p.x, p.z, dx, dz)); it != near.end())
                    for (auto& [ox, oz] : it->second)
                        free &= (p.x - ox) * (p.x - ox) + (p.z - oz) * (p.z - oz) >= k.spacing * k.spacing;
        if (!free)
            continue;
        near[square(p.x, p.z)].push_back({p.x, p.z});
        plants.push_back(p);
    }
    return plants.size() - before;
}
size_t Terrain::clear(int kind, float x, float z, float radius) {
    return std::erase_if(plants, [&](auto& p) {
        return (kind < 0 || p.kind == kind) && (p.x - x) * (p.x - x) + (p.z - z) * (p.z - z) <= radius * radius;
    });
}
bool Terrain::hole(int x, int z) const {
    if (holes.empty())
        return false;
    x = std::clamp(x, 0, cells - 1), z = std::clamp(z, 0, cells - 1);
    const size_t p = size_t(z) * (cells + 1) + x;
    return holes[p] || holes[p + 1] || holes[p + cells + 1] || holes[p + cells + 2];
}
float Terrain::height(float x, float z) const {
    float k = cells / size;
    x = std::clamp((x + size / 2) * k, 0.f, float(cells)), z = std::clamp((z + size / 2) * k, 0.f, float(cells));
    int i = std::min(int(x), cells - 1), j = std::min(int(z), cells - 1);
    float u = x - i, v = z - j;
    const size_t p = size_t(j) * (cells + 1) + i;
    float a = heights[p], b = heights[p + 1], c = heights[p + cells + 1], d = heights[p + cells + 2];
    return v >= u ? a + (d - c) * u + (c - a) * v : a + (b - a) * u + (d - b) * v; // Jolt splits cells the same way.
}
std::optional<float> Terrain::raycast(Vec3 eye, Vec3 ray, bool filled) const {
    // In grid units along x and z. Walks the cells under the ray and meets the two planes of each.
    float k = cells / size, ox = (eye.x + size / 2) * k, oz = (eye.z + size / 2) * k, dx = ray.x * k, dz = ray.z * k;
    float from = 0, to = INFINITY;
    for (auto [o, d] : {std::pair{ox, dx}, std::pair{oz, dz}}) {
        if (std::abs(d) < 1e-9f) {
            if (o < 0 || o > cells)
                return {};
            continue;
        }
        float a = -o / d, b = (cells - o) / d;
        from = std::max(from, std::min(a, b)), to = std::min(to, std::max(a, b));
    }
    if (!(from <= to))
        return {};
    auto cell = [&](float o, float d) { return std::clamp(int(std::floor(o + d * from + (d > 0 ? 1e-4f : d < 0 ? -1e-4f : 0))), 0, cells - 1); };
    int i = cell(ox, dx), j = cell(oz, dz);
    for (int guard = 0; guard < 2 * cells + 4; guard++) {
        const size_t p = size_t(j) * (cells + 1) + i;
        float a = heights[p], b = heights[p + 1], c = heights[p + cells + 1], d = heights[p + cells + 2], best = INFINITY;
        for (bool second : {false, true}) {
            // Height = a + sx * u + sz * v inside this triangle.
            float sx = second ? b - a : d - c, sz = second ? d - b : c - a;
            float slope = ray.y - sx * dx - sz * dz;
            if (std::abs(slope) < 1e-9f)
                continue;
            float t = (a + sx * (ox - i) + sz * (oz - j) - eye.y) / slope, u = ox + dx * t - i, v = oz + dz * t - j;
            constexpr float e = 1e-3f;
            if (t > 0 && t < best && u >= -e && v >= -e && u <= 1 + e && v <= 1 + e && (second ? u >= v - e : v >= u - e))
                best = t;
        }
        if (best < INFINITY && (filled || !hole(i, j)))
            return best;
        float nx = dx > 0 ? (i + 1 - ox) / dx : dx < 0 ? (i - ox) / dx : INFINITY, nz = dz > 0 ? (j + 1 - oz) / dz : dz < 0 ? (j - oz) / dz : INFINITY;
        if (nx <= nz)
            i += dx > 0 ? 1 : -1;
        else
            j += dz > 0 ? 1 : -1;
        if (std::min(nx, nz) == INFINITY || i < 0 || j < 0 || i >= cells || j >= cells)
            return {};
    }
    return {};
}
std::vector<LitVertex> Terrain::mesh(int x0, int z0, int width, int depth) const {
    if (x0 < 0 || z0 < 0 || width < 1 || depth < 1 || x0 + width > cells || z0 + depth > cells)
        throw std::invalid_argument("Outside the terrain");
    float step = size / cells;
    auto at = [&](int x, int z) { return heights[size_t(std::clamp(z, 0, cells)) * (cells + 1) + std::clamp(x, 0, cells)]; };
    std::vector<LitVertex> points;
    points.reserve(size_t(width + 1) * (depth + 1));
    for (int z = z0; z <= z0 + depth; z++)
        for (int x = x0; x <= x0 + width; x++) {
            LitVertex v{};
            v.pos = {x * step - size / 2, at(x, z), z * step - size / 2};
            v.normal = unit(Vec3{at(x - 1, z) - at(x + 1, z), 2 * step, at(x, z - 1) - at(x, z + 1)});
            v.u = float(x) / cells, v.v = float(z) / cells;
            points.push_back(v);
        }
    std::vector<LitVertex> out;
    out.reserve(size_t(width) * depth * 6);
    for (int z = 0; z < depth; z++)
        for (int x = 0; x < width; x++) {
            size_t a = size_t(z) * (width + 1) + x, c = a + width + 1;
            const bool open = hole(x0 + x, z0 + z); // Then without a surface: the number of triangles stays the same.
            for (auto i : {a, c, c + 1, a, c + 1, a + 1})
                out.push_back(points[open ? a : i]);
        }
    return out;
}
std::vector<LitVertex> Terrain::tile(int x0, int z0, int width, int step, float skirt) const {
    if (x0 < 0 || z0 < 0 || width < 1 || step < 1 || x0 + width * step > cells || z0 + width * step > cells)
        throw std::invalid_argument("Outside the terrain");
    const float meters = size / float(cells);
    auto at = [&](int x, int z) { return heights[size_t(std::clamp(z, 0, cells)) * size_t(cells + 1) + size_t(std::clamp(x, 0, cells))]; };
    std::vector<LitVertex> points, out;
    points.reserve(size_t(width + 1) * size_t(width + 1)), out.reserve(size_t(width) * size_t(width + 4) * 6);
    for (int k = 0; k <= width; k++)
        for (int i = 0; i <= width; i++) {
            const int x = x0 + i * step, z = z0 + k * step;
            LitVertex v{};
            v.pos = {float(x) * meters - size / 2, at(x, z), float(z) * meters - size / 2};
            v.normal = unit(Vec3{at(x - step, z) - at(x + step, z), 2 * meters * float(step), at(x, z - step) - at(x, z + step)});
            v.u = float(x) / float(cells), v.v = float(z) / float(cells);
            points.push_back(v);
        }
    for (int z = 0; z < width; z++)
        for (int x = 0; x < width; x++) {
            const size_t a = size_t(z * (width + 1) + x), c = a + size_t(width) + 1;
            const bool open = step == 1 && hole(x0 + x, z0 + z);
            for (auto i : {a, c, c + 1, a, c + 1, a + 1})
                out.push_back(points[open ? a : i]);
        }
    const bool inside[]{z0 > 0, z0 + width * step < cells, x0 > 0, x0 + width * step < cells};
    for (int side = 0; side < 4; side++)
        for (int i = 0; inside[side] && skirt > 1e-4f && i < width; i++) {
            auto corner = [&](int n) { return points[size_t(side < 2 ? (side ? width : 0) * (width + 1) + n : n * (width + 1) + (side == 3 ? width : 0))]; };
            LitVertex a = corner(i), b = corner(i + 1), c = a, d = b;
            c.pos.y -= skirt, d.pos.y -= skirt;
            out.insert(out.end(), {a, c, d, a, d, b});
        }
    return out;
}
std::vector<LitVertex> Terrain::mesh() const { return mesh(0, 0, cells, cells); }
DetailedMesh Terrain::detailed(int x0, int z0, int width) const {
    DetailedMesh out{mesh(x0, z0, width, width), {}, {}, {}};
    auto& v = out.vertices;
    bool open = false;
    for (int i = 0; i < width * width; i++)
        open |= hole(x0 + i % width, z0 + i / width);
    const int most = open ? 1 : 8;
    auto place = [&](int x, int z) { return x0 + x + size_t(z0 + z) * (cells + 1); };
    auto point = [&](int x, int z) { // As in the full mesh: the first corner of a cell, or the last ones of the cells before it.
        const int cx = std::min(x, width - 1), cz = std::min(z, width - 1);
        return v[size_t(cz * width + cx) * 6 + (x > cx ? (z > cz ? 2 : 5) : z > cz ? 1 : 0)];
    };
    // How far a level is from the field. sides: only there, where both neighbors find the same.
    float errors[4]{}, sides[4]{};
    for (int k = 1; 1 << k <= most; k++) {
        const int s = 1 << k;
        errors[k] = errors[k - 1];
        for (int z = 0; z <= width; z++)
            for (int x = 0; x <= width; x++) {
                const int cx = std::min(x / s * s, width - s), cz = std::min(z / s * s, width - s);
                const float a = heights[place(cx, cz)], b = heights[place(cx + s, cz)], c = heights[place(cx, cz + s)], d = heights[place(cx + s, cz + s)];
                const float u = float(x - cx) / s, w = float(z - cz) / s;
                errors[k] = std::max(errors[k], std::abs((w > u ? a + (c - a) * w + (d - c) * u : a + (b - a) * u + (d - b) * w) - heights[place(x, z)]));
            }
    }
    for (int s = 2; s <= 8; s *= 2) // The neighbor can be coarse where this one is not, so without a look at `most`.
        for (int i = 0; i < width; i++) {
            const int from = i / s * s;
            const float t = float(i - from) / s;
            auto off = [&](size_t a, size_t b, size_t at) { return std::abs(mix(heights[a], heights[b], t) - heights[at]); };
            sides[0] = std::max(sides[0], off(place(from, 0), place(from + s, 0), place(i, 0)));
            sides[1] = std::max(sides[1], off(place(from, width), place(from + s, width), place(i, width)));
            sides[2] = std::max(sides[2], off(place(0, from), place(0, from + s), place(0, i)));
            sides[3] = std::max(sides[3], off(place(width, from), place(width, from + s), place(width, i)));
        }
    const bool inside[]{z0 > 0, z0 + width < cells, x0 > 0, x0 + width < cells};
    const uint32_t full = uint32_t(v.size());
    for (int k = 0; 1 << k <= most; k++) {
        const int s = 1 << k;
        const auto first = uint32_t(v.size());
        for (int z = 0; z < width; z += s)
            for (int x = 0; x < width; x += s)
                if (!k)
                    std::copy_n(std::vector<LitVertex>(v.begin() + (z * width + x) * 6, v.begin() + (z * width + x) * 6 + 6).begin(), 6, std::back_inserter(v));
                else
                    for (auto [i, j] : {std::pair{0, 0}, {0, 1}, {1, 1}, {0, 0}, {1, 1}, {1, 0}})
                        v.push_back(point(x + i * s, z + j * s));
        for (int side = 0; side < 4; side++)
            if (inside[side] && sides[side] > 1e-4f)
                for (int i = 0; i < width; i += s) {
                    auto corner = [&](int at) { return side < 2 ? point(at, side ? width : 0) : point(side == 3 ? width : 0, at); };
                    LitVertex a = corner(i), b = corner(i + s), c = a, d = b;
                    c.pos.y -= 2 * sides[side], d.pos.y -= 2 * sides[side];
                    v.insert(v.end(), {a, c, d, a, d, b});
                }
        out.levels.push_back({first, uint32_t(v.size()) - first, errors[k]});
    }
    v.erase(v.begin(), v.begin() + full); // The full one again, now with its skirts.
    for (auto& l : out.levels)
        l.first -= full;
    return out;
}
void Terrain::apply(const Brush& b) {
    if (!(b.radius > 0) || !std::isfinite(b.x + b.z + b.amount + b.height + b.radius) || b.layer < 0 || b.layer > 3)
        throw std::invalid_argument("Invalid terrain brush");
    float step = size / cells;
    const bool cuts = b.kind == Brush::Kind::Hole;
    const float radius = cuts ? std::max(b.radius, step * .71f) : b.radius; // Always reaches a point.
    if (cuts && holes.empty())
        holes.assign(heights.size(), 0);
    if (b.kind == Brush::Kind::Grow && cover.empty())
        cover.assign(heights.size(), 128);
    auto low = [&](float p) { return std::clamp(int(std::ceil((p - radius + size / 2) / step)), 0, cells); };
    auto high = [&](float p) { return std::clamp(int(std::floor((p + radius + size / 2) / step)), 0, cells); };
    auto old = b.kind == Brush::Kind::Smooth ? heights : Field<float>{};
    const auto& before = old;
    for (int z = low(b.z); z <= high(b.z); z++)
        for (int x = low(b.x); x <= high(b.x); x++) {
            float dx = x * step - size / 2 - b.x, dz = z * step - size / 2 - b.z, d = (dx * dx + dz * dz) / (radius * radius);
            if (d >= 1)
                continue;
            float force = (1 - d) * (1 - d) * b.amount, part = std::clamp(force, 0.f, 1.f);
            size_t i = size_t(z) * (cells + 1) + x;
            if (cuts)
                holes[i] = b.amount > 0;
            else if (b.kind == Brush::Kind::Raise)
                heights[i] = std::clamp(heights[i] + force, -highest, highest);
            else if (b.kind == Brush::Kind::Flatten)
                heights[i] = mix(heights[i], std::clamp(b.height, -highest, highest), part);
            else if (b.kind == Brush::Kind::Smooth) {
                float sum = 0;
                for (int j = -1; j <= 1; j++)
                    for (int k = -1; k <= 1; k++)
                        sum += before[size_t(std::clamp(z + j, 0, cells)) * (cells + 1) + std::clamp(x + k, 0, cells)];
                heights[i] = mix(heights[i], sum / 9, part);
            } else if (b.kind == Brush::Kind::Grow) {
                const float to = b.amount < 0 ? 0.f : 255.f, way = 1 - std::pow(1 - std::min(std::abs(force) * 1.5f, 1.f), 2.f);
                cover[i] = uint8_t(b.amount < 0 ? std::floor(mix(float(cover[i]), to, way)) : std::ceil(mix(float(cover[i]), to, way)));
            } else {
                auto& w = weights[i];
                int rest = 0;
                for (int k = 0; k < 4; k++)
                    if (k != b.layer)
                        rest += w[k] = uint8_t(w[k] * (1 - part)); // Rounds down, so weak strokes also finish.
                w[b.layer] = uint8_t(255 - rest);
            }
        }
    if (!cuts)
        return;
    std::erase_if(plants, [&](auto& p) { return hole(int((p.x + size / 2) / step), int((p.z + size / 2) / step)); });
    if (std::ranges::find(holes, 1) == holes.end())
        holes.clear();
}
void Terrain::hills(uint32_t seed, float top, float width) {
    if (!(std::abs(top) <= highest / 2) || !(width >= 1 && width <= 100000))
        throw std::invalid_argument("Invalid hills");
    float step = size / cells;
    for (int z = 0; z <= cells; z++)
        for (int x = 0; x <= cells; x++) {
            float sum = 0, force = 1, all = 0, f = 1 / width;
            for (uint32_t o = 0; o < 5 && step * f < .5f; o++, f *= 2.03f, force *= .38f)
                sum += force * noise(x * step * f + 17.3f * o, z * step * f - 9.1f * o, seed + o), all += force;
            float h = all > 0 ? sum / all : 0;
            heights[size_t(z) * (cells + 1) + x] = top * h * h * (3 - 2 * h);
        }
}
// From Hyperion, TerrainGenerator::SampleProceduralBaseHeight, MIT, (c) The Hyperion Contributors. See Docs/Borrowed-code.md.
void Terrain::mountains(uint32_t seed, float top, float width) {
    if (!(std::abs(top) <= highest / 2) || !(width >= 1 && width <= 100000))
        throw std::invalid_argument("Invalid mountains");
    const float step = size / float(cells), warp = 1 / (width * 1.57f), region = 1 / (width * 3.14f), low = 1 / (width * .57f), high = 1 / width;
    auto octaves = [&](float f, int most) { // Without those that are finer than the cells.
        int n = 1;
        for (f *= 2; n < most && step * f < .5f; f *= 2)
            n++;
        return n;
    };
    auto smooth = [](float from, float to, float v) { return ease((v - from) / (to - from)); };
    const int warps = octaves(warp, 3), regions = octaves(region, 3), lows = octaves(low, 6), highs = octaves(high * .6f, 6), ridges = octaves(high, 4);
    for (int z = 0; z <= cells; z++)
        for (int x = 0; x <= cells; x++) {
            const float wx = float(x) * step, wz = float(z) * step;
            const float px = wx + layered(seed ^ 0x51ED2701u, wx * warp + 11.3f, wz * warp + 7.7f, warps) * width * .114f;
            const float pz = wz + layered(seed ^ 0x68BC21EBu, wx * warp + 3.1f, wz * warp + 17.9f, warps) * width * .114f;
            float h = layered(seed ^ 0x11F0A3E9u, px * low, pz * low, lows) * .083f;
            if (const float mask = smooth(.2f, .55f, layered(seed ^ 0x77E1D2A4u, wx * region, wz * region, regions) * .5f + .5f); mask > 0) {
                const float massif = layered(seed ^ 0x3A1F77C3u, px * high * .6f, pz * high * .6f, highs) * .5f + .5f;
                h += mask * std::pow(smooth(.2f, .85f, massif), 1.3f) * (.6f + .4f * ridged(seed ^ 0x22B7C9F5u, px * high, pz * high, ridges));
            }
            heights[size_t(z) * size_t(cells + 1) + size_t(x)] = top * h;
        }
}
void Terrain::follow(const std::vector<Vec3>& line, float half, float soft, bool bridges) {
    const float step = size / float(cells), all = half + step + soft;
    std::vector<std::pair<float, float>> near_(heights.size(), {INFINITY, 0}); // How far the line is, and its height there.
    for (size_t k = 0; k + 1 < line.size(); k++) {
        const Vec3 a = line[k], b = line[k + 1], way = flat(b - a);
        auto cell = [&](float p, bool up) { return std::clamp(int(up ? std::floor((p + size / 2) / step) : std::ceil((p + size / 2) / step)), 0, cells); };
        for (int z = cell(std::min(a.z, b.z) - all, false); z <= cell(std::max(a.z, b.z) + all, true); z++)
            for (int x = cell(std::min(a.x, b.x) - all, false); x <= cell(std::max(a.x, b.x) + all, true); x++) {
                const Vec3 p{float(x) * step - size / 2 - a.x, 0, float(z) * step - size / 2 - a.z};
                const float t = std::clamp(dot(p, way) / std::max(dot(way, way), 1e-6f), 0.f, 1.f), away = length(p - way * t);
                auto& best = near_[size_t(z) * size_t(cells + 1) + size_t(x)];
                if (away < best.first)
                    best = {away, mix(a.y, b.y, t)};
            }
    }
    for (size_t i = 0; i < heights.size(); i++) {
        const auto [away, to] = near_[i];
        if (away >= all)
            continue;
        const float gap = bridges ? 1 - ease((to - heights[i] - 2) / 2) : 1;
        heights[i] = mix(heights[i], std::clamp(to, -highest, highest), gap * (1 - ease((away - half - step) / std::max(soft, .01f))));
    }
}
// The method of Hans Theobald Beyer, "Implementation of a method for hydraulic erosion" (2015). The code is our own.
void Terrain::erode(int drops, uint32_t seed) {
    if (drops < 0 || drops > 2'000'000)
        throw std::invalid_argument("Use 0 to 2000000 drops");
    const float step = size / float(cells);
    const int row = cells + 1;
    auto at = [&](int x, int z) -> float& { return heights[size_t(z * row + x)]; };
    std::minstd_rand random(seed + 1);
    auto part = [&] { return float(random() % 1'000'003) / 1'000'003; };
    auto leave = [&](int cx, int cz, float u, float v, float soil) {
        at(cx, cz) += soil * (1 - u) * (1 - v) * step, at(cx + 1, cz) += soil * u * (1 - v) * step, at(cx, cz + 1) += soil * (1 - u) * v * step, at(cx + 1, cz + 1) += soil * u * v * step;
    };
    for (int d = 0; d < drops; d++) {
        float x = part() * float(cells), z = part() * float(cells), wayX = 0, wayZ = 0, speed = 1, water = 1, soil = 0;
        for (int life = 0; life < 48; life++) {
            const int cx = std::min(int(x), cells - 1), cz = std::min(int(z), cells - 1);
            const float u = x - float(cx), v = z - float(cz), a = at(cx, cz), b = at(cx + 1, cz), c = at(cx, cz + 1), e = at(cx + 1, cz + 1);
            const float slopeX = mix(b - a, e - c, v) / step, slopeZ = mix(c - a, e - b, u) / step, before = mix(mix(a, b, u), mix(c, e, u), v);
            wayX = wayX * .1f - slopeX * .9f, wayZ = wayZ * .1f - slopeZ * .9f;
            const float l = std::sqrt(wayX * wayX + wayZ * wayZ);
            if (l < 1e-5f || life == 47) { // It dries up.
                leave(cx, cz, u, v, soil);
                break;
            }
            wayX /= l, wayZ /= l, x += wayX, z += wayZ;
            if (x < 0 || z < 0 || x >= float(cells) || z >= float(cells))
                break;
            const int nx = int(x), nz = int(z);
            const float nu = x - float(nx), nv = z - float(nz);
            const float fall = (mix(mix(at(nx, nz), at(nx + 1, nz), nu), mix(at(nx, nz + 1), at(nx + 1, nz + 1), nu), nv) - before) / step; // Heights count in cells.
            const float most = std::max(-fall, .01f) * speed * water * 2;
            if (soil > most || fall > 0) { // It leaves soil, and never makes a hill in front of itself.
                const float drop = fall > 0 ? std::min(fall, soil) : (soil - most) * .3f;
                soil -= drop;
                leave(cx, cz, u, v, drop);
            } else {
                const float take = std::min((most - soil) * .1f, -fall);
                float all = 0;
                auto around = [&](auto fn) { // Over some cells, or it digs a hole of one point.
                    for (int j = std::max(0, cz - 2); j <= std::min(cells, cz + 3); j++)
                        for (int i = std::max(0, cx - 2); i <= std::min(cells, cx + 3); i++)
                            if (const float near_ = 2.5f - std::hypot(float(i) - (float(cx) + u), float(j) - (float(cz) + v)); near_ > 0)
                                fn(i, j, near_);
                };
                around([&](int, int, float w) { all += w; });
                const float floor = before + fall * step; // Water digs no deeper than where it flows to.
                around([&](int i, int j, float w) {
                    const float dug = std::clamp(at(i, j) - floor, 0.f, take * w / all * step);
                    at(i, j) -= dug, soil += dug / step;
                });
            }
            speed = std::min(2.f, std::sqrt(std::max(0.f, speed * speed - fall * 4))), water *= .98f;
        }
    }
    for (float& h : heights)
        h = std::clamp(h, -highest, highest);
}
// From Doriax, TerrainErosion::thermal, MIT, (c) Eduardo Doria and contributors. See Docs/Borrowed-code.md.
void Terrain::slump(int passes, float degrees) {
    if (passes < 0 || passes > 1000 || !(degrees >= 1 && degrees <= 89))
        throw std::invalid_argument("Use 0 to 1000 passes and a slope from 1 to 89 degrees");
    const int width = cells + 1;
    const float limit = std::tan(degrees * 3.14159265f / 180) * size / float(cells), rate = .5f;
    auto next = heights.flat();
    auto add = [&](int x, int y, float amount) {
        float& value = next[size_t(y) * width + x];
        const float previous = value;
        value = std::clamp(value + amount, -highest, highest);
        return value - previous;
    };
    for (int pass = 0; pass < passes; pass++) {
        // Neighbours are read from a copy so the pass doesn't depend on the order of the points.
        const auto source = next;
        auto sourceAt = [&](int x, int y) { return source[size_t(y) * width + x]; };
        bool any = false;
        for (int y = 0; y < width; y++)
            for (int x = 0; x < width; x++) {
                const float current = sourceAt(x, y);
                const int offsets[4][2] = {{-1, 0}, {1, 0}, {0, -1}, {0, 1}};
                float excess[4] = {}, total = 0;
                for (int n = 0; n < 4; n++) {
                    const int nx = x + offsets[n][0], ny = y + offsets[n][1];
                    if (nx < 0 || ny < 0 || nx >= width || ny >= width)
                        continue;
                    const float difference = current - sourceAt(nx, ny);
                    if (difference > limit) {
                        excess[n] = difference - limit;
                        total += excess[n];
                    }
                }
                if (total <= 0)
                    continue;
                any = true;
                const float moved = total * .5f * rate;
                for (int n = 0; n < 4; n++) {
                    if (excess[n] <= 0)
                        continue;
                    const float share = moved * (excess[n] / total);
                    const float landed = add(x + offsets[n][0], y + offsets[n][1], share);
                    add(x, y, -landed);
                }
            }
        if (!any)
            break;
    }
    heights = Field<float>(next);
}
void Terrain::paintBySlope() {
    float step = size / cells, bottom = extent().first, top = extent().second;
    auto at = [&, from = heights](int x, int z) { return from[size_t(std::clamp(z, 0, cells)) * (cells + 1) + std::clamp(x, 0, cells)]; };
    for (int z = 0; z <= cells; z++)
        for (int x = 0; x <= cells; x++) {
            float slope = std::hypot(at(x + 1, z) - at(x - 1, z), at(x, z + 1) - at(x, z - 1)) / (2 * step);
            float spot = noise(x * step / 7, z * step / 7, 99) - .5f;
            float rock = ease((slope + spot * .2f - .62f) / .2f), earth = ease((slope + spot * .25f - .36f) / .2f) * (1 - rock);
            float sand = top - bottom > 1 ? ease((.12f - (at(x, z) - bottom) / (top - bottom) + spot * .06f) / .07f) * (1 - rock - earth) : 0;
            auto& w = weights[size_t(z) * (cells + 1) + x];
            w[1] = uint8_t(earth * 255), w[2] = uint8_t(rock * 255), w[3] = uint8_t(std::max(sand, 0.f) * 255);
            w[0] = uint8_t(255 - std::min(255, w[1] + w[2] + w[3]));
        }
}
} // namespace engine
