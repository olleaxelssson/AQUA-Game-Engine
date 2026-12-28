#include "internal.hpp"
#include <engine/math.hpp>
#include <engine/playtest.hpp>
#include <algorithm>
#include <cmath>
#include <format>
#include <iomanip>
#include <sstream>
namespace engine {
PlayMoment led(PlayMoment m, const Components& parts) {
    if (const auto way = parts.going(), ahead = heading(m.yaw); !m.side && !m.ahead)
        m.side = dot(way, {ahead.z, 0, -ahead.x}), m.ahead = dot(way, ahead);
    m.keys |= parts.tapping();
    return m;
}
bool fellOut(const Physics& sim, const Level& level, Vec3 feet, Vec3 home) {
    if (feet.y >= home.y - 60)
        return false;
    const auto below = sim.raycast(feet + Vec3{0, .5f, 0}, {0, -1, 0}, 8000);
    return !below || !level.objects[below->object].terrain;
}
std::array<float, 2> playMoment(PlayPerson who, const PlayMoment& m, float seconds, const PlayExtra& extra) {
    static constexpr const char* names[]{"E", "Left mouse button", "Space", "Q", "R", "Right mouse button", "C"};
    static_assert(std::size(names) == size_t(Act::Count));
    auto& parts = who.parts;
    if (m.keys & PlayMoment::Skip)
        parts.skip();
    const auto forward = heading(m.yaw);
    Vec3 wish = forward * m.ahead + Vec3{forward.z, 0, -forward.x} * m.side;
    const bool fast = m.keys & PlayMoment::Run, jumps = m.keys & PlayMoment::Jump;
    if (length(wish) > 1)
        wish = unit(wish);
    wish = extra.way.value_or(wish * (fast ? parts.stride().run : parts.stride().speed));
    for (size_t i = 0; i < size_t(Act::Count); i++)
        parts.press(Act(i), m.keys >> i & 1, extra.keys.empty() ? names[i] : extra.keys.at(i));
    parts.steer(who.flat ? Vec3{m.side, m.ahead, 0} : wish, forward * std::cos(m.pitch) + Vec3{0, std::sin(m.pitch), 0});
    who.velocity = who.flat ? who.flat->walk(who.body, who.velocity, m.side, m.ahead, fast, jumps, m.keys & PlayMoment::Hold, seconds) : walk(who.body, who.velocity, wish, jumps, seconds, parts.stride());
    if (who.flat ? who.body.feet().y < who.flat->bottom : fellOut(who.sim, who.parts.level(), who.body.feet(), who.home))
        parts.sendBack();
    parts.step(seconds, &who.body);
    parts.settle(who.body, who.velocity, who.home, who.flat);
    return parts.turned();
}
std::array<float, 2> playTurn(PlayPerson who, const PlayTurn& turn, float seconds, const PlayExtra& extra) {
    if (!turn.touches.empty())
        for (const auto controls = who.parts.controls(); auto& t : turn.touches)
            touch(controls, t);
    Partners others;
    for (size_t i = 0; i < others.size(); i++) {
        auto& m = turn.who[i + 1];
        auto& o = others[i];
        o.side = m.side, o.ahead = m.ahead, o.run = m.keys & PlayMoment::Run, o.look = {m.yaw, m.pitch};
        for (size_t k = 0; k < o.acts.size(); k++)
            o.acts[k] = m.keys >> k & 1;
        if (m.keys & PlayMoment::Skip)
            who.parts.skip();
    }
    who.parts.partners(others);
    if (turn.click)
        who.parts.point(turn.click);
    const auto turned = playMoment(who, turn.who[0], seconds, extra);
    if (turn.click)
        who.parts.point({});
    return turned;
}
PlayTurn PlayRecord::turn(size_t step) const {
    PlayTurn out{.who = {moments.at(step)}};
    if (auto it = touches.find(step); it != touches.end())
        out.touches = it->second;
    if (auto it = clicks.find(step); it != clicks.end())
        out.click = it->second;
    return out;
}
void PlayRecord::add(const PlayMoment& moment, Vec3 feet) {
    moments.push_back(moment);
    if (moments.size() % rate == 0)
        places.push_back(feet);
}
void PlayRecord::meet(const Level& level) {
    names.clear();
    for (auto& o : level.objects)
        names.push_back(o.name);
}
void PlayRecord::fit(const Level& level) {
    if (names.empty())
        return;
    const auto was = std::move(names);
    meet(level);
    for (auto& [step, all] : touches)
        for (auto& t : all) {
            if (t.object >= was.size()) { // Not in the file: of a region, or the screen of a talk.
                t.object += names.size() - was.size();
                continue;
            }
            const auto same = std::count(was.begin(), was.begin() + ptrdiff_t(t.object), was[t.object]); // Those before it with its name.
            size_t now = 0;
            for (ptrdiff_t left = same; now < names.size() && (names[now] != was[t.object] || left--); now++) {
            }
            t.object = now < names.size() ? now : SIZE_MAX; // Gone: touches nothing.
        }
}
void PlayRecord::save(const std::filesystem::path& file) const {
    std::ostringstream out;
    out << "play 1\nlevel " << std::quoted(level) << "\n" << std::format("start {} {} {} {}\n", start.x, start.y, start.z, yaw);
    for (size_t i = 0; i < moments.size();) { // Those that are the same are one line.
        size_t end = i + 1;
        while (end < moments.size() && moments[end] == moments[i])
            end++;
        auto& m = moments[i];
        out << std::format("do {} {} {} {} {} {}\n", end - i, m.side, m.ahead, m.yaw, m.pitch, m.keys), i = end;
    }
    if (!touches.empty())
        for (auto& name : names)
            out << "object " << std::quoted(name) << "\n";
    for (auto& [step, all] : touches)
        for (auto& t : all)
            out << std::format("touch {} {} {} {} {} {} {} ", step, t.object, t.place, t.clicks, t.value, int(t.open), int(t.closed)) << std::quoted(t.typed) << "\n";
    for (auto& [step, c] : clicks)
        out << std::format("click {} {} {} {} {} {} {}\n", step, c.from.x, c.from.y, c.from.z, c.way.x, c.way.y, c.way.z);
    for (auto& p : places)
        out << std::format("at {} {} {}\n", p.x, p.y, p.z);
    for (auto& [name, value] : kept)
        out << "kept " << std::quoted(name) << std::format(" {}\n", value);
    writeFile(file, out.str());
}
PlayRecord PlayRecord::load(const std::filesystem::path& file) {
    auto fail = [&] { throw std::runtime_error("Not recorded play: " + file.string()); };
    std::istringstream in(readFile(file));
    std::string word;
    int version = 0;
    if (!(in >> word >> version) || word != "play" || version != 1)
        fail();
    PlayRecord out;
    auto good = [&](std::initializer_list<float> all) {
        for (float v : all)
            if (!std::isfinite(v) || std::abs(v) > 1e7f)
                fail();
    };
    while (in >> word) {
        if (word == "level")
            in >> std::quoted(out.level);
        else if (word == "start")
            in >> out.start.x >> out.start.y >> out.start.z >> out.yaw, good({out.start.x, out.start.y, out.start.z, out.yaw});
        else if (word == "do") {
            size_t count = 0;
            PlayMoment m;
            in >> count >> m.side >> m.ahead >> m.yaw >> m.pitch >> m.keys, good({m.side, m.ahead, m.yaw, m.pitch});
            if (count > most - out.moments.size() || std::abs(m.side) > 1 || std::abs(m.ahead) > 1)
                fail();
            out.moments.insert(out.moments.end(), count, m);
        } else if (word == "touch") {
            size_t step = 0;
            ScreenTouch t;
            in >> step >> t.object >> t.place >> t.clicks >> t.value >> t.open >> t.closed >> std::quoted(t.typed), good({t.value});
            out.touches[step].push_back(t);
        } else if (word == "click") {
            size_t step = 0;
            Pointer c{.from = {}, .way = {}, .held = true};
            in >> step >> c.from.x >> c.from.y >> c.from.z >> c.way.x >> c.way.y >> c.way.z, good({c.from.x, c.from.y, c.from.z, c.way.x, c.way.y, c.way.z});
            out.clicks[step] = c;
        } else if (word == "object") {
            in >> std::quoted(word), out.names.push_back(word);
        } else if (word == "at") {
            Vec3 p;
            in >> p.x >> p.y >> p.z, good({p.x, p.y, p.z}), out.places.push_back(p);
        } else if (word == "kept") {
            float value = 0;
            in >> std::quoted(word) >> value, good({value}), out.kept[word] = value;
        } else
            fail();
        if (!in)
            fail();
    }
    if (out.level.empty() || out.moments.empty() || out.places.size() != out.moments.size() / rate)
        fail();
    return out;
}
PlayWorld::PlayWorld(const Level& level, Vec3 start) : shown(level), sim(level), home(start) {
    regions.update(start, true);
    if (level.plane != Plane::None)
        flat.emplace(level), flat->enter(body, sim, home);
    else
        body.emplace(sim, home);
}
void PlayWorld::step(const PlayTurn& turn) {
    playTurn({sim, parts, *body, flat ? &*flat : nullptr, velocity, home}, turn, float(FixedClock<>::step));
    regions.update(body->feet(), true);
    parts.contacts(); // Empties the list.
}
std::string checkPlay(PlayRecord record, const Level& level) {
    playByNumbers();
    record.fit(level);
    PlayWorld world(level, record.start);
    for (size_t i = 0; i < record.moments.size(); i++) {
        world.step(record.turn(i));
        if ((i + 1) % record.rate)
            continue;
        const auto was = record.places[i / record.rate], now = world.body->feet();
        if (const float off = length(now - was); !(off < .1f))
            return std::format("After {} s the player is {:.2f} m from the recorded place: at {:.1f} {:.1f} {:.1f}, and it was {:.1f} {:.1f} {:.1f}", (i + 1) / record.rate, off, now.x, now.y, now.z, was.x, was.y, was.z);
    }
    for (auto& [name, value] : record.kept)
        if (const float now = world.parts.kept(name, NAN); !(std::abs(now - value) <= .001f * std::max(1.f, std::abs(value))))
            return std::isnan(now) ? std::format("Nothing keeps the number {} now. It was {:g}", name, value) : std::format("The number {} is {:g} at the end, and it was {:g}", name, now, value);
    return {};
}
} // namespace engine
