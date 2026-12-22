#include <engine/sequence.hpp>
#include <format>
#include <fstream>
#include <sstream>
#include <stdexcept>
namespace engine {
Sequence Sequence::load(const std::filesystem::path& file) {
    std::ifstream f(file);
    if (!f)
        throw std::runtime_error("Cannot open " + file.string());
    std::stringstream text;
    text << f.rdbuf();
    return parse(text.str(), file.string());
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
            later(s.fades, [](auto& f) { return f.first; });
            if (!(in >> black) || !(black >= 0 && black <= 1))
                fail("Expected black from 0 to 1");
            s.fades.push_back({time, black});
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
    by(fades, [](auto& f) { return f.first; });
    by(cues, [](auto& c) { return c.first; });
    by(notes, [](auto& n) { return n.first; });
}
std::string Sequence::text() const {
    std::vector<std::pair<float, std::string>> rows;
    auto at = [](Vec3 v) { return std::format("{:.6g} {:.6g} {:.6g}", v.x, v.y, v.z); };
    for (auto& [time, note] : notes)
        rows.push_back({time, "# " + note});
    rows.push_back({-.5f, std::format("length {:.6g}", end)});
    for (auto& [time, black] : fades)
        rows.push_back({time, std::format("fade {:.6g} {:.6g}", time, black)});
    for (auto& v : views)
        rows.push_back({v.time, std::format("{} {:.6g} eye {} look {} fov {:.6g}", v.cut ? "shot" : "move", v.time, at(v.eye), at(v.look), v.fov)});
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
    auto temp = file;
    temp += ".tmp";
    std::ofstream f(temp);
    f.exceptions(std::ios::failbit | std::ios::badbit);
    f << content;
    f.close();
    std::filesystem::rename(temp, file);
}
Sequence::Frame Sequence::sample(float time) const {
    Frame out;
    int n = int(views.size()), i = -1;
    while (i + 1 < n && views[i + 1].time <= time)
        i++;
    for (int k = 0; k <= i; k++)
        out.shot += views[k].cut;
    if (i >= 0) {
        View a = views[i], b = i + 1 < n && !views[i + 1].cut ? views[i + 1] : a;
        View before = !a.cut ? views[i - 1] : a, after = i + 2 < n && b.time > a.time && !views[i + 2].cut ? views[i + 2] : b;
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
        out.camera = c;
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
    for (size_t k = 0; k < fades.size(); k++) {
        if (fades[k].first <= time || !k)
            out.black = fades[k].second;
        if (fades[k].first <= time && k + 1 < fades.size() && fades[k + 1].first > time)
            out.black = mix(fades[k].second, fades[k + 1].second, ease((time - fades[k].first) / (fades[k + 1].first - fades[k].first)));
    }
    return out;
}
std::vector<std::string> Sequence::events(float from, float to) const {
    std::vector<std::string> out;
    for (auto& [time, name] : cues)
        if (time > from && time <= to)
            out.push_back(name);
    return out;
}
} // namespace engine
