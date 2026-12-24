#include <engine/flat.hpp>
#include <engine/math.hpp>
#include <engine/surface.hpp>
#include <engine/component.hpp>
#include <bx/math.h>
#include <map>
namespace engine {
namespace {
constexpr float part[]{.5f, .26f, .15f, .09f}, longer[]{1, .62f, .41f, .27f}, wayX[]{.9553f, .6216f, .3624f, -.4161f}, wayZ[]{.2955f, -.7833f, .9320f, .9093f};
constexpr float lift = .03f; // Of a road over the ground.
Vec3 through(Vec3 p, const Matrix& m) {
    auto v = bx::mul(bx::Vec3{p.x, p.y, p.z}, m.m);
    return {v.x, v.y, v.z};
}
} // namespace
Waves::Waves(const Component& c) : height(valueOf(c, "height", .25f)), length(std::max(.1f, valueOf(c, "length", 9))), speed(valueOf(c, "speed", 1)) {}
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
    return sum;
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
std::vector<LitVertex> roadMesh(std::span<const Vec3> points, float width, bool loop, const std::function<std::optional<float>(float, float)>& ground) {
    std::vector<Vec3> way;
    const int n = int(points.size()), pieces = loop && n > 2 ? n : n - 1;
    auto at = [&](int i) { return points[size_t(loop && n > 2 ? (i + n) % n : std::clamp(i, 0, n - 1))]; };
    float whole = 0;
    for (int i = 0; i < pieces; i++)
        whole += engine::length(at(i + 1) - at(i));
    if (n < 2 || !(whole > .01f) || !(width > 0))
        return {};
    const float step = std::max(std::min(1.f, width / 2), whole / 4000);
    for (int i = 0; i < pieces; i++) { // Catmull-Rom.
        const Vec3 a = at(i - 1), b = at(i), c = at(i + 1), d = at(i + 2);
        const int count = std::max(1, int(std::ceil(engine::length(c - b) / step)));
        for (int k = 0; k < count + (i == pieces - 1); k++) {
            const float t = float(k) / count;
            way.push_back((b * 2 + (c - a) * t + (a * 2 - b * 5 + c * 4 - d) * (t * t) + (b * 3 - a - c * 3 + d) * (t * t * t)) * .5f);
        }
    }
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
            v.pos.y = ground(v.pos.x, v.pos.z).value_or(v.pos.y) + lift;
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
    return out;
}
StandIn standIn(const Level& level) {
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
    std::map<std::string, Color> means;
    auto mean = [&](const std::string& texture) {
        auto [it, fresh] = means.try_emplace(texture, Color{1, 1, 1});
        if (fresh && !texture.empty()) {
            const auto sizes = imageSizes(texture);
            const auto image = readImage(sizes.empty() ? texture : sizes.begin()->second);
            double sum[3]{};
            for (size_t k = 0; k < image.pixels.size(); k += 4)
                for (int i = 0; i < 3; i++)
                    sum[i] += std::pow(image.pixels[k + i] / 255., 2.2);
            const double all = std::max<double>(1, double(image.pixels.size() / 4));
            it->second = {float(sum[0] / all), float(sum[1] / all), float(sum[2] / all)};
        }
        return it->second;
    };
    std::map<std::string, DetailedMesh> meshes;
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
        if (!visible[i] || findPicture(o) || findComponent(o, "Water") || findComponent(o, "Decal"))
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
        if (o.model.empty())
            continue;
        auto [it, fresh] = meshes.try_emplace(o.model);
        if (fresh)
            it->second = withDetail(readModel(o.model));
        auto& mesh = it->second;
        float scale = 0, radius = 0;
        for (int k : {0, 4, 8})
            scale = std::max(scale, engine::length(Vec3{poses[i].m[k], poses[i].m[k + 1], poses[i].m[k + 2]}));
        for (auto& v : mesh.vertices)
            radius = std::max(radius, engine::length(v.pos) * scale);
        if (radius < 1) // Nobody sees it from there.
            continue;
        size_t pick = 0;
        while (pick + 1 < mesh.levels.size() && mesh.levels[pick + 1].error * scale <= std::max(.2f, radius * .05f))
            pick++;
        const auto a = mean(o.material.texture), b = o.material.color;
        const size_t kind = color({a.r * b.r, a.g * b.g, a.b * b.b});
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
struct Water : Behaviour { // Lighting reads the values.
    float lift, drag;
    explicit Water(const Component& c) : lift(c.values.at("lift")), drag(c.values.at("drag")) {}
    void start() override {
        if (world->plane() != Plane::None)
            throw std::runtime_error("it is for a 3D level");
        world->air(); // Its clock moves the waves in the picture too.
    }
    void update(float dt) override {
        if (lift <= 0 || world->hidden().contains(self))
            return;
        auto& sim = world->physics();
        const Matrix place = waterPlace(world->pose(self));
        Matrix inverse;
        bx::mtxInverse(inverse.m, place.m);
        const Waves waves(*findComponent(world->object(self), "Water"));
        const double seconds = world->air().seconds;
        for (size_t i = 0; i < world->size(); i++) {
            if (world->object(i).body != Body::Dynamic || world->hidden().contains(i))
                continue;
            const auto box = sim.box(i);
            if (!box)
                continue;
            const float half = std::max(.05f, std::abs(box->axes[0].y) + std::abs(box->axes[1].y) + std::abs(box->axes[2].y));
            if (const auto p = through(box->center, inverse); std::abs(p.x) > .5f || std::abs(p.z) > .5f || p.y < -1.5f || box->center.y - half > place.m[13] + waves.height)
                continue;
            const auto body = sim.pose(i);
            const float mass = world->object(i).mass / 4;
            for (int k = 0; k < 4; k++) { // At its corners, so that it follows the slope of a wave.
                const Vec3 at = box->center + box->axes[0] * (k & 1 ? .7f : -.7f) + box->axes[2] * (k & 2 ? .7f : -.7f), arm = at - box->center;
                const float under = std::clamp((place.m[13] + waves.at(at.x, at.z, seconds) - (at.y - half)) / (2 * half), 0.f, 1.f);
                const float rises = (waves.at(at.x, at.z, seconds) - waves.at(at.x, at.z, seconds - dt)) / dt; // It drags things along up and down.
                auto slip = body.velocity + cross(body.spin, arm) - Vec3{0, rises, 0};
                slip.y *= 3; // A flat bottom brakes more than a side.
                if (under > 0)
                    sim.impulse(i, Vec3{0, 9.81f * lift * under * mass * dt, 0} - slip * (mass * under * std::min(1.f, drag * dt)), at);
            }
        }
    }
};
struct Cloth : Behaviour {
    int hangs;
    float wind, turn, stiff, weight, time = 0;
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
        const Vec3 way = heading(turn);
        auto* walker = world->hidden().contains(self) ? nullptr : world->walker();
        for (uint32_t k = 0; k < points.size(); k++) {
            if (std::ranges::binary_search(held, k))
                continue;
            auto v = points[k].velocity;
            if (wind > 0) { // It pushes what stands across it. Gusts run along it.
                const uint32_t i = k % row, j = k / row;
                const auto n = unit(cross(points[i < wide ? k + 1 : k].at - points[i ? k - 1 : k].at, points[j < high ? k + row : k].at - points[j ? k - row : k].at));
                const float along = dot(points[k].at, way), gust = .7f + .3f * std::sin(along * 1.7f - time * wind * 1.1f) + .25f * std::sin(along * .6f + points[k].at.y * 2.3f - time * 2.9f);
                v += n * (dot(way * (wind * gust) - v, n) * std::min(1.f, dt * .6f / std::max(.05f, weight)));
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
struct Drive : Behaviour {
    Vehicle::Settings settings;
    float radius, travel;
    int drives, channel;
    std::string name;
    std::optional<Vehicle> car;
    std::vector<std::pair<size_t, Quat>> wheels; // As they were turned at the start.
    explicit Drive(const Component& c)
        : settings{c.values.at("speed"), c.values.at("torque"), c.values.at("brake"), c.values.at("steer") * pi / 180, c.values.at("grip"), c.values.at("spring")}, radius(c.values.at("radius")), travel(c.values.at("travel")),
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
    }
    void update(float) override {
        const bool mine = world->riding() == self;
        const auto stick = mine && (!channel || world->on(channel)) ? world->stick() : Vec3{};
        const float now = car->speed();
        // Back first brakes, then goes back.
        const bool stops = stick.z != 0 && stick.z * now < -1;
        car->drive(stops ? 0 : stick.z, stick.x / (1 + std::abs(now) / 25), stops ? std::abs(stick.z) : 0, !mine || world->held(Act::Jump) ? 1.f : 0.f);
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
struct Still : Behaviour { // Lighting draws it.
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
          {"foam", .6f, 0, 1, false, "White where it meets the shore and other things"},
          {"lift", 1.6f, 0, 20, false, "More than 1: things float. Less: they sink slowly. 0: they fall through"},
          {"drag", 2, 0, 20, false, "How fast things come to rest in it"}},
         Needs::Nothing,
         makeBehaviour<Water>},
        {"Cloth",
         "A flag, a curtain or a banner: a Square with this hangs, blows in the wind and lies on bodies. The player walks through it",
         {{"hangs", 0, 0, 2, true, "The part that stays at the object, also when that moves", "Top side\0Left side\0Top corners\0"},
          {"wind", 2, 0, 60, false, "Meters per second. 0: still air"},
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
                    {"radius", .35f, .05f, 5, false, "Of a wheel, in meters"},
                    {"drives", 0, 0, 2, true, "The wheels with the motor", "Back\0Front\0All\0"},
                    {"channel", 0, 0, 64, true, "The motor only runs while this channel is on. 0: always"}},
         .needs = Needs::Solid,
         .make = makeBehaviour<Drive>,
         .text = true},
        {"Decal",
         "Puts the picture of this object's material on all that is in its box: dirt, a sign, blood, a hole. It shines along its blue axis",
         {{"opacity", 1, 0, 1, false, "1: it covers what is under it"}},
         Needs::Nothing,
         makeBehaviour<Still>},
        {"Road",
         "A road through the objects inside this one, in their order. It lies on the terrain, with the material of this object",
         {{"width", 6, .1f, 200, false, "Meters. The picture of the material is as long as this"},
          {"loop", 0, 0, 1, true, "The last one goes back to the first one"}},
         Needs::Nothing,
         makeBehaviour<Still>},
    };
}
} // namespace engine
