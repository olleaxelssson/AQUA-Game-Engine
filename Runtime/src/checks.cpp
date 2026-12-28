#include <engine/checks.hpp>
#include <engine/component.hpp>
#include <engine/interface.hpp>
#include <engine/log.hpp>
#include <engine/playtest.hpp>
#include <engine/shading.hpp>
#include <engine/story.hpp>
#include <algorithm>
#include <chrono>
#include <iomanip>
#include <set>
#include <sstream>
namespace engine {
namespace fs = std::filesystem;
namespace {
void checkLevel(const Project& project, const Level& level, const fs::path& file, bool prefab, std::vector<ProjectProblem>& out) {
    auto problem = [&](const std::string& object, std::string text, bool serious = true) { out.push_back({serious, file, object, std::move(text)}); };
    std::set<std::string> names{"player"};
    for (auto& o : level.objects)
        names.insert(o.name);
    std::error_code none;
    if (!level.environment.empty() && !fs::exists(level.environment, none))
        problem("", "the picture of the sky is missing: " + level.environment);
    for (auto& o : level.objects) {
        Level one;
        one.objects = {o}, one.objects[0].parts.reset();
        std::set<std::string> gone;
        mapFiles(one, [&](const fs::path& p) {
            if (!fs::exists(p, none))
                gone.insert(p.filename().string());
            return p.string();
        });
        for (auto& f : gone)
            problem(o.name, "the file " + f + " is missing");
        for (auto& c : o.components) {
            if (auto why = componentProblem(o, c); !why.empty()) {
                problem(o.name, why);
                continue;
            }
            for (auto& name : linkedNames(c))
                if (!names.contains(name) && !prefab) // A prefab can mean an object of the level that it goes into.
                    problem(o.name, c.type + " looks for " + name + ", and no object has that name");
            if ((c.type == "Exit" || c.type == "Button") && fs::exists(c.file, none))
                try {
                    auto to = Level::load(c.file);
                    const int number = c.values.contains("start") ? int(c.values.at("start")) : 0;
                    if (!playerStart(to, number))
                        problem(o.name, "it leads to " + fs::path(c.file).filename().string() + ", which has no object named Player start" + (number > 1 ? " " + std::to_string(number) : ""));
                } catch (const std::exception&) { // That file has a line of its own.
                }
            else if (c.type == "Exit" && c.file.empty())
                problem(o.name, "the Exit leads to no level");
        }
    }
    { // Buttons that a menu that speaks can say nothing about.
        auto controls = controlsOf(level);
        std::vector<std::pair<size_t, Control*>> all;
        for (auto& [object, c] : controls) {
            if (c.kind == Control::Kind::Canvas)
                c.open = true;
            all.emplace_back(object, &c);
        }
        Interface screen;
        screen.frame(all, [&](size_t i) { return level.objects[i].parent; }, {}, {}, 1280, 720);
        for (auto& p : screen.places())
            if ((p.control->kind >= Control::Kind::Button) && nameOf(screen.places(), p, {}).empty())
                problem(level.objects[p.object].name, "the " + p.control->settings.type + " has no words, so a menu that speaks cannot say what it does. Write a text in it, or in the Image on it", false);
    }
    auto start = level;
    if (!prefab && fs::weakly_canonical(project.folder / project.level, none) == fs::weakly_canonical(project.folder / file, none)) {
        if (!playerStart(start))
            problem("", "the game begins here, and there is no object named Player start");
        if (std::ranges::none_of(level.objects, [](auto& o) {
                return (o.body == Body::Fixed && !o.trigger) || std::ranges::any_of(o.components, [](auto& c) { return c.type == "Region"; });
            }))
            problem("", "there is nothing to stand on: no object has a Static body");
    }
}
void playLevel(const Level& level, const fs::path& file, std::vector<ProjectProblem>& out) {
    auto copy = level;
    const auto start = playerStart(copy);
    if (!start)
        return;
    PlayRecord record{.start = start->position, .yaw = start->yaw};
    record.moments.resize(size_t(PlayRecord::rate)), record.places.resize(2, start->position);
    const auto before = logHistory();
    const double from = before.empty() ? 0 : before.back().seconds;
    checkPlay(record, level); // Where the player gets to does not matter.
    std::set<std::string> told;
    for (auto& l : logHistory())
        if (l.seconds > from && l.severity >= Severity::Warning && told.insert(l.text).second)
            out.push_back({l.severity == Severity::Error, file, "", l.text});
}
std::string escaped(const std::string& text) {
    std::string out;
    for (unsigned char c : text)
        switch (c) {
        case '&': out += "&amp;"; break;
        case '<': out += "&lt;"; break;
        case '>': out += "&gt;"; break;
        case '"': out += "&quot;"; break;
        default: out += c < 32 ? ' ' : char(c);
        }
    return out;
}
std::string lineOf(const ProjectProblem& p) {
    std::ostringstream f;
    auto one = [](std::string s) { return std::ranges::replace(s, '\n', ' '), s; };
    f << (p.serious ? "error " : "warning ") << std::quoted(p.file.generic_string()) << " " << std::quoted(one(p.object)) << " " << std::quoted(one(p.text));
    return f.str();
}
} // namespace
std::vector<ProjectProblem> checkProject(const Project& project, bool play) {
    std::vector<ProjectProblem> out;
    std::vector<fs::path> files;
    std::error_code none;
    for (fs::recursive_directory_iterator it(project.folder, fs::directory_options::skip_permission_denied, none), end; !none && it != end; it.increment(none))
        if (it->is_directory(none)) {
            if (it->path().filename().string().starts_with("."))
                it.disable_recursion_pending();
        } else if (const auto ext = it->path().extension(); ext == ".level" || ext == ".prefab" || ext == ".material" || ext == ".surface" || ext == ".effect" || ext == ".story")
            files.push_back(it->path());
    std::ranges::sort(files);
    std::map<std::string, std::pair<fs::path, fs::path>> tellers; // Of each object with a story: its story, and the level.
    if (!fs::exists(project.folder / project.level))
        out.push_back({true, project.level, "", "the game begins in this level, and the file is missing"});
    for (auto& path : files) {
        const auto file = path.lexically_relative(project.folder);
        try {
            if (path.extension() == ".surface") {
                SurfaceGraph::load(path).check();
                continue;
            }
            if (path.extension() == ".effect") {
                auto e = Effect::load(path);
                for (auto* key : e.files())
                    if (key->find('#') == key->npos && !fs::exists(*key, none))
                        out.push_back({true, file, "", "the file " + fs::path(*key).filename().string() + " is missing"});
                continue;
            }
            if (path.extension() == ".material") {
                auto m = loadMaterial(path);
                for (auto* key : {&m.texture, &m.surface, &m.normal, &m.occlusion, &m.emission, &m.graph})
                    if (!key->empty() && key->find('#') == key->npos && !fs::exists(*key, none))
                        out.push_back({true, file, "", "the picture " + fs::path(*key).filename().string() + " is missing"});
                continue;
            }
            if (path.extension() == ".story")
                continue; // Below, with all others.
            const auto level = Level::load(path);
            for (auto& o : level.objects)
                for (auto& c : o.components)
                    if (c.type == "Story" && !c.file.empty() && path.extension() == ".level") {
                        const auto story = fs::weakly_canonical(c.file, none);
                        if (auto& first = tellers.try_emplace(o.name, story, file).first->second; first.first != story)
                            out.push_back({true, file, o.name, "it has another story than the object with the same name in " + first.second.filename().string() + ". Both would keep their place under one name: give one another name"});
                    }
            checkLevel(project, level, file, path.extension() == ".prefab", out);
            if (play && path.extension() == ".level")
                playLevel(level, file, out);
        } catch (const std::exception& e) {
            out.push_back({true, file, "", e.what()});
        }
    }
    std::vector<std::pair<fs::path, Story>> stories;
    for (auto& path : files)
        if (path.extension() == ".story")
            try {
                stories.emplace_back(path.lexically_relative(project.folder), Story::load(path));
            } catch (const std::exception& e) {
                out.push_back({true, path.lexically_relative(project.folder), "", e.what()});
            }
    for (auto& [file, story] : stories) {
        std::set<std::string> elsewhere;
        for (auto& [other, its] : stories)
            for (auto& n : its.nodes)
                if (&its != &story && n.kind == Story::Kind::Change && n.mode < 2)
                    elsewhere.insert(n.text);
        for (auto& text : unreachable(story, elsewhere))
            out.push_back({false, file, "", text});
    }
    return out;
}
std::string checkText(const std::vector<CheckResult>& results) {
    std::string out;
    size_t bad = 0;
    for (auto& r : results) {
        const bool failed = std::ranges::any_of(r.problems, &ProjectProblem::serious);
        bad += failed;
        out += std::format("{} {} ({:.1f} s)\n", failed ? "failed" : "passed", r.name, r.seconds);
        for (auto& p : r.problems)
            out += lineOf(p) + "\n";
    }
    return out + std::format("{} of {} passed\n", results.size() - bad, results.size());
}
std::string checkJunit(const std::vector<CheckResult>& results) {
    std::string cases;
    size_t bad = 0;
    double seconds = 0;
    for (auto& r : results) {
        std::string failures, warnings;
        for (auto& p : r.problems) {
            const auto text = p.file.generic_string() + (p.object.empty() ? "" : ", " + p.object) + ": " + p.text;
            p.serious ? failures += std::format("    <failure message=\"{}\"/>\n", escaped(text)) : warnings += escaped(text) + "\n";
        }
        bad += !failures.empty(), seconds += r.seconds;
        cases += std::format("  <testcase name=\"{}\" classname=\"AQUA\" time=\"{:.3f}\">\n{}{}  </testcase>\n", escaped(r.name), r.seconds, failures,
                             warnings.empty() ? "" : "    <system-out>" + warnings + "</system-out>\n");
    }
    return std::format("<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<testsuite name=\"AQUA\" tests=\"{}\" failures=\"{}\" time=\"{:.3f}\">\n{}</testsuite>\n", results.size(), bad, seconds, cases);
}
std::vector<ProjectProblem> readProblems(const std::string& text) {
    std::vector<ProjectProblem> out;
    std::istringstream lines(text);
    for (std::string line, kind, file; std::getline(lines, line);) {
        std::istringstream f(line);
        ProjectProblem p;
        if (f >> kind && (kind == "error" || kind == "warning") && f >> std::quoted(file) >> std::quoted(p.object) >> std::quoted(p.text))
            p.serious = kind == "error", p.file = file, out.push_back(std::move(p));
    }
    return out;
}
} // namespace engine
