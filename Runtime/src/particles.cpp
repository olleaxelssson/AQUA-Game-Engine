#include <algorithm>
#include <atomic>
#include <bx/math.h>
#include <engine/component.hpp>
#include <engine/math.hpp>
namespace engine {
static size_t trailPoints(float trail) { return size_t(std::clamp(trail * 16, 8.f, 48.f)); } // So a long one bends as smoothly as a short one.
static float trailStep(float trail) { return std::max(trail / float(trailPoints(trail)), 1 / 60.f); }
Emitter::Emitter(const Component& c, unsigned seed) : random(seed + 1) {
    auto get = [&](const char* name) { return c.values.at(name); };
    rate = get("rate"), burst = int(get("burst")), life = get("life"), speed = get("speed"), cone = get("cone") * pi / 180, radius = get("radius");
    gravity = get("gravity"), drag = get("drag"), size = get("size"), bounce = get("bounce"), grow = get("grow"), vary = get("vary"), turn = get("turn") * pi / 180;
    from = {get("red"), get("green"), get("blue")}, to = {get("end_red"), get("end_green"), get("end_blue")};
    opacity = get("opacity"), endOpacity = get("end_opacity"), seconds = get("seconds"), loop = get("loop") > 0;
    most = size_t(get("most"));
    swirl = get("swirl") * pi / 180, wind = Vec3{std::sin(get("wind_turn") * pi / 180), 0, std::cos(get("wind_turn") * pi / 180)} * get("wind");
    if (get("card") > 0) {
        static std::atomic<uint64_t> count = 0;
        shown.cloud = Particles::Cloud{++count, 0, 0, std::min(most, Particles::mostInCloud), gravity, drag, swirl, life, vary, speed, cone, radius, bounce, get("solid") > 0, wind, {}, from, to, opacity, endOpacity, size, grow, turn};
    } else
        most = std::min<size_t>(most, 5000);
    shown.texture = c.file, shown.glow = get("glow"), shown.stretch = get("stretch"), trail = get("trail");
}
void Emitter::step(float dt, const Matrix& pose, bool on, const Wall& wall) {
    std::erase_if(all, [&](auto& p) { return (p.age += dt) >= p.life; });
    const Vec3 middle{pose.m[12], pose.m[13], pose.m[14]}, up = unit(Vec3{pose.m[4], pose.m[5], pose.m[6]});
    auto swirled = [&, c = std::cos(swirl * dt), s = std::sin(swirl * dt)](Vec3 v) { return v * c + cross(up, v) * s + up * (dot(up, v) * (1 - c)); };
    if (shown.cloud)
        shown.cloud->clock += dt, shown.cloud->pose = pose;
    for (auto& p : all) {
        p.velocity = (p.velocity + Vec3{0, -gravity * dt, 0} - wind) * std::exp(-drag * dt) + wind;
        if (swirl != 0)
            p.velocity = swirled(p.velocity), p.position = middle + swirled(p.position - middle);
        // A ray for each particle in each step would be slow, so one tells about the next tenth of a second.
        if (constexpr float ahead = .1f; wall && (p.look -= dt) <= 0) {
            const auto way = p.velocity + Vec3{0, -gravity * ahead / 2, 0};
            const auto hit = length(way) > .001f ? wall(p.position, way, length(way) * ahead + .05f) : std::nullopt;
            p.normal = hit ? hit->second : Vec3{}, p.wall = hit ? hit->first : Vec3{}, p.look = ahead;
        }
        p.position = p.position + p.velocity * dt;
        if (length(p.normal) > 0)
            if (const float over = dot(p.position - p.wall, p.normal) - .01f; over < 0) {
                p.position = p.position - p.normal * over; // On the surface again.
                if (const float into = dot(p.velocity, p.normal); into < 0) {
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
        for (owed += rate * dt; owed >= 1; owed--)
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
} // namespace engine
