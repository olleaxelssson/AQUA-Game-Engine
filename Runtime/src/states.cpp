#include <engine/studio.hpp>
#include <engine/states.hpp>
#include <algorithm>
#include <cmath>
#include <format>
#include <fstream>
#include <iomanip>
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
            out << std::format("mix {:.6g} ", m.pace) << std::quoted(m.clip) << "\n";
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
StateGraph StateGraph::load(const std::filesystem::path& file) {
    return parse(readFile(file), file.filename().string());
}
void StateGraph::save(const std::filesystem::path& file) const {
    const auto out = text();
    parse(out, file.filename().string());
    auto fresh = file;
    fresh += ".tmp";
    {
        std::ofstream to(fresh, std::ios::binary);
        if (!(to << out) || !to.flush())
            throw std::runtime_error("Cannot write " + fresh.string());
    }
    std::filesystem::rename(fresh, file);
}
} // namespace engine
