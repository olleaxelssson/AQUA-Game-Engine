#include <engine/studio.hpp>
#include <engine/keyframes.hpp>
#include <array>
#include <format>
#include <fstream>
#include <sstream>
#include <stdexcept>
namespace engine {
static constexpr const char* ways[]{"smooth", "straight", "hold", "in", "out", "over", "bounce", "curve", "spring"}; // As Way.
static_assert(std::size(ways) == size_t(Keyframes::Way::Count));
// Over and Bounce are Robert Penner's easing functions (BSD licence).
float Keyframes::Key::along(float t) const {
    const float left = 1 - t;
    switch (way) {
    case Way::Smooth: return ease(t);
    case Way::In: return t * t;
    case Way::Out: return 1 - left * left;
    case Way::Over: return 1 - left * left * (2.70158f * left - 1.70158f);
    case Way::Bounce: {
        for (auto [until, middle, low] : {std::array{1.f, 0.f, 0.f}, {2.f, 1.5f, .75f}, {2.5f, 2.25f, .9375f}})
            if (t < until / 2.75f)
                return 7.5625f * (t - middle / 2.75f) * (t - middle / 2.75f) + low;
        return 7.5625f * (t - 2.625f / 2.75f) * (t - 2.625f / 2.75f) + .984375f;
    }
    case Way::Curve: { // A cubic Bezier curve from 0, 0 to 1, 1. Its time only grows, so halving finds the place.
        auto at = [](float a, float b, float s) { return 3 * s * (1 - s) * (1 - s) * a + 3 * s * s * (1 - s) * b + s * s * s; };
        float low = 0, high = 1;
        for (int i = 0; i < 20; i++) {
            const float middle = (low + high) / 2;
            (at(curve[0], curve[2], middle) < t ? low : high) = middle;
        }
        return at(curve[1], curve[3], (low + high) / 2);
    }
    // From Scion2D, ElasticOut in Tween.cpp, MIT License, Copyright (c) 2023 Dustin Clark, after Robert Penner (BSD). See Docs/Borrowed-code.md.
    case Way::Spring: {
        constexpr float p = .3f, s = p / 4;
        return t >= 1 ? 1 : std::pow(2.f, -10 * t) * std::sin((t - s) * 2 * pi / p) + 1;
    }
    default: return t;
    }
}
std::vector<Keyframes::Key>& Keyframes::of(const std::string& path) {
    if (path.empty())
        return keys;
    auto it = std::ranges::find(parts, path, &Part::path);
    if (it == parts.end())
        it = parts.insert(it, {path, {length}});
    return it->keys.keys;
}
// From o2, CalculateEllipseTangent and CurvesEditor::SmoothKey, MIT License, Copyright (c) 2020 Zenkovich Andrey. See Docs/Borrowed-code.md.
// Changed: the curve is the way that the object has gone, and a handle never goes past the next key. x is time, y is that way.
static Vec3 ellipseTangent(Vec3 begin, Vec3 middle, Vec3 end) {
    const Vec3 axis = end - begin;
    const float axisLength = length(axis);
    const Vec3 axisNorm = axis * (1 / axisLength), perpendicular{-axisNorm.y, axisNorm.x, 0}, centerToMiddle = middle - (begin + end) * .5f;
    const float xFromCenter = dot(axisNorm, middle - begin) - axisLength * .5f, ssq = axisLength * axisLength * .25f - xFromCenter * xFromCenter;
    const float circleY = ssq > 0 ? std::sqrt(ssq) : .00001f;
    const Vec3 toCirclePoint = axisNorm * xFromCenter + perpendicular * circleY, circleTangent = unit(Vec3{toCirclePoint.y, -toCirclePoint.x, 0});
    return unit(axisNorm * dot(axisNorm, circleTangent) + perpendicular * (dot(perpendicular, circleTangent) * dot(perpendicular, centerToMiddle) / circleY));
}
void Keyframes::flow(size_t place) {
    constexpr float autoSmoothCoef = .5f;
    const auto way = [&](size_t from) { // To the next key.
        const Key &a = keys[from], &b = keys[from + 1];
        return Vec3{b.time - a.time, engine::length(b.move - a.move) + engine::length(b.turn - a.turn) + engine::length(b.scale - a.scale), 0};
    };
    const bool first = !place, last = place + 1 >= keys.size();
    if (last && first)
        return;
    const Vec3 before = first ? Vec3{} : way(place - 1), after = last ? Vec3{} : way(place);
    Vec3 support = (first ? after : before) * autoSmoothCoef;
    if (!first && !last)
        support = ellipseTangent(before * -1, {}, after) * (std::min(engine::length(before), engine::length(after)) * autoSmoothCoef);
    if ((!first && before.y < 1e-5f) || (!last && after.y < 1e-5f)) // It stands still there.
        support = {std::min(first ? after.x : before.x, last ? before.x : after.x) * autoSmoothCoef, 0, 0};
    const auto put = [&](Key& key, size_t handle, Vec3 whole) {
        if (key.way == Way::Hold || whole.y < 1e-5f)
            return;
        if (key.way != Way::Curve) { // As the way was, for the end that stays.
            constexpr float a = 1 / 3.f, b = 2 / 3.f;
            key.curve = key.way == Way::Straight ? std::array{a, a, b, b} : key.way == Way::In ? std::array{a, 0.f, b, a} : key.way == Way::Out ? std::array{a, b, b, 1.f} : std::array{a, 0.f, b, 1.f};
            key.way = Way::Curve;
        }
        const Vec3 part = support * std::min({1.f, whole.x / support.x, support.y > 0 ? whole.y / support.y : 1.f});
        key.curve[handle] = handle ? 1 - part.x / whole.x : part.x / whole.x, key.curve[handle + 1] = handle ? 1 - part.y / whole.y : part.y / whole.y;
    };
    if (!first)
        put(keys[place - 1], 2, before);
    if (!last)
        put(keys[place], 0, after);
}
Keyframes::Key Keyframes::sample(float time) const {
    if (keys.empty())
        return {time};
    size_t next = 0;
    while (next < keys.size() && keys[next].time <= time)
        next++;
    Key out = keys[next ? next - 1 : 0];
    if (next && next < keys.size() && out.way != Way::Hold) {
        auto& to = keys[next];
        const float t = out.along((time - out.time) / (to.time - out.time));
        out.move = mix(out.move, to.move, t), out.turn = mix(out.turn, to.turn, t), out.scale = mix(out.scale, to.scale, t);
        for (float* s : {&out.scale.x, &out.scale.y, &out.scale.z}) // Over can go below nothing.
            *s = std::max(*s, .001f);
    }
    out.time = time;
    return out;
}
Transform Keyframes::pose(const Transform& home, float time) const {
    auto k = sample(time);
    return {home.position + k.move, home.rotation + k.turn, {home.scale.x * k.scale.x, home.scale.y * k.scale.y, home.scale.z * k.scale.z}};
}
size_t Keyframes::set(const Transform& home, float time, const Transform& pose) {
    time = std::clamp(time, 0.f, length);
    Key k = sample(time);
    auto near = [](float angle, float before) { return before + wrap(angle - before); }; // Not a round the other way.
    k.move = pose.position - home.position;
    auto turn = pose.rotation - home.rotation;
    k.turn = {near(turn.x, k.turn.x), near(turn.y, k.turn.y), near(turn.z, k.turn.z)};
    k.scale = {pose.scale.x / home.scale.x, pose.scale.y / home.scale.y, pose.scale.z / home.scale.z};
    size_t at = 0;
    while (at < keys.size() && keys[at].time < time - .005f)
        at++;
    if (at < keys.size() && keys[at].time <= time + .005f)
        k.time = keys[at].time, keys[at] = k;
    else
        keys.insert(keys.begin() + at, k);
    return at;
}
std::string Keyframes::text() const {
    std::string out = std::format("length {:.6g}\n", length);
    auto at = [](Vec3 v) { return std::format("{:.6g} {:.6g} {:.6g}", v.x, v.y, v.z); };
    auto write = [&](const std::vector<Key>& list) {
        for (auto& k : list)
            out += std::format("key {:.6g} move {} turn {} scale {} {}{}\n", k.time, at(k.move), at(k.turn * (180 / pi)), at(k.scale), ways[size_t(k.way)],
                               k.way == Way::Curve ? std::format(" {:.4g} {:.4g} {:.4g} {:.4g}", k.curve[0], k.curve[1], k.curve[2], k.curve[3]) : "");
    };
    write(keys);
    for (auto& p : parts)
        if (!p.keys.keys.empty())
            out += "object " + p.path + "\n", write(p.keys.keys);
    return out;
}
Keyframes Keyframes::parse(const std::string& text, const std::string& file) {
    Keyframes out;
    out.length = 0;
    int number = 0;
    std::vector<Key>* keys = &out.keys;
    auto fail = [&](const std::string& why) { throw std::runtime_error(file + " line " + std::to_string(number) + ": " + why); };
    std::istringstream input(text);
    for (std::string row; std::getline(input, row);) {
        number++;
        std::istringstream in(row.substr(0, row.find('#')));
        std::string word, move, turn, scale, way;
        if (!(in >> word))
            continue;
        if (word == "length") {
            if (out.length || !(in >> out.length) || !(out.length >= .1f && out.length <= 3600))
                fail("Expected one length from 0.1 to 3600 seconds");
        } else if (word == "object") { // The name goes on to the end of the line: it can have spaces.
            auto path = row.substr(row.find("object") + 6);
            path.erase(0, path.find_first_not_of(" \t"));
            path.erase(path.find_last_not_of(" \t\r") + 1);
            if (path.empty() || !out.length || std::ranges::find(out.parts, path, &Part::path) != out.parts.end())
                fail("Expected the names of an object below this one, once each, after length");
            keys = &out.of(path);
            continue;
        } else if (word == "key") {
            Key k;
            if (!(in >> k.time >> move >> k.move.x >> k.move.y >> k.move.z >> turn >> k.turn.x >> k.turn.y >> k.turn.z >> scale >> k.scale.x >> k.scale.y >> k.scale.z >> way) ||
                move != "move" || turn != "turn" || scale != "scale")
                fail("Expected key, a time, move, turn and scale with three numbers each, and the way to the next key");
            auto found = std::find(std::begin(ways), std::end(ways), way);
            if (found == std::end(ways))
                fail("Expected smooth, straight, hold, in, out, over, bounce, spring or curve");
            k.way = Way(found - std::begin(ways));
            if (k.way == Way::Curve) {
                auto& c = k.curve;
                if (!(in >> c[0] >> c[1] >> c[2] >> c[3]) || !(std::min(c[0], c[2]) >= 0 && std::max(c[0], c[2]) <= 1 && std::max(std::abs(c[1]), std::abs(c[3])) <= 10))
                    fail("Expected two handles after curve. The first and the third number are from 0 to 1");
            }
            k.turn = k.turn * (pi / 180);
            if (!(k.time >= 0 && k.time <= out.length) || (!keys->empty() && k.time <= keys->back().time))
                fail("Write the keys in order of time, after length");
            if (std::min({k.scale.x, k.scale.y, k.scale.z}) <= 0 || !std::isfinite(engine::length(k.move) + engine::length(k.turn) + engine::length(k.scale)))
                fail("A scale must be more than 0");
            keys->push_back(k);
        } else
            fail("Unknown command " + word);
        if (in >> word)
            fail("Unexpected " + word);
    }
    if (!out.length)
        fail("The animation has no length");
    return out;
}
Keyframes Keyframes::load(const std::filesystem::path& file) {
    return parse(readFile(file, true), file.string());
}
void Keyframes::save(const std::filesystem::path& file) const {
    auto content = text();
    parse(content, file.filename().string());
    writeFile(file, content);
}
} // namespace engine
