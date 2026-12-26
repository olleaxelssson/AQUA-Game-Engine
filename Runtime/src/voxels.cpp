#include "engine/voxels.hpp"
#include "engine/component.hpp"
#include "engine/flat.hpp"
#include "engine/log.hpp"
#include "engine/math.hpp"
#include "engine/surface.hpp"
#include "internal.hpp"
#include <algorithm>
#include <charconv>
#include <cmath>
#include <mutex>
namespace engine {
namespace {
float corner(int i, int j, int k, uint32_t seed) { // -1 to 1.
    uint32_t h = uint32_t(i) * 374761393u + uint32_t(j) * 668265263u + uint32_t(k) * 2147483647u + seed * 1274126177u;
    h = (h ^ (h >> 13)) * 1274126177u, h ^= h >> 16;
    return float(h & 0xffff) / 32767.5f - 1;
}
float noise(Vec3 p, uint32_t seed) {
    const float fx = std::floor(p.x), fy = std::floor(p.y), fz = std::floor(p.z);
    auto ease = [](float t) { return t * t * (3 - 2 * t); };
    const float u = ease(p.x - fx), v = ease(p.y - fy), w = ease(p.z - fz);
    float out = 0;
    for (int n = 0; n < 8; n++)
        out += corner(int(fx) + (n & 1), int(fy) + (n >> 1 & 1), int(fz) + (n >> 2), seed) * (n & 1 ? u : 1 - u) * (n & 2 ? v : 1 - v) * (n & 4 ? w : 1 - w);
    return out;
}
int8_t depth(float cells) { return int8_t(std::clamp(cells * 64, -127.f, 127.f)); }
std::string keyOf(const Object& o, const Component& c) {
    std::string out = std::format("{} {} {}", o.transform.scale.x, o.transform.scale.y, o.transform.scale.z);
    for (auto& [name, value] : c.values)
        if (name != "part")
            out += std::format(" {} {}", name, value);
    return out + "\n" + c.text;
}
struct Known {
    std::string key;
    std::shared_ptr<const Voxels> made;
};
std::mutex lock;
std::vector<Known> known; // The last ones, the newest first.
constexpr size_t knownMost = 8;
std::shared_ptr<Voxels> grow(const Object& o, const Component& c) {
    auto v = std::make_shared<Voxels>();
    const auto box = o.transform.scale;
    v->size = valueOf(c, "cell", .5f), v->tile = valueOf(c, "tile", 2), v->blocks = valueOf(c, "look", 0) > 0;
    auto cells = [&](float m) { return std::max(1, int(std::min(std::round(m / v->size), 1e6f))); };
    v->x = cells(box.x), v->y = cells(box.y), v->z = cells(box.z);
    if (double(v->x) * v->y * v->z > Voxels::most)
        throw std::runtime_error(std::format("{} has {} x {} x {} cells, which are too many. Make the box smaller or the cells larger", o.name, v->x, v->y, v->z));
    const size_t all = size_t(v->x) * size_t(v->y) * size_t(v->z);
    v->solid.resize(all), v->kind.resize(all);
    const float level = valueOf(c, "ground", .5f) * box.y, hills = valueOf(c, "hills", 2), width = valueOf(c, "width", 20), caves = valueOf(c, "caves", 0), top = valueOf(c, "top", 1), veins = valueOf(c, "veins", 0);
    const auto seed = uint32_t(valueOf(c, "seed", 1)) * 16;
    eachAtOnce(size_t(v->z), [&](size_t k) {
        for (int i = 0; i < v->x; i++) {
                const float px = (float(i) + .5f) * v->size, pz = (float(k) + .5f) * v->size;
                const Vec3 flat{px / width, 0, pz / width};
                const float height = level + hills * (noise(flat, seed) * .7f + noise(flat * 2.3f, seed + 1) * .3f);
                for (int j = 0; j < v->y; j++) {
                    const float py = (float(j) + .5f) * v->size, below = height - py;
                    float cellsDeep = below / v->size;
                    if (caves > 0 && py > 2 * v->size && below > -v->size) { // Long holes, where two noises are near 0. The floor stays.
                        const Vec3 p{px / 9, py / 6, pz / 9};
                        const float hole = std::max(std::abs(noise(p, seed + 2)), std::abs(noise(p, seed + 3))) - caves * .3f;
                        cellsDeep = std::min(cellsDeep, hole * 12 / v->size);
                    }
                    const size_t at = (k * size_t(v->y) + size_t(j)) * size_t(v->x) + size_t(i);
                    v->solid[at] = depth(cellsDeep);
                    v->kind[at] = below < top ? 0 : veins > 0 && noise({px / 3, py / 3, pz / 3}, seed + 4) > 1 - veins ? 2 : 1;
                }
            }
    });
    return v;
}
} // namespace
int Voxels::part(const Object& o) {
    auto* c = o.components.empty() ? nullptr : findComponent(o, "Voxels");
    return c ? int(valueOf(*c, "part", 0)) : 0;
}
Matrix Voxels::place(Matrix pose) {
    for (int a = 0; a < 3; a++) {
        const float size = std::max(1e-6f, std::hypot(pose.m[a * 4], pose.m[a * 4 + 1], pose.m[a * 4 + 2]));
        for (int k = 0; k < 3; k++)
            pose.m[a * 4 + k] /= size;
    }
    return pose;
}
std::shared_ptr<const Voxels> Voxels::of(const Object& o) {
    auto* c = findComponent(o, "Voxels");
    if (!c)
        throw std::invalid_argument(o.name + " has no Voxels");
    const auto key = keyOf(o, *c);
    {
        std::lock_guard hold(lock);
        if (auto it = std::ranges::find(known, key, &Known::key); it != known.end()) {
            std::rotate(known.begin(), it, it + 1);
            return known.front().made;
        }
    }
    auto v = grow(o, *c);
    if (!c->text.empty())
        try {
            std::vector<float> values;
            for (const char *at = c->text.data(), *end = at + c->text.size(); at < end;) {
                float value;
                auto [next, bad] = std::from_chars(at, end, value);
                if (bad != std::errc())
                    throw std::runtime_error("damaged");
                values.push_back(value);
                for (at = next; at < end && *at == ' ';)
                    at++;
            }
            const Voxels plain = *v;
            v->changes(plain, values);
        } catch (const std::exception&) { // Another size, or not from here.
            warn("voxels", "{}: what was dug by hand is for another size of its box or of its cells, so it is left out", o.name);
        }
    v->across = (v->x + chunk - 1) / chunk, v->up = (v->y + chunk - 1) / chunk, v->deep = (v->z + chunk - 1) / chunk;
    v->pieces.resize(size_t(v->across) * size_t(v->up) * size_t(v->deep)), v->old.assign(v->pieces.size(), 1);
    v->refresh(), v->version = 0;
    keep(o, v);
    return v;
}
void Voxels::keep(const Object& o, std::shared_ptr<const Voxels> now) {
    auto key = keyOf(o, *findComponent(o, "Voxels"));
    std::lock_guard hold(lock);
    std::erase_if(known, [&](auto& k) { return k.key == key; });
    known.insert(known.begin(), {std::move(key), std::move(now)});
    if (known.size() > knownMost)
        known.pop_back();
}
void Voxels::touched(int i, int j, int k) { // Also the chunks beside it that use this cell.
    for (int c = std::max(k - 1, 0) / chunk; c <= std::min(k + 1, z - 1) / chunk; c++)
        for (int b = std::max(j - 1, 0) / chunk; b <= std::min(j + 1, y - 1) / chunk; b++)
            for (int a = std::max(i - 1, 0) / chunk; a <= std::min(i + 1, x - 1) / chunk; a++)
                old[size_t((c * up + b) * across + a)] = 1;
}
std::optional<size_t> Voxels::cell(Vec3 at) const {
    const int i = int(std::floor(at.x / size + float(x) / 2)), j = int(std::floor(at.y / size + float(y) / 2)), k = int(std::floor(at.z / size + float(z) / 2));
    if (i < 0 || j < 0 || k < 0 || i >= x || j >= y || k >= z)
        return {};
    return index(i, j, k);
}
Vec3 Voxels::middle(size_t cell) const {
    const auto i = cell % size_t(x), j = cell / size_t(x) % size_t(y), k = cell / size_t(x) / size_t(y);
    return {(float(i) + .5f - float(x) / 2) * size, (float(j) + .5f - float(y) / 2) * size, (float(k) + .5f - float(z) / 2) * size};
}
std::optional<float> Voxels::raycast(Vec3 from, Vec3 way) const {
    const float far = length(way);
    if (!(far > 0))
        return {};
    float first = 0, last = INFINITY;
    for (auto [at, along, half] : {std::tuple{from.x, way.x, float(x) * size / 2}, {from.y, way.y, float(y) * size / 2}, {from.z, way.z, float(z) * size / 2}}) {
        const float a = (-half - at) / along, b = (half - at) / along;
        if (along == 0 && std::abs(at) > half)
            return {};
        if (along != 0)
            first = std::max(first, std::min(a, b)), last = std::min(last, std::max(a, b));
    }
    const float step = size * .25f / far;
    for (float t = first; t <= last; t += step)
        if (ground(from + way * t))
            return t;
    return {};
}
bool Voxels::ground(Vec3 at) const {
    const auto c = cell(at);
    return c && solid[*c] > 0;
}
std::array<float, Voxels::kinds> Voxels::change(Vec3 at, float radius, How how, int now, const std::function<bool(Vec3)>& free) {
    std::array<float, kinds> out{};
    now = std::clamp(now, 0, kinds - 1);
    const float volume = size * size * size;
    bool any = false;
    auto put = [&](int i, int j, int k, int8_t value, int material) {
        const auto n = index(i, j, k);
        if (solid[n] == value && kind[n] == material)
            return;
        // Of what is full, and a part of the cell at the surface.
        auto part = [&](int8_t s) { return blocks ? float(s > 0) : std::clamp(float(s) / 64 + .5f, 0.f, 1.f); };
        const float more = part(value) - part(solid[n]);
        out[size_t(more < 0 ? kind[n] : material)] += std::abs(more) * volume;
        solid[n] = value, kind[n] = uint8_t(material), any = true;
        touched(i, j, k);
    };
    if (!(radius >= 0) || !(std::abs(at.x) + std::abs(at.y) + std::abs(at.z) < 1e6f))
        throw std::invalid_argument("Invalid place to dig");
    if (radius <= 0) {
        if (const auto c = cell(at); c && !(how == How::Fill && free && free(middle(*c)))) {
            const int i = int(*c % size_t(x)), j = int(*c / size_t(x) % size_t(y)), k = int(*c / size_t(x) / size_t(y));
            if (how == How::Dig && solid[*c] > 0)
                put(i, j, k, -64, kind[*c]);
            else if (how == How::Fill && solid[*c] <= 0)
                put(i, j, k, 64, now);
            else if (how == How::Paint && solid[*c] > 0)
                put(i, j, k, solid[*c], now);
        }
        version += any;
        return out;
    }
    const Vec3 c{at.x / size + float(x) / 2 - .5f, at.y / size + float(y) / 2 - .5f, at.z / size + float(z) / 2 - .5f};
    const float r = radius / size, reach = r + 2;
    auto low = [&](float v) { return std::max(0, int(std::ceil(std::max(v - reach, -1.f)))); };
    auto high = [&](float v, int count) { return std::min(count - 1, int(std::floor(std::min(v + reach, 1e6f)))); };
    const std::vector<int8_t> before = how == How::Smooth ? solid : std::vector<int8_t>{};
    for (int k = low(c.z); k <= high(c.z, z); k++)
        for (int j = low(c.y); j <= high(c.y, y); j++)
            for (int i = low(c.x); i <= high(c.x, x); i++) {
                const float inside = r - length(Vec3{float(i), float(j), float(k)} - c);
                const auto n = index(i, j, k);
                if (how == How::Dig)
                    put(i, j, k, std::min(solid[n], depth(-inside)), kind[n]);
                else if (how == How::Fill) {
                    const auto more = depth(inside);
                    if (more > solid[n] && !(free && free(middle(n))))
                        put(i, j, k, more, more > 0 && solid[n] <= 0 ? now : kind[n]);
                } else if (inside > 0 && how == How::Paint)
                    put(i, j, k, solid[n], now);
                else if (inside > 0) {
                    int sum = 0, count = 0, near = kind[n];
                    for (int d = 0; d < 27; d++)
                        if (const int a = i + d % 3 - 1, b = j + d / 3 % 3 - 1, e = k + d / 9 - 1; a >= 0 && b >= 0 && e >= 0 && a < x && b < y && e < z) {
                            const auto m = index(a, b, e);
                            sum += before[m], count++;
                            if (before[m] > 0 && solid[n] <= 0)
                                near = kind[m];
                        }
                    put(i, j, k, int8_t(sum / count), near);
                }
            }
    version += any;
    return out;
}
std::vector<size_t> Voxels::refresh() {
    std::vector<size_t> out;
    for (size_t i = 0; i < old.size(); i++)
        if (std::exchange(old[i], char(0)))
            out.push_back(i);
    eachAtOnce(out.size(), [&](size_t i) { pieces[out[i]] = piece(out[i]); });
    return out;
}
std::array<Voxels::Mesh, Voxels::kinds> Voxels::piece(size_t at) const {
    // The cells of the chunk with one more on each side. Outside of the box there is air.
    constexpr int wide = chunk + 2;
    const int from[3]{int(at % size_t(across)) * chunk, int(at / size_t(across) % size_t(up)) * chunk, int(at / size_t(across) / size_t(up)) * chunk}, count[3]{x, y, z};
    std::array<int8_t, wide * wide * wide> s;
    std::array<uint8_t, wide * wide * wide> m{};
    auto place = [](int i, int j, int k) { return size_t(((k + 1) * wide + j + 1) * wide + i + 1); };
    bool full = false, empty = false;
    for (int k = -1; k <= chunk; k++)
        for (int j = -1; j <= chunk; j++)
            for (int i = -1; i <= chunk; i++) {
                const int a = from[0] + i, b = from[1] + j, c = from[2] + k;
                auto& v = s[place(i, j, k)] = -127;
                if (a >= 0 && b >= 0 && c >= 0 && a < x && b < y && c < z)
                    v = solid[index(a, b, c)], m[place(i, j, k)] = kind[index(a, b, c)];
                (v > 0 ? full : empty) = true;
            }
    if (!full || !empty)
        return {};
    std::array<std::vector<LitVertex>, kinds> made;
    const Vec3 zero{.5f - float(x) / 2, .5f - float(y) / 2, .5f - float(z) / 2};
    // Four corners in a circle, in cells from the first one of the box: equal numbers in two chunks, so that nothing shows between them. turned: the circle goes the other way around.
    auto quad = [&](int material, const std::array<Vec3, 4>& p, const std::array<Vec3, 4>& normal, Vec3 out, bool turned) {
        const int side = std::abs(out.y) >= std::max(std::abs(out.x), std::abs(out.z)) ? 1 : std::abs(out.x) > std::abs(out.z) ? 0 : 2;
        const Vec3 along = side == 0 ? Vec3{0, 0, 1} : Vec3{1, 0, 0}, down = side == 1 ? Vec3{0, 0, 1} : Vec3{0, -1, 0};
        std::array<LitVertex, 4> v;
        for (size_t n = 0; n < 4; n++) {
            v[n].pos = (zero + p[n]) * size, v[n].normal = normal[n];
            v[n].u = dot(v[n].pos, along) / tile, v[n].v = dot(v[n].pos, down) / tile;
            const auto t = unit(along - normal[n] * dot(along, normal[n]), along);
            v[n].tangent[0] = t.x, v[n].tangent[1] = t.y, v[n].tangent[2] = t.z, v[n].tangent[3] = dot(cross(normal[n], t), down) < 0 ? 1.f : -1.f; // Green in a normal map is up.
        }
        for (size_t n : turned ? std::array<size_t, 6>{0, 2, 1, 0, 3, 2} : std::array<size_t, 6>{0, 1, 2, 0, 2, 3})
            made[size_t(material)].push_back(v[n]);
    };
    if (blocks) {
        for (int d = 0; d < 3; d++) {
            const int e = (d + 1) % 3, f = (d + 2) % 3;
            for (int layer = from[d] ? 0 : -1; layer < chunk; layer++) {
                std::array<int, chunk * chunk> mask{};
                for (int v = 0; v < chunk; v++)
                    for (int u = 0; u < chunk; u++) {
                        int a[3], b[3];
                        a[d] = layer, a[e] = u, a[f] = v, b[d] = layer + 1, b[e] = u, b[f] = v;
                        const auto one = place(a[0], a[1], a[2]), two = place(b[0], b[1], b[2]);
                        mask[size_t(v * chunk + u)] = (s[one] > 0) == (s[two] > 0) ? 0 : s[one] > 0 ? m[one] + 1 : -m[two] - 1;
                    }
                for (int v = 0; v < chunk; v++)
                    for (int u = 0; u < chunk;) {
                        const int what = mask[size_t(v * chunk + u)];
                        int w = 1, h = 1;
                        while (what && u + w < chunk && mask[size_t(v * chunk + u + w)] == what)
                            w++;
                        auto same = [&](int row) {
                            for (int n = 0; n < w; n++)
                                if (mask[size_t(row * chunk + u + n)] != what)
                                    return false;
                            return true;
                        };
                        while (what && v + h < chunk && same(v + h))
                            h++;
                        if (what) {
                            for (int n = 0; n < w * h; n++)
                                mask[size_t((v + n / w) * chunk + u + n % w)] = 0;
                            std::array<Vec3, 4> p;
                            for (size_t n = 0; n < 4; n++) {
                                float c[3];
                                c[d] = float(from[d] + layer) + .5f, c[e] = float(from[e] + u) - .5f + (n == 1 || n == 2 ? float(w) : 0), c[f] = float(from[f] + v) - .5f + (n > 1 ? float(h) : 0);
                                p[n] = {c[0], c[1], c[2]};
                            }
                            float o[3]{};
                            o[d] = what > 0 ? 1.f : -1.f;
                            const Vec3 out{o[0], o[1], o[2]};
                            quad(std::abs(what) - 1, p, {out, out, out, out}, out, what < 0);
                        }
                        u += w;
                    }
            }
        }
    } else {
        // One corner in each cube of eight middles that the surface goes through.
        struct Corner {
            Vec3 at, normal;
        };
        constexpr int cubes = chunk + 1; // From -1.
        std::array<Corner, cubes * cubes * cubes> corners;
        auto of = [](int i, int j, int k) { return size_t(((k + 1) * cubes + j + 1) * cubes + i + 1); };
        for (int k = -1; k < chunk; k++)
            for (int j = -1; j < chunk; j++)
                for (int i = -1; i < chunk; i++) {
                    float v[8];
                    int inside = 0;
                    for (int n = 0; n < 8; n++)
                        v[n] = s[place(i + (n & 1), j + (n >> 1 & 1), k + (n >> 2))], inside += v[n] > 0;
                    if (inside == 0 || inside == 8)
                        continue;
                    Vec3 sum{}, slope{};
                    int hits = 0;
                    for (int n = 0; n < 8; n++)
                        for (int bit : {1, 2, 4}) {
                            if (n & bit)
                                continue;
                            const float a = v[n], b = v[n | bit], change = a - b;
                            (bit == 1 ? slope.x : bit == 2 ? slope.y : slope.z) += change;
                            if ((a > 0) == (b > 0))
                                continue;
                            Vec3 p{float(n & 1), float(n >> 1 & 1), float(n >> 2)};
                            (bit == 1 ? p.x : bit == 2 ? p.y : p.z) = a / change;
                            sum = sum + p, hits++;
                        }
                    corners[of(i, j, k)] = {Vec3{float(from[0] + i), float(from[1] + j), float(from[2] + k)} + sum * (1 / float(hits)), unit(slope, {0, 1, 0})};
                }
        for (int d = 0; d < 3; d++) {
            const int e = (d + 1) % 3, f = (d + 2) % 3;
            int a[3];
            for (a[2] = d == 2 && !from[2] ? -1 : 0; a[2] < chunk; a[2]++)
                for (a[1] = d == 1 && !from[1] ? -1 : 0; a[1] < chunk; a[1]++)
                    for (a[0] = d == 0 && !from[0] ? -1 : 0; a[0] < chunk; a[0]++) {
                        int b[3]{a[0], a[1], a[2]};
                        b[d]++;
                        const auto one = place(a[0], a[1], a[2]), two = place(b[0], b[1], b[2]);
                        if ((s[one] > 0) == (s[two] > 0))
                            continue;
                        std::array<Vec3, 4> p, n;
                        for (size_t q = 0; q < 4; q++) {
                            int c[3]{a[0], a[1], a[2]};
                            c[e] -= q == 1 || q == 2, c[f] -= q > 1;
                            const auto& corner = corners[of(c[0], c[1], c[2])];
                            p[q] = corner.at, n[q] = corner.normal;
                        }
                        quad(s[one] > 0 ? m[one] : m[two], p, n, unit(n[0] + n[1] + n[2] + n[3], n[0]), s[one] <= 0);
                    }
        }
    }
    std::array<Mesh, kinds> out;
    for (size_t n = 0; n < kinds; n++)
        if (!made[n].empty())
            out[n] = std::make_shared<const std::vector<LitVertex>>(std::move(made[n]));
    return out;
}
std::vector<LitVertex> Voxels::mesh(int only) const {
    std::vector<LitVertex> out;
    for (auto& p : pieces)
        for (int n = 0; n < kinds; n++)
            if (auto& mesh = p[size_t(n)]; mesh && (only < 0 || only == n))
                out.insert(out.end(), mesh->begin(), mesh->end());
    return out;
}
std::vector<float> Voxels::changes(const Voxels& from) const {
    std::vector<float> out{float(x), float(y), float(z)};
    size_t last = 0;
    for (size_t i = 0; i < solid.size(); i++) {
        if (solid[i] == from.solid[i] && kind[i] == from.kind[i])
            continue;
        const size_t begin = i;
        while (i + 1 < solid.size() && solid[i + 1] == solid[begin] && kind[i + 1] == kind[begin] && !(solid[i + 1] == from.solid[i + 1] && kind[i + 1] == from.kind[i + 1]))
            i++;
        out.insert(out.end(), {float(begin - last), float(i + 1 - begin), float((solid[begin] + 128) * kinds + kind[begin])});
        last = i + 1;
    }
    return out;
}
void Voxels::changes(const Voxels& from, const std::vector<float>& v) {
    if (v.size() < 3 || v.size() % 3 || v[0] != float(x) || v[1] != float(y) || v[2] != float(z))
        throw std::runtime_error("This is of another ground");
    auto nextSolid = from.solid;
    auto nextKind = from.kind;
    size_t at = 0;
    for (size_t i = 3; i < v.size(); i += 3) {
        if (!(v[i] >= 0 && v[i + 1] >= 1 && v[i + 2] >= 0 && v[i + 2] < 256 * kinds && double(at) + v[i] + v[i + 1] <= double(solid.size())))
            throw std::runtime_error("This is of another ground");
        at += size_t(v[i]);
        const int value = int(v[i + 2]);
        for (size_t n = size_t(v[i + 1]); n--; at++)
            nextSolid[at] = int8_t(value / kinds - 128), nextKind[at] = uint8_t(value % kinds);
    }
    for (size_t i = 0; i < solid.size() && !old.empty(); i++)
        if (solid[i] != nextSolid[i] || kind[i] != nextKind[i])
            touched(int(i % size_t(x)), int(i / size_t(x) % size_t(y)), int(i / size_t(x) / size_t(y)));
    solid = std::move(nextSolid), kind = std::move(nextKind), version++;
}
std::string Voxels::text(const std::vector<float>& changes) { // shortcut: about 8 letters for each run, pack them when levels get large.
    if (changes.size() <= 3)
        return {};
    std::string out;
    for (float v : changes)
        out += std::to_string(size_t(v)) + " ";
    out.pop_back();
    return out;
}
} // namespace engine
