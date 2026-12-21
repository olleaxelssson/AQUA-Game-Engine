#pragma once
// Vector and quaternion helpers for game code. Not included by the other engine headers.
#include <engine/runtime.hpp>
#include <algorithm>
#include <cmath>
namespace engine {
inline Vec3 operator+(Vec3 a, Vec3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
inline Vec3 operator-(Vec3 a, Vec3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
inline Vec3 operator-(Vec3 a) { return {-a.x, -a.y, -a.z}; }
inline Vec3 operator*(Vec3 a, float k) { return {a.x * k, a.y * k, a.z * k}; }
inline Vec3& operator+=(Vec3& a, Vec3 b) { return a = a + b; }
inline float dot(Vec3 a, Vec3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline Vec3 cross(Vec3 a, Vec3 b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
inline float length(Vec3 a) { return std::sqrt(dot(a, a)); }
inline Vec3 unit(Vec3 a, Vec3 fallback = {0, 0, 1}) {
    float l = length(a);
    return l > 1e-6f ? a * (1 / l) : fallback;
}
inline Vec3 flat(Vec3 a) { return {a.x, 0, a.z}; }
inline Vec3 mix(Vec3 a, Vec3 b, float t) { return a + (b - a) * t; }
inline float mix(float a, float b, float t) { return a + (b - a) * t; }
inline float ease(float t) {
    t = std::clamp(t, 0.f, 1.f);
    return t * t * (3 - 2 * t);
}
// The part of the way a value covers in dt when it closes in at `rate` per second. Independent of frame rate.
inline float approach(float rate, float dt) { return 1 - std::exp(-rate * dt); }
constexpr float pi = 3.14159265f;
inline float wrap(float angle) { return std::remainder(angle, 2 * pi); }
// Yaw turns +Z towards +X.
inline Vec3 heading(float yaw) { return {std::sin(yaw), 0, std::cos(yaw)}; }
inline float yawOf(Vec3 d) { return std::atan2(d.x, d.z); }
struct Quat {
    float x = 0, y = 0, z = 0, w = 1;
    static Quat axis(Vec3 n, float angle) {
        float s = std::sin(angle / 2);
        return {n.x * s, n.y * s, n.z * s, std::cos(angle / 2)};
    }
    // Degrees. Roll (z), then pitch (x), then yaw (y).
    static Quat euler(Vec3 d);
    // The shortest turn that takes direction a to direction b (unit vectors).
    static Quat between(Vec3 a, Vec3 b);
    Quat operator*(Quat b) const { // Applies b first.
        return {w * b.x + x * b.w + y * b.z - z * b.y, w * b.y - x * b.z + y * b.w + z * b.x,
                w * b.z + x * b.y - y * b.x + z * b.w, w * b.w - x * b.x - y * b.y - z * b.z};
    }
    Quat inverse() const { return {-x, -y, -z, w}; } // Of a unit quaternion.
    Vec3 rotate(Vec3 v) const {
        Vec3 q{x, y, z}, t = cross(q, v) * 2;
        return v + t * w + cross(q, t);
    }
};
inline Quat unit(Quat q) {
    float l = std::sqrt(q.x * q.x + q.y * q.y + q.z * q.z + q.w * q.w);
    return l > 1e-8f ? Quat{q.x / l, q.y / l, q.z / l, q.w / l} : Quat{};
}
inline Quat Quat::euler(Vec3 d) {
    constexpr float r = pi / 180;
    return axis({0, 1, 0}, d.y * r) * axis({1, 0, 0}, d.x * r) * axis({0, 0, 1}, d.z * r);
}
inline Quat Quat::between(Vec3 a, Vec3 b) {
    float c = dot(a, b);
    if (c < -.9999f)
        return axis(unit(std::abs(a.x) < .9f ? cross(a, {1, 0, 0}) : cross(a, {0, 1, 0})), pi);
    Vec3 n = cross(a, b);
    return unit(Quat{n.x, n.y, n.z, 1 + c});
}
inline Quat slerp(Quat a, Quat b, float t) { // Normalized lerp: exact enough for animation blends.
    float s = a.x * b.x + a.y * b.y + a.z * b.z + a.w * b.w < 0 ? -1.f : 1.f;
    return unit(Quat{mix(a.x, b.x * s, t), mix(a.y, b.y * s, t), mix(a.z, b.z * s, t), mix(a.w, b.w * s, t)});
}
inline Matrix pose(Vec3 p, Quat q = {}, Vec3 scale = {1, 1, 1}) {
    Vec3 rows[] = {q.rotate({scale.x, 0, 0}), q.rotate({0, scale.y, 0}), q.rotate({0, 0, scale.z}), p};
    Matrix m;
    for (int i = 0; i < 4; i++)
        m.m[i * 4] = rows[i].x, m.m[i * 4 + 1] = rows[i].y, m.m[i * 4 + 2] = rows[i].z;
    return m;
}
} // namespace engine
