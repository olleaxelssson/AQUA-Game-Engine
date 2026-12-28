#include <engine/component.hpp>
#include <engine/interface.hpp>
#include <engine/math.hpp>
#include <engine/studio.hpp>
#include <sstream>
using namespace engine;
namespace {
struct Code : Behaviour {
    struct Place {
        std::vector<size_t> objects;
        std::string name, words;
        bool wrong = false; // The drawing is wrong here.
    };
    float reach;
    std::string file, first, agree, shown;
    std::vector<Place> sheets, places;
    std::vector<Control> parts;
    bool up = false, told = false, down = false;
    float left = 0; // Seconds that the answer still shows.
    explicit Code(const Component& c) : reach(c.values.at("reach")), file(c.file) {}
    void start() override {
        if (file.empty())
            throw std::runtime_error("choose the .txt file with its words");
        auto words = readFile(file);
        std::erase(words, '\r');
        for (auto& line : splitNames(words, '\n')) {
            const auto middle = line.find('=');
            const auto ends = splitNames(line.substr(0, middle), ' ');
            if (middle == line.npos || ends.empty())
                throw std::runtime_error("write a word, a name, = and what it says: " + line);
            const auto kind = ends[0], says = line.substr(std::min(line.size(), line.find_first_not_of(' ', middle + 1)));
            if (kind == "first" || kind == "agree") {
                (kind == "first" ? first : agree) = says;
                continue;
            }
            if (kind != "sheet" && kind != "find" && kind != "look")
                throw std::runtime_error("a line begins with sheet, find, look, first or agree, and not with " + kind);
            Place one{.words = says, .wrong = kind == "find"};
            for (size_t i = 1; i < ends.size(); i++)
                one.name += (i > 1 ? " " : "") + ends[i];
            one.objects = world->find(one.name);
            if (one.objects.empty())
                throw std::runtime_error("no object has the name " + one.name);
            (kind == "sheet" ? sheets : places).push_back(std::move(one));
        }
        if (sheets.empty())
            throw std::runtime_error("write a sheet: the drawing of a floor");
        show(nullptr);
    }
    void show(const Place* sheet) {
        for (auto& one : sheets)
            for (size_t i : one.objects)
                if (world->hidden().contains(i) == (&one == sheet))
                    world->show(i, &one == sheet);
    }
    const Place& here() const { // The highest sheet that is not above the feet.
        const Place *best = nullptr, *lowest = &sheets[0];
        const auto high = [&](const Place& p) { return world->position(p.objects[0]).y; };
        for (auto& one : sheets) {
            if (high(one) < high(*lowest))
                lowest = &one;
            if (high(one) < world->walker()->feet().y + .3f && (!best || high(one) > high(*best)))
                best = &one;
        }
        return best ? *best : *lowest;
    }
    float away(size_t object, Vec3 at) const { // Meters to its box.
        const auto m = world->pose(object);
        const auto to = at - world->position(object);
        Vec3 out;
        for (int k = 0; k < 3; k++) {
            const Vec3 axis{m.m[k * 4], m.m[k * 4 + 1], m.m[k * 4 + 2]};
            const float along = dot(to, unit(axis));
            (k == 0 ? out.x : k == 1 ? out.y : out.z) = std::max(0.f, std::abs(along) - length(axis) / 2);
        }
        return length(out);
    }
    const Place* nearest(Vec3 at, float far) const {
        const Place* best = nullptr;
        for (auto& one : places) // Of two as near, the first one in the text.
            for (size_t i : one.objects)
                if (const float d = away(i, at); d < far)
                    far = d, best = &one;
        return best;
    }
    void mark(Vec3 at, float far) {
        const Place* best = nearest(at, far);
        if (best && best->wrong)
            world->keep("mark " + best->name, 1);
        say(best ? best->words : agree);
    }
    void say(const std::string& what) { shown = what, left = 2 + float(what.size()) * .06f; }
    void update(float dt) override {
        if (!world->walker())
            return;
        if (world->use(Act::Reload, up ? "Put the drawing away" : "Hold up the drawing", 50)) {
            up = !up, left = 0;
            if (up && !std::exchange(told, true))
                say(first);
        }
        left -= dt;
        const auto* sheet = up ? &here() : nullptr;
        show(sheet), parts.clear();
        const auto& p = world->pointer();
        const bool now = p && p->held, clicks = now && !std::exchange(down, now);
        down = now;
        if (!sheet)
            return;
        if (world->use(Act::Use, "Mark this place, or click on one", nearest(world->middle(), 1) ? 0.f : 2.4f)) // Where nothing is to mark, a note or a person at hand goes before it.
            mark(world->middle(), 1);
        if (p)
            if (const auto hit = world->seen(p->from, p->way); hit && length(hit->point - world->middle()) < reach) {
                world->pick(self, 0); // The click is not for the ground. One that is farther away walks there.
                world->label(hit->point, "+", {.1f, .25f, .6f}, 30);
                if (clicks)
                    mark(hit->point, .15f);
            }
        std::string marked;
        for (auto& one : places)
            if (one.wrong && world->kept("mark " + one.name) > 0) {
                marked += (marked.empty() ? "" : ", ") + one.name;
                for (size_t i : one.objects)
                    if (length(world->position(i) - world->middle()) < 7)
                        world->label(world->position(i), "\xc3\x97 " + one.name, {1, .4f, .3f}, 24);
            }
        parts.push_back(part("Canvas", "", {{"order", 15}}));
        paper(sheet->words + (marked.empty() ? "" : " / Marked: " + marked), 0, 0, 24, 84, 40, 19); // Below what the player has to do.
        if (left > 0 && !shown.empty())
            paper(shown, .5f, 1, 0, -36, 64, 23);
    }
    void paper(const std::string& text, float ax, float ay, float x, float y, size_t wide, float size) {
        std::vector<std::string> lines;
        for (auto& one : splitNames(text, '/')) {
            std::istringstream in(one);
            std::string line;
            for (std::string word; in >> word; line += (line.empty() ? "" : " ") + word)
                if (line.size() + word.size() > wide)
                    lines.push_back(std::exchange(line, ""));
            lines.push_back(line);
        }
        const float row = size * 1.4f, high = float(lines.size()) * row + 24, w = float(wide) * size * .43f + 32;
        parts.push_back(part("Image", "", {{"anchor_x", ax}, {"anchor_y", ay}, {"x", x}, {"y", y}, {"width", w}, {"height", high}, {"red", .9f}, {"green", .89f}, {"blue", .82f}, {"opacity", .95f}, {"corner", 4}}));
        for (size_t i = 0; i < lines.size(); i++)
            parts.push_back(part("Text", lines[i], {{"anchor_x", ax}, {"anchor_y", ay}, {"x", ax > 0 ? x : x + 16}, {"y", ay > 0 ? y - 12 - float(lines.size() - 1 - i) * row : y + 12 + float(i) * row}, {"width", w - 32}, {"height", row}, {"size", size}, {"align", ax > 0 ? 1.f : 0.f}, {"red", .1f}, {"green", .16f}, {"blue", .36f}}));
    }
    std::vector<Control*> screen() override { return pointers(parts); }
    void inspect(Values& v) override { v("up", up), v("told", told); }
};
Script script({.name = "SurveyComponent",
               .help = "The player holds an old drawing over the real floor with R, and marks what is different: a click on a place, or E beside it. The file has lines such as: sheet Floor 1 = what stands on the drawing. find Old door = the answer for a place where the drawing is wrong. "
                       "look Lamp = the answer for another place. first = the first words. agree = the answer for all other places. "
                       "sheet: an object with the lines, which shows while the player is on its floor. A / begins a new line in the picture. find and look: objects whose box is the place. A find sets the kept number mark and its name, such as mark Old door, to 1",
               .fields = {{"reach", 3.5f, .5f, 100, false, "Meters from the player for a click. One that is farther away walks there"}},
               .make = makeBehaviour<Code>,
               .file = ".txt"});
}
