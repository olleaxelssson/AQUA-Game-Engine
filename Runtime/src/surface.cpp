#include "internal.hpp"
#include "coast.hpp"
#include "spectrum.hpp"
#include <engine/flat.hpp>
#include <engine/math.hpp>
#include <engine/handshape.hpp>
#include <engine/surface.hpp>
#include <engine/voxels.hpp>
#include <engine/component.hpp>
#include <bx/math.h>
#include <map>
#include <engine/log.hpp>
namespace engine {
namespace {
constexpr float part[]{.5f, .26f, .15f, .09f}, longer[]{1, .62f, .41f, .27f}, wayX[]{.9553f, .6216f, .3624f, -.4161f}, wayZ[]{.2955f, -.7833f, .9320f, .9093f};

Vec3 through(Vec3 p, const Matrix& m) {
    auto v = bx::mul(bx::Vec3{p.x, p.y, p.z}, m.m);
    return {v.x, v.y, v.z};
}
} // namespace
Waves::Waves(const Component& c) : height(valueOf(c, "height", .25f)), length(std::max(.1f, valueOf(c, "length", 9))), speed(valueOf(c, "speed", 1)), chop(valueOf(c, "detail", 0) * std::min(1.f, height * 2)), surf(valueOf(c,"surf",0)), beachX(valueOf(c,"beach_x",0)), beachZ(valueOf(c,"beach_z",0)), spectrum(valueOf(c,"spectrum",0)) {}
std::array<float, 4> Waves::phases(double seconds) const {
    std::array<float, 4> out;
    for (int i = 0; i < 4; i++) // Longer waves are faster, as on deep water.
        out[size_t(i)] = float(std::fmod(std::sqrt(9.81 * 2 * bx::kPi / (length * longer[i])) * speed * seconds, 2 * bx::kPi));
    return out;
}
float Waves::at(float x, float z, double seconds) const {
    const auto phase = phases(seconds);
    float sum = 0;
    for (int i = 0; i < 4; i++)
        sum += height * part[i] * std::sin((x * wayX[i] + z * wayZ[i]) * 2 * pi / (length * longer[i]) - phase[size_t(i)]);
    // Sharpen crests and compensate for the mean square of the four sinusoids.
    const float q = sum / std::max(height, .001f);
    const float open = sum + chop * height * .32f * (q * q - .1741f);
    const float d = beachX-x, mix = surf*coast::blend(d,z-beachZ);
    const float base = mix > 0 ? std::lerp(open, coast::Train(height,length,seconds*speed).at(d,z).height,mix) : open;
    return spectrum > 0 ? base + coast::ocean(seconds*speed).at(x,z)*height*spectrum*(1-.72f*mix) : base;
}
static int slotOf(int cell) { return ((cell % Ripples::cells) + Ripples::cells) % Ripples::cells; }
Ripples::Ripples(size_t object, Vec3 middle)
    : object(object), height(size_t(cells) * cells), rises(height.size()), open(height.size(), 1.f), firstX(int(std::lround(middle.x / cell)) - cells / 2), firstZ(int(std::lround(middle.z / cell)) - cells / 2) {
    edges();
}
void Ripples::edges() { // The last 4 m take the waves away, so that none comes back from the edge.
    for (auto [keep, first] : {std::pair{&keepX, firstX}, {&keepZ, firstZ}})
        for (int k = 0; k < cells; k++) {
            const float in = float(std::min(k, cells - 1 - k)) / 16;
            (*keep)[size_t(slotOf(first + k))] = in < 1 ? 1 - .15f * (1 - in) * (1 - in) : 1;
        }
}
void Ripples::center(Vec3 at) {
    const int x = int(std::lround(at.x / cell)) - cells / 2, z = int(std::lround(at.z / cell)) - cells / 2;
    if (std::max(std::abs(x - firstX), std::abs(z - firstZ)) < 8) // Not back and forth at each step.
        return;
    auto stays = [](int slot, int from, int to) { return from + slotOf(slot - from) == to + slotOf(slot - to); }; // The slot keeps its place in the world.
    for (int j = 0; j < cells; j++)
        for (int i = 0; i < cells; i++)
            if (!stays(i, firstX, x) || !stays(j, firstZ, z)) {
                const auto k = size_t(j) * cells + size_t(i);
                height[k] = rises[k] = 0, open[k] = 1;
            }
    firstX = x, firstZ = z, version++;
    edges();
}
void Ripples::push(Vec3 at, float radius, Vec3 velocity, float seconds) {
    const float r = std::max(radius, 1.5f * cell), most = .1f + .4f * r, part = (radius / r) * (radius / r); // A small thing moves little water.
    if (length(velocity) < .02f)
        return;
    calm = false;
    const int reach = int(std::ceil(2.5f * r / cell)), x = int(std::floor(at.x / cell)), z = int(std::floor(at.z / cell));
    for (int j = std::max(z - reach, firstZ); j <= std::min(z + reach, firstZ + cells - 1); j++)
        for (int i = std::max(x - reach, firstX); i <= std::min(x + reach, firstX + cells - 1); i++) {
            const float dx = ((float(i) + .5f) * cell - at.x) / r, dz = ((float(j) + .5f) * cell - at.z) / r, away = dx * dx + dz * dz;
            const auto k = size_t(slotOf(j)) * cells + size_t(slotOf(i));
            // The sum over all cells is 0 for both parts: no water comes or goes.
            const float more = (.3f * velocity.y * (1 - away) + 1.5f * (velocity.x * dx + velocity.z * dz)) * std::exp(-away) * seconds * part * open[k];
            height[k] = std::clamp(height[k] + more, std::min(height[k], -most), std::max(height[k], most));
        }
}
void Ripples::step(float seconds) {
    if (calm)
        return;
    if (seconds > .04f) // More than a cell and a half at once would make the waves grow.
        return step(seconds / 2), step(seconds / 2);
    const float pull = speed * speed / (cell * cell) * seconds, keep = std::exp(-.5f * seconds);
    for (int j = 0; j < cells; j++) {
        const auto row = size_t(j) * cells, up = size_t(slotOf(j - 1)) * cells, down = size_t(slotOf(j + 1)) * cells;
        const float *h = &height[row], *hu = &height[up], *hd = &height[down], *o = &open[row], *ou = &open[up], *od = &open[down];
        float* v = &rises[row];
        const float kept = keep * keepZ[size_t(j)];
        auto one = [&](int i, int left, int right) { // A closed cell gives nothing: the wave turns back.
            const float bend = o[left] * (h[left] - h[i]) + o[right] * (h[right] - h[i]) + ou[i] * (hu[i] - h[i]) + od[i] * (hd[i] - h[i]);
            v[i] = (v[i] + pull * bend) * kept * keepX[size_t(i)];
        };
        one(0, cells - 1, 1);
        for (int i = 1; i < cells - 1; i++)
            one(i, i - 1, i + 1);
        one(cells - 1, cells - 2, 0);
    }
    float most = 0;
    const float level = 1 - .2f * seconds;
    for (size_t k = 0; k < height.size(); k++) {
        rises[k] *= open[k];
        height[k] = (height[k] * level + rises[k] * seconds) * open[k];
        most = std::max(most, std::abs(height[k]));
    }
    if (calm = most < .0005f; calm)
        std::ranges::fill(height, 0.f), std::ranges::fill(rises, 0.f);
    version++;
}
void Ripples::look(int count, const std::function<bool(float x, float z)>& blocked) {
    for (; count > 0; count--, next = (next + 1) % (cells * cells)) {
        const int i = firstX + slotOf(next % cells - firstX), j = firstZ + slotOf(next / cells - firstZ);
        open[size_t(next)] = blocked((float(i) + .5f) * cell, (float(j) + .5f) * cell) ? 0.f : 1.f;
    }
}
float Ripples::sample(const std::vector<float>& of, float x, float z) const {
    if (std::max(std::abs(x - middleX()), std::abs(z - middleZ())) >= width / 2 - cell)
        return 0;
    const float u = x / cell - .5f, v = z / cell - .5f;
    const int i = int(std::floor(u)), j = int(std::floor(v));
    const float a = u - float(i), b = v - float(j);
    auto get = [&](int di, int dj) { return of[size_t(slotOf(j + dj)) * cells + size_t(slotOf(i + di))]; };
    return (get(0, 0) * (1 - a) + get(1, 0) * a) * (1 - b) + (get(0, 1) * (1 - a) + get(1, 1) * a) * b;
}
Matrix waterPlace(const Matrix& pose) {
    Matrix out = pose;
    for (int k = 0; k < 3; k++)
        out.m[12 + k] += pose.m[4 + k] / 2;
    return out;
}
std::optional<float> waterOver(const Component& c, const Matrix& pose, Vec3 at, double seconds) {
    const Matrix place = waterPlace(pose);
    Matrix inverse;
    bx::mtxInverse(inverse.m, place.m);
    if (const auto p = through(at, inverse); std::abs(p.x) > .5f || std::abs(p.z) > .5f || p.y < -1)
        return {};
    return place.m[13] + Waves(c).at(at.x, at.z, seconds);
}
std::pair<Vec3, Vec3> flowAxes(const Component& c, const Matrix& pose) {
    const float speed = valueOf(c, "flow", 0);
    if (c.file.empty())
        return {heading(valueOf(c, "turn", 0) * pi / 180) * speed, {}};
    return {unit(flat({pose.m[0], 0, pose.m[2]})) * speed, unit(flat({pose.m[8], 0, pose.m[10]})) * speed};
}
Vec3 flowAt(const Component& c, const Image& picture, const Matrix& pose, Vec3 at) {
    const auto [red, green] = flowAxes(c, pose);
    if (picture.pixels.empty())
        return red;
    Matrix inverse;
    bx::mtxInverse(inverse.m, pose.m);
    const Vec3 p = through(at, inverse);
    const float x = std::clamp((p.x + .5f) * float(picture.width) - .5f, 0.f, float(picture.width - 1)), y = std::clamp((.5f - p.z) * float(picture.height) - .5f, 0.f, float(picture.height - 1));
    const int i = std::min(int(x), std::max(0, picture.width - 2)), k = std::min(int(y), std::max(0, picture.height - 2));
    float way[2];
    for (int n = 0; n < 2; n++) {
        auto pixel = [&](int dx, int dy) { return std::max(-1.f, (float(picture.pixels[(size_t(std::min(k + dy, picture.height - 1)) * picture.width + std::min(i + dx, picture.width - 1)) * 4 + n]) - 128) / 127); };
        way[n] = std::lerp(std::lerp(pixel(0, 0), pixel(1, 0), x - float(i)), std::lerp(pixel(0, 1), pixel(1, 1), x - float(i)), y - float(k));
    }
    return red * way[0] + green * way[1];
}
Image flowAround(const Level& level, size_t water, float turn) {
    constexpr int n = 128;
    const auto poses = level.matrices();
    if (water >= level.objects.size() || !findComponent(level.objects[water], "Water"))
        throw std::runtime_error("Select an object with Water");
    const Matrix place = waterPlace(poses[water]);
    Matrix inverse;
    bx::mtxInverse(inverse.m, place.m);
    const Vec3 x{place.m[0], 0, place.m[2]}, z{place.m[8], 0, place.m[10]};
    const float wide = engine::length(x) / n, deep = engine::length(z) / n; // Meters of a cell.
    if (!(wide > 0 && deep > 0))
        throw std::runtime_error("The water has no size");
    std::vector<char> solid(n * n);
    auto mark = [&](float u, float v) { // On the surface, -.5 to .5. Rows go along z here.
        if (const int i = int(std::floor((u + .5f) * n)), k = int(std::floor((v + .5f) * n)); i >= 0 && k >= 0 && i < n && k < n)
            solid[size_t(k * n + i)] = 1;
    };
    std::vector<bool> shown;
    for (size_t i = 0; i < level.objects.size(); i++) {
        auto& o = level.objects[i];
        shown.push_back(o.visible && (o.parent < 0 || shown[size_t(o.parent)]));
        if (!shown.back() || i == water || o.body == Body::Dynamic || o.trigger || followsPath(o) || onlyPlace(o) || findComponent(o, "Water") || findComponent(o, "Decal"))
            continue;
        if (o.terrain) {
            Matrix back;
            bx::mtxInverse(back.m, poses[i].m);
            for (int k = 0; k < n * n; k++) {
                const float u = (k % n + .5f) / n - .5f, v = (k / n + .5f) / n - .5f;
                const Vec3 p = through(through({u, 0, v}, place), back);
                if (std::max(std::abs(p.x), std::abs(p.z)) <= o.terrain->size / 2 && o.terrain->height(p.x, p.z) > p.y)
                    mark(u, v);
            }
            continue;
        }
        if (o.model.empty())
            continue;
        const auto mesh = readModel(o.model);
        std::vector<std::vector<float>> crossings(n); // Of its outline with the middle of each row, to fill it.
        for (size_t k = 0; k + 2 < mesh.size(); k += 3) { // Where the surface cuts its triangles.
            Vec3 p[3], cut[3];
            int cuts = 0;
            for (int c = 0; c < 3; c++)
                p[c] = through(through(mesh[k + size_t(c)].pos, poses[i]), inverse);
            for (int c = 0; c < 3; c++)
                if (const auto &a = p[c], &b = p[(c + 1) % 3]; (a.y > 0) != (b.y > 0))
                    cut[cuts++] = mix(a, b, a.y / (a.y - b.y));
            if (cuts < 2)
                continue;
            const Vec3 a = flat(cut[0]), b = flat(cut[1]);
            const int steps = 1 + int(std::min(engine::length(b - a), 500.f) * n * 2);
            for (int s = 0; s <= steps; s++)
                mark(std::lerp(a.x, b.x, float(s) / float(steps)), std::lerp(a.z, b.z, float(s) / float(steps)));
            for (int row = 0; row < n; row++)
                if (const float v = (row + .5f) / n - .5f; (a.z > v) != (b.z > v))
                    crossings[size_t(row)].push_back(std::lerp(a.x, b.x, (v - a.z) / (b.z - a.z)));
        }
        for (int row = 0; row < n; row++) {
            auto& at = crossings[size_t(row)];
            std::ranges::sort(at);
            for (size_t k = 0; at.size() % 2 == 0 && k < at.size(); k += 2) // Odd: the mesh is not closed.
                for (int i = 0; i < n; i++)
                    if (const float u = (i + .5f) / n - .5f; u > at[k] && u < at[k + 1])
                        mark(u, (row + .5f) / n - .5f);
        }
    }
    // Water without whirls is the slope of a potential that is even (Laplace). Nothing goes through a side of something solid. At the
    // edges of the water it is that of a straight current.
    const Vec3 way = heading(turn);
    const float alongX = dot(way, unit(x)), alongZ = dot(way, unit(z)), sideX = 1 / (wide * wide), sideZ = 1 / (deep * deep);
    std::vector<float> height(n * n);
    for (int k = 0; k < n * n; k++)
        height[size_t(k)] = float(k % n) * wide * alongX + float(k / n) * deep * alongZ;
    for (int round = 0; round < 1500; round++) // Over-relaxation: far fewer rounds than without. With 1.94, a closed bay keeps a current.
        for (int k = 1; k < n - 1; k++)
            for (int i = 1; i < n - 1; i++) {
                const int at = k * n + i;
                if (solid[size_t(at)])
                    continue;
                float sum = 0, weight = 0;
                for (auto [next, w] : {std::pair{at - 1, sideX}, {at + 1, sideX}, {at - n, sideZ}, {at + n, sideZ}})
                    if (!solid[size_t(next)])
                        sum += w * height[size_t(next)], weight += w;
                if (weight > 0)
                    height[size_t(at)] += 1.98f * (sum / weight - height[size_t(at)]);
            }
    std::vector<Vec3> flow(n * n);
    std::vector<float> speeds;
    for (int k = 0; k < n; k++)
        for (int i = 0; i < n; i++) {
            const int at = k * n + i;
            if (solid[size_t(at)])
                continue;
            auto slope = [&](bool first, bool last, int step, float meters) { // The mean of what goes through its two sides.
                const float before = first ? 0 : solid[size_t(at - step)] ? 0 : (height[size_t(at)] - height[size_t(at - step)]) / meters, after = last ? 0 : solid[size_t(at + step)] ? 0 : (height[size_t(at + step)] - height[size_t(at)]) / meters;
                return first ? after : last ? before : (before + after) / 2;
            };
            flow[size_t(at)] = {slope(i == 0, i == n - 1, 1, wide), 0, slope(k == 0, k == n - 1, n, deep)};
            speeds.push_back(engine::length(flow[size_t(at)]));
        }
    if (speeds.empty())
        throw std::runtime_error("The ground is over all of the water");
    std::ranges::sort(speeds);
    const float fast = speeds[speeds.size() * 95 / 100];
    if (!(fast > .02f))
        throw std::runtime_error("Land is around the water, so nothing can flow. Let the water reach the edge of its box on two sides");
    Image out{n, n, std::vector<uint8_t>(n * n * 4, 255)};
    for (int k = 0; k < n * n; k++) {
        auto v = flow[size_t(k)] * (1 / fast);
        v = v * (1 / std::max(1.f, engine::length(v)));
        auto* pixel = &out.pixels[size_t((n - 1 - k / n) * n + k % n) * 4];
        pixel[0] = uint8_t(std::lround(128 + 127 * v.x)), pixel[1] = uint8_t(std::lround(128 + 127 * v.z)), pixel[2] = 128;
    }
    return out;
}
std::vector<Vec3> pathThrough(std::span<const Vec3> points, bool loop, float step) {
    std::vector<Vec3> way;
    const int n = int(points.size()), pieces = loop && n > 2 ? n : n - 1;
    auto at = [&](int i) { return points[size_t(loop && n > 2 ? (i + n) % n : std::clamp(i, 0, n - 1))]; };
    float whole = 0;
    for (int i = 0; i < pieces; i++)
        whole += engine::length(at(i + 1) - at(i));
    if (n < 2 || !(whole > .01f))
        return {};
    step = std::max(step, whole / 4000);
    for (int i = 0; i < pieces; i++) { // Catmull-Rom.
        const Vec3 a = at(i - 1), b = at(i), c = at(i + 1), d = at(i + 2);
        const int count = std::max(1, int(std::ceil(engine::length(c - b) / step)));
        for (int k = 0; k < count + (i == pieces - 1); k++) {
            const float t = float(k) / float(count);
            way.push_back((b * 2 + (c - a) * t + (a * 2 - b * 5 + c * 4 - d) * (t * t) + (b * 3 - a - c * 3 + d) * (t * t * t)) * .5f);
        }
    }
    return way;
}
std::vector<LitVertex> roadMesh(std::span<const Vec3> points, float width, bool loop, const Ground& ground, bool bridges, float clearance) {
    if (!(width > 0))
        return {};
    const auto way = pathThrough(points, loop, std::min(1.f, width / 2));
    if (way.empty())
        return {};
    const int across = std::clamp(int(std::ceil(width)), 1, 8), row = across + 1, rows = int(way.size());
    std::vector<LitVertex> grid;
    float along = 0;
    for (int i = 0; i < rows; i++) {
        const Vec3 ahead = unit(flat(way[size_t(std::min(i + 1, rows - 1))] - way[size_t(std::max(i - 1, 0))])), right = cross({0, 1, 0}, ahead);
        along += i ? engine::length(way[size_t(i)] - way[size_t(i - 1)]) : 0;
        for (int k = 0; k < row; k++) {
            LitVertex v{};
            v.u = float(k) / across, v.v = along / width;
            v.pos = way[size_t(i)] + right * ((v.u - .5f) * width);
            const float under = ground(v.pos.x, v.pos.z).value_or(v.pos.y);
            v.pos.y = (bridges ? std::max(under, v.pos.y) : under) + clearance;
            v.tangent[0] = right.x, v.tangent[1] = right.y, v.tangent[2] = right.z, v.tangent[3] = 1;
            grid.push_back(v);
        }
    }
    auto place = [&](int i, int k) -> LitVertex& { return grid[size_t(std::clamp(i, 0, rows - 1) * row + std::clamp(k, 0, across))]; };
    std::vector<LitVertex> out;
    for (int i = 0; i < rows; i++)
        for (int k = 0; k < row; k++)
            place(i, k).normal = unit(cross(place(i + 1, k).pos - place(i - 1, k).pos, place(i, k + 1).pos - place(i, k - 1).pos), {0, 1, 0});
    for (int i = 0; i + 1 < rows; i++)
        for (int k = 0; k < across; k++)
            for (auto [z, x] : {std::pair{0, 0}, {1, 0}, {1, 1}, {0, 0}, {1, 1}, {0, 1}})
                out.push_back(place(i + z, k + x));
    if (!bridges)
        return out;
    constexpr float thick = .4f;
    auto high = [&](int i) { // Of the road over the ground, at the side where it is highest.
        float most = 0;
        for (int k : {0, across / 2, across})
            most = std::max(most, place(i, k).pos.y - clearance - ground(place(i, k).pos.x, place(i, k).pos.z).value_or(-INFINITY));
        return most > .1f;
    };
    auto wall = [&](LitVertex a, LitVertex b, LitVertex c, LitVertex d) {
        const Vec3 normal = unit(cross(b.pos - a.pos, d.pos - a.pos), {0, -1, 0});
        for (auto* v : {&a, &b, &c, &d})
            v->normal = normal;
        out.insert(out.end(), {a, b, c, a, c, d});
    };
    for (int i = 0; i + 1 < rows; i++) {
        if (!high(i) && !high(i + 1))
            continue;
        LitVertex top[]{place(i, 0), place(i + 1, 0), place(i + 1, across), place(i, across)}, low[]{top[0], top[1], top[2], top[3]};
        for (auto& v : low)
            v.pos.y -= thick;
        for (int k : {0, 1}) // The sides show a strip of the picture as wide as they are high.
            low[k].u = thick / width, low[3 - k].u = 1 - thick / width;
        wall(low[0], low[1], top[1], top[0]), wall(low[2], low[3], top[3], top[2]), wall(low[3], low[2], low[1], low[0]);
        if (i == 0 || (!high(i - 1) && !high(i)))
            wall(low[3], low[0], top[0], top[3]);
        if (i + 2 == rows || (!high(i + 1) && !high(i + 2)))
            wall(low[1], low[2], top[2], top[1]);
    }
    return out;
}
bool followsPath(const Object& o) { return !o.components.empty() && (findComponent(o, "Road") || findComponent(o, "Row") || findComponent(o, "River") || findComponent(o, "Cut") || findComponent(o, "Blend") || findComponent(o, "Stairs") || findComponent(o, "Lathe") || partsOf(o)); }
const Component* partsOf(const Object& o) {
    auto* building = findComponent(o, "Building");
    if (!building)
        building = findComponent(o, "Rooms");
    if (!building)
        building = findComponent(o, "Voxels");
    return building ? building : findComponent(o, "HandShape");
}
const Component* wholeOf(const Level& level, const Object& o) {
    auto* own = partsOf(o);
    auto* above = own && valueOf(*own, "part", 0) > 0 && o.parent >= 0 && !level.objects[size_t(o.parent)].components.empty() ? partsOf(level.objects[size_t(o.parent)]) : nullptr;
    return above && above->type == own->type ? above : nullptr;
}
bool isHole(const Level& level, size_t i) {
    const int above = level.objects[i].parent;
    if (above >= 0 && !level.objects[size_t(above)].components.empty() && findComponent(level.objects[size_t(above)], "Blend"))
        return !level.objects[i].model.empty() && !level.objects[i].terrain;
    auto* c = above < 0 || level.objects[size_t(above)].components.empty() ? nullptr : findComponent(level.objects[size_t(above)], "Cut");
    return c && level.objects[i].name.starts_with(c->text.empty() ? "Hole" : c->text);
}
std::vector<Vec3> riverWay(const Component& c, std::span<const Vec3> points) { return pathThrough(points, false, std::min(1.f, valueOf(c, "width", 8) / 2)); }
std::optional<Current> riverAt(const Component& c, std::span<const Vec3> way, Vec3 at) {
    const float half = valueOf(c, "width", 8) / 2;
    float best = half;
    std::optional<Current> out;
    for (size_t k = 0; k + 1 < way.size(); k++) {
        const Vec3 along = way[k + 1] - way[k], level = flat(along);
        const float whole = dot(level, level), t = dot(flat(at - way[k]), level) / std::max(whole, 1e-6f);
        if ((t < 0 && k == 0) || (t > 1 && k + 2 == way.size()))
            continue;
        const float part = std::clamp(t, 0.f, 1.f), away = engine::length(flat(at - way[k]) - level * part), height = way[k].y + along.y * part;
        if (away >= best || at.y > height + 100 || at.y < height - valueOf(c, "depth", 2))
            continue;
        const float steep = std::clamp((1 - std::sqrt(whole) / std::max(engine::length(along), 1e-4f)) * 6, 0.f, 1.f); // As vs_river.sc.
        best = away;
        out = {height, unit(along) * (valueOf(c, "speed", 1.5f) * (1 - .6f * away * away / (half * half)) * (1 + steep)), level * (along.y / std::max(whole, 1e-6f))};
    }
    return out;
}
namespace {
// A flat side of a mesh. After csg.js by Evan Wallace (MIT licence). A hole is convex here, so that a wall can have any number of triangles.
struct Face {
    std::vector<LitVertex> points;
    Vec3 normal;
    float d; // dot(normal, p) of its points.
    static std::optional<Face> of(const LitVertex* v) {
        Vec3 n = cross(v[1].pos - v[0].pos, v[2].pos - v[0].pos);
        if (!(engine::length(n) > 1e-10f))
            return {};
        n = unit(n) * (dot(n, v[0].normal + v[1].normal + v[2].normal) < 0 ? -1.f : 1.f);
        return Face{{v, v + 3}, n, dot(n, v[0].pos)};
    }
    // Its parts before and behind a plane. One in the plane is before it when `same` says so.
    void split(Vec3 n, float at, bool same, std::optional<Face>& before, std::optional<Face>& behind) const {
        constexpr float thin = 1e-4f;
        bool some = false, less = false;
        std::vector<float> over;
        for (auto& p : points)
            over.push_back(dot(n, p.pos) - at), some |= over.back() > thin, less |= over.back() < -thin;
        if (!some && !less)
            return void(((dot(n, normal) > 0) == same ? before : behind) = *this);
        if (!less)
            return void(before = *this);
        if (!some)
            return void(behind = *this);
        Face a{{}, normal, d}, b = a;
        for (size_t i = 0; i < points.size(); i++) {
            const size_t k = (i + 1) % points.size();
            if (over[i] >= -thin)
                a.points.push_back(points[i]);
            if (over[i] <= thin)
                b.points.push_back(points[i]);
            if (std::max(over[i], over[k]) > thin && std::min(over[i], over[k]) < -thin) {
                const float t = over[i] / (over[i] - over[k]);
                auto v = points[i];
                auto& w = points[k];
                v.pos = mix(v.pos, w.pos, t), v.normal = unit(mix(v.normal, w.normal, t), normal), v.u = engine::mix(v.u, w.u, t), v.v = engine::mix(v.v, w.v, t);
                for (int c = 0; c < 3; c++)
                    v.tangent[c] = engine::mix(v.tangent[c], w.tangent[c], t);
                a.points.push_back(v), b.points.push_back(v);
            }
        }
        if (a.points.size() > 2)
            before = std::move(a);
        if (b.points.size() > 2)
            behind = std::move(b);
    }
};
std::vector<LitVertex> placed(std::vector<LitVertex> mesh, const Matrix& m) { // In the world.
    Matrix back;
    bx::mtxInverse(back.m, m.m);
    for (auto& v : mesh) {
        const Vec3 n = v.normal, t{v.tangent[0], v.tangent[1], v.tangent[2]}, zero = through({}, m);
        v.pos = through(v.pos, m);
        v.normal = unit({n.x * back.m[0] + n.y * back.m[1] + n.z * back.m[2], n.x * back.m[4] + n.y * back.m[5] + n.z * back.m[6], n.x * back.m[8] + n.y * back.m[9] + n.z * back.m[10]}, {0, 1, 0});
        const Vec3 side = unit(through(t, m) - zero, {1, 0, 0});
        v.tangent[0] = side.x, v.tangent[1] = side.y, v.tangent[2] = side.z;
    }
    return mesh;
}
} // namespace
void cutHole(std::vector<LitVertex>& mesh, std::vector<LitVertex> hole) {
    if (hole.empty())
        return;
    struct Plane {
        Vec3 n;
        float d;
    };
    std::vector<Plane> sides;
    std::vector<Face> faces;
    auto read = [&] {
        sides.clear(), faces.clear();
        for (size_t i = 0; i + 2 < hole.size(); i += 3)
            if (auto f = Face::of(&hole[i])) {
                if (std::ranges::none_of(sides, [&](auto& s) { return dot(s.n, f->normal) > .99999f && std::abs(s.d - f->d) < 1e-4f; }))
                    sides.push_back({f->normal, f->d});
                faces.push_back(std::move(*f));
            }
        return std::ranges::all_of(sides, [&](auto& s) { return std::ranges::all_of(hole, [&](auto& v) { return dot(s.n, v.pos) - s.d < 1e-3f; }); });
    };
    if (hole.size() > 6000 || !read()) {
        const auto box = boundsOf(hole);
        hole = placed(readModel("@box"), pose({box.center[0], box.center[1], box.center[2]}, {}, {2 * box.extent[0], 2 * box.extent[1], 2 * box.extent[2]}));
        read();
    }
    std::vector<LitVertex> out;
    auto put = [&](const Face& f) {
        for (size_t i = 1; i + 1 < f.points.size(); i++)
            out.insert(out.end(), {f.points[0], f.points[i], f.points[i + 1]});
    };
    std::vector<Face> gone; // The parts of the mesh in the hole.
    for (size_t i = 0; i + 2 < mesh.size(); i += 3) {
        const bool beside = std::ranges::any_of(sides, [&](auto& s) { return std::ranges::all_of(std::span(&mesh[i], 3), [&](auto& v) { return dot(s.n, v.pos) - s.d > 0; }); });
        auto rest = beside ? std::nullopt : Face::of(&mesh[i]);
        if (!rest) {
            out.insert(out.end(), &mesh[i], &mesh[i] + 3);
            continue;
        }
        for (auto& s : sides) {
            std::optional<Face> before, behind;
            rest->split(s.n, s.d, false, before, behind);
            if (before)
                put(*before);
            rest = std::move(behind);
            if (!rest)
                break;
        }
        if (rest)
            gone.push_back(std::move(*rest));
    }
    if (gone.empty())
        return;
    // Those parts tell which side is inside the mesh, anywhere in the hole. Each cuts the space behind and before the ones above it.
    struct Node {
        Vec3 n;
        float d;
        int before = -1, behind = -1;
    };
    std::vector<Node> tree;
    for (auto& g : gone) {
        std::vector<std::pair<int, Face>> work{{0, g}};
        while (!work.empty()) {
            auto [at, f] = std::move(work.back());
            work.pop_back();
            if (tree.empty()) {
                tree.push_back({f.normal, f.d});
                continue;
            }
            if (std::abs(dot(tree[size_t(at)].n, f.normal)) > .99999f && std::ranges::all_of(f.points, [&](auto& p) { return std::abs(dot(tree[size_t(at)].n, p.pos) - tree[size_t(at)].d) < 1e-4f; }))
                continue; // In its plane.
            std::optional<Face> parts[2];
            f.split(tree[size_t(at)].n, tree[size_t(at)].d, true, parts[0], parts[1]);
            for (int k : {0, 1})
                if (parts[k]) {
                    int& next = k ? tree[size_t(at)].behind : tree[size_t(at)].before;
                    if (next >= 0)
                        work.emplace_back(next, std::move(*parts[k]));
                    else {
                        next = int(tree.size());
                        tree.push_back({parts[k]->normal, parts[k]->d}); // next is not used after this.
                    }
                }
        }
    }
    for (auto& side : faces) { // The sides of the hole, where the mesh is around them.
        std::vector<std::pair<int, Face>> work{{0, side}};
        while (!work.empty()) {
            auto [at, f] = std::move(work.back());
            work.pop_back();
            std::optional<Face> before, behind;
            auto& node = tree[size_t(at)];
            f.split(node.n, node.d, true, before, behind);
            if (before && node.before >= 0)
                work.emplace_back(node.before, std::move(*before));
            if (behind && node.behind >= 0)
                work.emplace_back(node.behind, std::move(*behind));
            else if (behind) {
                std::ranges::reverse(behind->points);
                for (auto& v : behind->points)
                    v.normal = v.normal * -1;
                put(*behind);
            }
        }
    }
    mesh = std::move(out);
}
std::vector<Vec3> pointsOf(const Level& level, std::span<const Matrix> poses, size_t object) {
    std::vector<Vec3> points;
    for (size_t i = object + 1; i < level.objects.size(); i++)
        if (level.objects[i].parent == int(object))
            points.push_back({poses[i].m[12], poses[i].m[13], poses[i].m[14]});
    return points;
}
std::vector<LitVertex> pathMesh(const Level& level, std::span<const Matrix> poses, size_t object) {
    std::vector<std::pair<const Terrain*, std::pair<Matrix, Matrix>>> fields;
    for (size_t i = 0; i < level.objects.size(); i++)
        if (auto& t = level.objects[i].terrain) {
            fields.push_back({t.get(), {poses[i], {}}});
            bx::mtxInverse(fields.back().second.second.m, poses[i].m);
        }
    const Ground ground = [&](float x, float z) {
        std::optional<float> top;
        for (auto& [t, m] : fields)
            if (const auto p = through({x, 0, z}, m.second); std::max(std::abs(p.x), std::abs(p.z)) <= t->size / 2) // shortcut: for a field that is level. A tilted one needs a ray.
                top = std::max(top.value_or(-INFINITY), through({p.x, t->height(p.x, p.z), p.z}, m.first).y);
        return top;
    };
    auto& o = level.objects[object];
    if (findComponent(o, "Cut")) {
        if (o.model.empty())
            return {};
        auto mesh = placed(readModel(o.model), poses[object]);
        for (size_t i = object + 1; i < level.objects.size(); i++)
            if (level.objects[i].parent == int(object) && level.objects[i].visible && !level.objects[i].model.empty() && isHole(level, i))
                cutHole(mesh, placed(readModel(level.objects[i].model), poses[i]));
        return mesh;
    }
    if (findComponent(o, "Blend"))
        return blendMesh(level, poses, object);
    if (auto* c = findComponent(o, "Stairs"))
        return stairsMesh(*c, poses[object]);
    if (auto* c = findComponent(o, "Lathe"))
        return latheMesh(*c, poses[object]);
    if (auto* c = partsOf(o)) { // The roof, the glass and the floors of a building take its size and its values.
        const auto part = int(valueOf(*c, "part", 0));
        auto* whole = wholeOf(level, o);
        if (c->type == "Voxels") {
            const auto at = whole ? size_t(o.parent) : object;
            return placed(Voxels::of(level.objects[at])->mesh(part), Voxels::place(poses[at]));
        }
        if (c->type == "HandShape") {
            const auto at = whole ? size_t(o.parent) : object;
            return HandShape::of(level.objects[at])->mesh(part, poses[at], valueOf(whole ? *whole : *c, "tile", 1));
        }
        return (c->type == "Rooms" ? roomsMesh : buildingMesh)(whole ? *whole : *c, part, poses[whole ? size_t(o.parent) : object]);
    }
    const auto points = pointsOf(level, poses, object);
    if (auto* c = findComponent(o, "River"))
        return roadMesh(points, valueOf(*c, "width", 8), false, [](float, float) { return std::optional<float>{}; }, false, 0);
    if (auto* c = findComponent(o, "Road"))
        return roadMesh(points, valueOf(*c, "width", 6), valueOf(*c, "loop", 0) > 0, ground, valueOf(*c, "bridges", 0) > 0);
    auto& c = *findComponent(o, "Row");
    const auto way = pathThrough(points, valueOf(c, "loop", 0) > 0, .25f);
    if (way.empty() || o.model.empty())
        return {};
    const auto piece = readModel(o.model);
    const auto box = boundsOf(piece);
    const Vec3 scale = o.transform.scale;
    std::vector<float> along{0};
    for (size_t i = 1; i < way.size(); i++)
        along.push_back(along.back() + engine::length(way[i] - way[i - 1]));
    const size_t count = std::clamp<size_t>(size_t(std::lround(along.back() / std::max(valueOf(c, "spacing", 2), .05f))), 1, std::max<size_t>(1, 900'000 / piece.size())); // shortcut: one mesh. More pieces than this need instances.
    const bool panels = valueOf(c, "pieces", 0) > 0, lies = valueOf(c, "ground", 1) > 0;
    auto at = [&](float part) {
        const float far_ = part * along.back();
        const size_t i = std::clamp<size_t>(size_t(std::ranges::lower_bound(along, far_) - along.begin()), 1, way.size() - 1);
        Vec3 p = mix(way[i - 1], way[i], (far_ - along[i - 1]) / std::max(along[i] - along[i - 1], 1e-6f));
        if (lies)
            p.y = ground(p.x, p.z).value_or(p.y);
        return p;
    };
    std::vector<LitVertex> out;
    out.reserve(piece.size() * (count + 1));
    for (size_t i = 0; i < count + (!panels && !(valueOf(c, "loop", 0) > 0)); i++) {
        const float n = float(count);
        const Vec3 a = panels ? at(float(i) / n) : at(std::max(0.f, float(i) / n - .01f)), b = panels ? at(float(i + 1) / n) : at(std::min(1.f, float(i) / n + .01f)), foot = panels ? (a + b) * .5f : at(float(i) / n);
        Vec3 x = unit(b - a, {1, 0, 0});
        if (!panels)
            x = unit(flat(x), {1, 0, 0}); // A post stands upright, also on a slope.
        const Vec3 z = unit(cross(x, {0, 1, 0}), {0, 0, 1}), y = cross(z, x);
        const float wide = panels ? engine::length(b - a) / std::max(2 * box.extent[0], 1e-4f) : scale.x;
        for (auto v : piece) {
            const Vec3 p{(v.pos.x - (panels ? box.center[0] : 0)) * wide, (v.pos.y - box.center[1] + box.extent[1]) * scale.y, v.pos.z * scale.z}, m{v.normal.x / wide, v.normal.y / scale.y, v.normal.z / scale.z}, t{v.tangent[0] * wide, v.tangent[1] * scale.y, v.tangent[2] * scale.z};
            v.pos = foot + x * p.x + y * p.y + z * p.z, v.normal = unit(x * m.x + y * m.y + z * m.z, {0, 1, 0});
            const Vec3 side = unit(x * t.x + y * t.y + z * t.z, {1, 0, 0});
            v.tangent[0] = side.x, v.tangent[1] = side.y, v.tangent[2] = side.z;
            out.push_back(v);
        }
    }
    return out;
}
size_t levelGround(Level& level, size_t road) {
    const auto poses = level.matrices();
    auto* c = road < level.objects.size() ? findComponent(level.objects[road], "Road") : nullptr;
    auto* river = c || road >= level.objects.size() ? nullptr : findComponent(level.objects[road], "River");
    if (!(c = c ? c : river))
        throw std::runtime_error("Select an object with a Road or a River");
    const float width = valueOf(*c, "width", river ? 8.f : 6.f), under = river ? valueOf(*c, "depth", 2) * .8f : 0;
    const auto way = pathThrough(pointsOf(level, poses, road), valueOf(*c, "loop", 0) > 0, std::min(1.f, width / 2));
    if (way.empty())
        throw std::runtime_error("The road needs two objects inside it");
    size_t changed = 0;
    for (size_t i = 0; i < level.objects.size(); i++) {
        auto& t = level.objects[i].terrain;
        if (!t)
            continue;
        Matrix back;
        bx::mtxInverse(back.m, poses[i].m);
        std::vector<Vec3> line;
        for (auto& p : way)
            line.push_back(through(p - Vec3{0, under, 0}, back));
        const float scale = std::max(engine::length(Vec3{poses[i].m[0], poses[i].m[1], poses[i].m[2]}), 1e-4f);
        auto next = std::make_shared<Terrain>(*t);
        next->follow(line, (river ? width / 4 : width / 2) / scale, std::max(width, 4.f) / scale, valueOf(*c, "bridges", 0) > 0);
        if (next->heights != t->heights)
            t = std::move(next), changed++;
    }
    return changed;
}
bool onlyPlace(const Object& o) { return !o.components.empty() && (findComponent(o, "RoomLight") || findComponent(o, "Echo") || findComponent(o, "Mist")); }
static Color meanOf(const Image& image) {
    double sum[3]{};
    size_t many[3][256]{}; // How many pixels have each value.
    for (size_t k = 0; k < image.pixels.size(); k += 4)
        for (size_t i = 0; i < 3; i++)
            many[i][image.pixels[k + i]]++;
    for (size_t i = 0; i < 3; i++)
        for (size_t v = 0; v < 256; v++)
            sum[i] += double(many[i][v]) * std::pow(double(v) / 255, 2.2);
    const double all = std::max<double>(1, double(image.pixels.size() / 4));
    return {float(sum[0] / all), float(sum[1] / all), float(sum[2] / all)};
}
Color meanColor(const std::string& texture) {
    if (texture.empty())
        return {1, 1, 1};
    const auto sizes = imageSizes(texture);
    const auto key = sizes.empty() ? texture : sizes.begin()->second;
    if (fileEnd(key) != key.size()) { // Not to open the model again only for this.
        Color mean = 0;
        FromBytes{kept("mean", key, [&](auto&) {
            ToBytes to;
            to(meanOf(readImage(key)));
            return std::move(to.bytes);
        })}(mean);
        return mean;
    }
    return meanOf(readImage(key));
}
// Makes a value once. Who gets it while another thread makes it waits: that thread never waits for this one.
template <class T, class Make> static const std::shared_future<T>& once(std::mutex& lock, std::map<std::string, std::shared_future<T>>& all, const std::string& key, Make&& make) {
    std::promise<T> made;
    std::unique_lock guard(lock);
    auto [it, fresh] = all.try_emplace(key);
    if (fresh)
        it->second = made.get_future().share();
    auto& value = it->second; // Stays there, as nothing leaves the map.
    guard.unlock();
    if (fresh)
        try {
            made.set_value(make());
        } catch (...) {
            made.set_exception(std::current_exception());
        }
    return value;
}
const std::shared_future<Color>& StandInParts::startMean(const std::string& texture) {
    return once(lock, means, texture, [&] { return meanColor(texture); });
}
const std::shared_future<std::pair<DetailedMesh, float>>& StandInParts::startMesh(const std::string& model) {
    return once(lock, meshes, model, [&] {
        std::pair<DetailedMesh, float> out{withDetail(readModel(model)), 0.f};
        for (auto& v : out.first.vertices)
            out.second = std::max(out.second, engine::length(v.pos));
        return out;
    });
}
StandIn standIn(const Level& level, StandInParts& parts) {
    StandIn out;
    const auto poses = level.matrices();
    std::vector<uint8_t> colors;
    auto color = [&](Color c) { // Its place in the picture, counted from 0.
        uint8_t rgb[3];
        for (int i = 0; i < 3; i++)
            rgb[i] = uint8_t(std::lround(std::pow(std::clamp((&c.r)[i], 0.f, 1.f), 1 / 2.2f) * 255));
        for (size_t k = 0; k < colors.size(); k += 4)
            if (std::equal(rgb, rgb + 3, &colors[k]))
                return k / 4;
        colors.insert(colors.end(), {rgb[0], rgb[1], rgb[2], 255});
        return colors.size() / 4 - 1;
    };
    auto mean = [&](const std::string& texture) { return parts.mean(texture); };
    for (auto& o : level.objects) // Else the threads of similar levels wait for each other at each model.
        if (o.visible && !o.model.empty() && !o.terrain)
            parts.prepare(o);
    std::vector<bool> visible;
    std::vector<size_t> of; // The color of each triangle.
    auto add = [&](const LitVertex* t, const Matrix& pose, size_t kind) {
        LitVertex v[3]{t[0], t[1], t[2]};
        for (auto& p : v)
            p.pos = through(p.pos, pose);
        const auto normal = cross(v[1].pos - v[0].pos, v[2].pos - v[0].pos);
        for (auto& p : v) {
            const auto n = bx::mulXyz0(bx::Vec3{p.normal.x, p.normal.y, p.normal.z}, pose.m); // shortcut: not exact for uneven scales, which nobody sees from there.
            p.normal = unit(Vec3{n.x, n.y, n.z}, unit(normal, {0, 1, 0}));
            out.mesh.push_back(p);
        }
        of.push_back(kind);
    };
    for (size_t i = 0; i < level.objects.size(); i++) {
        auto& o = level.objects[i];
        visible.push_back(o.visible && (o.parent < 0 || visible[size_t(o.parent)]));
        if (!visible[i] || isHole(level, i) || findPicture(o) || findComponent(o, "Water") || findComponent(o, "Decal"))
            continue;
        if (o.terrain) {
            auto& t = *o.terrain;
            size_t layers[4];
            for (int k = 0; k < 4; k++) {
                const auto a = mean(t.layers[k].texture), b = t.layers[k].color;
                layers[k] = color({a.r * b.r, a.g * b.g, a.b * b.b});
            }
            constexpr int size = 32;
            for (int z = 0; z < t.cells; z += size)
                for (int x = 0; x < t.cells; x += size) {
                    const auto mesh = t.detailed(x, z, size);
                    auto& l = mesh.levels[std::min<size_t>(2, mesh.levels.size() - 1)];
                    for (uint32_t k = l.first; k < l.first + l.count; k += 3) {
                        auto& v = mesh.vertices[k];
                        auto& w = t.weights[size_t(std::lround(v.v * t.cells)) * (t.cells + 1) + size_t(std::lround(v.u * t.cells))];
                        add(&v, poses[i], layers[std::max_element(w.begin(), w.end()) - w.begin()]);
                    }
                }
            continue;
        }
        const auto paint = [&] {
            const auto a = mean(o.material.texture), b = o.material.color;
            return color({a.r * b.r, a.g * b.g, a.b * b.b});
        };
        if (followsPath(o)) {
            const auto mesh = pathMesh(level, poses, i);
            const size_t kind = mesh.empty() ? 0 : paint();
            for (size_t k = 0; k + 2 < mesh.size(); k += 3)
                add(&mesh[k], Transform{}.matrix(), kind);
            continue;
        }
        if (o.model.empty())
            continue;
        auto& [mesh, reach] = parts.mesh(o.model);
        float scale = 0;
        for (int k : {0, 4, 8})
            scale = std::max(scale, engine::length(Vec3{poses[i].m[k], poses[i].m[k + 1], poses[i].m[k + 2]}));
        const float radius = reach * scale;
        if (radius < 1) // Nobody sees it from there.
            continue;
        size_t pick = 0;
        while (pick + 1 < mesh.levels.size() && mesh.levels[pick + 1].error * scale <= std::max(.2f, radius * .05f))
            pick++;
        const size_t kind = paint();
        auto& l = mesh.levels[pick];
        for (uint32_t k = l.first; k < l.first + l.count; k += 3)
            add(&mesh.vertices[k], poses[i], kind);
    }
    if (out.mesh.empty())
        return out;
    // Square, as a texture has a largest side.
    const int side = int(std::ceil(std::sqrt(double(colors.size() / 4))));
    colors.resize(size_t(side) * side * 4, 255);
    out.colors = {side, side, std::move(colors)};
    for (size_t k = 0; k < out.mesh.size(); k++)
        out.mesh[k].u = (float(of[k / 3] % size_t(side)) + .5f) / float(side), out.mesh[k].v = (float(of[k / 3] / size_t(side)) + .5f) / float(side);
    return out;
}
} // namespace engine
namespace engine {
namespace {
// Lifts and slows a body in water. surface: its height at a place, and how it moves. Nothing: no water there.
template <class Surface> void floats(Components& world, size_t i, const Physics::Box& box, float lift, float drag, float dt, const Surface& surface) {
    auto& sim = world.physics();
    const auto body = sim.pose(i);
    const float mass = world.object(i).mass / 4, half = std::max(.05f, std::abs(box.axes[0].y) + std::abs(box.axes[1].y) + std::abs(box.axes[2].y));
    for (int k = 0; k < 4; k++) { // At its corners, so that it follows the slope of a wave.
        const Vec3 at = box.center + box.axes[0] * (k & 1 ? .7f : -.7f) + box.axes[2] * (k & 2 ? .7f : -.7f), arm = at - box.center;
        const std::pair<float, Vec3> top = surface(at);
        const float under = std::clamp((top.first - (at.y - half)) / (2 * half), 0.f, 1.f);
        auto slip = body.velocity + cross(body.spin, arm) - top.second;
        slip.y *= 3; // A flat bottom brakes more than a side.
        if (under > 0)
            sim.impulse(i, Vec3{0, 9.81f * lift * under * mass * dt, 0} - slip * (mass * under * std::min(1.f, drag * dt)), at);
    }
}
struct River : Behaviour { // Lighting draws it.
    Component c;
    std::vector<Vec3> way;
    explicit River(const Component& from) : c(from) {}
    void start() override {
        std::vector<Vec3> points;
        for (size_t i = self + 1; i < world->size(); i++)
            if (world->object(i).parent == int(self))
                points.push_back(world->position(i));
        way = riverWay(c, points);
        if (way.empty() || world->plane() != Plane::None)
            throw std::runtime_error("It needs two objects inside it, in a 3D level");
        world->air(); // Its clock moves the water in the picture too.
    }
    void update(float dt) override {
        if (auto* who = world->walker()) // In water to the hips.
            if (const auto now = riverAt(c, way, who->feet()); now && now->height > who->feet().y + who->height() * .5f)
                world->carry(flat(now->flow));
        const float lift = c.values.at("lift");
        for (size_t i = 0; lift > 0 && i < world->size(); i++) {
            if (world->object(i).body != Body::Dynamic || world->hidden().contains(i))
                continue;
            const auto box = world->physics().box(i);
            const auto now = box ? riverAt(c, way, box->center) : std::nullopt;
            if (now)
                floats(*world, i, *box, lift, c.values.at("drag"), dt, [&](Vec3 at) { return std::pair{now->height + dot(now->slope, at - box->center), now->flow}; });
        }
    }
    std::optional<float> water(Vec3 at) const override {
        const auto now = riverAt(c, way, at);
        return now ? std::optional(now->height) : std::nullopt;
    }
};
struct Water : Behaviour { // Lighting reads the values.
    float lift, drag, flow, rings, splash;
    Image picture;
    std::shared_ptr<Ripples> ripples;
    std::map<size_t, bool> wasIn; // For the splash. player: the player.
    std::optional<Vec3> feet;     // Of the player, in the step before.
    struct Drop {
        float age, life;
    };
    std::vector<Drop> drops; // One for each particle.
    Particles spray;
    std::minstd_rand random;
    explicit Water(const Component& c) : lift(c.values.at("lift")), drag(c.values.at("drag")), flow(c.values.at("flow")), rings(c.values.at("rings")), splash(c.values.at("splash")) {}
    const Particles* particles() override { return spray.all.empty() ? nullptr : &spray; }
    // Something at the surface: top is the height of the water there, and half how far it goes up and down.
    void stir(size_t who, Vec3 at, float half, float radius, Vec3 velocity, float top, float dt) {
        const bool in = at.y - half < top && at.y + half > top - 1;
        if (in && at.y + half > top - .2f && ripples)
            ripples->push(at, radius, velocity * rings, dt);
        if (const auto [it, fresh] = wasIn.try_emplace(who, in); !fresh && in && !it->second && velocity.y < -1.5f) {
            if (ripples) // All at once: a strong push at each step would make floating things swing by themselves.
                ripples->push(at, radius, {0, velocity.y * rings, 0}, .4f);
            burst({at.x, top, at.z}, radius, -velocity.y);
        }
        wasIn[who] = in;
    }
    void burst(Vec3 at, float radius, float speed) {
        std::uniform_real_distribution<float> part(0, 1);
        const int count = int(std::min(60.f, (6 + speed * 5) * splash));
        for (int k = 0; k < count && spray.all.size() < 400; k++) {
            const Vec3 way = heading(part(random) * 2 * pi);
            const float fast = std::min(speed, 9.f) * (.35f + .5f * part(random));
            drops.push_back({0, 2 * fast / 9.81f + .1f});
            spray.all.push_back({at + way * radius, way * (fast * (.2f + .3f * part(random))) + Vec3{0, fast, 0}, {.9f, .95f, 1}, .8f, .03f + .05f * part(random) * std::sqrt(std::min(1.f, radius)), 0});
        }
    }
    void fall(float dt) {
        for (size_t k = 0; k < drops.size();)
            if ((drops[k].age += dt) >= drops[k].life)
                drops[k] = drops.back(), spray.all[k] = spray.all.back(), drops.pop_back(), spray.all.pop_back();
            else {
                auto& p = spray.all[k++];
                p.velocity.y -= 9.81f * dt, p.position = p.position + p.velocity * dt;
            }
    }
    void start() override {
        if (world->plane() != Plane::None)
            throw std::runtime_error("it is for a 3D level");
        world->air(); // Its clock moves the waves in the picture too.
        if (auto& file = findComponent(world->object(self), "Water")->file; flow > 0 && !file.empty())
            picture = readImage(file);
        random.seed(unsigned(self) + 1), spray.stretch = .03f;
    }
    void answer(const Matrix& inverse, float still, float dt) { // The rings go on, around the player. Without one: around the middle.
        auto* who = world->walker();
        const Vec3 middle = who ? who->feet() : world->position(self);
        const bool fresh = !ripples;
        if (fresh) {
            ripples = std::make_shared<Ripples>(self, middle);
            auto& all = world->air().ripples;
            std::erase_if(all, [&](auto& r) { return r->object == self; });
            all.push_back(ripples);
        }
        ripples->center(middle);
        ripples->look(fresh ? Ripples::cells * Ripples::cells : 128, [&](float x, float z) {
            if (const auto p = through({x, still, z}, inverse); std::abs(p.x) > .5f || std::abs(p.z) > .5f)
                return true;
            return world->physics().filled({x, still, z}, {.2f, .1f, .2f}, self, true);
        });
        ripples->step(dt);
    }
    void update(float dt) override {
        fall(dt);
        if (world->hidden().contains(self))
            return;
        auto& water = *findComponent(world->object(self), "Water");
        const Matrix pose = world->pose(self);
        if (auto* who = flow > 0 ? world->walker() : nullptr) // In water to the hips.
            if (const auto top = waterOver(water, pose, who->feet(), world->air().seconds); top && *top > who->feet().y + who->height() * .5f)
                world->carry(flowAt(water, picture, pose, who->feet()));
        auto& sim = world->physics();
        const Matrix place = waterPlace(world->pose(self));
        Matrix inverse;
        bx::mtxInverse(inverse.m, place.m);
        const Waves waves(water);
        const double seconds = world->air().seconds;
        auto current = [&](Vec3 at) { return flow > 0 ? flowAt(water, picture, pose, at) : Vec3{}; };
        if (rings > 0)
            answer(inverse, place.m[13], dt);
        if (auto* who = world->walker()) {
            const Vec3 now = who->feet(), middle = now + Vec3{0, who->height() / 2, 0};
            const auto p = through(middle, inverse);
            if (feet && std::abs(p.x) < .5f && std::abs(p.z) < .5f && length(now - *feet) < 1) // Farther: it was put there.
                stir(player, middle, who->height() / 2, .35f, (now - *feet) * (1 / dt) - current(now), place.m[13] + waves.at(now.x, now.z, seconds), dt);
            feet = now;
        }
        if (lift <= 0 && !ripples)
            return;
        for (size_t i = 0; i < world->size(); i++) {
            if (world->object(i).body != Body::Dynamic || world->hidden().contains(i))
                continue;
            const auto box = sim.box(i);
            if (!box)
                continue;
            const float half = std::max(.05f, std::abs(box->axes[0].y) + std::abs(box->axes[1].y) + std::abs(box->axes[2].y));
            if (const auto p = through(box->center, inverse); std::abs(p.x) > .5f || std::abs(p.z) > .5f || p.y < -1.5f || box->center.y - half > place.m[13] + waves.height * (1 + .27f * waves.chop + 1.2f * waves.surf)) {
                wasIn[i] = false;
                continue;
            }
            const auto body = sim.pose(i);
            const float wide = std::max(.1f, std::min(std::hypot(box->axes[0].x, box->axes[1].x, box->axes[2].x), std::hypot(box->axes[0].z, box->axes[1].z, box->axes[2].z)));
            const float rise = ripples ? ripples->rise(box->center.x, box->center.z) : 0;
            stir(i, box->center, half, wide, body.velocity - current(box->center) - Vec3{0, rise, 0}, place.m[13] + waves.at(box->center.x, box->center.z, seconds), dt);
            if (lift <= 0)
                continue;
            floats(*world, i, *box, lift, drag, dt, [&](Vec3 at) {
                const float now = waves.at(at.x, at.z, seconds), ring = ripples ? ripples->at(at.x, at.z) : 0;
                const Vec3 along = current(at);
                const float up = (now - waves.at(at.x, at.z, seconds - dt)) / dt + (ripples ? ripples->rise(at.x, at.z) : 0);
                return std::pair{place.m[13] + now + ring, Vec3{along.x, up, along.z}}; // It drags things along, also up and down.
            });
        }
    }
};
struct VoxelGround : Behaviour {
    std::shared_ptr<const Voxels> before;
    std::shared_ptr<Voxels> now;
    mutable std::vector<float> kept;
    mutable size_t keptAt = 0;
    explicit VoxelGround(const Component&) {}
    void start() override {
        if (wholeOf(world->level(), world->object(self)))
            return;
        if (world->plane() != Plane::None)
            throw std::runtime_error("it is for 3D levels");
        before = Voxels::of(world->object(self)), now = std::make_shared<Voxels>(*before);
    }
    std::shared_ptr<Voxels> voxels() override { return now; }
    std::vector<float> save() const override {
        if (now && (kept.empty() || keptAt != now->version))
            kept = now->changes(*before), keptAt = now->version;
        return kept;
    }
    void load(const std::vector<float>& v) override {
        if (!now || v == save())
            return;
        now->changes(*before, v);
        const auto fresh = now->refresh();
        world->physics().reshape(self, *now, fresh);
    }
};
struct Cloth : Behaviour {
    int hangs;
    float wind, turn, stiff, weight, time = 0, run = 0; // run: meters of the wind.
    std::optional<SoftBody> body;
    uint32_t wide, high;
    std::vector<uint32_t> held;
    std::vector<LitVertex> shown;
    explicit Cloth(const Component& c)
        : hangs(int(c.values.at("hangs"))), wind(c.values.at("wind")), turn(c.values.at("turn") * pi / 180), stiff(c.values.at("stiff")), weight(c.values.at("weight")), wide(uint32_t(c.values.at("detail"))), high(wide) {}
    Vec3 rest(uint32_t k, const Matrix& m) const { return through({float(k % (wide + 1)) / wide - .5f, .5f - float(k / (wide + 1)) / high, 0}, m); }
    void start() override {
        if (world->object(self).body != Body::None || world->plane() != Plane::None)
            throw std::runtime_error("it is for an object without a body, in a 3D level");
        const auto m = world->pose(self);
        const Vec3 x{m.m[0], m.m[1], m.m[2]}, y{m.m[4], m.m[5], m.m[6]};
        const float sizeX = length(x), sizeY = length(y);
        // Square cells.
        (sizeX > sizeY ? high : wide) = std::max(2u, uint32_t(std::lround(wide * std::min(sizeX, sizeY) / std::max(sizeX, sizeY))));
        SoftBody::Shape shape{.mass = std::max(.05f, weight * sizeX * sizeY)};
        const uint32_t row = wide + 1;
        for (uint32_t k = 0; k < row * (high + 1); k++) {
            shape.points.push_back(rest(k, m));
            const uint32_t i = k % row, j = k / row;
            if (hangs == 0 ? j == 0 : hangs == 1 ? i == 0 : j == 0 && (i == 0 || i == wide))
                held.push_back(k);
        }
        const float soft = 1e-3f * std::pow(1 - stiff, 3.f); // Of the threads that keep it from folding.
        for (uint32_t j = 0; j <= high; j++)
            for (uint32_t i = 0; i <= wide; i++) {
                const uint32_t k = j * row + i;
                for (auto [a, b, loose] : {std::tuple{1u, 0u, 0.f}, {0u, 1u, 0.f}, {1u, 1u, 1e-5f}, {2u, 0u, soft}, {0u, 2u, soft}})
                    if (i + a <= wide && j + b <= high)
                        shape.edges.push_back({k, k + b * row + a, loose});
                if (i < wide && j < high)
                    shape.edges.push_back({k + 1, k + row, 1e-5f}), shape.faces.push_back({k, k + row, k + 1}), shape.faces.push_back({k + 1, k + row, k + row + 1});
                if (std::ranges::binary_search(held, k))
                    continue;
                auto near = std::ranges::min(held, {}, [&](uint32_t h) { return length(shape.points[h] - shape.points[k]); });
                shape.tethers.push_back({near, k, length(shape.points[near] - shape.points[k]) * 1.02f});
            }
        shape.held = held;
        body.emplace(world->physics(), self, shape);
    }
    void update(float dt) override {
        time += dt;
        const auto points = body->points();
        const auto m = world->pose(self);
        for (auto k : held)
            body->velocity(k, (rest(k, m) - points[k].at) * (1 / dt));
        const uint32_t row = wide + 1;
        const float breeze = world->air().breeze, blows = breeze > 0 ? breeze : wind; // The weather has the word, when there is some.
        const Vec3 way = breeze > 0 ? windWay : heading(turn);
        run += blows * dt;
        auto* walker = world->hidden().contains(self) ? nullptr : world->walker();
        for (uint32_t k = 0; k < points.size(); k++) {
            if (std::ranges::binary_search(held, k))
                continue;
            auto v = points[k].velocity;
            if (blows > 0) { // It pushes what stands across it. Gusts run along it.
                const uint32_t i = k % row, j = k / row;
                const auto n = unit(cross(points[i < wide ? k + 1 : k].at - points[i ? k - 1 : k].at, points[j < high ? k + row : k].at - points[j ? k - row : k].at));
                const float along = dot(points[k].at, way), gust = .7f + .3f * std::sin(along * 1.7f - run * 1.1f) + .25f * std::sin(along * .6f + points[k].at.y * 2.3f - time * 2.9f);
                v += n * (dot(way * (blows * gust) - v, n) * std::min(1.f, dt * .6f / std::max(.05f, weight)));
            }
            if (walker) {
                const auto feet = walker->feet();
                const float up = std::clamp(points[k].at.y, feet.y + .3f, feet.y + 1.45f);
                const Vec3 out = points[k].at - Vec3{feet.x, up, feet.z};
                if (const float away = length(out); away < .4f)
                    v = v + unit(out, way) * std::min(4.f, (.4f - away) / dt * .5f);
            }
            body->velocity(k, v);
        }
    }
    const std::vector<LitVertex>* mesh() override {
        const auto points = body->points();
        const uint32_t row = wide + 1;
        std::vector<LitVertex> grid(points.size());
        for (uint32_t k = 0; k < grid.size(); k++) {
            const uint32_t i = k % row, j = k / row;
            const auto across = points[i < wide ? k + 1 : k].at - points[i ? k - 1 : k].at, down = points[j < high ? k + row : k].at - points[j ? k - row : k].at;
            auto& v = grid[k];
            v.pos = points[k].at, v.normal = unit(cross(down, across)), v.u = float(i) / wide, v.v = float(j) / high;
            const auto t = unit(across);
            v.tangent[0] = t.x, v.tangent[1] = t.y, v.tangent[2] = t.z, v.tangent[3] = 1;
        }
        shown.clear();
        for (float side : {1.f, -1.f}) // Each side has its own light.
            for (uint32_t j = 0; j < high; j++)
                for (uint32_t i = 0; i < wide; i++)
                    for (uint32_t k : {0u, row, row + 1, 0u, row + 1, 1u}) {
                        auto v = grid[j * row + i + k];
                        v.normal = v.normal * side, v.pos += v.normal * .004f;
                        shown.push_back(v);
                    }
        return &shown;
    }
};
struct Driver { // Follows a line with a vehicle: it looks ahead, slows down in bends, and waits for what is in its way.
    std::vector<Vec3> way;
    struct Crossing { // Where the way of another one goes over this one.
        size_t at;
        Vec3 place;
        std::vector<size_t> cars; // Those on the other way.
    };
    std::vector<Crossing> crossings;
    float pass, lane = 0;              // Meters to the left, to go past somebody, and how much of it now.
    std::optional<size_t> slow;        // Whom it goes past.
    bool loop, stops;
    float speed, side, back = 0, stuck = 0;
    int channel;
    size_t at = 0; // The place on the way that it is next to.
    bool there = false;
    Driver(const Components& world, const Component& c, Vec3 from)
        : loop(valueOf(c, "loop", 1) > 0), stops(valueOf(c, "stops", 1) > 0), speed(valueOf(c, "speed", 12)), side(valueOf(c, "side", 0)), channel(int(valueOf(c, "channel", 0))), pass(valueOf(c, "overtake", 0)) {
        way = wayOf(world, c);
        if (way.empty())
            throw std::runtime_error(c.text.empty() || world.find(c.text).empty() ? "write the name of the Road, or of an object with the points of the way inside it" : "the way needs 2 or more points");
        if (stops)
            findCrossings(world, c.text);
        for (size_t i = 0; i < way.size(); i++)
            if (length(flat(way[i] - from)) < length(flat(way[at] - from)))
                at = i;
    }
    static std::vector<Vec3> wayOf(const Components& world, const Component& c) {
        std::vector<Vec3> points;
        if (const auto lines = c.text.empty() ? std::vector<size_t>{} : world.find(c.text); !lines.empty())
            for (size_t i = 0; i < world.size(); i++)
                if (world.object(i).parent == int(lines.front()))
                    points.push_back(world.position(i));
        return points.size() < 2 ? std::vector<Vec3>{} : pathThrough(points, valueOf(c, "loop", 1) > 0, 1);
    }
    void findCrossings(const Components& world, const std::string& mine) {
        std::map<std::string, std::pair<const Component*, std::vector<size_t>>> roads;
        for (size_t i = 0; i < world.size(); i++)
            if (auto* c = findComponent(world.object(i), "Driver")) {
                auto& road = roads[c->text];
                road.first = c, road.second.push_back(i);
            }
        auto side = [](Vec3 a, Vec3 b, Vec3 p) { return (b.x - a.x) * (p.z - a.z) - (b.z - a.z) * (p.x - a.x); };
        for (auto& [name, road] : roads) {
            const bool own = name == mine; // A way can cross itself, like an 8.
            const auto other = own ? way : wayOf(world, *road.first);
            for (size_t i = 0; i + 1 < way.size(); i++)
                for (size_t k = own ? i + 10 : 0; k + 1 < other.size(); k++) {
                    const auto a = way[i], b = way[i + 1], c = other[k], d = other[k + 1];
                    if (std::max(std::abs(a.x - c.x), std::abs(a.z - c.z)) > 4 || std::abs(a.y - c.y) > 2.5f || (own && loop && i + way.size() - k < 10)) // Far away, a bridge, or where the round closes.
                        continue;
                    if (side(a, b, c) * side(a, b, d) >= 0 || side(c, d, a) * side(c, d, b) >= 0)
                        continue;
                    crossings.push_back({i, a, road.second});
                    if (own)
                        crossings.push_back({k, a, road.second});
                }
        }
    }
    Vec3 place(size_t i) const { return way[loop ? i % way.size() : std::min(i, way.size() - 1)]; }
    struct Wish {
        float ahead = 0, right = 0, brake = 0;
    };
    Wish drive(Components& world, size_t self, float now, float reach, float dt) {
        const auto pose = world.physics().pose(self);
        const Quat turn{pose.rotation[0], pose.rotation[1], pose.rotation[2], pose.rotation[3]};
        const auto nose = unit(flat(turn.rotate({0, 0, 1}))), right = Vec3{nose.z, 0, -nose.x};
        for (size_t k = 0; k < way.size() && length(flat(place(at + 1) - pose.position)) <= length(flat(place(at) - pose.position)); k++) {
            if (!loop && at + 1 >= way.size())
                break;
            at = loop ? (at + 1) % way.size() : at + 1;
        }
        there = !loop && at + 2 >= way.size();
        if (there || (channel && !world.on(channel)))
            return {0, 0, 1};
        auto beside = [&](size_t i) {
            const auto along = unit(flat(place(i + 1) - place(i)), nose);
            return place(i) + Vec3{along.z, 0, -along.x} * (side - lane);
        };
        auto step = [&](float meters) { // Places on the way until it is this far from here.
            size_t k = 1;
            for (float went = 0; went < meters && k < way.size(); k++)
                went += length(place(at + k) - place(at + k - 1));
            return at + k;
        };
        const auto to = flat(beside(step(3 + std::abs(now) * .5f)) - pose.position);
        const float off = std::atan2(dot(to, right), dot(to, nose));
        // The bend in the way that it needs to brake: how fast it can go there with 4 m/s2 to the side.
        float most = speed;
        const float look = 5 + now * now / 8;
        const size_t end = step(look);
        for (size_t k = at + 2; k + 2 < end; k += 2) {
            const auto a = flat(place(k) - place(k - 2)), b = flat(place(k + 2) - place(k));
            const float bend = std::acos(std::clamp(dot(unit(a, nose), unit(b, nose)), -1.f, 1.f)) / std::max(.5f, (length(a) + length(b)) / 2);
            const float there0 = std::sqrt(4 / std::max(bend, .001f)), gap = length(flat(place(k) - pose.position));
            most = std::min(most, std::sqrt(there0 * there0 + 2 * 4 * gap));
        }
        if (!loop) {
            float left = 0;
            for (size_t k = at; k + 1 < way.size() && left < look; k++)
                left += length(way[k + 1] - way[k]);
            most = std::min(most, std::sqrt(2 * 3 * std::max(0.f, left - 1)) + .5f);
        }
        for (auto& c : crossings) { // Who would be there first goes first. That is the same for all, so nobody waits for somebody who waits.
            const float zone = reach + 4, far = length(flat(c.place - pose.position));
            const size_t steps = c.at >= at ? c.at - at : loop ? c.at + way.size() - at : way.size();
            if (far < zone || float(steps) > look + zone + 15 || back > 0)
                continue;
            const float mine = (far - zone) / std::max(now, 2.f);
            for (auto i : c.cars) {
                if (i == self || world.hidden().contains(i))
                    continue;
                const auto body = world.physics().pose(i);
                const auto front = unit(flat(Quat{body.rotation[0], body.rotation[1], body.rotation[2], body.rotation[3]}.rotate({0, 0, 1}))), to2 = flat(c.place - body.position);
                const float left = length(to2);
                if (dot(front, nose) > .7f || std::abs(body.position.y - c.place.y) > 4 || (left > zone && dot(front, unit(to2, front)) < .5f))
                    continue; // On the same way, on a bridge, or it goes elsewhere.
                const float theirs = std::max(0.f, left - zone) / std::max(length(flat(body.velocity)), 2.f);
                if (left < zone || theirs < mine || (theirs == mine && i < self)) {
                    most = std::min(most, std::sqrt(2 * 3 * std::max(0.f, far - zone - 1)));
                    if (most < 1)
                        stuck = 0;
                }
            }
        }
        if (slow) { // Past it, or somebody comes.
            const auto away = world.physics().pose(*slow).position - pose.position;
            if (dot(away, nose) < -2 * reach - 3 || length(away) > 60 || world.hidden().contains(*slow))
                slow.reset();
        }
        lane += std::clamp((slow ? pass : 0) - lane, -2.5f * dt, 2.5f * dt);
        if (stops && back <= 0) { // Three rays from its nose along where it will go.
            const float see = reach + 2 + now * now / 10;
            const auto along = unit(nose + unit(to, nose), nose);
            float gap = INFINITY;
            size_t who = SIZE_MAX;
            for (float s : {-.7f, 0.f, .7f})
                if (auto hit = world.physics().raycast(pose.position + right * s + Vec3{0, .15f, 0}, along, see, 0xffff, self); hit && std::abs(hit->normal.y) < .6f && hit->distance - reach < gap && !(slow && hit->object == *slow))
                    gap = hit->distance - reach, who = hit->object;
            if (pass != 0 && !slow && who != SIZE_MAX && findComponent(world.object(who), "Driver")) {
                const auto other = world.physics().pose(who);
                const float quicker = speed - dot(other.velocity, nose), need = 2 * speed * ((std::max(gap, 0.f) + 4 * reach + 6) / std::max(quicker, 1.f) + 2); // Its own way past it, and as much for one who comes.
                const auto far = unit(flat(place(at + size_t(need)) - place(at)), nose), near0 = unit(flat(place(at + 4) - place(at)), nose);
                auto open = [&](Vec3 way0, float meters) {
                    return std::ranges::none_of(std::array{-.8f, 0.f, .8f}, [&](float s) { return world.physics().raycast(pose.position + Vec3{near0.z, 0, -near0.x} * (s - pass) + Vec3{0, .15f, 0}, way0, meters, 0xffff, self).has_value(); });
                };
                const bool crossing = std::ranges::any_of(crossings, [&](auto& c) { return length(flat(c.place - pose.position)) < need; });
                if (dot(other.velocity, nose) > -.5f && dot(other.velocity, nose) < speed * .75f && dot(far, near0) > .985f && dot(nose, near0) > .95f && !crossing && open(near0, need) && open(near0 * -1.f, 15))
                    slow = who, gap = INFINITY;
            }
            if (world.walker())
                if (const auto person = world.middle() - pose.position; dot(person, along) > 0 && dot(person, along) < see && std::abs(dot(person, Vec3{along.z, 0, -along.x})) < 1.3f && std::abs(person.y) < 2.5f)
                    gap = std::min(gap, dot(person, along) - reach);
            if (gap < INFINITY) {
                most = std::min(most, gap < 1.5f ? 0 : std::sqrt(2 * 3 * (gap - 1.5f)));
                if (most < 1)
                    stuck = 0; // It waits. That is not stuck.
            }
        }
        if (back > 0) {
            back -= dt;
            return {-.6f, std::clamp(-off * 2, -1.f, 1.f), 0};
        }
        stuck = std::abs(now) < .5f && most > 1 ? stuck + dt : 0;
        if (stuck > 2.5f)
            stuck = 0, back = 1.6f;
        const float more = most - now;
        return {std::clamp(more * .5f, 0.f, 1.f), std::clamp(off * 1.8f, -1.f, 1.f), most <= 0 ? 1.f : more < -.3f ? std::min(1.f, -more * .6f) : 0.f};
    }
};
struct Drive : Behaviour {
    std::optional<Driver> driver;
    Vehicle::Settings settings;
    float radius, travel, downforce, drag, slipstream;
    std::vector<size_t> others; // With wheels.
    int drives, channel;
    std::string name;
    std::optional<Vehicle> car;
    std::vector<std::pair<size_t, Quat>> wheels; // As they were turned at the start.
    explicit Drive(const Component& c)
        : settings{c.values.at("speed"), c.values.at("torque"), c.values.at("brake"), c.values.at("steer") * pi / 180, c.values.at("grip"), c.values.at("spring")}, radius(c.values.at("radius")), travel(c.values.at("travel")), downforce(c.values.at("downforce")), drag(c.values.at("drag")), slipstream(c.values.at("slipstream")),
          drives(int(c.values.at("drives"))), channel(int(c.values.at("channel"))), name(c.text) {}
    void start() override {
        if (world->object(self).body != Body::Dynamic || world->plane() != Plane::None)
            throw std::runtime_error("its body must be Dynamic, in a 3D level");
        std::vector<size_t> found;
        for (auto i : world->find(name.empty() ? "Wheel" : name))
            if (world->object(i).parent == int(self) && world->object(i).body == Body::None)
                found.push_back(i);
        auto at = [&](size_t i) { return world->object(i).transform.position; };
        std::sort(found.begin(), found.end(), [&](size_t a, size_t b) { return std::abs(at(a).z - at(b).z) > .1f ? at(a).z > at(b).z : at(a).x < at(b).x; });
        if (found.size() < 2)
            throw std::runtime_error("it needs 2 or more wheels: objects without a body inside this one, named " + (name.empty() ? "Wheel" : name));
        const auto size = world->object(self).transform.scale;
        std::vector<Vehicle::Wheel> all;
        for (auto i : found) {
            const auto p = at(i);
            const bool front = p.z > 0;
            all.push_back({{p.x * size.x, p.y * size.y, p.z * size.z}, radius, radius * .6f, travel, front, drives == 2 || front == (drives == 1)});
            const auto r = world->object(i).transform.rotation;
            wheels.emplace_back(i, Quat::euler(r * (180 / pi)));
        }
        car.emplace(world->physics(), self, all, settings);
        for (size_t i = 0; i < world->level().objects.size(); i++)
            if (i != self && findComponent(world->object(i), "Vehicle"))
                others.push_back(i);
        if (auto* c = findComponent(world->object(self), "Driver"))
            driver.emplace(*world, *c, world->position(self));
    }
    float shelter() const { // 0 to 1: how much a vehicle that goes the same way keeps the air away.
        constexpr float reach = 25, wide = 2; // Meters, from middle to middle.
        const auto body = world->physics().pose(self);
        const Vec3 way = unit(body.velocity);
        float most = 0;
        for (auto i : others) {
            if (world->hidden().contains(i))
                continue;
            const auto other = world->physics().pose(i);
            const Vec3 to = other.position - body.position;
            const float ahead = dot(to, way), aside = length(to - way * ahead);
            if (ahead > 0 && ahead < reach && aside < wide && dot(other.velocity, way) > length(body.velocity) / 2)
                most = std::max(most, (1 - ahead / reach) * (1 - aside / wide));
        }
        return most;
    }
    std::vector<float> save() const override { return driver ? std::vector{float(driver->at)} : std::vector<float>{}; }
    void load(const std::vector<float>& v) override {
        if (driver && v[0] >= 0 && v[0] < float(driver->way.size()))
            driver->at = size_t(v[0]);
    }
    void update(float dt) override {
        const bool mine = world->riding() == self;
        const auto stick = mine && (!channel || world->on(channel)) ? world->stick() : Vec3{};
        const float now = car->speed();
        // Back first brakes, then goes back.
        const bool stops = stick.z != 0 && stick.z * now < -1;
        if (driver && !mine && !world->hidden().contains(self)) {
            const auto wish = driver->drive(*world, self, now, world->object(self).transform.scale.z / 2, dt);
            car->drive(wish.ahead, wish.right, wish.brake, wish.brake >= 1 && std::abs(now) < .5f ? 1.f : 0.f);
        } else
            car->drive(stops ? 0 : stick.z, stick.x / (1 + std::abs(now) / 25), stops ? std::abs(stick.z) : 0, !mine || world->held(Act::Jump) ? 1.f : 0.f);
        if (downforce > 0)
            world->physics().impulse(self, {0, -downforce * 9.81f * world->object(self).mass * now * now / (27.8f * 27.8f) * dt, 0}); // 27.8 m/s is 100 km/h.
        const float wake = drag > 0 ? shelter() : 0;
        if (const Vec3 velocity = world->physics().pose(self).velocity; drag > 0 && length(velocity) > 1)
            world->physics().impulse(self, velocity * (-drag * (1 - slipstream * wake) * world->object(self).mass * length(velocity) / (27.8f * 27.8f) * dt));
        const auto poses = car->wheels();
        const auto size = world->object(self).transform.scale;
        for (size_t k = 0; k < wheels.size(); k++) {
            auto& m = poses[k];
            const auto turn = decompose(m).rotation;
            const auto q = Quat::euler(turn * (180 / pi)) * wheels[k].second;
            world->move(wheels[k].first, {m.m[12] / size.x, m.m[13] / size.y, m.m[14] / size.z}, decompose(pose({}, q)).rotation);
        }
        if (mine) {
            world->keep("speed", std::round(std::abs(now) * 3.6f)), world->keep("gear", float(std::max(0, car->gear())));
            if (drag > 0)
                world->keep("slipstream", std::round(wake * 100) / 100);
            const auto body = world->physics().pose(self);
            if (Quat{body.rotation[0], body.rotation[1], body.rotation[2], body.rotation[3]}.rotate({0, 1, 0}).y < .4f && length(body.velocity) < 2) {
                world->hint(Act::Reload, "Turn it over", 0);
                if (world->held(Act::Reload)) {
                    const auto turn = Quat::axis({0, 1, 0}, yawOf(Quat{body.rotation[0], body.rotation[1], body.rotation[2], body.rotation[3]}.rotate({0, 0, 1})));
                    world->physics().pose(self, {body.position + Vec3{0, 1.5f, 0}, {turn.x, turn.y, turn.z, turn.w}, {}, {}});
                }
            }
        }
    }
};
struct Doppler : Behaviour {
    float strength;
    explicit Doppler(const Component& c) : strength(c.values.at("strength")) {}
    void start() override { update(0); }
    void update(float) override { world->air().doppler = strength; }
};
struct Still : Behaviour { // Lighting draws it, or Sounds uses it.
    explicit Still(const Component&) {}
};
} // namespace
std::vector<ComponentType> surfaceTypes() {
    using Needs = ComponentType::Needs;
    return {
        {"Water",
         "Water with waves. Its surface is the top of the object's box, and the color and the roughness are those of its material. Dynamic objects float in the box",
         {{"height", .25f, 0, 20, false, "Of the waves over the still water, in meters. 0: it is flat"},
          {"length", 9, .5f, 1000, false, "Meters between the largest waves. At least 10 times the height looks right"},
          {"speed", 1, 0, 10, false, "1: as real water"},
          {"clear", 5, .05f, 1000, false, "Meters that one can see into it"},
          {"detail", 0, 0, 1, false, "Depth color, small waves and crest foam. 0 keeps the original shading"},
          {"spectrum",0,0,1,false,"Strength of the periodic FFT wind sea"},
          {"detect",0,0,1,true,"Detect banks from terrain and fixed boxes inside the surf strip"},
          {"curl",0,0,1,false,"Size of the overturning lip at breaking crests"},
          {"spray",0,0,1,false,"Density of airborne spray at breaking crests"},
          {"surf", 0, 0, 1, false, "Breaking waves on a beach that rises 1 in 8 toward positive X"},
          {"beach_x", 0, -100000, 100000, false, "World X at the still shoreline in meters"},
          {"beach_z", 0, -100000, 100000, false, "Center Z of the 64 meter surf strip"},
          {"foam", .6f, 0, 1, false, "White where it meets the shore and other things"},
          {"lift", 1.6f, 0, 20, false, "More than 1: things float. Less: they sink slowly. 0: they fall through"},
          {"drag", 2, 0, 20, false, "How fast things come to rest in it"},
          {"flow", 0, 0, 20, false, "Meters per second of the current. It takes along what floats, and the player"},
          {"turn", 0, -360, 360, false, "Degrees: where the current goes. 0 is along z. With a flow map, the map says it"},
          {"rings", 1, 0, 3, false, "How much things that fall, swim and walk in it make waves, up to 24 m around the player. 0: it does not answer"},
          {"splash", 1, 0, 3, false, "How many drops fly up when something falls into it. 0: none"}},
         Needs::Nothing,
         makeBehaviour<Water>,
         ".png"},
        {"River",
         "Water that flows through the objects inside this one, in their order, from the first to the last. It takes along what floats in it, and the player. Color and roughness are those of its material. Dig the bed brings the terrain below it",
         {{"width", 8, .5f, 200, false, "Meters"},
          {"depth", 2, .1f, 50, false, "Meters under the surface that are still water"},
          {"speed", 1.5f, 0, 20, false, "Meters per second in the middle. Faster where it is steep"},
          {"clear", 3, .05f, 1000, false, "Meters that one can see into it"},
          {"detail", 0, 0, 1, false, "Depth color, small waves and crest foam. 0 keeps the original shading"},
          {"foam", .7f, 0, 1, false, "White at the banks and where it is steep"},
          {"lift", 1.6f, 0, 20, false, "More than 1: things float. 0: they fall through"},
          {"drag", 2, 0, 20, false, "How fast things take on its speed"}},
         Needs::Nothing,
         makeBehaviour<River>},
        {"Glass",
         "One can see through this object, and it bends what is behind it. The color is that of its material, and a rough material is frosted glass. Its shadow in the sun is light of its color, unless Cast shadow is off. In the views of the lighting it is solid",
         {{"clear", .95f, 0, 1, false, "0: solid. 1: only its mirror light shows"},
          {"bend", .1f, 0, 10, false, "Meters that the light goes in it. A window .02, a ball as large as itself"}},
         Needs::Nothing,
         makeBehaviour<Still>},
        {.name = "Cut",
         .help = "Holes in this object's model, for doors and windows: each object inside it whose name begins with Hole takes its shape away, and does not show. With a Fixed body one can go through. A hole is a box or another shape without dents. Text: another word than Hole",
         .needs = Needs::Still,
         .make = makeBehaviour<Still>,
         .text = true, .names = true},
        {"Blend",
         "Melts the shapes inside this object into one: rocks, caves, snow, a statue. Boxes, cylinders and balls count as they are, and others as a ball of their size. A shape whose name begins with Hole takes away. The material is that of this object. With a Fixed body it is solid",
         {{"smooth", .5f, 0, 100, false, "Meters over which the shapes flow into each other"},
          {"rough", 0, 0, 20, false, "Meters that the surface goes up and down, as rock does"},
          {"size", 1, .05f, 100, false, "Meters between those bumps"},
          {"detail", 40, 8, 128, true, "Cells along the longest side. More takes longer, most of all while you move a shape"},
          {"tile", 2, .05f, 1000, false, "Meters that the picture of the material covers"}},
         Needs::Still,
         makeBehaviour<Still>},
        {"Stairs",
         "Stairs in the box of this object. They go up along its blue axis, or wind around its middle. With a Fixed body one can walk on them",
         {{"step", .18f, .02f, 5, false, "Meters that each step is high. A little more or less, so that all are the same. The player climbs .4"},
          {"turn", 0, -7200, 7200, false, "Degrees that they wind around the middle. 0: straight. 360: once around"},
          {"full", 0, 0, 1, true, "Down to the ground. If not, one can go below them"},
          {"rail", 1, 0, 1, true, "A handrail"},
          {"tile", 2, .05f, 1000, false, "Meters that the picture of the material covers"}},
         Needs::Still,
         makeBehaviour<Still>},
        {.name = "Lathe",
         .help = "A round shape in the box of this object, turned around its green axis: a vase, a column, a bowl, or one of your own. Text: the outline from below, as pairs of how far out and how high, both 0 to 1, such as 0 0, 1 0, .5 .5, 1 1",
         .fields = {{"kind", 1, 0, 5, true, "Your own is the text", "Your own\0Vase\0Column\0Bowl\0Barrel\0Bottle\0"},
                    {"sides", 24, 3, 128, true, "Around it. More is rounder"},
                    {"smooth", 1, 0, 1, true, "Soft bends look round. Corners stay sharp"},
                    {"tile", 1, .05f, 1000, false, "Meters that the picture of the material covers"},
                    {"turn", 360, 1, 360, false, "Degrees around. Less leaves a piece with two flat sides: half a column for a wall, a slice of a cheese, a round bench"}},
         .make = makeBehaviour<Still>,
         .text = true},
        {"Building",
         "A building with floors, windows and a door in the box of this object. The front is against its blue axis. Add roof, glass and floors in the Inspector makes objects inside this one for them, each with its own material. With a Fixed body one can walk in",
         {{"part", 0, 0, 3, true, "Those other than Walls take the values and the size of the building that they are in", "Walls\0Roof\0Glass\0Floors\0"},
          {"floor", 3, 1, 100, false, "Meters from floor to floor. A little more or less, so that they fill the box"},
          {"window", 2.5f, .5f, 100, false, "Meters from window to window"},
          {"wall", .25f, .02f, 5, false, "Meters that the walls are thick"},
          {"pitch", 35, 0, 70, false, "Degrees that the roof is steep. 0: flat"},
          {"door", 1, 0, 1, true, "In the middle of the front"},
          {"stairs", 1, 0, 1, true, "From floor to floor, when there is room for them"},
          {"rail", 0, 0, 3, false, "Meters that a railing is high, beside the holes for the stairs and around a flat roof. 0: none"},
          {"round", 0, 0, 1, true, "A tower: the walls go around, and a steep roof is a cone"},
          {"corner_x", 0, 0, .8f, false, "With corner_z: the plan is an L. This part of the width is missing at the back, at its right side as seen from the back axis. 0: a plain box"},
          {"corner_z", 0, 0, .8f, false, "The part of the depth that is missing there"},
          {"tile", 2, .05f, 1000, false, "Meters that the picture of the material covers"}},
         Needs::Still,
         makeBehaviour<Still>},
        {"Rooms",
         "A dungeon in the box of this object: rooms with corridors, other ones for each seed. One can walk from each room to each other one, and there is always one in the middle. Add floor and ceiling in the Inspector makes objects inside this one for them, each with its own material. With a Fixed body one can go in",
         {{"part", 0, 0, 2, true, "Those other than Walls take the values and the size of the rooms that they are in", "Walls\0Floor\0Ceiling\0"},
          {"seed", 1, 0, 100000, true, "Another number, other rooms"},
          {"rooms", 8, 1, 200, true, "How many, when there is place for them"},
          {"smallest", 3, 1, 50, true, "Squares that a room is wide, at least"},
          {"largest", 6, 1, 50, true, "Squares that a room is wide, at most"},
          {"corridor", 1, 1, 10, true, "Squares that a corridor is wide"},
          {"door", 1, 0, 1, true, "A way in, in the middle of the front, which is against its blue axis"},
          {"loops", .25f, 0, 2, false, "More corridors than it needs, as a part of the rooms, so that there are ways around"},
          {"square", 2, .25f, 50, false, "Meters. All walls stand on a floor of such squares"},
          {"tile", 2, .05f, 1000, false, "Meters that the picture of the material covers"}},
         Needs::Still,
         makeBehaviour<Still>},
        {"HandShape",
         "The shape of this object can be changed by hand: Edit shape in the Inspector shows its corners, edges and faces in the 3D view, and tools to pull them out, to cut them and more. A face can have its own material: that makes an object inside this one for it",
         {{"part", 0, 0, 63, true, "0: the shape. Others: the faces with this number of the shape that this object is in"},
          {"tile", 1, .05f, 1000, false, "Meters that the picture of the material covers"}},
         Needs::Nothing,
         makeBehaviour<Still>},
        {"Voxels",
         "Ground of small cells in the box of this object, with caves and overhangs. DigComponent and scripts dig and fill it while the game plays, and the window Terrain does it by hand. Add materials in the Inspector makes objects inside this one for what is below the top. Give this object a Fixed body",
         {{"part", 0, 0, 3, true, "Those other than Whole take the values and the size of the ground that they are in", "Whole and top\0Below the top\0Veins\0By hand\0"},
          {"look", 0, 0, 1, true, "Blocks: each cell is a cube", "Smooth\0Blocks\0"},
          {"cell", .5f, .1f, 10, false, "Meters of a cell. Half of it means eight times as many"},
          {"ground", .5f, 0, 1, false, "How much of the box is full. 0: nothing, to build with a brush or a script. 1: all"},
          {"hills", 2, 0, 200, false, "Meters that the ground goes up and down"},
          {"width", 20, 1, 1000, false, "Meters from one hill to the next"},
          {"caves", 0, 0, 1, false, "How much of the ground is long holes"},
          {"top", 1, 0, 100, false, "Meters down to the second material"},
          {"veins", 0, 0, 1, false, "How much of the ground below the top is of the third material"},
          {"seed", 1, 0, 100000, true, "Another number, another ground"},
          {"tile", 2, .05f, 1000, false, "Meters that the picture of the material covers"}},
         Needs::Still,
         makeBehaviour<VoxelGround>},
        {"PhotoMode",
         "Lets the player take pictures: the menu of the exported game gets Photo mode, with a free camera while the game stands still. Once in a 3D level",
         {{"distance", 15, 1, 1000, false, "Meters that the camera can go away"}},
         Needs::Nothing,
         makeBehaviour<Still>},
        {"Mist",
         "Mist or smoke in the box of this object, in the color of its material. Lamps and the sun shine into it, and their shadows show. The box does not show",
         {{"thick", .15f, .001f, 5, false, "Of a meter of it. .05: a hazy hall. .5: one can hardly see through"},
          {"uneven", .5f, 0, 1, false, "0: the same everywhere. 1: clouds with air between them"},
          {"drift", .3f, 0, 20, false, "How fast it moves"}},
         Needs::Nothing,
         makeBehaviour<Still>},
        {"SoundGroup",
         "The sounds of this object and of those below it, together: how loud and how dull they are. Groups can be in groups",
         {{"volume", 1, 0, 1, false, ""},
          {"dull", 0, 0, 1, false, "1: as behind a thick wall, or under water"},
          {"channel", 0, 0, 64, true, "Volume and dull are only so while this channel is on. 0: always"},
          {"seconds", .5f, 0, 60, false, "Of a change"}},
         Needs::Nothing,
         makeBehaviour<Still>,
         "",
         true},
        {"SoundBus",
         "Sets one channel of the mixer for the whole level: all music, all effects, all voices or all surroundings. The window Mixer makes these. With a channel, it is so while that is on, such as dull music in a menu",
         {{"bus", 0, 0, 3, true, "Which sounds", "Effects\0Music\0Voices\0Surroundings\0"},
          {"volume", 1, 0, 1, false, ""},
          {"dull", 0, 0, 1, false, "1: as behind a thick wall, or under water"},
          {"echo", 0, 0, 1, false, "How loud their echo is"},
          {"tail", 1.5f, .1f, 10, false, "Seconds until the echo is gone"},
          {"most", 1, .05f, 1, false, "They never get louder than this together: the loud ones are pressed down. 1: only when all sounds together are too loud"},
          {"channel", 0, 0, 64, true, "Only while this channel is on. 0: always"},
          {"seconds", .5f, 0, 60, false, "Of a change"}},
         Needs::Nothing,
         makeBehaviour<Still>},
        {"Music",
         "Music in layers that keep the same beat. Give the same object a MusicLayer for each file, and it can get more danger or calm without a break",
         {{"tempo", 120, 20, 400, false, "Beats in a minute"},
          {"bar", 4, 1, 32, true, "Beats in a bar"},
          {"channel", 0, 0, 64, true, "Only while this channel is on: it begins at its start, and ends at the next beat or bar of its layers. 0: always"}},
         Needs::Nothing,
         makeBehaviour<Still>},
        {.name = "MusicLayer",
         .help = "One file of the Music on this object. It comes in and goes out on the beat, with a channel or with a kept number. It can have many",
         .fields = {{"plays", 0, 0, 2, true, "Another piece begins at its beginning when it comes in. Once is for a short piece over the music, such as a win", "In step with the others\0From its beginning, again and again\0From its beginning, once\0"},
                    {"channel", 0, 0, 64, true, "Only while this channel is on. 0: always"},
                    {"volume", 1, 0, 1, false, "The name of a kept number under it makes it softer: at 0 nothing, at 1 this volume. Such as danger"},
                    {"change", 2, 0, 2, true, "When it comes in or goes out", "At once\0On the next beat\0On the next bar\0"},
                    {"seconds", .05f, 0, 60, false, "Of the fade when it comes in or goes out"}},
         .make = makeBehaviour<Still>,
         .file = ".wav.ogg.mp3.m4a.flac",
         .text = true},
        {"Echo",
         "A room, a cave or a church sounds like one: while the player is in the object's box, the sounds around come back from its walls. Of boxes in each other, the smallest counts. The box does not show",
         {{"seconds", 1.5f, .1f, 10, false, "Until the echo is gone. A living room .4, a hall 2, a cathedral 6"},
          {"strength", .4f, 0, 1, false, "How loud the echo is"}},
         Needs::Nothing,
         makeBehaviour<Still>},
        {"Speech",
         "Someone speaks: while a sound of this object plays, the music is quieter. Music is a sound that repeats and is as loud everywhere",
         {{"music", .3f, 0, 1, false, "How much of the music is left"},
          {"seconds", .4f, .01f, 10, false, "Until it is quieter, and until it is back"}},
         Needs::Nothing,
         makeBehaviour<Still>},
        {"Doppler",
         "Sounds that come nearer are higher, and those that go away are lower, such as a car that passes. Once in a level",
         {{"strength", 1, 0, 10, false, "1: as in air"}},
         Needs::Nothing,
         makeBehaviour<Doppler>},
        {"Cloth",
         "A flag, a curtain or a banner: a Square with this hangs, blows in the wind and lies on bodies. The player walks through it",
         {{"hangs", 0, 0, 2, true, "The part that stays at the object, also when that moves", "Top side\0Left side\0Top corners\0"},
          {"wind", 2, 0, 60, false, "Meters per second. 0: still air. A Climate sets its own"},
          {"turn", 0, -360, 360, false, "Where the wind goes, in degrees. 0: along the blue axis of the level"},
          {"weight", .3f, .02f, 20, false, "Kilogram for each square meter. Silk .05, canvas .5"},
          {"stiff", .3f, 0, 1, false, "1: it hardly folds"},
          {"detail", 20, 4, 60, true, "Cells along its longer side. More takes longer"}},
         Needs::Nothing,
         makeBehaviour<Cloth>},
        {.name = "Vehicle",
         .help = "A car with real wheels: springs, a motor with gears, brakes and tires that slip. Add MountRiderComponent, and wheels as objects inside this one. W, A, S and D drive, and Space is the hand brake. {speed} and {gear} show in texts. Its front is its blue axis. Text: the name of the wheels, else Wheel",
         .fields = {{"speed", 40, 2, 150, false, "The most, in meters per second"},
                    {"torque", 500, 1, 20000, false, "Newton meters of the motor. 500 is a strong car of 1500 kg"},
                    {"brake", 1500, 0, 50000, false, "Newton meters of the brake of each wheel"},
                    {"steer", 35, 1, 80, false, "Degrees that the front wheels turn"},
                    {"grip", 1.2f, .05f, 10, false, "Of the tires. Ice: .1"},
                    {"spring", 1.5f, .5f, 10, false, "Swings in a second. More is stiffer"},
                    {"travel", .25f, .02f, 3, false, "Meters that a wheel goes up and down"},
                    {"downforce", 0, 0, 5, false, "How hard the air presses it on the road at 100 km/h, times its weight. It grips better in fast bends. A racing car: 1"},
                    {"radius", .35f, .05f, 5, false, "Of a wheel, in meters"},
                    {"drives", 0, 0, 2, true, "The wheels with the motor", "Back\0Front\0All\0"},
                    {"channel", 0, 0, 64, true, "The motor only runs while this channel is on. 0: always"},
                    {"drag", 0, 0, 20, false, "How hard the air holds it back at 100 km/h, in meters per second squared. Four times as much at twice the speed. A real car: .3, for a clear slipstream: 2"},
                    {"slipstream", .5f, 0, 1, false, "The part of that drag that is gone right behind another vehicle. Up to 25 m behind it, less and less. {slipstream%} shows how much shelter there is"}},
         .needs = Needs::Solid,
         .make = makeBehaviour<Drive>,
         .text = true, .names = true},
        {.name = "Driver",
         .help = "Drives the Vehicle of this object along a Road, or along the points inside another object. It slows down in bends, waits behind others, at crossings and for the player, and gets out when it is stuck. A player who rides in it drives. Text: the name of the Road",
         .fields = {{"speed", 12, 1, 100, false, "The most, in meters per second"},
                    {"side", 0, -50, 50, false, "Meters to the right of the middle of the road. Below 0: to the left"},
                    {"loop", 1, 0, 1, true, "After the last point it goes on to the first one. If not, it stops there"},
                    {"stops", 1, 0, 1, true, "It waits for what is in its way. Where the ways of two drivers cross, who is there first goes first"},
                    {"overtake", 0, -20, 20, false, "Meters to the left where it goes past a slower driver, when the road is straight and nobody comes. Below 0: to the right. 0: it stays behind"},
                    {"channel", 0, 0, 64, true, "It only drives while this channel is on. 0: always"}},
         .needs = Needs::Solid,
         .make = makeBehaviour<Still>,
         .text = true},
        {"Decal",
         "Puts the picture of this object's material on all that is in its box: dirt, a sign, blood, a hole. It shines along its blue axis",
         {{"opacity", 1, 0, 1, false, "1: it covers what is under it"},
          {"edge", 0, 0, 1, true, "Edge wraps around a crease along the red axis. Center the box on the seam. The smaller cross section sets the width", "Flat\0Edge\0"},
          {"feather", .45f, .01f, 1, false, "Fraction of the edge strip that fades into the surface"},
          {"fractured", 0, 0, 1, true, "Allow stone detail on recessed faces of displaced edges"},
          {"spall", 0, 0, 1, true, "Fractured stone and concrete with exposed aggregate"},
          {"damage", .5f, 0, 1, false, "Coverage of chipped paint. Zero keeps the edge clean"},
          {"rounding", 0, 0, 1, false, "Virtual bevel radius as a fraction of strip width"},
          {"parallax", 0, 0, 1, false, "View-dependent recess depth of the edge wear"},
          {"breakup", .55f, 0, 1, false, "Chips in the edge strip. Zero for a continuous trim"},
          {"repeat", 0, 0, 100, false, "Length in meters of one texture repeat along the edge. Zero stretches one copy"},
          {"seed", 0, 0, 4095, true, "Pattern of wear on this edge"}},
         Needs::Nothing,
         makeBehaviour<Still>},
        {"Row",
         "Copies of this object's model along a line through the objects inside this one: a fence, a rail, street lamps, the pillars of a bridge. With a Fixed body they are solid",
         {{"spacing", 2, .05f, 1000, false, "Meters from one to the next. A little more or less, so that the last one is at the end"},
          {"pieces", 0, 0, 1, true, "Panels are stretched along their red axis to meet each other, and follow slopes", "Posts\0Panels\0"},
          {"loop", 0, 0, 1, true, "The line goes back to the first point"},
          {"ground", 1, 0, 1, true, "They stand on the terrain. If not: at the height of the points"}},
         Needs::Nothing,
         makeBehaviour<Still>},
        {"RoomLight",
         "Light that bounces, in the box of this object: walls light each other, daylight comes only through openings, and smooth things show the room in place of the sky. Make the box as large as the room inside. The nearest 4 are in a picture. It follows doors and lamps after a moment. Outdoors, one box that goes along with the camera gives streets and valleys the light of their walls",
         {{"spacing", 1, .25f, 10, false, "Meters between the points that hold the light. Less is finer and takes longer"},
          {"strength", 1, 0, 8, false, "1: as real light"},
          {"reflections", 1, 0, 1, true, "Smooth things show the room. Not outdoors"},
          {"outdoors", 0, 0, 1, true, "The box goes along with the camera. The size of the object is how far the light reaches, such as 90 x 30 x 90 with a spacing of 4"}},
         Needs::Nothing,
         makeBehaviour<Still>},
        {"Road",
         "A road through the objects inside this one, in their order. It lies on the terrain, with the material of this object. Level the ground brings the terrain to it. With a Fixed body it is solid, which a bridge needs",
         {{"width", 6, .1f, 200, false, "Meters. The picture of the material is as long as this"},
          {"loop", 0, 0, 1, true, "The last one goes back to the first one"},
          {"bridges", 0, 0, 1, true, "Where the points are over the ground, the road stays up there as a bridge"}},
         Needs::Nothing,
         makeBehaviour<Still>},
    };
}
} // namespace engine
