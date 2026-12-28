#include <engine/studio.hpp>
#include <engine/sequence.hpp>
#include <engine/runtime.hpp>
#include <bx/math.h>
#include <format>
#include <iomanip>
#include <fstream>
#include <sstream>
#include <stdexcept>
namespace engine {
static constexpr const char* holds[]{"", "watch", "follow", "ride"};
static constexpr const char* shapes[]{"even", "circle", "sweep", "blinds"}; // As Shape.
static_assert(std::size(shapes) == Sequence::Shapes);
static constexpr const char* sides[]{"left", "right", "top", "bottom"}; // As Side.
static_assert(std::size(sides) == Sequence::Sides);
void Sequence::View::place(const Matrix& object) {
    const auto to = [&](Vec3 v) {
        const auto& m = object.m;
        const Vec3 at{m[12], m[13], m[14]};
        return hold == Ride ? at + unit(Vec3{m[0], m[1], m[2]}) * v.x + unit(Vec3{m[4], m[5], m[6]}) * v.y + unit(Vec3{m[8], m[9], m[10]}) * v.z : at + v;
    };
    if (hold != Free)
        look = to(look);
    if (hold > Watch)
        eye = to(eye);
}
void Sequence::View::unplace(const Matrix& object) {
    const auto to = [&](Vec3 v) {
        const auto& m = object.m;
        v = v - Vec3{m[12], m[13], m[14]};
        return hold == Ride ? Vec3{dot(v, unit(Vec3{m[0], m[1], m[2]})), dot(v, unit(Vec3{m[4], m[5], m[6]})), dot(v, unit(Vec3{m[8], m[9], m[10]}))} : v;
    };
    if (hold != Free)
        look = to(look);
    if (hold > Watch)
        eye = to(eye);
}
double Sequence::played(float time) const {
    double out = from, since = 0, speed = 1;
    for (auto& [at, next] : speeds) {
        if (at >= time)
            break;
        out += (at - since) * speed, since = at, speed = next;
    }
    return out + (time - since) * speed;
}
Sequence Sequence::load(const std::filesystem::path& file) {
    return parse(readFile(file, true), file.string());
}
Sequence Sequence::parse(const std::string& text, const std::string& file) {
    Sequence s;
    int number = 0;
    auto fail = [&](const std::string& why) { throw std::runtime_error(file + " line " + std::to_string(number) + ": " + why); };
    std::istringstream input(text);
    std::vector<std::string> waiting; // Comments since the last row.
    for (std::string row; std::getline(input, row);) {
        number++;
        if (auto hash = row.find('#'); hash != row.npos) {
            auto from = row.find_first_not_of(" \t#", hash), to = row.find_last_not_of(" \t\r");
            if (from != row.npos && from <= to)
                waiting.push_back(row.substr(from, to - from + 1));
            row.erase(hash);
        }
        while (!row.empty() && (row.back() == '\r' || row.back() == ' '))
            row.pop_back();
        std::istringstream in(row);
        std::string word;
        if (!(in >> word))
            continue;
        if (word == "play" || word == "figure") {
            if (word == "play" && (!(in >> s.from) || !(s.from >= 0 && s.from <= 3600)))
                fail("Expected a time in seconds after play");
            if (!(in >> std::quoted(word == "play" ? s.play : s.figure)) || !(in >> std::ws).eof())
                fail("Expected a name in quotes");
            for (auto& note : waiting)
                s.notes.push_back({-1, note});
            waiting.clear();
            continue;
        }
        float time = 0;
        if (!(in >> time) || !(time >= 0 && time <= 3600))
            fail("Expected a time in seconds after " + word);
        if (word != "length" && !(s.end > 0))
            fail("Start the file with length");
        if (word != "length" && time > s.end)
            fail("The time is after the end");
        for (auto& note : waiting)
            s.notes.push_back({word == "length" ? -1 : time, note});
        waiting.clear();
        auto later = [&](auto& list, auto get) {
            if (!list.empty() && get(list.back()) > time)
                fail("Write the " + word + " lines in order of time");
        };
        auto expect = [&](const char* key) {
            std::string k;
            if (!(in >> k) || k != key)
                fail(std::string("Expected ") + key);
        };
        auto vector = [&] {
            Vec3 v;
            if (!(in >> v.x >> v.y >> v.z))
                fail("Expected three numbers");
            return v;
        };
        if (word == "length") {
            s.end = time;
        } else if (word == "shot" || word == "move") {
            later(s.views, [](auto& v) { return v.time; });
            View v{time, word == "shot"};
            expect("eye"), v.eye = vector();
            expect("look"), v.look = vector();
            expect("fov");
            if (!(in >> v.fov) || !(v.fov >= 5 && v.fov <= 120))
                fail("Expected a field of view from 5 to 120");
            if (!v.cut && s.views.empty())
                fail("Start with a shot");
            for (std::string part; in >> part;)
                if (part == "blur") {
                    if (!(in >> v.blur) || !(v.blur >= 0 && v.blur <= 1))
                        fail("Expected a blur from 0 to 1");
                } else if (const auto way = std::ranges::find(holds + 1, std::end(holds), part); way != std::end(holds)) {
                    v.hold = View::Hold(way - holds);
                    if (!(in >> std::quoted(v.on)) || v.on.empty())
                        fail("Expected an object in quotes after " + part);
                } else
                    fail("Unexpected " + part);
            in.clear();
            s.views.push_back(v);
        } else if (word == "mark") {
            std::string actor;
            in >> actor;
            auto& list = s.marks[actor];
            later(list, [](auto& m) { return m.time; });
            Mark m{time};
            expect("at"), m.position = vector();
            expect("face");
            if (!(in >> m.yaw))
                fail("Expected an angle");
            m.yaw *= pi / 180;
            expect("play");
            if (!(in >> m.clip))
                fail("Expected a clip name");
            list.push_back(m);
        } else if (word == "say") {
            Line l{time};
            if (!(in >> l.length >> l.speaker) || !(l.length > 0) || !std::getline(in >> std::ws, l.text))
                fail("Expected a length, a speaker and words");
            later(s.lines, [](auto& x) { return x.start + x.length - 1e-3f; });
            s.lines.push_back(l);
        } else if (word == "fade") {
            float black;
            later(s.fades, [](auto& f) { return f.time; });
            if (!(in >> black) || !(black >= 0 && black <= 1))
                fail("Expected black from 0 to 1");
            Fade f{time, black};
            if (std::string shape; in >> shape) {
                const auto it = std::ranges::find(shapes, shape);
                if (it == std::end(shapes))
                    fail("There is no black of the shape " + shape);
                f.shape = Shape(it - shapes);
                if (std::string more; f.shape && in >> more) {
                    const bool circle = f.shape == Circle;
                    if (more != (circle ? "on" : "from"))
                        fail("Unexpected " + more);
                    if (circle && (!(in >> std::quoted(f.on)) || f.on.empty()))
                        fail("Expected an object in quotes after on");
                    if (!circle) {
                        in >> more;
                        const auto side = std::ranges::find(sides, more);
                        if (!in || side == std::end(sides))
                            fail("Expected left, right, top or bottom after from");
                        f.side = Side(side - sides);
                    }
                }
            }
            in.clear();
            s.fades.push_back(f);
        } else if (word == "speed") {
            float speed;
            later(s.speeds, [](auto& f) { return f.first; });
            if (!(in >> speed) || !(speed >= 0 && speed <= fastest))
                fail(std::format("Expected a speed from 0 to {}", fastest));
            s.speeds.push_back({time, speed});
        } else if (word == "event") {
            std::string name;
            later(s.cues, [](auto& c) { return c.first; });
            if (!(in >> name))
                fail("Expected an event name");
            s.cues.push_back({time, name});
        } else
            fail("Unknown command " + word);
        std::string extra;
        if (word != "say" && in >> extra)
            fail("Unexpected " + extra);
    }
    if (!(s.end > 0))
        fail("The sequence has no length");
    if (!s.play.empty() ? !s.marks.empty() || !s.cues.empty() : !s.speeds.empty() || !s.figure.empty())
        fail(s.play.empty() ? "Only a film of recorded play has a speed and a figure" : "A film of recorded play has no marks and events: the play has its own");
    for (auto& note : waiting)
        s.notes.push_back({s.end, note});
    return s;
}
void Sequence::sort() {
    auto by = [](auto& list, auto time) {
        std::stable_sort(list.begin(), list.end(), [&](auto& a, auto& b) { return time(a) < time(b); });
    };
    by(views, [](auto& v) { return v.time; });
    for (auto& [name, list] : marks)
        by(list, [](auto& m) { return m.time; });
    by(lines, [](auto& l) { return l.start; });
    by(fades, [](auto& f) { return f.time; });
    by(cues, [](auto& c) { return c.first; });
    by(speeds, [](auto& s) { return s.first; });
    by(notes, [](auto& n) { return n.first; });
}
std::string Sequence::text() const {
    std::vector<std::pair<float, std::string>> rows;
    auto named = [](const std::string& name) {
        std::ostringstream out;
        out << std::quoted(name);
        return out.str();
    };
    if (!play.empty())
        rows.push_back({-.25f, std::format("play {:.6g} {}", from, named(play))});
    if (!figure.empty())
        rows.push_back({-.25f, "figure " + named(figure)});
    for (auto& [time, speed] : speeds)
        rows.push_back({time, std::format("speed {:.6g} {:.6g}", time, speed)});
    auto at = [](Vec3 v) { return std::format("{:.6g} {:.6g} {:.6g}", v.x, v.y, v.z); };
    for (auto& [time, note] : notes)
        rows.push_back({time, "# " + note});
    rows.push_back({-.5f, std::format("length {:.6g}", end)});
    for (auto& f : fades)
        rows.push_back({f.time, std::format("fade {:.6g} {:.6g}", f.time, f.black) + (f.shape ? std::string(" ") + shapes[f.shape] : "") +
                                    (f.shape == Circle && !f.on.empty() ? " on " + named(f.on) : f.shape > Circle && f.side ? std::string(" from ") + sides[f.side] : "")});
    for (auto& v : views)
        rows.push_back({v.time, std::format("{} {:.6g} eye {} look {} fov {:.6g}", v.cut ? "shot" : "move", v.time, at(v.eye), at(v.look), v.fov) +
                                    (v.blur > 0 ? std::format(" blur {:.6g}", v.blur) : "") + (v.hold ? std::format(" {} {}", holds[v.hold], named(v.on)) : "")});
    for (auto& [name, list] : marks)
        for (auto& m : list)
            rows.push_back({m.time, std::format("mark {:.6g} {} at {} face {:.6g} play {}", m.time, name, at(m.position), m.yaw * 180 / pi, m.clip)});
    for (auto& l : lines)
        rows.push_back({l.start, std::format("say {:.6g} {:.6g} {} {}", l.start, l.length, l.speaker, l.text)});
    for (auto& [time, name] : cues)
        rows.push_back({time, std::format("event {:.6g} {}", time, name)});
    std::stable_sort(rows.begin(), rows.end(), [](auto& a, auto& b) { return a.first < b.first; });
    std::string out;
    for (auto& [time, row] : rows)
        out += row + "\n";
    return out;
}
void Sequence::save(const std::filesystem::path& file) const {
    auto content = text();
    parse(content, file.filename().string());
    for (auto& l : lines)
        if (l.speaker.empty()) // Loading would take the first word as the speaker.
            throw std::runtime_error(std::format("Give the line at {:.6g} s a speaker", l.start));
    for (auto& v : views)
        if (v.hold && v.on.find_first_of("#\n") != v.on.npos) // # starts a comment.
            throw std::runtime_error("A camera cannot hold on to " + v.on + ": give the object a name without #");
    if ((play + figure).find('#') != std::string::npos)
        throw std::runtime_error("The recording and the figure need names without #");
    writeFile(file, content);
}
Sequence::Frame Sequence::sample(float time, const Place& place) const {
    Frame out;
    int n = int(views.size()), i = -1;
    while (i + 1 < n && views[i + 1].time <= time)
        i++;
    for (int k = 0; k <= i; k++)
        out.shot += views[k].cut;
    if (i >= 0) {
        View a = views[i], b = i + 1 < n && !views[i + 1].cut ? views[i + 1] : a;
        View before = !a.cut ? views[i - 1] : a, after = i + 2 < n && b.time > a.time && !views[i + 2].cut ? views[i + 2] : b;
        if (place)
            for (auto* v : {&a, &b, &before, &after})
                if (v->hold)
                    if (const auto at = place(v->on))
                        v->place(*at);
        float span = b.time - a.time, t = span > 0 ? std::clamp((time - a.time) / span, 0.f, 1.f) : 0;
        // Ease at the ends of a shot and pass smoothly through the views inside it.
        auto curve = [&](Vec3 View::*m) {
            auto slope = [&](const View& p, const View& q) { return q.time > p.time ? (q.*m - p.*m) * (span / (q.time - p.time)) : Vec3{}; };
            Vec3 m0 = a.cut ? Vec3{} : slope(before, b), m1 = after.time > b.time ? slope(a, after) : Vec3{};
            float t2 = t * t, t3 = t2 * t;
            return a.*m * (2 * t3 - 3 * t2 + 1) + m0 * (t3 - 2 * t2 + t) + b.*m * (3 * t2 - 2 * t3) + m1 * (t3 - t2);
        };
        Camera c;
        c.eye = curve(&View::eye);
        c.target = curve(&View::look);
        c.fov = mix(a.fov, b.fov, ease(t));
        out.camera = c, out.blur = mix(a.blur, b.blur, ease(t));
    }
    for (auto& [name, list] : marks) {
        size_t k = 0;
        while (k + 1 < list.size() && list[k].time <= time)
            k++;
        // k is the mark being approached, or the last one once it is reached.
        bool reached = list[k].time <= time;
        const Mark &to = list[k], &from = reached || !k ? to : list[k - 1];
        float t = to.time > from.time ? std::clamp((time - from.time) / (to.time - from.time), 0.f, 1.f) : 1;
        Actor a;
        a.position = mix(from.position, to.position, t);
        a.yaw = from.yaw + wrap(to.yaw - from.yaw) * ease(std::min(1.f, t * 3));
        a.clip = to.clip;
        // A clip keeps running over marks that repeat it.
        size_t first = k;
        while (first > 0 && list[first - 1].clip == to.clip)
            first--;
        a.clipTime = time - (first ? list[first - 1].time : 0);
        if (first) {
            a.before = list[first - 1].clip;
            size_t earlier = first - 1;
            while (earlier > 0 && list[earlier - 1].clip == a.before)
                earlier--;
            a.beforeTime = time - (earlier ? list[earlier - 1].time : 0);
        }
        out.actors[name] = a;
    }
    for (auto& l : lines)
        if (time >= l.start && time < l.start + l.length)
            out.line = &l;
    const Fade* now = nullptr;
    for (size_t k = 0; k < fades.size(); k++) {
        if (fades[k].time <= time || !k)
            out.black = fades[k].black, now = &fades[k];
        if (fades[k].time <= time && k + 1 < fades.size() && fades[k + 1].time > time) {
            out.black = mix(fades[k].black, fades[k + 1].black, ease((time - fades[k].time) / (fades[k + 1].time - fades[k].time)));
            now = &fades[k + 1], out.leaves = fades[k + 1].black < fades[k].black;
        }
    }
    if (now) {
        out.shape = now->shape, out.side = now->side;
        if (const auto at = place && !now->on.empty() ? place(now->on) : std::nullopt)
            out.around = Vec3{at->m[12], at->m[13], at->m[14]};
    }
    return out;
}
// From Skia, LinearWipeAdapter and VenetianBlindsAdapter::onMakeMask, BSD 3-Clause License, Copyright (c) 2011 Google Inc.
// See Docs/Borrowed-code.md. Changed: only along the picture or down it, a softness of its own, and what comes covers the picture.
static std::vector<Sequence::Stop> wiped(const Sequence::Frame& f, float w) {
    const float t = f.leaves ? 1 - f.black : f.black;               // How much of the old is gone.
    const auto left = [&](float old) { return f.leaves ? old : 1 - old; }; // Old is the black, or the picture under it.
    if (f.shape == Sequence::Sweep) { // The soft part is outside of the picture at the start and at the end.
        const float feather = .1f * w, at = t * (w + feather) - feather;
        return {{std::min(at, 0.f), left(0)}, {at, left(0)}, {at + feather, left(1)}, {std::max(at + feather, w), left(1)}};
    }
    constexpr int strips = 12;
    constexpr float df = .1f; // The soft part of a strip.
    const float df0 = .5f * std::min(df, t), df1 = .5f * std::min(df, 1 - t);
    const float g01 = std::max(0.f, .5f * (1 + (0 - t) / df)), g23 = std::min(1.f, .5f * (1 + (1 - t) / df)); // The least and the most in a narrow one.
    std::vector<Sequence::Stop> out;
    for (int k = -1; k < strips; k++)
        for (auto [at, old] : {std::pair{df0, g01}, {t - df0, g01}, {t + df1, g23}, {1 - df1, g23}})
            out.push_back({(float(k) + at) * w / strips, left(old)});
    out.push_back({(strips + df0) * w / strips, left(g01)});
    return out;
}
std::array<float, 2> Sequence::Frame::middle(float w, float h) const {
    if (!around || !camera)
        return {w / 2, h / 2};
    const Vec3 ahead = unit(camera->target - camera->eye), right = unit(cross(camera->up, ahead)), to = *around - camera->eye;
    const float away = dot(to, ahead), scale = h / 2 / std::tan(camera->fov * pi / 360) / away;
    if (away < camera->nearPlane) // Behind the camera.
        return {w / 2, h / 2};
    return {std::clamp(w / 2 + dot(to, right) * scale, 0.f, w), std::clamp(h / 2 - dot(to, cross(ahead, right)) * scale, 0.f, h)};
}
std::vector<Sequence::Stop> Sequence::Frame::stops(float w, float h) const {
    if (shape != Circle)
        return wiped(*this, side < Top ? w : h);
    // From Solar2D, kernel_filter_iris_gl.lua, MIT License, Copyright (c) 2020-2021 Solar2D. See Docs/Borrowed-code.md.
    // Changed: in pixels, the center can be an object, and the border is always a tenth as soft as it can be.
    const auto [x, y] = middle(w, h);
    const float thickness = .05f * h, mostDistance = std::hypot(std::max(x, w - x), std::max(y, h - y)) + thickness; // The border can move out of view.
    const float upper = (1 - black) * mostDistance, lower = upper - thickness;
    const float first = std::max(lower, 0.f);
    return {{first, (first - lower) / thickness}, {std::max(upper, first), 1}, {mostDistance, 1}};
}
std::vector<std::string> Sequence::events(float from, float to) const {
    std::vector<std::string> out;
    for (auto& [time, name] : cues)
        if (time > from && time <= to)
            out.push_back(name);
    return out;
}
} // namespace engine
