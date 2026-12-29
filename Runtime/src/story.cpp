#include <engine/studio.hpp>
#include <engine/flat.hpp>
#include <engine/interface.hpp>
#include <engine/log.hpp>
#include <engine/math.hpp>
#include <engine/story.hpp>
#include <algorithm>
#include <format>
#include <iomanip>
#include <sstream>
namespace engine {
using Kind = Story::Kind;
static constexpr const char* names[]{"start", "say", "choose", "goal", "wait", "check", "change", "object", "note", "group"}; // As Kind.
static constexpr int modeCounts[]{1, 1, 1, 2, 3, 3, 4, 5, 1, 1};
const char* Story::modes(Kind kind) {
    switch (kind) {
    case Kind::Wait: return "Some seconds\0Until a channel is on\0Until a channel is off\0";
    case Kind::Check: return "A number is at least\0A number is less than\0A channel is on\0";
    case Kind::Change: return "Set a number\0Add to a number\0Turn a channel on\0Turn it off again\0";
    case Kind::Object: return "Show it\0Hide it\0Play its sound\0Play a clip\0Go to the level of its Exit\0";
    default: return nullptr;
    }
}
bool Story::channel(const Node& n) { return (n.kind == Kind::Wait && n.mode > 0) || ((n.kind == Kind::Check || n.kind == Kind::Change) && n.mode >= 2); }
static bool begins(char c) { return (c & 0xC0) != 0x80; } // A letter. In UTF-8, one can have more bytes.
Story::Node* Story::find(int id) {
    auto it = std::find_if(nodes.begin(), nodes.end(), [&](auto& n) { return n.id == id; });
    return it == nodes.end() ? nullptr : &*it;
}
Story::Node& Story::add(Kind kind, float x, float y) {
    Node n;
    for (auto& other : nodes)
        n.id = std::max(n.id, other.id);
    n.id++, n.kind = kind, n.x = x, n.y = y;
    n.ways.resize(silent(kind) ? 0 : kind == Kind::Check || kind == Kind::Choose ? 2 : 1);
    if (kind == Kind::Group)
        n.wide = 480, n.high = 260, n.text = "Group";
    if (kind == Kind::Choose)
        n.ways[0].text = "Yes", n.ways[1].text = "No";
    if (kind == Kind::Goal)
        n.value = 1.5f, n.mode = 1;
    if (kind == Kind::Wait || kind == Kind::Check || kind == Kind::Change)
        n.value = 1;
    if (kind == Kind::Check || kind == Kind::Change)
        n.text = "coins";
    return nodes.emplace_back(std::move(n));
}
void Story::remove(int id) {
    std::erase_if(nodes, [&](auto& n) { return n.id == id; });
    for (auto& n : nodes)
        for (auto& w : n.ways)
            if (w.to == id)
                w.to = 0;
}
std::string Story::text() const {
    std::ostringstream out;
    out << "story 1\n";
    for (auto& n : nodes) {
        out << std::format("node {} {} {:.6g} {:.6g} {} {:.6g} ", n.id, names[size_t(n.kind)], n.x, n.y, n.mode, n.value) << std::quoted(n.object) << " " << std::quoted(n.text) << "\n";
        if (n.kind == Kind::Group)
            out << std::format("size {:.6g} {:.6g}\n", n.wide, n.high);
        if (!n.voice.empty())
            out << "voice " << std::quoted(n.voice) << "\n";
        for (auto& w : n.ways) {
            out << "way " << w.to << " " << std::quoted(w.text) << "\n";
            if (w.need >= 0)
                out << std::format("if {} {:.6g} ", w.need, w.value) << std::quoted(w.number) << " " << std::quoted(w.reason) << "\n";
        }
    }
    return out.str();
}
Story Story::parse(const std::string& text, const std::string& file) {
    Story out;
    std::istringstream in(text);
    auto fail = [&](const std::string& why) { throw std::runtime_error(file + ": " + why); };
    std::string word, kind;
    int version = 0;
    if (!(in >> word >> version) || word != "story" || version != 1)
        fail("this is not a story, or it needs a later AQUA");
    while (in >> word) {
        if (word == "node") {
            Node n;
            if (!(in >> n.id >> kind >> n.x >> n.y >> n.mode >> n.value >> std::quoted(n.object) >> std::quoted(n.text)))
                fail(std::format("a wrong step after {} steps", out.nodes.size()));
            auto it = std::find(std::begin(names), std::end(names), kind);
            if (it == std::end(names))
                fail("unknown step " + kind);
            n.kind = Kind(it - std::begin(names));
            if (n.id < 1 || n.id > 1'000'000 || out.find(n.id))
                fail(std::format("the number {} is wrong or used twice", n.id));
            if (n.mode < 0 || n.mode >= modeCounts[size_t(n.kind)] || (channel(n) && (n.value < 1 || n.value > 64)) || (n.kind == Kind::Goal && !(n.value > 0)))
                fail(std::format("step {} has a wrong value", n.id));
            out.nodes.push_back(std::move(n));
        } else if (word == "size" && !out.nodes.empty()) {
            auto& n = out.nodes.back();
            if (!(in >> n.wide >> n.high))
                fail(std::format("step {} has a wrong size", n.id));
        } else if (word == "voice" && !out.nodes.empty()) {
            if (!(in >> std::quoted(out.nodes.back().voice)))
                fail(std::format("step {} has a wrong voice", out.nodes.back().id));
        } else if (word == "way" && !out.nodes.empty()) {
            Way w;
            if (!(in >> w.to >> std::quoted(w.text)))
                fail(std::format("step {} has a wrong way", out.nodes.back().id));
            out.nodes.back().ways.push_back(std::move(w));
        } else if (word == "if" && !out.nodes.empty() && out.nodes.back().kind == Kind::Choose && !out.nodes.back().ways.empty()) {
            auto& w = out.nodes.back().ways.back();
            if (!(in >> w.need >> w.value >> std::quoted(w.number) >> std::quoted(w.reason)) || w.need < 0 || w.need > 2 || (w.need == 2 && (w.value < 1 || w.value > 64)))
                fail(std::format("step {} has an answer with a wrong condition", out.nodes.back().id));
        } else
            fail("unknown word " + word);
    }
    if (std::count_if(out.nodes.begin(), out.nodes.end(), [](auto& n) { return n.kind == Kind::Start; }) != 1)
        fail("a story has one start");
    for (auto& n : out.nodes) {
        if (n.kind == Kind::Group && !(n.wide >= 60 && n.wide <= 1e5f && n.high >= 60 && n.high <= 1e5f))
            fail(std::format("step {} has a wrong size", n.id));
        const size_t least = silent(n.kind) ? 0 : n.kind == Kind::Check ? 2 : 1, most = n.kind == Kind::Choose ? answers : least;
        if (n.ways.size() < least || n.ways.size() > most)
            fail(std::format("step {} has a wrong number of ways", n.id));
        for (auto& w : n.ways)
            if (auto* to = out.find(w.to); w.to && (!to || silent(to->kind)))
                fail(std::format("step {} goes to {}, which is {}", n.id, w.to, to ? "a note or a group" : "not there"));
    }
    return out;
}
Story Story::load(const std::filesystem::path& file) {
    return parse(readFile(file), file.filename().string());
}
void Story::save(const std::filesystem::path& file) const {
    const auto out = text();
    parse(out, file.filename().string());
    writeFile(file, out);
}
std::string storyProblem(const Story& story, const Story::Node& n, const Level& level) {
    auto object = [&]() -> std::string {
        if (n.object.empty())
            return n.kind == Kind::Goal ? "Choose a place" : "Choose an object";
        auto it = std::find_if(level.objects.begin(), level.objects.end(), [&](auto& o) { return o.name == n.object; });
        if (it == level.objects.end())
            return "No object named " + n.object;
        if (n.kind == Kind::Object && n.mode == 4 && !findComponent(*it, "Exit"))
            return n.object + " has no Exit";
        return n.kind == Kind::Object && n.mode == 2 && it->sound.file.empty() ? n.object + " has no sound" : "";
    };
    if (!n.voice.empty() && std::none_of(level.objects.begin(), level.objects.end(), [&](auto& o) { return o.name == n.voice && !o.sound.file.empty(); }))
        return "No sound on an object named " + n.voice;
    switch (n.kind) {
    case Kind::Start: return n.ways[0].to ? "" : "Add the first step";
    case Kind::Say: return n.text.empty() ? "Write the words" : "";
    case Kind::Choose:
        for (auto& w : n.ways)
            if (w.text.empty() || (w.need >= 0 && w.need < 2 && w.number.empty()))
                return w.text.empty() ? "An answer has no words" : "Write the name of the number of an answer";
        return std::ranges::all_of(n.ways, [](auto& w) { return w.need >= 0; }) ? "One answer must always be there" : "";
    case Kind::Goal: return object();
    case Kind::Object: return n.mode == 3 && n.text.empty() ? "Write the name of the clip" : object();
    case Kind::Check:
    case Kind::Change: return !Story::channel(n) && n.text.empty() ? "Write the name of the number" : "";
    default: return "";
    }
}
std::vector<std::string> unreachable(const Story& story, const std::set<std::string>& elsewhere) {
    std::map<std::string, size_t> known; // The numbers that only this story changes.
    for (auto& n : story.nodes)
        if (n.kind == Kind::Change && n.mode < 2 && !elsewhere.contains(n.text))
            known.emplace(n.text, known.size());
    using State = std::pair<int, std::vector<float>>;
    const auto can = [&](const State& s, int mode, float value, const std::string& number, bool yes) {
        const auto it = mode == 2 ? known.end() : known.find(number);
        return it == known.end() || ((s.second[it->second] >= value) == (mode == 0)) == yes;
    };
    std::set<State> seen;
    std::vector<State> next;
    std::set<std::pair<int, size_t>> taken;
    std::set<int> reached;
    const int first = std::ranges::find(story.nodes, Kind::Start, &Story::Node::kind)->ways[0].to;
    const auto visit = [&](int to, std::vector<float> numbers) {
        if (State s{to ? to : first, std::move(numbers)}; s.first && seen.insert(s).second)
            next.push_back(std::move(s));
    };
    visit(first, std::vector<float>(known.size()));
    while (!next.empty()) {
        if (seen.size() > 100'000)
            return {"This story has too many ways to go through all of them"};
        const auto s = std::move(next.back());
        next.pop_back(), reached.insert(s.first);
        auto& n = *story.find(s.first);
        auto numbers = s.second;
        if (n.kind == Kind::Change && n.mode < 2)
            if (auto it = known.find(n.text); it != known.end()) // Not without an end when a story adds each time.
                numbers[it->second] = std::clamp(n.value + (n.mode ? numbers[it->second] : 0), -100.f, 100.f);
        for (size_t k = 0; k < n.ways.size(); k++) {
            auto& w = n.ways[k];
            if (n.kind == Kind::Check ? can(s, n.mode, n.value, n.text, k == 0) : w.need < 0 || can(s, w.need, w.value, w.number, true))
                taken.emplace(n.id, k), visit(w.to, numbers);
        }
    }
    std::vector<std::string> out;
    for (auto& n : story.nodes)
        if (n.kind != Kind::Start && !Story::silent(n.kind) && !reached.contains(n.id))
            out.push_back(std::format("nobody gets to step {}{}", n.id, n.text.empty() ? "" : ": " + n.text));
        else if (n.kind == Kind::Choose)
            for (size_t k = 0; k < n.ways.size(); k++)
                if (!taken.contains({n.id, k}))
                    out.push_back(std::format("nobody can give the answer \"{}\" of step {}", n.ways[k].text, n.id));
    return out;
}
namespace {
struct Portrait : Behaviour { // Teller::talk reads it from the object.
    explicit Portrait(const Component& c) {
        if (c.file.empty())
            throw std::runtime_error("Choose the picture of this person.");
    }
};
struct Teller : Behaviour { // Runs a Story.
    Story story;
    std::string name;
    int channel, now = 0; // now: the step that waits. 0: none.
    bool once, begun = false;
    float left = 0;
    std::set<int> held;           // Channels that this story turned on.
    std::vector<Control> shown;   // Its part of the screen.
    size_t first = 0;             // Of the buttons in it.
    std::optional<size_t> voice;  // The object that speaks.
    std::vector<int> open;        // For each answer on the screen, its place in the step.
    std::vector<std::string> before; // The last lines, for the player who wants to read them again.
    bool reading = false;
    float letters = 1; // The size that the screen was made for.
    explicit Teller(const Component& c) : channel(int(c.values.at("channel"))), once(c.values.at("once") > 0) {
        if (c.file.empty())
            throw std::runtime_error("Choose the .story file, or make one in Tools > Story.");
        story = Story::load(c.file);
    }
    void start() override { name = "story " + world->object(self).name; }
    void update(float dt) override {
        if (!begun) { // Not in start(): load() comes after that.
            if (channel && !world->on(channel))
                return;
            begun = true;
            if (!once || world->kept(name) >= 0)
                go(std::find_if(story.nodes.begin(), story.nodes.end(), [](auto& n) { return n.kind == Kind::Start; })->ways[0].to);
            return;
        }
        auto* n = story.find(now);
        if (!n) {
            if (!once && channel && !world->on(channel))
                begun = false; // Again when the channel goes on the next time: somebody to talk to.
            return;
        }
        if (letters != world->letters()) { // The player chose another size, or a saved game goes on.
            letters = world->letters();
            if (!shown.empty())
                shown.clear(), n->kind == Kind::Say || n->kind == Kind::Choose ? talk(*n) : banner(n->text);
        }
        switch (n->kind) {
        case Kind::Say:
        case Kind::Choose:
            left += dt; // How long these words are there.
            for (size_t k = first; k < shown.size(); k++)
                if (shown[k].clicks && k - first < open.size())
                    return leave(*n, open[k - first]);
                else if (shown[k].clicks) {
                    reading = !reading, shown.clear(), talk(*n);
                    shown[first].begins = false, shown[first + open.size()].begins = true;
                    return;
                }
            break;
        case Kind::Goal: {
            auto* walker = world->walker();
            const auto places = world->find(n->object);
            if (!walker || places.empty())
                break;
            const auto way = world->position(places[0]) - walker->feet();
            const float far = length(world->ground(way));
            const bool above = world->plane() == Plane::Above;
            if (far <= n->value && (above || std::abs(way.y) <= std::max(n->value, 2.5f)) && (!n->mode || above || walker->grounded())) {
                if (n->mode)
                    world->checkpoint(walker->feet());
                return go(n->ways[0].to);
            }
            if (!shown.empty())
                shown.back().settings.text = std::format("{}   {:.0f} m", world->say(n->text), far);
            break;
        }
        case Kind::Wait:
            if (n->mode ? world->on(int(n->value)) == (n->mode == 1) : (left -= dt) <= 0)
                go(n->ways[0].to);
            break;
        default: break;
        }
    }
    std::string used(const Story::Way& w) const { return name + " said " + w.text; }
    void leave(const Story::Node& n, int way) { // way: -1 when no answer can be given.
        const auto words = world->say(n.text);
        if (!words.empty())
            before.push_back(n.object.empty() ? words : world->say(n.object) + ": " + words);
        if (n.kind == Kind::Choose && way >= 0)
            before.push_back("> " + world->say(n.ways[size_t(way)].text)), world->keep(used(n.ways[size_t(way)]), 1);
        if (before.size() > 30)
            before.erase(before.begin(), before.end() - 30);
        reading = false;
        go(way < 0 ? 0 : n.ways[size_t(way)].to);
    }
    void go(int to) { // Does each step until one that waits.
        for (int steps = 0;; steps++) {
            now = to, shown.clear();
            if (voice && !world->object(*voice).sound.file.empty()) // It can be gone with its region.
                world->play(*voice, 0);
            voice.reset();
            auto* n = story.find(to);
            world->keep(name, n ? float(to) : -1.f);
            if (!n || enter(*n))
                return;
            if (steps == 1000)
                throw std::runtime_error("the story goes round without a step that waits");
            to = n->ways[n->kind == Kind::Check && !holds(n->mode, n->value, n->text)].to;
        }
    }
    bool holds(int mode, float value, const std::string& number) const {
        return mode == 2 ? world->on(int(value)) : (world->kept(number) >= value) == (mode == 0);
    }
    void banner(const std::string& words) { // What the player has to do, at the top.
        if (words.empty())
            return;
        shown.push_back(part("Canvas", "", {{"order", 40}}));
        shown.push_back(part("Image", "", {{"anchor_y", 0}, {"y", 16}, {"width", std::min(1200.f, 140 + 13.f * world->letters() * float(std::ranges::count_if(world->say(words), begins)))}, {"height", 44}, {"red", .05f}, {"green", .07f}, {"blue", .1f}, {"opacity", .7f}, {"corner", 8}}));
        shown.push_back(part("Text", world->say(words), {{"anchor_y", 0}, {"y", 16}, {"width", 1160}, {"height", 44}, {"size", 24}, {"align", 1}}));
    }
    bool enter(const Story::Node& n) { // True: it waits.
        switch (n.kind) {
        case Kind::Say:
        case Kind::Choose:
            talk(n);
            left = 0;
            return true;
        case Kind::Wait:
            left = n.value;
            banner(n.text);
            return true;
        case Kind::Goal:
            if (world->find(n.object).empty()) {
                warn("story", "{}: no place named {}", name, n.object);
                return false; // The story does not stop here for ever.
            }
            banner(n.text);
            return true;
        case Kind::Change:
            if (n.mode < 2)
                world->keep(n.text, n.value + (n.mode ? world->kept(n.text) : 0));
            else if (const int c = int(n.value); n.mode == 2 ? held.insert(c).second : held.erase(c) > 0)
                world->send(c, n.mode == 2);
            return false;
        case Kind::Object: {
            const auto all = world->find(n.object);
            if (all.empty())
                warn("story", "{}: no object named {}", name, n.object);
            for (auto i : all)
                if (n.mode < 2)
                    world->show(i, n.mode == 0);
                else if (n.mode == 3)
                    world->animate(i, n.text);
                else if (n.mode == 4) {
                    if (auto* exit = findComponent(world->object(i), "Exit"); exit && !exit->file.empty())
                        world->leave(exit->file, int(valueOf(*exit, "start", 0)), valueOf(*exit, "stay", 0) > 0);
                    else
                        warn("story", "{}: {} has no Exit with a level", name, n.object);
                }
                else if (world->object(i).sound.file.empty())
                    warn("story", "{}: {} has no sound", name, n.object);
                else
                    world->play(i);
            return false;
        }
        default: return false;
        }
    }
    void talk(const Story::Node& n) {
        const auto text = readMarks(world->say(n.text)); // For the room that it needs. The screen translates.
        if (!n.voice.empty() && !voice) {
            for (auto i : world->find(n.voice))
                if (!voice && !world->object(i).sound.file.empty())
                    world->play(*(voice = i), 1, left); // left: after a load, the voice goes on.
            if (!voice)
                warn("story", "{}: no sound on an object named {}", name, n.voice);
        }
        std::string face;
        if (!n.object.empty())
            for (auto i : world->find(n.object))
                if (auto* c = findComponent(world->object(i), "Portrait"); c && face.empty())
                    face = c->file;
        const float side = face.empty() ? 0.f : 128.f; // Of the picture, with the words beside it.
        const auto linesOf = [](const std::string& s, size_t wide) {
            int lines = s.empty() ? 0 : 1;
            for (size_t i = 0, along = 0; i < s.size(); i++)
                if (s[i] == '\n' || (begins(s[i]) && ++along > wide))
                    lines++, along = 0;
            return lines;
        };
        std::vector<std::pair<const Story::Way*, bool>> rows; // And whether it can be chosen.
        open.clear();
        if (n.kind == Kind::Choose)
            for (auto& w : n.ways)
                if (const bool can = w.need < 0 || holds(w.need, w.value, w.number); can || !w.reason.empty()) {
                    rows.emplace_back(&w, can);
                    if (can)
                        open.push_back(int(&w - n.ways.data()));
                }
        const bool asks = !open.empty();
        const float buttons = 44.f * float(rows.size() + !asks) + (asks && !before.empty() ? 34.f : 0.f);
        int lines = 0;
        float line = 0, words = 0, top = 0, high = 0; // line: the height of one. Larger letters get it, as far as the screen has room.
        for (float larger = world->letters();; larger = std::max(1.f, larger * .93f)) {
            lines = linesOf(text, size_t((face.empty() ? 74 : 62) / larger)), line = 30 * larger, words = line * float(lines);
            top = n.object.empty() ? 14.f : 16 + line, high = std::max(top + words + buttons + 20, side + 24);
            if (high < 660 || larger == 1)
                break;
        }
        // In units of a 1280 x 720 screen. from: under the upper edge of the box.
        auto at = [&](float from, float h) { return std::map<std::string, float>{{"anchor_y", 1}, {"y", from + h - high - 24}, {"x", side ? side / 2 + 8 : 0}, {"width", side ? 844 - side : 860}, {"height", h}}; };
        auto with = [](std::map<std::string, float> a, std::map<std::string, float> b) { return b.merge(a), b; };
        shown.push_back(part("Canvas", "", {{"menu", 1}, {"order", 50}}));
        shown.push_back(part("Image", "", with(at(0, high), {{"x", 0}, {"width", 900}, {"red", .05f}, {"green", .07f}, {"blue", .1f}, {"opacity", .9f}, {"corner", 12}})));
        if (side) {
            shown.push_back(part("Image", "", with(at(12, side), {{"x", side / 2 - 438}, {"width", side}})));
            shown.back().settings.file = face;
        }
        if (!n.object.empty())
            shown.push_back(part("Text", n.object, with(at(12, line), {{"size", 24}, {"red", .46f}, {"green", .93f}, {"blue", .85f}})));
        if (lines)
            shown.push_back(part("Text", n.text, with(at(top, words), {{"size", 24}})));
        const auto row = [&](size_t k) { return at(top + words + 10 + 44 * float(k), 38); };
        first = shown.size();
        for (size_t k = 0; k < rows.size(); k++)
            if (rows[k].second) {
                shown.push_back(part("Button", rows[k].first->text, with(row(k), {{"size", 22}})));
                if (world->kept(used(*rows[k].first)) > 0) // Said before.
                    shown.back().settings.values["red"] = .17f, shown.back().settings.values["green"] = .2f, shown.back().settings.values["blue"] = .25f;
            }
        if (!asks) {
            open.push_back(n.kind == Kind::Choose ? -1 : 0);
            shown.push_back(part("Button", "Continue", with(row(rows.size()), {{"width", 150}, {"x", 355}, {"size", 20}})));
        }
        if (!before.empty())
            // Lower than the others: a menu begins at the upper button.
            shown.push_back(part("Button", "Earlier", with(at(top + words + 14 + 44 * float(rows.size()), 28), {{"width", 110}, {"x", side ? side - 365 : -375}, {"size", 18}})));
        shown[first].begins = true;
        for (size_t k = 0; k < rows.size(); k++)
            if (!rows[k].second)
                shown.push_back(part("Text", world->say(rows[k].first->text) + " (" + world->say(rows[k].first->reason) + ")", with(row(k), {{"size", 22}, {"align", 1}, {"red", .64f}, {"green", .66f}, {"blue", .7f}})));
        if (reading) { // The last lines that have room above the box.
            std::string all;
            int high_ = 0;
            for (size_t k = before.size(); k-- > 0;) {
                const int more = linesOf(readMarks(before[k]), 80);
                if (float(high_ + more) * 26 > 720 - high - 120)
                    break;
                all = before[k] + (all.empty() ? "" : "\n") + all, high_ += more;
            }
            const float tall = 26.f * float(high_);
            shown.push_back(part("Image", "", with(at(-tall - 32, tall + 20), {{"x", 0}, {"width", 900}, {"red", .05f}, {"green", .07f}, {"blue", .1f}, {"opacity", .9f}, {"corner", 12}})));
            shown.push_back(part("Text", all, with(at(-tall - 22, tall), {{"x", 0}, {"width", 860}, {"size", 20}, {"red", .75f}, {"green", .78f}, {"blue", .82f}})));
        }
    }
    std::vector<Control*> screen() override {
        std::vector<Control*> out;
        for (auto& c : shown)
            out.push_back(&c);
        return out;
    }
    std::vector<float> save() const override {
        std::vector<float> out{float(begun), float(now), left};
        out.insert(out.end(), held.begin(), held.end());
        return out;
    }
    void load(const std::vector<float>& v) override {
        begun = v.at(0) > 0, now = int(v.at(1));
        for (size_t k = 3; k < v.size(); k++)
            if (held.insert(int(v[k])).second)
                world->send(int(v[k]), true);
        auto* n = story.find(now);
        if (n && (n->kind == Kind::Say || n->kind == Kind::Choose))
            left = v.at(2);
        if (n && enter(*n)) // It waited there, so this changes nothing in the level.
            left = v.at(2);
    }
};
} // namespace
std::vector<ComponentType> storyTypes() {
    return {{"Story",
             "Tells a story with dialogue, answers and goals. Edit it in Tools > Story",
             {{"channel", 0, 0, 64, true, "0: when play starts. Else when this channel is on."}, {"once", 1, 0, 1, true, "Not again after its end, also when the player comes back to this level. Off, with a channel: each time that the channel goes on"}},
             ComponentType::Needs::Nothing,
             makeBehaviour<Teller>,
             ".story"},
            {"Portrait", "The picture of this person beside the words, when a Story lets this object speak. A square picture fits best", {}, ComponentType::Needs::Nothing, makeBehaviour<Portrait>, ".png"}};
}
} // namespace engine
