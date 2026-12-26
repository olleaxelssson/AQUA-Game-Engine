#include <engine/studio.hpp>
#include <engine/states.hpp>
#include <algorithm>
#include <cmath>
#include <format>
#include <iomanip>
#include <iterator>
#include <limits>
#include <map>
#include <sstream>
namespace engine {
static constexpr const char* names[]{"faster", "slower", "air", "ground", "rises", "falls", "on", "off", "least", "less"}; // As When.
StateGraph::State* StateGraph::find(int id) {
    auto it = std::find_if(states.begin(), states.end(), [&](auto& s) { return s.id == id; });
    return it == states.end() ? nullptr : &*it;
}
StateGraph::State& StateGraph::add(const std::string& clip, float px, float py) {
    State s;
    for (auto& other : states)
        s.id = std::max(s.id, other.id);
    s.id++, s.name = s.clip = clip, s.x = px, s.y = py;
    return states.emplace_back(std::move(s));
}
void StateGraph::remove(int id) {
    std::erase_if(states, [&](auto& s) { return s.id == id; });
    std::erase_if(ways, [&](auto& w) { return w.from == id || w.to == id; });
}
const StateGraph::Way* StateGraph::next(int state, float left, const std::function<bool(const Condition&)>& holds) const {
    for (int from : {0, state})
        for (auto& w : ways)
            if (w.from == from && w.to != state && (!w.end || left <= w.fade + 1e-4f) && std::all_of(w.conditions.begin(), w.conditions.end(), holds))
                return &w;
    return nullptr;
}
std::string StateGraph::text() const {
    std::ostringstream out;
    out << std::format("states 1\nany {:.6g} {:.6g}\n", x, y);
    for (auto& s : states) {
        out << std::format("state {} {:.6g} {:.6g} ", s.id, s.x, s.y) << std::quoted(s.name) << " " << std::quoted(s.clip) << std::format(" {:.6g} {} {:.6g}\n", s.speed, int(s.loop), s.pace);
        for (auto& m : s.mixes)
            out << (m.side != 0 || m.pace < 0 ? std::format("go {:.6g} {:.6g} ", m.pace, m.side) : std::format("mix {:.6g} ", m.pace)) << std::quoted(m.clip) << "\n";
    }
    for (auto& w : ways) {
        out << std::format("way {} {} {:.6g} {}\n", w.from, w.to, w.fade, int(w.end));
        for (auto& c : w.conditions)
            out << std::format("when {} {:.6g} ", names[size_t(c.when)], c.value) << std::quoted(c.name) << "\n";
    }
    return out.str();
}
StateGraph StateGraph::parse(const std::string& text, const std::string& file) {
    StateGraph out;
    std::istringstream in(text);
    auto fail = [&](const std::string& why) { throw std::runtime_error(file + ": " + why); };
    std::string word;
    int version = 0;
    if (!(in >> word >> version) || word != "states" || version != 1)
        fail("this is not a state graph, or it needs a later AQUA");
    while (in >> word) {
        if (word == "any") {
            if (!(in >> out.x >> out.y))
                fail("a wrong place of any state");
        } else if (word == "state") {
            State s;
            if (!(in >> s.id >> s.x >> s.y >> std::quoted(s.name) >> std::quoted(s.clip) >> s.speed >> s.loop >> s.pace) || !(s.speed > 0 && s.speed <= 10) || !(s.pace >= 0 && s.pace <= 100))
                fail(std::format("a wrong state after {} states", out.states.size()));
            if (s.id < 1 || s.id > 1'000'000 || out.find(s.id))
                fail(std::format("the number {} is wrong or used twice", s.id));
            out.states.push_back(std::move(s));
        } else if (word == "mix" && !out.states.empty()) {
            StateGraph::State::Mix m;
            if (!(in >> m.pace >> std::quoted(m.clip)) || !(m.pace >= 0 && m.pace <= 100))
                fail(std::format("state {} has a wrong mix", out.states.size()));
            out.states.back().mixes.push_back(std::move(m));
        } else if (word == "go" && !out.states.empty()) {
            StateGraph::State::Mix m;
            if (!(in >> m.pace >> m.side >> std::quoted(m.clip)) || !(std::abs(m.pace) <= 100 && std::abs(m.side) <= 100))
                fail(std::format("state {} has a wrong direction", out.states.size()));
            out.states.back().mixes.push_back(std::move(m));
        } else if (word == "way") {
            Way w;
            if (!(in >> w.from >> w.to >> w.fade >> w.end) || !(w.fade >= 0 && w.fade <= 10) || w.from == w.to)
                fail(std::format("a wrong way after {} ways", out.ways.size()));
            out.ways.push_back(std::move(w));
        } else if (word == "when" && !out.ways.empty()) {
            Condition c;
            std::string kind;
            if (!(in >> kind >> c.value >> std::quoted(c.name)))
                fail(std::format("way {} has a wrong condition", out.ways.size()));
            auto it = std::find(std::begin(names), std::end(names), kind);
            if (it == std::end(names))
                fail("unknown condition " + kind);
            c.when = When(it - std::begin(names));
            if (channel(c.when) && !(c.value >= 1 && c.value <= 64 && c.value == std::floor(c.value)))
                fail(std::format("way {} has a wrong channel", out.ways.size()));
            out.ways.back().conditions.push_back(std::move(c));
        } else
            fail("unknown word " + word);
    }
    if (out.states.empty())
        fail("it has no states");
    for (auto& w : out.ways)
        if ((w.from && !out.find(w.from)) || !out.find(w.to))
            fail(std::format("a way goes from {} to {}, and one is not there", w.from, w.to));
    return out;
}
using Point = std::array<float, 2>;
static Point operator-(Point a, Point b) { return {a[0] - b[0], a[1] - b[1]}; }
static float dot(Point a, Point b) { return a[0] * b[0] + a[1] * b[1]; }
static float cross(Point a, Point b) { return a[0] * b[1] - a[1] * b[0]; }
Around::Around(std::vector<Point> all) : points(std::move(all)) {
    std::vector<int> own; // One of each place.
    for (int i = 0; i < int(points.size()); i++)
        if (std::ranges::none_of(own, [&](int k) { return points[k] == points[i]; }))
            own.push_back(i);
    if (own.size() < 3)
        return;
    // Delaunay: each point in turn takes away the triangles whose circle it is in, and makes new ones to the edges around them.
    auto places = points;
    auto [left, right] = std::ranges::minmax(own, {}, [&](int i) { return points[i][0]; });
    auto [low, high] = std::ranges::minmax(own, {}, [&](int i) { return points[i][1]; });
    const float wide = 100 * std::max(points[right][0] - points[left][0], points[high][1] - points[low][1]);
    const Point middle{(points[left][0] + points[right][0]) / 2, (points[low][1] + points[high][1]) / 2};
    const int real = int(points.size());
    places.insert(places.end(), {{middle[0] - wide, middle[1] - wide}, {middle[0], middle[1] + wide}, {middle[0] + wide, middle[1] - wide}});
    triangles = {{real, real + 1, real + 2}};
    auto inCircle = [&](const std::array<int, 3>& t, Point p) {
        const Point b = places[t[1]] - places[t[0]], c = places[t[2]] - places[t[0]];
        const float twice = 2 * cross(b, c);
        const Point centre{(c[1] * dot(b, b) - b[1] * dot(c, c)) / twice, (b[0] * dot(c, c) - c[0] * dot(b, b)) / twice}, to = p - places[t[0]] - centre;
        return dot(to, to) < dot(centre, centre) * (1 - 1e-5f); // Four in one circle: the edge that is there stays.
    };
    for (int i : own) {
        std::vector<std::array<int, 2>> edges;
        std::erase_if(triangles, [&](auto& t) {
            if (!inCircle(t, places[i]))
                return false;
            for (int k = 0; k < 3; k++) { // An edge of two triangles is inside, and goes.
                const std::array edge{t[k], t[(k + 1) % 3]}, back{edge[1], edge[0]};
                if (!std::erase(edges, back))
                    edges.push_back(edge);
            }
            return true;
        });
        for (auto [a, b] : edges)
            if (std::abs(cross(places[b] - places[a], places[i] - places[a])) > 1e-9f)
                triangles.push_back({a, b, i});
    }
    std::erase_if(triangles, [&](auto& t) { return std::ranges::max(t) >= real; });
}
std::vector<float> Around::at(float x, float y) const {
    std::vector<float> out(points.size());
    if (points.empty())
        return out;
    const Point p{x, y};
    for (auto [a, b, c] : triangles) {
        const Point ab = points[b] - points[a], ac = points[c] - points[a], ap = p - points[a];
        const float all = cross(ab, ac), u = cross(ap, ac) / all, v = cross(ab, ap) / all;
        if (u >= 0 && v >= 0 && u + v <= 1)
            return out[a] = 1 - u - v, out[b] = u, out[c] = v, out;
    }
    float best = std::numeric_limits<float>::max(), length = best;
    int from = 0, to = 0;
    float part = 0;
    auto edge = [&](int a, int b) { // Of two as near, the short one: points in one line are then between their neighbours.
        const Point way = points[b] - points[a];
        const float t = dot(way, way) > 0 ? std::clamp(dot(p - points[a], way) / dot(way, way), 0.f, 1.f) : 0;
        const Point off = p - points[a] - Point{way[0] * t, way[1] * t};
        if (const float away = dot(off, off), size = dot(way, way); away < best - 1e-6f || (away < best + 1e-6f && size < length))
            best = std::min(best, away), length = size, from = a, to = b, part = t;
    };
    for (auto [a, b, c] : triangles)
        edge(a, b), edge(b, c), edge(c, a);
    if (triangles.empty())
        for (int a = 0; a < int(points.size()); a++)
            for (int b = a + 1; b < int(points.size()); b++)
                if (points[a] != points[b])
                    edge(a, b);
    out[from] = 1 - part, out[to] += part;
    return out;
}
StateGraph StateGraph::load(const std::filesystem::path& file) {
    return parse(readFile(file), file.filename().string());
}
StateGraph StateGraph::flat(const std::filesystem::path& file, int deep) const {
    if (deep > 8)
        throw std::runtime_error(file.filename().string() + ": this graph is inside itself");
    StateGraph out;
    out.x = x, out.y = y;
    int last = 0;
    for (auto& s : states)
        last = std::max(last, s.id);
    std::map<int, std::vector<int>> parts; // Of each state here: its states in out.
    std::map<int, std::vector<Way>> own;   // Of each state in out: the ways inside its graph.
    for (auto& s : states) {
        if (!s.graph()) {
            out.states.push_back(s), out.states.back().top = s.id, parts[s.id] = {s.id};
            continue;
        }
        const auto path = file.parent_path() / s.clip;
        auto inner = load(path).flat(path, deep + 1);
        std::map<int, int> number;
        for (auto& i : inner.states)
            parts[s.id].push_back(number[i.id] = ++last);
        for (auto& i : inner.states) {
            for (int from : {0, i.id})
                for (auto w : inner.ways)
                    if (w.from == from && w.to != i.id)
                        w.from = number[i.id], w.to = number[w.to], own[w.from].push_back(std::move(w));
            i.id = number[i.id], i.top = s.id;
            out.states.push_back(std::move(i));
        }
    }
    for (auto& s : states)
        for (int part : parts[s.id]) {
            for (int from : {0, s.id})
                for (auto w : ways)
                    if (w.from == from && w.to != s.id)
                        w.from = part, w.to = parts[w.to].front(), out.ways.push_back(std::move(w));
            std::ranges::move(own[part], std::back_inserter(out.ways));
        }
    return out;
}
void StateGraph::save(const std::filesystem::path& file) const {
    const auto out = text();
    parse(out, file.filename().string());
    writeFile(file, out);
}
} // namespace engine
