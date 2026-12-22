#include <algorithm>
#include <bx/math.h>
#include <engine/component.hpp>
#include <engine/math.hpp>
namespace engine {
Emitter::Emitter(const Component& c, unsigned seed) : random(seed + 1) {
    auto get = [&](const char* name) { return c.values.at(name); };
    rate = get("rate"), burst = int(get("burst")), life = get("life"), speed = get("speed"), cone = get("cone") * pi / 180, radius = get("radius");
    gravity = get("gravity"), drag = get("drag"), size = get("size"), grow = get("grow"), vary = get("vary"), turn = get("turn") * pi / 180;
    from = {get("red"), get("green"), get("blue")}, to = {get("end_red"), get("end_green"), get("end_blue")};
    opacity = get("opacity"), endOpacity = get("end_opacity"), seconds = get("seconds"), loop = get("loop") > 0;
    most = size_t(get("most"));
    shown.texture = c.file, shown.glow = get("glow"), shown.stretch = get("stretch");
}
void Emitter::step(float dt, const Matrix& pose, bool on) {
    std::erase_if(all, [&](auto& p) { return (p.age += dt) >= p.life; });
    for (auto& p : all) {
        p.velocity = (p.velocity + Vec3{0, -gravity * dt, 0}) * std::exp(-drag * dt);
        p.position = p.position + p.velocity * dt;
        p.angle += p.turn * dt;
    }
    auto next = [&] { return float(random() % 65536) / 65536; };
    auto some = [&](float v) { return v * (1 + vary * (next() * 2 - 1)); };
    auto add = [&] {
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
    shown.all.clear();
    for (auto& p : all) {
        const float t = p.age / p.life;
        auto mix = [&](float a, float b) { return a + (b - a) * t; };
        shown.all.push_back({p.position, p.velocity, {mix(from.r, to.r), mix(from.g, to.g), mix(from.b, to.b)}, mix(opacity, endOpacity) * std::min(1.f, p.age * 20), p.size * mix(1, grow), p.angle});
    }
    return shown;
}
} // namespace engine
