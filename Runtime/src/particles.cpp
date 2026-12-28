#include <algorithm>
#include <array>
#include <atomic>
#include <bx/math.h>
#include <engine/component.hpp>
#include <engine/math.hpp>
#include <numeric>
#include "internal.hpp"
namespace engine {
static size_t trailPoints(float trail) { return size_t(std::clamp(trail * 16, 8.f, 48.f)); } // So a long one bends as smoothly as a short one.
// From rbfx, PerlinNoise::GetDouble with its helpers, and CurlNoise3DInstance::Generate, MIT, (c) the rbfx project. See Docs/Borrowed-code.md.
static double perlin(double x, double y, double z) { // -1 to 1, the same again after 256.
    static const auto p = [] {
        std::array<int, 512> all;
        std::iota(all.begin(), all.begin() + 256, 0);
        std::shuffle(all.begin(), all.begin() + 256, std::minstd_rand{1});
        std::copy_n(all.begin(), 256, all.begin() + 256);
        return all;
    }();
    auto fade = [](double t) { return t * t * t * (t * (t * 6 - 15) + 10); };
    const int i = int(std::floor(x)) & 255, j = int(std::floor(y)) & 255, k = int(std::floor(z)) & 255;
    x -= std::floor(x), y -= std::floor(y), z -= std::floor(z);
    const double u = fade(x), v = fade(y), w = fade(z);
    auto corner = [&](int a, int b, int c) {
        const int h = p[size_t(p[size_t(p[size_t((i + a) & 255)] + ((j + b) & 255))] + ((k + c) & 255))] & 15; // One of 12 directions.
        const double dx = x - a, dy = y - b, dz = z - c, s = h < 8 ? dx : dy, t = h < 4 ? dy : h == 12 || h == 14 ? dx : dz;
        return (h & 1 ? -s : s) + (h & 2 ? -t : t);
    };
    auto row = [&](int b, int c) { return std::lerp(corner(0, b, c), corner(1, b, c), u); };
    return std::lerp(std::lerp(row(0, 0), row(1, 0), v), std::lerp(row(0, 1), row(1, 1), v), w);
}
static Vec3 whirl(Vec3 at, double time) { // Air that turns: as much comes to each place as goes from it, so nothing heaps up.
    constexpr double offset = .01;
    const double x = at.x, y = at.y, z = at.z + time, here = perlin(x, y, z);
    const double dx = (perlin(x + offset, y, z) - here) / offset, dy = (perlin(x, y + offset, z) - here) / offset, dz = (perlin(x, y, z + offset) - here) / offset;
    return {float(dz - dy), float(dx - dz), float(dy - dx)};
}
static float trailStep(float trail) { return std::max(trail / float(trailPoints(trail)), 1 / 60.f); }
Emitter::Emitter(const Component& c, unsigned seed) : random(seed + 1) {
    auto get = [&](const char* name) { return c.values.at(name); };
    rate = get("rate"), burst = int(get("burst")), life = get("life"), speed = get("speed"), cone = get("cone") * pi / 180, radius = get("radius");
    gravity = get("gravity"), drag = get("drag"), size = get("size"), bounce = get("bounce"), grow = get("grow"), vary = get("vary"), turn = get("turn") * pi / 180;
    from = {get("red"), get("green"), get("blue")}, to = {get("end_red"), get("end_green"), get("end_blue")};
    opacity = get("opacity"), endOpacity = get("end_opacity"), seconds = get("seconds"), loop = get("loop") > 0;
    most = size_t(get("most"));
    swirl = get("swirl") * pi / 180, wind = Vec3{std::sin(get("wind_turn") * pi / 180), 0, std::cos(get("wind_turn") * pi / 180)} * get("wind");
    curl = get("curl"), curlSize = get("curl_size");
    pull = get("pull"), pullReach = get("pull_reach"), pullFade = get("pull_fade"), pullLine = get("pull_line");
    if (get("card") > 0) {
        static std::atomic<uint64_t> count = 0;
        shown.cloud = Particles::Cloud{++count, 0, 0, std::min(most, Particles::mostInCloud), gravity, drag, swirl, life, vary, speed, cone, radius, bounce, get("solid") > 0, wind, {}, from, to, opacity, endOpacity, size, grow, turn};
    } else
        most = std::min<size_t>(most, 5000);
    shown.texture = c.file, shown.glow = get("glow"), shown.stretch = get("stretch"), trail = get("trail");
}
Emitter::Emitter(const Effect::Part& p, unsigned seed, float scale, std::shared_ptr<const std::vector<Vec3>> corners) : random(seed + 1), part(p), surface(std::move(corners)) {
    rate = p.born == Effect::Born::Effect ? p.rate : 0, burst = p.born == Effect::Born::Effect ? int(p.burst) : 0;
    life = p.kind == Effect::Kind::Sound ? .05f : p.life, speed = p.speed * scale, cone = p.cone * pi / 180, radius = 0;
    gravity = p.gravity * scale, drag = p.drag, size = p.size * scale, bounce = p.bounce, grow = 1, vary = p.vary, turn = p.turn * pi / 180, swirl = p.swirl * pi / 180, curl = p.curl * scale, curlSize = p.curlSize * scale, pull = p.pull * scale, pullReach = p.pullReach * scale, pullFade = p.pullFade, pullLine = p.pullLine;
    opacity = p.opacity, endOpacity = 0, seconds = p.seconds, loop = false, most = size_t(p.most), trail = p.trail;
    part->wide *= scale, part->high *= scale, part->deep *= scale;
    shown.texture = p.file, shown.glow = p.glow, shown.stretch = p.stretch, shown.columns = int(p.columns), shown.rows = int(p.rows);
    float sum = 0;
    for (size_t k = 0; surface && k + 2 < surface->size(); k += 3)
        areas.push_back(sum += length(cross((*surface)[k + 1] - (*surface)[k], (*surface)[k + 2] - (*surface)[k])));
}
void Emitter::bear(Vec3 at, const Axes& axes, Vec3 along) {
    if (all.size() >= most)
        return;
    using Start = Effect::Start;
    auto next = [&] { return float(random() % 65536) / 65536; };
    auto some = [&](float v) { return v * (1 + vary * (next() * 2 - 1)); };
    auto turned = [](const Axes& a, Vec3 v) { return a[0] * v.x + a[1] * v.y + a[2] * v.z; };
    auto ball = [&](float cone) { // Even over the part of a ball around up.
        const float up = 1 - next() * (1 - std::cos(cone)), side = std::sqrt(std::max(0.f, 1 - up * up)), a = next() * 2 * pi;
        return Vec3{side * std::cos(a), up, side * std::sin(a)};
    };
    auto& p = *part;
    Vec3 start{};
    Axes to = axes;
    if (p.start == Start::Ball)
        start = ball(pi) * (p.wide / 2 * std::cbrt(next()));
    else if (p.start == Start::Box)
        start.x = (next() - .5f) * p.wide, start.y = (next() - .5f) * p.high, start.z = (next() - .5f) * p.deep;
    else if (p.start == Start::Ring) {
        const float a = next() * 2 * pi;
        start = Vec3{std::cos(a), 0, std::sin(a)} * (p.wide / 2);
    }
    start = turned(axes, start);
    Vec3 out = unit(start, axes[1]);
    if (p.start == Start::Model && !areas.empty()) {
        const auto k = std::min(size_t(std::ranges::upper_bound(areas, next() * areas.back()) - areas.begin()), areas.size() - 1) * 3;
        auto corner = [&](size_t i) { auto& v = (*surface)[k + i]; return Vec3{v.x * grown.x, v.y * grown.y, v.z * grown.z}; };
        const Vec3 a = corner(0), b = corner(1) - a, c = corner(2) - a;
        float u = next(), v = next();
        if (u + v > 1)
            u = 1 - u, v = 1 - v;
        const Vec3 up = unit(turned(axes, cross(b, c)), axes[1]), side = unit(cross(up, std::abs(up.x) < .9f ? Vec3{1, 0, 0} : Vec3{0, 0, 1}));
        start = turned(axes, a + b * u + c * v), out = up, to = {side, up, cross(side, up)};
    }
    Vec3 way = turned(to, ball(cone));
    if (p.outward > 0)
        way = unit(way * (1 - p.outward) + out * p.outward, out);
    One one{at + start, way * some(speed) + along * p.inherit, 0, std::max(.01f, some(life)), some(size), next() * 2 * pi, some(turn)};
    one.cell = next();
    if (trail > 0)
        one.been = {one.position};
    events.push_back({Effect::Born::Birth, one.position, one.velocity, {}});
    all.push_back(std::move(one));
}
static std::array<Vec3, 3> axesOf(const Matrix& pose) { // Without the scale.
    return {unit(Vec3{pose.m[0], pose.m[1], pose.m[2]}), unit(Vec3{pose.m[4], pose.m[5], pose.m[6]}), unit(Vec3{pose.m[8], pose.m[9], pose.m[10]})};
}
void Emitter::follow(const Emitter& parent, float dt, const Matrix& pose) {
    using Born = Effect::Born;
    const auto axes = axesOf(pose);
    if (part->born == Born::Way) { // Counted from its age, so it needs no memory.
        for (auto& p : parent.all)
            for (auto k = std::floor(double(p.age) * part->rate) - std::floor(double(std::max(p.age - dt, 0.f)) * part->rate); k > 0; k--)
                bear(p.position, axes, p.velocity);
        return;
    }
    for (auto& e : parent.events)
        if (e.what == part->born) {
            auto to = axes;
            if (length(e.normal) > 0)
                to[1] = e.normal, to[0] = unit(cross(to[1], std::abs(to[1].x) < .9f ? Vec3{1, 0, 0} : Vec3{0, 0, 1})), to[2] = cross(to[0], to[1]);
            for (int k = 0; k < int(part->burst); k++)
                bear(e.at, to, e.velocity);
        }
}
// From DragonDreams, debpParticleEmitterInstanceType::ApplyForceField, MIT, (c) 2024 DragonDreams GmbH. See Docs/Borrowed-code.md.
static Vec3 pulled(Vec3 position, Vec3 middle, float force, float radius, float exponent) {
    const Vec3 direction = middle - position;
    const float squared = dot(direction, direction);
    if (squared >= radius * radius || squared < 1e-6f)
        return {};
    const float distance = std::sqrt(squared);
    return direction * (force * std::pow(1 - distance / radius, exponent) / distance);
}
void Emitter::step(float dt, const Matrix& pose, bool on, const Wall& wall) {
    events.clear();
    clock += dt;
    if (part && part->model.empty())
        grown = {length(Vec3{pose.m[0], pose.m[1], pose.m[2]}), length(Vec3{pose.m[4], pose.m[5], pose.m[6]}), length(Vec3{pose.m[8], pose.m[9], pose.m[10]})};
    std::erase_if(all, [&](auto& p) {
        if ((p.age += dt) < p.life)
            return false;
        if (part)
            events.push_back({Effect::Born::End, p.position, p.velocity, {}});
        return true;
    });
    const Vec3 middle{pose.m[12], pose.m[13], pose.m[14]}, up = unit(Vec3{pose.m[4], pose.m[5], pose.m[6]});
    auto swirled = [&, c = std::cos(swirl * dt), s = std::sin(swirl * dt)](Vec3 v) { return v * c + cross(up, v) * s + up * (dot(up, v) * (1 - c)); };
    if (shown.cloud)
        shown.cloud->clock += dt, shown.cloud->pose = pose;
    for (auto& p : all) {
        if (pull != 0)
            p.velocity = p.velocity + pulled(p.position, pullLine > 0 ? middle + up * dot(p.position - middle, up) : middle, pull, pullReach, pullFade) * dt;
        p.velocity = (p.velocity + Vec3{0, -gravity * dt, 0} - wind) * std::exp(-drag * dt) + wind;
        if (swirl != 0)
            p.velocity = swirled(p.velocity), p.position = middle + swirled(p.position - middle);
        const Vec3 carried = curl > 0 ? whirl(p.position * (1 / curlSize), clock) * curl : Vec3{};
        // A ray for each particle in each step would be slow, so one tells about the next tenth of a second.
        if (constexpr float ahead = .1f; wall && (p.look -= dt) <= 0) {
            const auto way = p.velocity + carried + Vec3{0, -gravity * ahead / 2, 0};
            const auto hit = length(way) > .001f ? wall(p.position, way, length(way) * ahead + .05f) : std::nullopt;
            p.normal = hit ? hit->second : Vec3{}, p.wall = hit ? hit->first : Vec3{}, p.look = ahead;
        }
        p.position = p.position + carried * dt + p.velocity * (part ? dt * part->speeds.at(p.age / p.life) : dt);
        if (length(p.normal) > 0)
            if (const float over = dot(p.position - p.wall, p.normal) - .01f; over < 0) {
                p.position = p.position - p.normal * over; // On the surface again.
                if (const float into = dot(p.velocity, p.normal); into < 0) {
                    if (part && into < -.5f)
                        events.push_back({Effect::Born::Hit, p.position, p.velocity, p.normal});
                    p.velocity = (p.velocity - p.normal * into) * (into < -.5f ? .8f : std::exp(-6 * dt)) - p.normal * (into < -.5f ? into * bounce : 0);
                    if (into < -.5f)
                        p.look = 0;
                }
            }
        p.angle += p.turn * dt;
        if (trail > 0 && (p.since += dt) >= trailStep(trail)) {
            p.since = std::fmod(p.since, trailStep(trail));
            if (p.been.size() > trailPoints(trail))
                p.been.pop_back();
            p.been.insert(p.been.begin(), p.position - p.velocity * p.since);
        }
    }
    auto next = [&] { return float(random() % 65536) / 65536; };
    auto some = [&](float v) { return v * (1 + vary * (next() * 2 - 1)); };
    auto add = [&] {
        if (part)
            return bear(middle, axesOf(pose), {});
        if (shown.cloud) {
            shown.cloud->born++;
            return;
        }
        if (all.size() >= most)
            return;
        // Even over the part of a ball around the object's up, and over a flat ring on its ground.
        const float up = 1 - next() * (1 - std::cos(cone)), side = std::sqrt(std::max(0.f, 1 - up * up)), a = next() * 2 * pi, b = next() * 2 * pi, r = radius * std::sqrt(next());
        const Vec3 way{side * std::cos(a), up, side * std::sin(a)}, start{r * std::cos(b), 0, r * std::sin(b)};
        auto turned = [&](Vec3 v) { // Without the scale of the object.
            Vec3 out;
            for (int k = 0; k < 3; k++) {
                Vec3 axis{pose.m[k * 4], pose.m[k * 4 + 1], pose.m[k * 4 + 2]};
                out = out + unit(axis) * (k == 0 ? v.x : k == 1 ? v.y : v.z);
            }
            return out;
        };
        const Vec3 at = Vec3{pose.m[12], pose.m[13], pose.m[14]} + turned(start);
        all.push_back({at, turned(way) * some(speed), 0, std::max(.01f, some(life)), some(size), next() * 2 * pi, some(turn)});
        if (trail > 0)
            all.back().been = {at};
    };
    if (!on) {
        was = false;
        return;
    }
    if (!was) // Each time that it goes on.
        was = true, time = owed = 0;
    if (time == 0)
        for (int i = 0; i < burst; i++)
            add();
    if (loop || time < seconds)
        for (owed += rate * dt; owed >= (part ? .999f : 1); owed--) // The sum of small steps can be a little too small.
            add();
    time += dt;
    if (loop && burst && time >= seconds)
        time = 0;
}
const Particles& Emitter::particles() {
    shown.all.clear(), shown.trails.clear();
    for (auto& p : all) {
        const float t = p.age / p.life;
        auto mix = [&](float a, float b) { return a + (b - a) * t; };
        if (part) {
            const int cells = shown.columns * shown.rows, cell = part->rounds > 0 ? int(t * part->rounds * float(cells)) % cells : int(p.cell * float(cells));
            shown.all.push_back({p.position, p.velocity, part->color(t), std::max(opacity * part->opacities.at(t), 0.f), std::max(p.size * part->sizes.at(t), 0.f), p.angle, float(cell)});
        } else
            shown.all.push_back({p.position, p.velocity, {mix(from.r, to.r), mix(from.g, to.g), mix(from.b, to.b)}, mix(opacity, endOpacity) * std::min(1.f, p.age * 20), p.size * mix(1, grow), p.angle});
        if (trail <= 0)
            continue;
        const auto& one = shown.all.back();
        auto end = [&](size_t k) { // 0: the particle itself.
            auto at = [&](size_t i) { return i ? p.been[std::min(i, p.been.size()) - 1] : p.position; };
            const float old = std::min(1.f, k ? (p.since + float(k - 1) * trailStep(trail)) / trail : 0);
            return Particles::Piece::End{at(k), at(k ? k - 1 : 0) - at(k + 1), one.opacity * (1 - old), one.size * (1 - .7f * old)};
        };
        for (size_t k = 0; k < p.been.size(); k++)
            if (const auto a = end(k), b = end(k + 1); a.opacity > 0)
                shown.trails.push_back({a, b, one.color});
    }
    return shown;
}
EffectPlayer::EffectPlayer(std::shared_ptr<const Effect> of, unsigned seed, float scale, const std::string& own) : effect(std::move(of)), size(scale) {
    for (size_t k = 0; k < effect->parts.size(); k++) {
        auto& p = effect->parts[k];
        std::shared_ptr<std::vector<Vec3>> corners;
        if (const auto& model = p.model.empty() ? own : p.model; p.start == Effect::Start::Model && !model.empty()) {
            corners = std::make_shared<std::vector<Vec3>>();
            Level whole;
            whole.objects = {{.model = model}};
            if (const auto ext = extensionOf(model); ext == ".glb" || ext == ".gltf" || ext == ".fbx") // All of a file, and not one of its meshes.
                whole.objects = importGltf(model);
            const auto places = whole.matrices();
            for (size_t i = 0; i < whole.objects.size(); i++)
                if (!whole.objects[i].model.empty()) {
                    const auto mesh = readModel(whole.objects[i].model);
                    auto of = [](auto& v) { return Vec3{v.x, v.y, v.z}; };
                    for (size_t j = 0; j + 2 < mesh.size(); j += 3) {
                        const Vec3 a = of(mesh[j].pos), way = cross(of(mesh[j + 1].pos) - a, of(mesh[j + 2].pos) - a);
                        const bool turned = dot(way, of(mesh[j].normal)) < 0; // So that the order of its corners says where out is.
                        for (size_t n : {j, j + (turned ? 2 : 1), j + (turned ? 1 : 2)}) {
                            const auto at = bx::mul(bx::Vec3{mesh[n].pos.x, mesh[n].pos.y, mesh[n].pos.z}, places[i].m);
                            corners->push_back(Vec3{at.x, at.y, at.z} * (p.model.empty() ? 1 : scale));
                        }
                    }
                }
        }
        emitters.emplace_back(p, seed * 37 + unsigned(k), scale, std::move(corners)); // Of its own, so that a new part leaves the others as they are.
    }
}
void EffectPlayer::step(float dt, const Matrix& pose, bool on, const Emitter::Wall& wall) {
    noises.clear();
    if (!on)
        was = false;
    else if (!std::exchange(was, true)) {
        time = 0;
        for (auto& e : emitters)
            e.was = false;
    } else if (effect->loop && time >= effect->seconds - dt / 2) {
        time = std::max(0.f, time - effect->seconds);
        for (auto& e : emitters)
            e.again();
    }
    for (size_t k = 0; k < emitters.size(); k++) {
        auto& p = effect->parts[k];
        auto& e = emitters[k];
        e.step(dt, pose, on && p.parent < 0 && time >= p.delay - dt / 2, p.solid > 0 ? wall : nullptr);
        if (p.parent >= 0)
            e.follow(emitters[size_t(p.parent)], dt, pose);
        if (p.kind == Effect::Kind::Sound)
            for (auto& born : e.events)
                if (born.what == Effect::Born::Birth)
                    noises.push_back({p.file, born.at, p.volume, p.pitch * (1 + p.vary * .5f * (float(e.random() % 2001) / 1000 - 1)), p.reach * size});
    }
    time += dt;
}
void EffectPlayer::particles(std::vector<Particles>& out) {
    for (size_t k = 0; k < emitters.size(); k++)
        if (effect->parts[k].kind == Effect::Kind::Particles && !emitters[k].all.empty())
            out.push_back(emitters[k].particles());
}
void EffectPlayer::lights(std::vector<Light>& out) const {
    for (size_t k = 0; k < emitters.size(); k++)
        if (auto& p = effect->parts[k]; p.kind == Effect::Kind::Light)
            for (size_t i = 0; i < std::min<size_t>(emitters[k].all.size(), 8); i++) {
                auto& one = emitters[k].all[i];
                const float t = one.age / one.life;
                Light l;
                l.type = Light::Type::Point, l.position = one.position, l.color = p.color(t), l.range = p.reach * size;
                l.intensity = std::max(p.bright * p.opacities.at(t), 0.f) * size * size;
                out.push_back(l);
            }
}
void EffectPlayer::resume(float at) {
    was = true, time = at;
    for (size_t k = 0; k < emitters.size(); k++)
        if (const float since = at - effect->parts[k].delay; since > 0)
            emitters[k].resume(since);
}
bool EffectPlayer::done() const {
    for (size_t k = 0; k < emitters.size(); k++)
        if (auto& p = effect->parts[k]; !emitters[k].all.empty() || (was && p.parent < 0 && (effect->loop || time <= p.delay + p.seconds * float(p.rate > 0))))
            return false;
    return true;
}
} // namespace engine
