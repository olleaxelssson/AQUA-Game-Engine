// Plays the scripts of GameScripts that need a player, a vehicle or some time, each in a small level of its own.
#include <chrono>
#include <iostream>
static int faults = 0;
#define CHECK(x)                                                    \
    if (!(x))                                                       \
        faults++, std::cerr << "Failed line " << __LINE__ << " " << #x << "\n"
#include "check.hpp"
#include "../src/pictures.hpp"
#include <engine/book.hpp>
#include <engine/flat.hpp>
#include <engine/interface.hpp>
#include <engine/playtest.hpp>
#include <engine/world.hpp>
namespace {
using Values = std::map<std::string, float>;
Component part(const char* type, Values values = {}, const char* text = "") { return {type, std::move(values), "", text}; }
const Component life = part("HealthComponent", {{"who", 1}, {"most", 100}});
Object spot(const char* name, Vec3 at, std::vector<Component> parts) { return thing(name, at, {1, 1, 1}, Body::None, std::move(parts)); }
Object rules(std::vector<Component> parts) { return spot("Rules", {}, std::move(parts)); }
Object person(const char* name, Vec3 at, std::vector<Component> parts = {life}) { return thing(name, at, {1, 2, 1}, Body::Fixed, std::move(parts)); }
Object trigger(Object o) { return o.trigger = true, o; }
Object car(std::vector<Component> parts) {
    auto o = thing("Car", {0, .8f, 0}, {1.8f, .6f, 3.6f}, Body::Dynamic, std::move(parts));
    o.mass = 900;
    return o;
}
Object hook(Vec3 at) { return thing("Hook", at, {.3f, .3f, .3f}, Body::None, {part("TetherSwingComponent", {{"reach", 12}})}); }
const Object ledge = thing("Ledge", {0, 1.9f, 0}, {4, 3.8f, 4}, Body::Fixed); // To jump from it to a hook.
double timeOf(auto action) { // In milliseconds.
    const auto from = std::chrono::steady_clock::now();
    action();
    return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - from).count();
}
int copiesWanted = 0;
struct CopyTest : Behaviour {
    explicit CopyTest(const Component&) {}
    void update(float) override {
        for (; copiesWanted; copiesWanted--)
            world->copy(1);
    }
    void made(size_t object) override { world->show(object, false); }
};
Script copyTest({"CopyTest", "Makes copies of object 1", {}, ComponentType::Needs::Nothing, makeBehaviour<CopyTest>});
struct Game { // A floor, the player at the start, and the objects, which begin with number 1.
    Level level;
    std::unique_ptr<Physics> sim;
    std::unique_ptr<Components> parts;
    std::unique_ptr<Sounds> sounds;
    std::unique_ptr<Regions> world; // Makes the copies.
    std::unique_ptr<Character> who;
    Vec3 velocity, home{}, stick;
    float yaw = 0, pitch = 0, dt = 1 / 120.f;
    std::set<Act> keys;
    bool fast = false;
    size_t stopped = 0; // Components that a test expects to stop.
    explicit Game(std::vector<Object> objects, Vec3 at = {}) {
        level.objects = std::move(objects);
        level.objects.insert(level.objects.begin(), thing("Floor", {0, -.5f, 0}, {400, 1, 400}, Body::Fixed));
        sim = std::make_unique<Physics>(level), parts = std::make_unique<Components>(*sim);
        who = std::make_unique<Character>(*sim, at);
        begin();
    }
    void begin(const std::vector<int>& copies = {}) {
        static Jobs jobs;
        sounds = std::make_unique<Sounds>(level, false), world = std::make_unique<Regions>(level, *sim, *parts, *sounds, jobs), world->restoreCopies(copies);
        play(1);
    }
    Progress leave() { // As the player's program does it.
        auto p = progressOf("x", level.objects.size() - world->copies().second.size(), *sim, *parts, &*world);
        p.game = "1", p.kept = parts->kept();
        p.save("scripts-test.txt");
        return Progress::load("scripts-test.txt");
    }
    void goOn(Level next, const Progress& p) {
        who.reset(), world.reset(), sounds.reset(), parts.reset(), sim.reset();
        level = std::move(next);
        addCopies(level, p);
        sim = std::make_unique<Physics>(level), placeBodies(*sim, level, p);
        parts = std::make_unique<Components>(*sim, p.kept, &p.own.memory), who = std::make_unique<Character>(*sim, Vec3{});
        begin(p.copies);
    }
    ~Game() {
        size_t running = 0 - stopped;
        for (auto& o : level.objects)
            running += o.components.size();
        if (parts->running() != running)
            faults++, std::cerr << parts->running() << " of " << running << " components run in the level with " << level.objects[1].name << "\n";
    }
    Vec3 look() const { return heading(yaw) * std::cos(pitch) + Vec3{0, std::sin(pitch), 0}; }
    void play(int steps) {
        for (int i = 0; i < steps; i++) {
            const auto ahead = heading(yaw);
            const auto m = led({.side = stick.x, .ahead = stick.z, .yaw = yaw}, *parts);
            for (size_t k = 0; k < size_t(Act::Count); k++)
                parts->press(Act(k), keys.contains(Act(k)) || m.keys >> k & 1, "key");
            const auto wish = (ahead * m.ahead + Vec3{ahead.z, 0, -ahead.x} * m.side) * (fast ? parts->stride().run : parts->stride().speed);
            parts->steer(wish, look());
            velocity = walk(*who, velocity, wish, keys.contains(Act::Jump) && !i, dt, parts->stride());
            parts->step(dt * parts->slowed(), &*who);
            parts->settle(*who, velocity, home);
            world->update(who->feet());
            const auto [side, up] = parts->turned();
            yaw += side, pitch += up;
        }
    }
    void press(Act act, int steps = 3) { keys.insert(act), play(steps), keys.erase(act), play(2); }
    void go(Vec3 to) { who->place(to), velocity = {}, play(2); }
    Vec3 feet() const { return who->feet(); }
    Vec3 at(size_t i) const { return parts->position(i); }
    float kept(const char* name) const { return parts->kept(name); }
    float health(size_t i) const { return findComponent(parts->object(i), "HealthComponent")->values.at("now"); }
    bool gone(size_t i) const { return parts->hidden().contains(i); }
    bool shows(const std::string& words) {
        (void)parts->view(&*who, yaw, pitch, 70);
        auto all = parts->controls();
        return std::any_of(all.begin(), all.end(), [&](auto& c) { return c.second->settings.text.find(words) != words.npos; });
    }
};
void moves() {
    { // A camera from above, to the side: W goes away from it, also when the mouse turns.
        auto eye = spot("Eye", {-10, 12, -10}, {part("Camera")});
        eye.transform.rotation = {-.955f, -pi / 6, 0};
        Game g({rules({part("WalkAlongCameraComponent")}), eye});
        g.yaw = 2, g.pitch = .4f, g.play(1);
        g.stick.z = 1;
        for (int i = 0; i < 200; i++)
            g.yaw += .02f, g.play(2);
        CHECK(g.feet().z > 7 && std::abs(g.feet().x - g.feet().z) < .3f);
        CHECK(std::abs(g.yaw - pi / 4) < .01f && std::abs(g.pitch) < .01f);
    }
    { // A click on the ground: around a wall, through one that nobody sees, and the keys stop it.
        auto glass = thing("Glass", {0, 4, -4}, {20, 8, .2f}, Body::Fixed);
        auto step = thing("Step", {-9, .1f, 0}, {4, .2f, 4}, Body::Fixed); // A floor that nobody sees counts.
        glass.visible = step.visible = false;
        auto eye = spot("Eye", {-20, 20, -20}, {part("Camera", {{"flat", 20}})});
        eye.transform.rotation = {-.955f, -pi / 6, 0};
        Game g({rules({part("Navigation", {{"width", 30}, {"depth", 30}}), part("ClickToWalkComponent"), part("WalkAlongCameraComponent")}), eye, thing("Wall", {0, 1, 4}, {6, 2, .4f}, Body::Fixed), glass, step});
        const auto click = [&](Vec3 to) {
            const auto c = *g.parts->eye();
            const auto ahead = unit(c.target - c.eye), right = unit(cross(c.up, ahead)), up = cross(ahead, right);
            auto p = pointAt(c, dot(to - c.eye, right) / (c.ortho / 2 * 1.5f), dot(to - c.eye, up) / (c.ortho / 2), 1.5f);
            CHECK(length(cross(to - p.from, p.way)) < .01f);
            p.held = true, g.parts->point(p), g.play(5), p.held = false, g.parts->point(p);
        };
        g.play(5);
        CHECK(g.parts->cursorShows() && length(flat(g.feet())) < .1f);
        click({0, 0, 7}), g.play(1000);
        CHECK(length(flat(g.feet() - Vec3{0, 0, 7})) < .4f);
        click({0, 0, -2}), g.play(60), g.stick.x = 1, g.play(30), g.stick = {}, g.play(60);
        const auto there = g.feet();
        g.play(300);
        CHECK(length(g.feet() - there) < .05f && there.z > 3);
        click({-9, .2f, 0}), g.play(1500);
        CHECK(length(g.feet() - Vec3{-9, .2f, 0}) < .4f);
    }
    { // An upper floor goes while the player is in the room, and clicks go through it, and through the hole in a wall.
        auto room = thing("Room", {0, 1, 8}, {4, 2, 4}, Body::None), eye = spot("Eye", {0, 20, -20}, {part("Camera", {{"flat", 20}})});
        room.visible = false, eye.transform.rotation = {-pi / 4, 0, 0};
        auto upper = thing("Upper", {0, 3, 8}, {5, .2f, 7}, Body::Fixed, {part("OpenForPlayerComponent", {{"seconds", .1f}}, "Room")}), tree = thing("Tree", {0, 1.5f, -2}, {3, 3, .2f}, Body::Fixed, {part("OpenForPlayerComponent")});
        Game g({room, upper, tree, eye, rules({part("ClickToWalkComponent"), part("Navigation", {{"width", 30}, {"depth", 30}})})});
        const auto below = [&](Vec3 to) { return g.parts->seen(to + Vec3{0, 20, -20}, {0, -1, 1})->object; };
        const auto open = [&] { const auto it = g.parts->tints().find(2); return it == g.parts->tints().end() ? 0 : it->second.open; };
        g.play(3);
        CHECK(open() == 0 && below({0, 0, 8}) == 2 && below({0, 1, 0}) == 0 && below({1.4f, 1, -.6f}) == 3); // Object 0 is the floor.
        g.go({0, 0, 8}), g.play(6);
        CHECK(open() > .3f && open() < .9f);
        g.play(20);
        CHECK(open() == 1 && below({0, 0, 8}) == 0 && below({0, 1, 0}) == 3);
        g.go({0, 0, 0}), g.play(20);
        CHECK(open() == 0 && below({0, 0, 8}) == 2);
    }
    { // Each ground has its own steps, in the boxes that it names.
        const auto steps = [](const char* name, const char* boxes) { auto o = spot(name, {}, {part("FootstepAudioComponent", {{"step", .7f}}, boxes)}); return o.sound.file = "a.wav", o; };
        Game g({thing("Stone", {0, 1, 0}, {8, 2, 4}, Body::None), thing("Grass", {0, 1, 6}, {8, 2, 8}, Body::None), steps("Hard", "Stone"), steps("Soft", "Grass"), steps("All", "")});
        std::array<int, 3> heard{};
        const auto walk = [&](Vec3 from) {
            g.go(from), g.play(5), g.parts->sounds(), heard = {}, g.stick.x = 1;
            for (int i = 0; i < 120; i++) {
                g.play(1);
                for (auto& s : g.parts->sounds())
                    heard.at(s.object - 3)++;
            }
            g.stick = {};
        };
        walk({-3.5f, 0, 0});
        CHECK(heard[0] >= 3 && heard[1] == 0 && heard[2] == heard[0]);
        walk({-3.5f, 0, 6});
        CHECK(heard[0] == 0 && heard[1] >= 3 && heard[2] == heard[1]);
    }
    { // An old drawing over the floor: R holds it up, a click or E marks a place, and a click that is far away still walks.
        auto eye = spot("Eye", {0, 20, -20}, {part("Camera", {{"flat", 20}})});
        eye.transform.rotation = {-pi / 4, 0, 0};
        const auto place = [](const char* name, Vec3 at) { return thing(name, at, {1, 1, 1}, Body::None); };
        std::ofstream("survey.txt") << "sheet Low = Ground floor\r\nsheet High = Upper floor\n\nfind Old door = A door, bricked up\nlook Lamp = Only a lamp\nfirst = Look well\nagree = Both agree\n";
        const auto survey = spot("Survey", {}, {Component{.type = "SurveyComponent", .values = {{"reach", 4.f}}, .file = "survey.txt"}});
        const std::vector<Object> all{rules({part("Navigation", {{"width", 30}, {"depth", 30}}), part("ClickToWalkComponent"), part("WalkAlongCameraComponent")}), eye, survey, place("Low", {0, 0, 9}), place("High", {0, 3, 9}), place("Old door", {2, .5f, 0}), place("Lamp", {-2, .5f, 0})};
        Game g(all);
        const auto at = [&](Vec3 to) {
            const auto c = *g.parts->eye();
            const auto ahead = unit(c.target - c.eye), right = unit(cross(c.up, ahead)), up = cross(ahead, right);
            return pointAt(c, dot(to - c.eye, right) / (c.ortho / 2 * 1.5f), dot(to - c.eye, up) / (c.ortho / 2), 1.5f);
        };
        const auto click = [&](Vec3 to) {
            auto p = at(to);
            g.parts->point(p), g.play(3), p.held = true, g.parts->point(p), g.play(60), p.held = false, g.parts->point(p), g.play(3);
        };
        const size_t low = 4, high = 5; // Object 0 is the floor.
        g.play(3);
        CHECK(g.parts->hidden().contains(low) && g.parts->hidden().contains(high));
        g.press(Act::Reload);
        CHECK(!g.parts->hidden().contains(low) && g.parts->hidden().contains(high) && g.shows("Look well") && g.shows("Ground floor"));
        click({0, 0, 2});
        CHECK(g.shows("Both agree") && length(flat(g.feet())) < .05f);
        click({-2, 0, 0});
        CHECK(g.shows("Only a lamp") && !g.kept("mark Lamp") && !g.kept("mark Old door"));
        click({2, 0, 0});
        CHECK(g.shows("A door, bricked") && g.shows("Marked: Old door") && g.kept("mark Old door") == 1 && length(flat(g.feet())) < .05f);
        const auto saved = g.leave();
        g.goOn(g.level, saved);
        CHECK(g.kept("mark Old door") == 1 && g.shows("Marked: Old door") && !g.shows("Look well"));
        click({0, 0, 7}), g.play(1000);
        CHECK(length(flat(g.feet() - Vec3{0, 0, 7})) < .4f);
        g.press(Act::Reload);
        CHECK(g.parts->hidden().contains(low) && !g.shows("Ground floor"));
        // With E, and a click in recorded play.
        Game e(all);
        e.go({-1.4f, 0, 0}), e.press(Act::Reload), e.press(Act::Use);
        CHECK(e.shows("Only a lamp"));
        e.go({1.4f, 0, 0}), e.press(Act::Use);
        CHECK(e.kept("mark Old door") == 1);
        auto noted = all; // A paper beside the place does not take the key while the drawing is up.
        noted.push_back(place("Paper", {1.4f, 1, 0})), noted.back().components.push_back({.type = "NoteComponent", .values = {{"reach", 2.5f}, {"channel", 0.f}}, .text = "Title | Words"});
        Game n(noted);
        n.go({1.4f, 0, 0}), n.press(Act::Reload), n.press(Act::Use);
        CHECK(n.kept("mark Old door") == 1 && !n.kept("read Paper"));
        n.press(Act::Reload), n.press(Act::Use);
        CHECK(n.kept("read Paper") == 1);
        PlayRecord r{.level = "a.level", .start = {0, .1f, 0}, .moments = std::vector<PlayMoment>(120), .kept = {{"mark Old door", 1.f}}};
        for (size_t i = 60; i < 63; i++)
            r.moments[i].keys = 1 << int(Act::Reload);
        r.places.push_back({}), r.clicks[80] = {Vec3{2, 20, -20}, unit(Vec3{0, -1, 1}), true};
        r.save("survey.play");
        const auto again = PlayRecord::load("survey.play");
        const auto same = checkPlay(again, e.level);
        std::cout << (same.empty() ? "" : same + "\n");
        CHECK(same.empty() && again.clicks.size() == 1);
        std::filesystem::remove("survey.play"), std::filesystem::remove("survey.txt");
    }
    { // A book: papers to mark, to compare and to read as text, and an entry that leads to a place on two maps.
        std::ofstream("book.book") << "\xef\xbb\xbf# Pages\r\nperson Vag\nwhen knows Vag\nwords The chief\n\npaper One\nin Tube\nwords " << [] { std::string s = "First"; for (int i = 0; i < 400; i++) s += " word"; return s + " last"; }() << "\n"
            "paper Two\nin Tube\nwrong\nwords A sheet of 1994\npaper Old map\nwhen has maps\npicture old.png\nwords Streets\nspot Plot 8 = 10 10 20 20\nspot Plot 9 = 40 10 20 20\n"
            "paper New map\nwhen has maps\npicture new.png\nwords Blocks\nspot Core A = 10 50 20 20\nspot Core B = 40 25 20 20\n"
            "entry Row IX\nwhen has maps\nwords Ferryman's Row, IX\nstep Old map / Plot 9 = Find the plot | Count again\nstep New map / Core B = What is there now? | Not there\nfound It is core B\nentry 2\nwhen has maps\n"
            "group Tube\nask Mark what does not belong\nmiss Look at the dates\nright Three men, one year\n";
        const auto book = Book::load("book.book");
        CHECK(book.items.size() == 7 && book.pictures() == (std::vector<std::string>{"old.png", "new.png"}) && std::ranges::count(book.texts(), "Count again") == 1);
        const auto fails = [](const char* text) {
            std::ofstream("bad.book") << text;
            try {
                Book::load("bad.book");
            } catch (const std::exception& e) {
                return std::string(e.what());
            }
            return std::string();
        };
        CHECK(fails("paper A\npaper A\n").find("line 2") != std::string::npos && !fails("words Lost\n").empty() && !fails("paper A\nin Nothing\n").empty() && !fails("paper A\nspot B = 1 2 3\n").empty());
        CHECK(!fails("paper A\nspot B = 1 2 3 4\nentry C\nstep A / D = Where | No\n").empty() && fails("paper A\nspot B = 1 2 3 4\nentry C\nstep A / B = Where | No\n").empty());
        const auto notebook = spot("Notebook", {}, {Component{.type = "NotebookComponent", .values = {{"channel", 7.f}, {"during", 8.f}}, .file = "book.book"}});
        CHECK(picturesOf({.objects = {notebook}}).contains("old.png"));
        Game g({notebook});
        const auto screens = [&] { // As the program does it.
            std::vector<Control*> out;
            for (auto& [object, c] : g.parts->controls())
                out.push_back(c);
            return out;
        };
        const auto click = [&](const std::string& words, int which = 0) {
            for (auto* c : screens())
                if (c->kind == Control::Kind::Button && c->settings.text.find(words) != words.npos && which-- == 0) {
                    c->clicks++, g.play(2);
                    return true;
                }
            return false;
        };
        const auto fits = [&] { // Nothing goes over the edge of the screen.
            return std::ranges::all_of(screens(), [](auto* c) { return c->kind == Control::Kind::Canvas || (std::abs(c->of("x")) + c->of("width") / 2 <= 640 && std::abs(c->of("y")) + c->of("height") / 2 <= 360); });
        };
        g.play(3);
        CHECK(!g.shows("Papers") && !g.parts->on(8));
        g.parts->send(7, true), g.play(3);
        CHECK(g.parts->on(8));
        CHECK(g.shows("First word") && !g.shows("last") && !g.shows("People") && !g.shows("Old map") && g.shows("Mark what does not") && g.kept("read One") == 1 && !g.kept("read Two") && fits());
        for (int i = 0; i < 9 && !g.shows("last"); i++)
            click("More");
        CHECK(g.shows("last"));
        click("It does not belong");
        CHECK(g.kept("mark One") == 1 && g.shows("Look at the dates") && !g.kept("sorted Tube"));
        click("It belongs"), click("Put another");
        CHECK(!g.kept("mark One") && g.shows("First word") && g.shows("A sheet of 1994") && g.kept("read Two") == 1 && fits());
        click("It does not belong", 1);
        CHECK(g.kept("mark Two") == 1 && g.kept("sorted Tube") == 1 && g.shows("Three men") && !g.shows("It belongs"));
        g.parts->keep("has maps", 1), g.parts->keep("knows Vag", 1), g.play(2);
        CHECK(g.shows("People") && click("Entries") && g.shows("Lines that you cannot read yet: 1"));
        click("Core B"), click("Plot 8");
        CHECK(!g.kept("entry Row IX") && g.shows("Count again") && !g.shows("Core A"));
        click("Plot 9");
        CHECK(g.kept("entry Row IX") == 1 && g.shows("What is there now?") && g.shows("Core A") && !g.shows("Plot 8"));
        const auto pictures = [&] { return std::ranges::count_if(screens(), [](auto* c) { return !c->settings.file.empty(); }); };
        CHECK(pictures() == 1 && click("Lay on top") && pictures() == 2 && !click("Lay on top") && click("Put it away") && pictures() == 1);
        screens()[0]->open = false, g.play(2); // Esc, as Interface does it.
        CHECK(!g.parts->on(8) && !g.shows("Entries"));
        g.parts->send(7, false), g.play(2), g.parts->send(7, true), g.play(3);
        CHECK(g.parts->on(8) && !g.shows("What is there now?") && g.kept("read Old map") == 1); // The new paper first,
        click("Entries"), screens()[0]->open = false, g.play(2), g.parts->send(7, false), g.play(2), g.parts->send(7, true), g.play(3);
        CHECK(g.shows("What is there now?")); // and then the page where the player was.
        const auto saved = g.leave();
        g.goOn(g.level, saved), g.parts->letters(1.75f), g.play(2), g.parts->send(7, true), g.play(3);
        CHECK(g.kept("mark Two") == 1 && click("Entries") && g.shows("What is there now?") && fits());
        click("Core B");
        CHECK(g.kept("entry Row IX") == 2 && g.shows("It is core B") && !g.shows("Core A") && fits());
        click("Papers"), click("Old map"), click("See the paper"); // Large letters began with the text.
        CHECK(pictures() == 1 && screens().back()->kind == Control::Kind::Button);
        click("One"), click("Old map");
        for (auto* c : screens())
            if (c->kind == Control::Kind::Button && c->settings.text.empty()) {
                c->clicks++, g.play(2); // The upper left part of it becomes large.
                break;
            }
        CHECK(std::ranges::any_of(screens(), [](auto* c) { return !c->settings.file.empty() && c->from == std::array{0.f, 0.f, .5f, .5f}; }) && click("Whole paper"));
        std::filesystem::remove("book.book"), std::filesystem::remove("bad.book");
    }
    { // A click on a thing goes there and uses it, once. Another thing that is nearer to the way does not get it.
        auto eye = spot("Eye", {0, 20, -20}, {part("Camera", {{"flat", 20}})});
        eye.transform.rotation = {-pi / 4, 0, 0};
        const auto door = [](const char* name, Vec3 at, float channel) {
            return spot(name, at, {part("HighlightComponent", {}, name), part("Press", {{"channel", channel}, {"stay", 1}}, "Open")});
        };
        Game g({rules({part("Navigation", {{"width", 30}, {"depth", 30}}), part("ClickToWalkComponent"), part("WalkAlongCameraComponent")}), eye, door("Near", {1.5f, 0, 5}, 5), door("Far", {0, 0, 8}, 6)});
        const auto point = [&](Vec3 to, bool held) {
            const auto c = *g.parts->eye();
            const auto ahead = unit(c.target - c.eye), right = unit(cross(c.up, ahead)), up = cross(ahead, right);
            auto p = pointAt(c, dot(to - c.eye, right) / (c.ortho / 2 * 1.5f), dot(to - c.eye, up) / (c.ortho / 2), 1.5f);
            p.held = held, g.parts->point(p), g.play(3);
        };
        g.play(5), point({0, 1, 8}, false);
        CHECK(g.parts->picked() == 4 && g.shows("Far"));
        point({0, 1, 8}, true), point({0, 1, 8}, false), g.parts->point({}), g.play(1000);
        CHECK(g.parts->on(6) && !g.parts->on(5) && length(flat(g.feet() - Vec3{0, 0, 8})) < 2.2f);
        g.press(Act::Dash), g.play(600); // To the next one, without using it.
        CHECK(length(flat(g.feet() - Vec3{1.5f, 0, 5})) < 1 && !g.parts->on(5));
        g.press(Act::Use);
        CHECK(g.parts->on(5) && g.parts->on(6));
    }
    {
        Game g({rules({part("CrouchComponent")}), thing("Roof", {0, 1.6f, 10}, {10, .4f, 6}, Body::Fixed)});
        g.stick.z = 1, g.play(400);
        CHECK(g.feet().z < 7.2f); // Too high for it.
        g.keys = {Act::Crouch}, g.play(400);
        CHECK(g.feet().z > 8 && g.who->height() < 1);
        g.keys.clear(), g.play(30);
        CHECK(g.who->height() < 1.5f); // No room to stand up.
        CHECK(g.parts->view(&*g.who, 0, 0, 70)->eye.y < g.feet().y + 1.3f);
        g.play(700);
        CHECK(g.feet().z > 13 && g.who->height() == 1.75f);
        g.go({30, 0, 0}), g.fast = true, g.play(60);
        const float from = g.feet().z;
        g.keys = {Act::Crouch}, g.play(60);
        CHECK(g.feet().z - from > 3.3f); // Slides: faster than it runs.
    }
    {
        Game g({rules({part("GlidingComponent")})}, {0, 30, 0});
        g.keys = {Act::Jump}, g.play(480);
        CHECK(g.feet().y > 21 && g.feet().y < 25 && g.feet().z > 15);
        g.keys.clear(), g.play(120);
        CHECK(g.feet().y < 18);
    }
    {
        Game g({thing("High", {0, 12, 2}, {.3f, .3f, .3f}, Body::None, {part("ZiplineComponent", {}, "Low")}), thing("Low", {0, 4, 42}, {.3f, .3f, .3f}),
                thing("Tower", {0, 4.9f, 0}, {4, 9.8f, 4}, Body::Fixed)},
               {0, 9.8f, 1});
        g.press(Act::Use), g.play(240);
        CHECK(g.feet().z > 12 && g.feet().y > 4 && std::abs(g.feet().y + 2.1f - (12 - (g.feet().z - 2) * .2f)) < .1f);
        g.play(600);
        CHECK(g.feet().y < .1f && g.feet().z > 40 && !g.parts->hidden().contains(1));
    }
    { // Up a wall for a price that is paid once, with somebody who comes after, and down again.
        Game g({spot("Foot", {0, 0, 2}, {part("ClimbLineComponent", {{"done", 5}, {"during", 6}}, "pitons 1 = tally 1, Top")}), spot("Top", {0, 3, 3.6f}, {part("ClimbLineComponent", {}, "Foot")}),
                thing("Wall", {0, 1.5f, 6}, {8, 3, 6}, Body::Fixed), thing("Friend", {1, .5f, 0}, {.6f, 1, .6f}, Body::None, {part("CompanionFollowComponent")})},
               {0, 0, 1.5f});
        g.press(Act::Use), g.play(300);
        CHECK(g.feet().y < .1f && !g.parts->on(5)); // Not without a piton.
        g.parts->keep("pitons", 2), g.play(2), g.press(Act::Use), g.play(60);
        CHECK(g.feet().y > .4f && g.parts->on(6));
        g.play(400);
        CHECK(std::abs(g.feet().y - 3) < .1f && g.feet().z > 3.3f && g.parts->on(5) && !g.parts->on(6) && g.kept("pitons") == 1 && g.kept("tally") == 1);
        g.play(360);
        CHECK(g.parts->position(4).y > 2.9f);
        g.press(Act::Use), g.play(500);
        CHECK(g.feet().y < .1f && g.feet().z < 2.2f);
        g.press(Act::Use), g.play(500);
        CHECK(g.feet().y > 2.9f && g.kept("pitons") == 1);
    }
    { // A friend that was hidden comes in beside the player, however far away it was.
        Game g({thing("Friend", {0, .5f, 30}, {.6f, 1, .6f}, Body::None, {part("CompanionFollowComponent"), part("VisibilityComponent", {{"channel", 7}, {"hides", 0}})}),
                thing("Clock", {0, 0, 0}, {.1f, .1f, .1f}, Body::None, {part("TimerComponent", {{"seconds", 1}, {"lasts", 9}, {"channel", 7}})})});
        g.play(30);
        CHECK(g.parts->hidden().contains(1) && g.parts->position(1).z > 29);
        g.play(120);
        CHECK(!g.parts->hidden().contains(1) && length(g.parts->position(1) - g.feet()) < 4);
    }
    {
        Game g({hook({0, 9, 6}), ledge}, {0, 3.9f, 1.5f});
        g.press(Act::Use), g.stick.z = 1;
        float most = 0, low = 99;
        for (int i = 0; i < 240; i++)
            g.play(1), most = std::max(most, g.feet().z), low = std::min(low, g.feet().y);
        CHECK(most > 9 && low < 3 && low > .2f); // To the other side, without the floor.
        g.press(Act::Jump), g.play(400);
        CHECK(g.feet().y < .1f);
    }
    {
        Game g({rules({part("TeleportBlinkComponent")}), thing("Wall", {0, 2, 4}, {10, 4, .5f}, Body::Fixed)});
        g.press(Act::Dash);
        CHECK(g.feet().z > 2.8f && g.feet().z < 3.6f);
        g.play(250), g.yaw = pi, g.press(Act::Dash);
        CHECK(std::abs(g.feet().z + 3.6f) < .6f);
    }
    {
        Game g({rules({part("JetpackComponent"), part("FallDamageComponent", {{"damage", 5}}), part("HealthComponent", {{"most", 100}})})});
        g.press(Act::Jump, 20), g.press(Act::Jump, 200);
        CHECK(g.feet().y > 7 && g.kept("jet") < 25);
        g.play(300);
        CHECK(g.feet().y < .1f && g.kept("health") < 70 && g.kept("health") > 0 && g.kept("jet") > 50);
        const float before = g.kept("health");
        g.press(Act::Jump, 5), g.play(200);
        CHECK(g.kept("health") == before);
    }
    {
        Game g({thing("Ice", {0, .05f, 20}, {10, .1f, 40}, Body::Fixed, {part("IceFrictionComponent")})}, {0, .1f, 1});
        g.play(10), g.stick.z = 1, g.play(30);
        const float slow = g.feet().z;
        g.play(400), g.stick = {};
        const float from = g.feet().z;
        g.play(120);
        CHECK(slow < 1.45f && from > 5 && g.feet().z - from > 1);
    }
}
void rides() {
    {
        Game g({car({part("MountRiderComponent", {{"channel", 4}}, "Drive"), part("WheeledVehicleComponent", {{"channel", 2}}), part("FuelConsumptionComponent", {{"seconds", 20}, {"channel", 2}})})}, {-2.2f, 0, 0});
        g.play(120);
        CHECK(std::abs(g.at(1).y - .55f) < .12f && g.shows("Drive")); // On its springs.
        g.press(Act::Use);
        CHECK(g.parts->riding() == size_t(1) && length(g.feet() - g.at(1)) < .2f && g.parts->on(4));
        g.stick.z = 1, g.play(360);
        CHECK(g.at(1).z > 25 && std::abs(g.at(1).x) < .5f && std::abs(g.at(1).y - .55f) < .2f && g.kept("speed") > 50 && g.kept("fuel") < 90 && std::abs(g.yaw) < .05f);
        CHECK(length(g.parts->view(&*g.who, g.yaw, g.pitch, 70)->eye - g.at(1)) > 6);
        g.stick.x = 1, g.play(240);
        CHECK(g.at(1).x > 3 && g.yaw > .5f); // To the right, and the view turns along.
        g.stick = {}, g.play(700);
        CHECK(length(g.sim->velocity(1)) < 1);
        g.press(Act::Use);
        CHECK(!g.parts->riding() && !g.parts->on(4) && length(flat(g.feet() - g.at(1))) > 1 && g.feet().y < .2f);
        g.press(Act::Use), g.stick = {1, 0, 1}, g.play(2700);
        CHECK(g.kept("fuel") == 0 && !g.parts->on(2) && length(g.sim->velocity(1)) < 3);
    }
    {
        auto gun = thing("Gun", {0, .6f, 0}, {.4f, .4f, 1.6f}, Body::None, {part("TurretAimingComponent", {{"who", 2}, {"channel", 3}})});
        gun.parent = 1;
        Game g({car({part("MountRiderComponent"), part("WheeledVehicleComponent", {{"tracks", 1}, {"speed", 8}})}), gun}, {-2.2f, 0, 0});
        g.play(60), g.press(Act::Use);
        const auto was = g.at(1);
        g.stick.x = 1, g.play(120);
        CHECK(length(flat(g.at(1) - was)) < .6f && g.yaw > 1); // Turns on the spot.
        g.stick = {}, g.pitch = .3f, g.play(240);
        const auto m = g.parts->pose(2);
        CHECK(dot(unit(Vec3{m.m[8], m.m[9], m.m[10]}), g.look()) > .995f && g.parts->on(3));
    }
    {
        auto boat = thing("Boat", {0, 4, 0}, {2, .6f, 4}, Body::Dynamic, {part("MountRiderComponent"), part("BoatHullComponent")});
        boat.mass = 300;
        Game g({trigger(thing("Lake", {0, 2, 0}, {200, 4, 200}, Body::Fixed, {part("WaterVolumeComponent")})), boat}, {0, 4.4f, 0});
        g.play(120), g.press(Act::Use);
        CHECK(g.parts->riding() == size_t(2));
        g.stick.z = 1, g.play(360);
        CHECK(g.at(2).z > 12 && g.at(2).y > 3.4f && !g.parts->particles().empty());
        g.stick.x = 1, g.play(180);
        CHECK(g.yaw > .6f && g.at(2).x > 1);
    }
    {
        auto plane = thing("Plane", {0, .5f, -150}, {6, .6f, 5}, Body::Dynamic, {part("MountRiderComponent", {{"turns", 0}}), part("AircraftControlComponent")});
        plane.friction = .02f, plane.mass = 500;
        Game g({plane}, {-4, 0, -150});
        g.press(Act::Use), g.stick.z = 1, g.play(700);
        CHECK(g.kept("gas") == 100 && g.kept("speed") > 80);
        g.pitch = .4f, g.play(500);
        CHECK(g.at(1).y > 15);
        g.pitch = 0, g.yaw = pi / 2, g.play(700);
        CHECK(g.at(1).x > 40 && g.sim->velocity(1).x > 20 && g.at(1).y > 10);
    }
    {
        Game g({thing("Ship", {0, 1, 0}, {2, 1, 3}, Body::Dynamic, {part("MountRiderComponent", {{"turns", 0}}), part("SpaceshipComponent")})}, {-2, 0, 0});
        g.play(120);
        CHECK(std::abs(g.at(1).y - 1) < .1f);
        g.press(Act::Use), g.keys = {Act::Jump}, g.play(120), g.keys.clear(), g.play(300);
        const float high = g.at(1).y;
        CHECK(high > 10);
        g.yaw = pi / 2, g.play(200), g.stick.z = 1, g.play(120);
        CHECK(g.at(1).x > 6 && std::abs(g.at(1).y - high) < 1);
    }
    {
        Game g({car({part("MountRiderComponent"), part("WheeledVehicleComponent", {{"speed", 10}, {"power", 30}})}), thing("Wall", {0, 2, 12}, {20, 4, 1}, Body::Fixed)}, {-2.2f, 0, 0});
        g.press(Act::Use), g.stick.z = 1, g.play(400);
        CHECK(g.at(1).z < 11);
        g.home = {50, 0, 0}, g.parts->sendBack(), g.play(3);
        CHECK(length(g.feet() - Vec3{50, 0, 0}) < .5f && !g.parts->riding()); // Dies in the car.
    }
}
void fights() {
    {
        Game g({person("Foe", {0, 1, 1.4f}, {part("EnemyAIComponent", {{"every", .5f}, {"radius", 0}, {"angle", 360}}), life}),
                rules({part("ParryDeflectComponent", {{"window", .6f}, {"stun", 1}, {"damage", 30}}), part("HealthComponent")})}, {40, 0, 0});
        g.keys = {Act::Aim}, g.go({}), g.play(70);
        CHECK(g.kept("health") == 100 && g.health(1) == 70 && g.parts->tints().contains(1));
        g.keys.clear(), g.play(35);
        CHECK(g.kept("health") == 100); // It still stands still.
        g.play(200);
        CHECK(g.kept("health") < 100);
    }
    {
        Game g({person("Foe", {0, 1, 12}, {part("EnemyAIComponent", {{"radius", 0}, {"angle", 360}, {"damage", 0}}), life, part("StaggerPoiseComponent", {{"poise", 30}, {"seconds", 1}})})});
        g.play(60);
        const float moving = g.at(1).z;
        CHECK(moving < 11);
        g.parts->hurt(1, 20, {}), g.play(2), g.parts->hurt(1, 20, {}), g.play(4);
        const float stop = g.at(1).z;
        g.play(90);
        CHECK(std::abs(g.at(1).z - stop) < .05f && g.shows("* * *"));
        g.play(90);
        CHECK(g.at(1).z < stop - 1);
    }
    {
        Game g({rules({part("TimeDilationComponent", {{"when", 1}, {"seconds", 1}}), part("StealthVisibilityComponent"), part("CrouchComponent")})});
        CHECK(std::abs(g.parts->concealed() - 1) < .01f || g.kept("seen") == 60);
        g.keys = {Act::Dash}, g.play(60);
        CHECK(std::abs(g.parts->slowed() - .3f) < .01f);
        g.play(400);
        CHECK(g.parts->slowed() == 1);
        g.keys = {Act::Crouch}, g.play(60);
        CHECK(g.kept("seen") == 30);
    }
    {
        auto foe = [](float x) { return person("Foe", {x, 1, 12}, {part("EnemyAIComponent", {{"radius", 0}, {"angle", 360}, {"sees", 14}, {"damage", 0}, {"channel", 3}, {"marks", 1}})}); };
        Game g({foe(0), rules({part("StealthVisibilityComponent", {{"still", .3f}}), part("NoiseEmitterComponent", {{"channel", 9}})})});
        g.play(60);
        CHECK(!g.parts->on(3));
        g.parts->send(9, true), g.play(30);
        CHECK(g.parts->on(3) && g.shows("?"));
        g.stick.x = 1, g.play(60);
        CHECK(g.shows("!"));
    }
    {
        auto emitter = thing("Emitter", {-5, 1, 3}, {.2f, .2f, .2f}, Body::None, {part("LaserBeamComponent", {{"alarm", 5}, {"damage", 50}})});
        emitter.transform.rotation.y = -pi / 2;
        Game g({emitter, rules({part("HealthComponent")})});
        g.play(60);
        CHECK(!g.parts->on(5) && g.kept("health") == 100 && g.parts->particles().size() == 1);
        g.go({0, 0, 3}), g.play(60);
        CHECK(g.parts->on(5) && g.kept("health") < 90);
        g.go({0, 0, 0}), g.play(5);
        CHECK(!g.parts->on(5));
    }
    {
        Game g({thing("Mine", {0, .1f, 5}, {.5f, .2f, .5f}, Body::Fixed, {part("TrapTriggerComponent", {{"channel", 6}}), part("ExplosionComponent", {{"channel", 6}, {"damage", 40}, {"radius", 4}})}),
                thing("Fire", {20, .5f, 0}, {1, 1, 1}, Body::Fixed, {part("AuraComponent", {{"who", 2}, {"damage", 10}, {"reach", 3}})}), person("Post", {21, 1, 1.5f}),
                rules({part("HealthComponent")})});
        g.play(240);
        CHECK(!g.gone(1));
        g.go({0, 0, 3.4f}), g.play(30);
        CHECK(!g.gone(1) && !g.parts->on(6));
        g.play(60);
        CHECK(g.gone(1) && g.kept("health") < 100);
        const float before = g.kept("health"), post = g.health(3);
        g.go({22, 0, 0}), g.play(240);
        CHECK(std::abs(before - g.kept("health") - 20) < 6 && std::abs(post - g.health(3) - 20) < 6);
    }
    {
        auto post = [](float z) { return person("Post", {3, 1, z}); };
        Game g({post(0), post(3), post(6), post(30), rules({part("ChainLightningComponent", {{"part", 50}})})});
        g.parts->hurt(1, 40, {}), g.play(6);
        CHECK(g.health(1) == 60 && g.health(2) == 80 && g.health(3) == 90 && g.health(4) == 100);
        g.play(60);
        CHECK(g.health(1) == 60 && g.health(2) == 80);
    }
    {
        Game g({person("King", {0, 1, 10}, {life, part("BossPhaseComponent", {{"fight", 2}, {"channel_1", 3}, {"channel_2", 4}}, "The King")}),
                thing("Chest", {-10, .5f, 0}, {1, 1, 1}, Body::Fixed, {part("MimicDisguiseComponent", {{"channel", 5}}), part("EnemyAIComponent", {{"damage", 0}, {"angle", 360}, {"radius", 0}})})});
        g.play(60);
        CHECK(g.parts->on(2) && g.shows("The King") && !g.parts->on(3) && length(g.at(2) - Vec3{-10, .5f, 0}) < .01f);
        g.parts->hurt(1, 40, {}), g.play(3);
        CHECK(g.parts->on(3) && !g.parts->on(4));
        g.parts->hurt(1, 70, {}), g.parts->hurt(2, 1, {}), g.play(60);
        CHECK(!g.parts->on(2) && !g.shows("The King") && g.parts->on(5) && g.at(2).x > -9);
    }
    {
        Game g({rules({part("DirectorAIDifficultyComponent", {{"calm", 1}, {"fight", 2}, {"channel", 7}}), part("HealthComponent")})});
        g.play(130);
        CHECK(g.parts->on(7));
        g.parts->hurt(player, 80, {}), g.play(5);
        CHECK(!g.parts->on(7));
        g.play(150);
        CHECK(!g.parts->on(7)); // A longer rest.
    }
    {
        Game g({person("Foe", {0, 1, 7}), thing("Dog", {2, .5f, -2}, {.6f, 1, .6f}, Body::None, {part("CompanionFollowComponent", {{"damage", 60}}, "Foe")})});
        g.play(400);
        CHECK(g.gone(1));
        g.go({20, 0, 0}), g.play(700);
        CHECK(std::abs(length(flat(g.at(2) - g.feet())) - 2.5f) < .5f && std::abs(g.at(2).y - .5f) < .05f);
    }
    { // A shot that gets stronger, a bullet that finds its way, one that bounces, and a hit from behind.
        Game g({person("Foe", {0, 1, 10}), rules({part("WeaponComponent", {{"charge", .5f}, {"damage", 10}, {"spread", 0}})})});
        g.pitch = -.05f, g.keys = {Act::Attack}, g.play(90);
        CHECK(g.health(1) == 100);
        g.keys.clear(), g.play(5);
        CHECK(g.health(1) == 70);
    }
    {
        Game g({person("Foe", {6, 1, 14}), rules({part("WeaponComponent", {{"speed", 12}}, "Shot")}),
                thing("Shot", {}, {.2f, .2f, .2f}, Body::Dynamic, {part("ProjectileComponent", {{"homing", 180}})})});
        g.press(Act::Attack), g.play(240);
        CHECK(g.health(1) == 80);
    }
    {
        Game g({person("Foe", {0, 1, 1.5f}), rules({part("MeleeComboComponent", {{"behind", 3}, {"damage", 10}})})});
        g.press(Act::Attack);
        CHECK(g.health(1) == 70);
        g.go({0, 0, 3}), g.yaw = pi, g.play(120), g.press(Act::Attack);
        CHECK(g.health(1) == 60);
    }
}
void worlds() {
    {
        Game g({rules({part("NeedsComponent", {{"seconds", 1}, {"back", 2}, {"channel", 3}}, "air"), part("HealthComponent")})});
        CHECK(g.kept("air") == 100);
        g.parts->send(3, true), g.play(250);
        CHECK(g.kept("air") == 0 && g.kept("health") < 100);
        g.parts->send(3, false), g.play(130);
        CHECK(std::abs(g.kept("air") - 54) < 3);
    }
    {
        Game g({person("Guide", {0, 1, 4}, {part("DialogueBarkComponent", {}, "Hello there | Nice day")}), thing("Letter", {1, 1, 1}, {.3f, .3f, .3f}, Body::None, {part("NoteComponent", {{"channel", 4}}, "Dear friend | Come to the old mill")}),
                rules({part("AchievementTrackerComponent", {{"channel", 5}}, "coins 10 = Rich"), part("TutorialPromptComponent", {{"key", 3}, {"channel", 6}}, "Jump"), part("CrosshairSpreadComponent"), part("CompassBarComponent", {}, "Letter")})});
        g.play(10);
        CHECK((g.shows("Hello there") || g.shows("Nice day")) && g.shows("Jump") && g.shows("NE") && !g.shows("old mill") && !g.shows("Rich"));
        g.press(Act::Use);
        CHECK(g.shows("old mill") && g.parts->on(4) && g.parts->kept("read Letter") == 1);
        g.press(Act::Use);
        CHECK(!g.shows("old mill"));
        g.parts->keep("coins", 10), g.press(Act::Jump);
        CHECK(g.shows("Rich") && g.parts->on(5) && g.parts->on(6) && !g.shows("Jump"));
        g.play(600);
        CHECK(!g.shows("Rich"));
    }
    {
        Game g({thing("Home", {-10, .5f, 0}, {1, 1, 1}, Body::Fixed), thing("Shop", {10, .5f, 0}, {1, 1, 1}, Body::Fixed), thing("Baker", {0, 1, 3}, {.6f, 2, .6f}, Body::None, {part("DayScheduleComponent", {{"speed", 6}}, "8 Shop, 18 Home")}),
                rules({part("Day", {{"hour", 7}, {"minutes", .25f}})})}, {0, 0, -20});
        g.play(55);
        CHECK(g.at(3).x < -1); // From yesterday it is still at home.
        g.play(600);
        CHECK(length(flat(g.at(3) - g.at(2))) < 1.8f);
    }
    {
        auto man = [](float x) { return thing("Man", {x, 1, -6}, {.6f, 2, .6f}, Body::None, {part("FormationSlotComponent")}); };
        Game g({man(-3), man(-1), man(1), man(3)});
        g.stick.z = 1, g.play(700);
        const auto to = g.feet();
        for (size_t i : {1, 2, 3, 4})
            CHECK(length(flat(g.at(i) - to)) < 7.5f && g.at(i).z < to.z - 1);
        CHECK(length(g.at(1) - g.at(2)) > 1.5f && length(g.at(3) - g.at(4)) > 1.5f);
    }
    {
        auto wall = [] { return thing("Wall", {0, -20, 0}, {2, 1, .5f}, Body::Fixed, {life}); };
        Game g({wall(), wall(), wall(), rules({part("GridPlacementComponent", {}, "wood 2 = Wall")})});
        CHECK(g.gone(1) && g.gone(2));
        g.pitch = -.4f, g.play(2), g.press(Act::Attack);
        CHECK(g.gone(1)); // No wood.
        g.parts->keep("wood", 4), g.press(Act::Attack);
        CHECK(!g.gone(1) && g.kept("wood") == 2 && std::abs(g.at(1).y - .5f) < .01f && std::abs(g.at(1).x - std::floor(g.at(1).x) - .5f) < .01f);
        g.press(Act::Attack);
        CHECK(!g.gone(2) && length(g.at(1) - g.at(2)) > .4f && g.kept("wood") == 0);
    }
    {
        Game g({thing("Tree", {0, 1, 1.5f}, {.6f, 2, .6f}, Body::Fixed, {part("ResourceNodeComponent", {{"holds", 2}, {"back", 1}}, "wood")}), thing("Mill", {10, 1, 0}, {1, 1, 1}, Body::Fixed, {part("ProductionQueueComponent", {{"every", 1}, {"channel", 8}}, "wood 2 = plank 1"), part("PowerGridComponent", {{"channel", 8}, {"makes", -5}})}),
                thing("Wheel", {15, 1, 0}, {1, 1, 1}, Body::Fixed, {part("PowerGridComponent", {{"makes", 4}})}), spot("Panel", {20, 1, 0}, {part("PowerGridComponent", {{"makes", 4}}), part("VisibilityComponent", {{"channel", 9}})}),
                rules({part("MeleeComboComponent", {{"every", .1f}})}), thing("Wheat", {-5, .5f, 0}, {.4f, 1, .4f}, Body::None, {part("CropGrowthComponent", {{"seconds", 2}}, "wheat")})});
        g.press(Act::Attack), g.play(20), g.press(Act::Attack), g.play(20);
        CHECK(g.kept("wood") == 2 && g.gone(1));
        g.play(140);
        CHECK(!g.gone(1) && !g.parts->on(8) && g.kept("plank") == 0);
        g.parts->send(9, true), g.play(200);
        CHECK(g.parts->on(8) && g.kept("plank") == 1 && g.kept("wood") == 0 && std::abs(g.parts->object(6).transform.scale.y - 1) < .01f);
        g.go({-5, 0, -1}), g.press(Act::Use);
        CHECK(g.kept("wheat") == 3 && g.parts->object(6).transform.scale.y < .3f && std::abs(g.at(6).y - g.parts->object(6).transform.scale.y / 2) < .01f);
    }
    {
        std::vector<Object> all{spot("Field", {0, 20, 0}, {part("FoliageScatterComponent", {{"gap", 2}, {"seed", 7}}, "Rock")})};
        for (int i = 0; i < 12; i++)
            all.push_back(thing("Rock", {0, -9, 0}, {1, 1, 1}));
        Game g(all, {50, 0, 0}), h(all, {50, 0, 0});
        for (size_t i = 2; i < 14; i++) {
            CHECK(!g.gone(i) && std::abs(g.at(i).y - .5f) < .05f && std::abs(g.at(i).x) <= 10 && length(g.at(i) - h.at(i)) < .001f);
            for (size_t k = 2; k < i; k++)
                CHECK(length(g.at(i) - g.at(k)) > 1.99f);
        }
    }
    {
        Game g({spot("Hole", {0, 1, 10}, {part("GravityWellComponent", {{"pull", 60}})}), thing("Ball", {4, 1, 10}, {.5f, .5f, .5f}, Body::Dynamic, {part("TrailRendererComponent")}),
                trigger(thing("Fan", {30, 5, 0}, {4, 10, 4}, Body::Fixed, {part("WindZoneComponent", {{"x", 0}, {"y", 5}, {"gusts", 0}})})), thing("Leaf", {31, 1, 0}, {.4f, .4f, .4f}, Body::Dynamic),
                spot("Cave", {-30, 0, 0}, {part("PostProcessVolumeComponent", {{"light", .5f}, {"fog", .05f}, {"reach", 5}, {"fade", .5f}})})});
        g.play(90);
        CHECK(g.at(2).x < 3 && !g.parts->particles().empty() && g.at(4).y > 2 && g.parts->mood({}) == PostSettings{});
        g.go({30, 0, 0}), g.play(200);
        CHECK(g.feet().y > 5);
        g.go({-30, 0, 0}), g.play(90);
        CHECK(std::abs(g.parts->mood({}).exposure - .5f) < .01f && std::abs(g.parts->mood({}).fog - .05f) < .001f);
    }
    {
        Game g({spot("Swamp", {-30, 0, 0}, {part("PostProcessVolumeComponent", {{"color", .2f}, {"contrast", 1.5f}, {"warmth", -.6f}, {"corners", .8f}, {"reach", 10}, {"edge", 6}, {"fade", .1f}})})});
        const PostSettings own{.contrast = 2, .saturation = 2, .vignette = .5f, .warmth = -.1f};
        g.go({-19, 0, 0}), g.play(30);
        CHECK(g.parts->mood(own) == own);
        g.go({-23, 0, 0}), g.play(30);
        CHECK(std::abs(g.parts->mood(own).saturation - 1.2f) < .1f && std::abs(g.parts->mood(own).warmth + .4f) < .04f);
        g.go({-30, 0, 0}), g.play(30);
        const auto look = g.parts->mood(own);
        CHECK(std::abs(look.saturation - .4f) < .001f && look.contrast == 3 && std::abs(look.warmth + .7f) < .001f && look.vignette == 1);
        look.validate();
    }
    {
        Game g({person("Foe", {1, 1, 10}), rules({part("AimAssistComponent")}), rules({part("GhostReplayComponent", {{"channel", 2}})}),
                rules({part("BountyWantedComponent", {{"more", 1}, {"cools", 1}, {"channel", 20}}, "Foe")})});
        g.keys = {Act::Aim}, g.play(240);
        CHECK(std::abs(g.yaw - .1f) < .02f);
        g.keys.clear(), g.parts->hurt(1, 1, {}), g.play(2), g.parts->hurt(1, 1, {}), g.play(3);
        CHECK(g.kept("wanted") == 2 && g.parts->on(20) && g.parts->on(21));
        g.play(130);
        CHECK(g.kept("wanted") == 1 && !g.parts->on(21));
        g.go({0, 0, 0}), g.yaw = 0, g.parts->send(2, true), g.stick.x = 1, g.play(240);
        CHECK(g.gone(3));
        g.parts->send(2, false), g.play(5), g.stick = {}, g.go({0, 0, 0}), g.parts->send(2, true), g.play(120);
        CHECK(!g.gone(3) && std::abs(g.at(3).x - 3) < .5f && std::abs(g.kept("best") - 2) < .15f);
    }
    {
        std::vector<Object> all{thing("Stop", {0, 1, 0}, {1, 1, 1}), thing("Stop", {0, 1, 30}, {1, 1, 1})};
        for (float ahead : {0.f, 4.f})
            all.push_back(thing("Wagon", {}, {1, 1, 3}, Body::None, {part("SplineFollowerComponent", {{"loop", 0}, {"ahead", ahead}}, "Stop")}));
        Game g(all, {20, 0, 0});
        g.play(120);
        CHECK(std::abs(g.at(4).z - g.at(3).z - 4) < .1f);
    }
}
void many() { // What goes wrong only with more than one.
    const auto post = [](Vec3 at) { return person("Post", at, {part("HealthComponent", {{"who", 1}, {"most", 1000}})}); };
    { // The second ChainLightning stops, so that they do not answer each other.
        const auto chain = rules({part("ChainLightningComponent", {{"part", 50}})});
        Game g({post({0, 1, 20}), post({3, 1, 20}), post({6, 1, 20}), chain, chain});
        g.stopped = 1;
        g.parts->hurt(1, 80, {}), g.play(10);
        CHECK(g.health(1) == 920 && g.health(2) == 960 && g.health(3) == 980);
    }
    { // E goes to the nearest one only.
        auto shop = [](float x, const char* deal) { return thing("Shop", {x, 1, 1}, {.5f, 1, .5f}, Body::Fixed, {part("TradeComponent", {}, deal)}); };
        auto button = thing("Button", {.9f, 1, 1.5f}, {.2f, .2f, .2f}, Body::None, {part("Press", {{"channel", 5}, {"near", 5}, {"stay", 1}}, "Push")});
        Game g({shop(-.5f, "coins 5 = sword 1"), shop(.6f, "coins 5 = shield 1"), button});
        g.parts->keep("coins", 20), g.play(2), g.press(Act::Use);
        CHECK(g.kept("coins") == 15 && g.kept("sword") == 1 && g.kept("shield") == 0 && !g.parts->on(5));
        g.go({1.2f, 0, 1.8f}), g.press(Act::Use);
        CHECK(g.kept("coins") == 15 && g.parts->on(5));
        g.press(Act::Use);
        CHECK(!g.parts->on(5));
        g.parts->keep("coins", 0), g.go({}), g.press(Act::Use); // The nearest one says what is missing, and no other takes the key.
        CHECK(g.kept("sword") == 1 && !g.parts->on(5) && g.shows("You need"));
    }
    { // Two hooks: one rope at a time, and from one to the next.
        Game g({hook({0, 9, 6}), hook({1.5f, 9, 8}), ledge}, {0, 3.9f, 1.5f});
        const auto fastest = [&](int steps) {
            float top = 0;
            for (int i = 0; i < steps; i++) {
                const auto was = g.feet();
                g.play(1), top = std::max(top, length(g.feet() - was) * 120);
            }
            return top;
        };
        g.press(Act::Use);
        CHECK(fastest(100) < 31);
        g.press(Act::Use), g.press(Act::Use);
        CHECK(fastest(100) < 31);
    }
    { // The sword leaves out the car that the player sits in, and E only gets out.
        Game g({car({part("MountRiderComponent"), part("WheeledVehicleComponent"), life}), rules({part("MeleeComboComponent")}), post({1.8f, 1, 0}), thing("Shop", {0, 1, 1}, {.2f, .2f, .2f}, Body::None, {part("TradeComponent", {}, " = gift 1")})}, {-2.2f, 0, -.5f});
        g.play(60), g.press(Act::Use);
        CHECK(g.parts->riding() == 1 && g.kept("gift") == 0);
        g.yaw = pi / 2, g.play(2), g.press(Act::Attack);
        CHECK(g.health(1) == 100 && g.health(3) < 1000);
        g.press(Act::Use);
        CHECK(!g.parts->riding() && g.kept("gift") == 0);
    }
    { // Nets: one with enough, one without, and one that joins when a pole comes.
        std::vector<Object> all;
        auto pole = [&](float x, float makes, int channel) { all.push_back(spot("Pole", {x, 1, 20}, {part("PowerGridComponent", {{"makes", makes}, {"reach", 5}, {"channel", float(channel)}})})); };
        pole(0, 3, 0), pole(4, -2, 1), pole(12, -2, 2), pole(8, 2, 0);
        Game g(all);
        CHECK(g.parts->on(1) && g.parts->on(2));
        g.parts->show(4, false), g.play(40);
        CHECK(g.parts->on(1) && !g.parts->on(2));
        g.parts->show(1, false), g.play(40);
        CHECK(!g.parts->on(1) && !g.parts->on(2));
        g.parts->show(4, true), g.parts->show(1, true), g.play(40);
        CHECK(g.parts->on(1) && g.parts->on(2));
    }
    { // 200 poles. Each worked out all nets by itself: 3.5 seconds in one step.
        std::vector<Object> all;
        for (int i = 0; i < 200; i++)
            all.push_back(thing("Pole", {float(i % 20) * 5, 1, 20 + float(i / 20) * 5}, {1, 1, 1}, Body::Fixed, {part("PowerGridComponent", {{"makes", 1}})}));
        Game g(all);
        CHECK(timeOf([&] { g.play(120); }) < 2000);
    }
    { // A wall does not go into another one, or into a house. Next to it is fine, and so is a slope below it.
        auto wall = [] { return thing("Wall", {0, -20, 0}, {3, 3, .3f}, Body::Fixed, {life}); };
        auto slope = thing("Slope", {30, 4, 0}, {20, 1, 20}, Body::Fixed);
        slope.transform.rotation.x = .2f;
        Game g({wall(), wall(), wall(), rules({part("GridPlacementComponent", {}, "Wall")}), thing("House", {.5f, 1.5f, -3.9f}, {6, 3, 1}, Body::Fixed), slope});
        const auto look = [&](float x, float z) { g.yaw = std::atan2(x, z), g.pitch = -std::atan2(1.5f, std::hypot(x, z)), g.play(2), g.press(Act::Attack); };
        look(.5f, 4.5f);
        CHECK(!g.gone(1) && std::abs(g.at(1).x - .5f) < .01f && std::abs(g.at(1).z - 4.5f) < .01f);
        look(2.6f, 4.5f);
        CHECK(g.gone(2) && g.shows("No room"));
        look(3.5f, 4.5f);
        CHECK(!g.gone(2) && std::abs(g.at(2).x - 3.5f) < .01f);
        look(.5f, -3.5f);
        CHECK(g.gone(3));
        g.go({30, 4.8f, 0}), g.play(30), look(.5f, 3);
        CHECK(!g.gone(3) && g.at(3).y > 4);
    }
    { // Digging collects what goes, and building needs it.
        Game g({rules({part("DigComponent", {{"radius", 1}, {"material", 1}}, "earth, stone")}),
                thing("Cliff", {0, 4, 8}, {10, 8, 10}, Body::Fixed, {part("Voxels", {{"ground", 1}, {"hills", 0}, {"top", 0}})})});
        g.play(2), g.press(Act::Aim);
        CHECK(g.shows("Dig") && g.kept("stone") == 0);
        g.press(Act::Attack);
        const float stone = g.kept("stone");
        CHECK(stone > 1.5f && stone < 3 && g.kept("earth") == 0);
        g.play(30), g.press(Act::Aim);
        CHECK(g.kept("stone") < stone && !g.parts->cell({-3, -5, 0}, {0, 0, 1}, 9));
    }
    { // Two slow motions at once still count real seconds.
        Game g({rules({part("TimeDilationComponent", {{"when", 1}, {"times", .2f}, {"seconds", 1}}), part("TimeDilationComponent", {{"when", 2}, {"times", .2f}, {"seconds", 1}})})});
        g.keys = {Act::Dash, Act::Aim}, g.play(60);
        CHECK(g.parts->slowed() < .1f);
        g.play(120);
        CHECK(g.parts->slowed() == 1);
    }
}
void copies() {
    const auto wall = thing("Wall", {0, -20, 0}, {2, 1, .5f}, Body::Fixed, {life});
    auto flag = thing("Flag", {0, 1, 0}, {.5f, .5f, .5f});
    flag.parent = 1;
    Game g({wall, flag, rules({part("GridPlacementComponent", {{"copies", 3}}, "Wall")})});
    Level start;
    start.objects.assign(g.level.objects.begin(), g.level.objects.begin() + 4);
    CHECK(g.level.objects.size() == 8 && g.level.objects[4].name == "Wall" && g.level.objects[7].parent == 6 && g.gone(4) && g.gone(7));
    g.pitch = -.4f, g.play(2), g.press(Act::Attack);
    g.go({20, 0, 0}), g.press(Act::Attack), g.go({40, 0, 0}), g.press(Act::Attack);
    CHECK(!g.gone(1) && !g.gone(4) && !g.gone(5) && !g.gone(6) && g.shows("No pieces left"));
    CHECK(length(g.at(4) - g.at(1)) > 10 && std::abs(g.at(7).x - g.at(6).x) < .1f && g.at(7).y > g.at(6).y + .9f);
    CHECK(g.sim->raycast(g.at(6) + Vec3{0, 5, 0}, {0, -1, 0}, 10)->object == 6); // It is solid.
    g.parts->hurt(4, 1000, {}), g.play(4);
    CHECK(g.gone(4) && !g.gone(1) && !g.gone(6)); // Only this one.
    // The player goes on another day, two times.
    for (int k = 0; k < 2; k++) {
        const auto was = g.at(6);
        const auto saved = g.leave();
        CHECK(saved.copies == std::vector<int>({1, 1}));
        g.goOn(start, saved), g.play(5);
        CHECK(g.level.objects.size() == 8 && !g.gone(1) && g.gone(4) && !g.gone(6) && !g.gone(7) && length(g.at(6) - was) < .001f && g.sim->raycast(was + Vec3{0, 5, 0}, {0, -1, 0}, 10)->object == 6);
    }
    { // A copy goes for good, and the next one gets its place. The others stay as they are, also on another day.
        g.parts->discard(4), g.play(1);
        CHECK(g.world->copies().first == std::vector<int>({1}) && !g.gone(6) && g.level.objects[6].name == "Wall");
        const auto was = g.at(6);
        const auto saved = g.leave();
        CHECK(saved.copies == std::vector<int>({1}));
        g.goOn(start, saved), g.play(5);
        CHECK(g.level.objects.size() >= 6 && g.level.objects[5].parent == 4 && length(g.at(4) - was) < .001f);
    }
    {
        Game r({wall, flag, rules({part("CopyTest")})});
        const auto make = [&](int count) { copiesWanted = count, r.play(2); };
        make(2);
        CHECK(r.level.objects.size() == 8 && r.level.objects[7].parent == 6);
        r.parts->discard(4), r.play(1);
        CHECK(r.level.objects[4].name == "(empty)" && r.world->copies().first == std::vector<int>({1}));
        make(1);
        CHECK(r.level.objects.size() == 8 && r.level.objects[4].name == "Wall" && r.level.objects[5].parent == 4 && r.level.objects[7].parent == 6);
        for (int i = 0; i < 50; i++)
            r.parts->discard(4), r.play(1), make(1);
        CHECK(r.level.objects.size() == 8 && r.world->copies().second.size() == 4);
        r.parts->bring(4, {5, .5f, 5}), r.play(2);
        CHECK(r.sim->raycast({5, 5, 5}, {0, -1, 0}, 10)->object == 4 && !r.gone(5));
        r.parts->discard(1), r.play(1); // Not a copy: it only hides.
        CHECK(r.gone(1) && r.level.objects[1].name == "Wall");
    }
    std::filesystem::remove("scripts-test.txt");
    {
        const double took = timeOf([] {
            Game f({spot("Field", {0, 20, 0}, {part("FoliageScatterComponent", {{"gap", 1}, {"wide", 200}, {"deep", 200}, {"copies", 1000}}, "Tree")}), person("Tree", {0, -9, 0})}, {150, 0, 0});
            CHECK(f.level.objects.size() == 1002 && f.kept("placed") == 1000);
        });
        std::cout << "1000 copies: " << took << " ms\n";
    }
    { // Bullets and enemies from one of each, and a level that is full.
        auto ball = thing("Ball", {0, -9, 0}, {.3f, .3f, .3f}, Body::Dynamic, {part("ProjectileComponent")});
        Game s({rules({part("WeaponComponent", {{"every", .1f}, {"copies", 6}}, "Ball")}), ball, thing("Box", {0, -9, 5}, {1, 1, 1}, Body::Dynamic),
                spot("Nest", {30, 4, 30}, {part("SpawnerComponent", {{"every", .1f}, {"copies", 5}}, "Box")})});
        s.keys = {Act::Attack}, s.play(120);
        size_t balls = 0, boxes = 0;
        for (size_t i = 1; i < s.level.objects.size(); i++)
            balls += s.level.objects[i].name == "Ball" && !s.gone(i), boxes += s.level.objects[i].name == "Box" && !s.gone(i);
        CHECK(balls >= 5 && boxes == 5);
        std::vector<Object> many(maxObjects - 3, thing("Dust", {}, {1, 1, 1}));
        many.push_back(spot("Nest", {30, 4, 30}, {part("SpawnerComponent", {{"copies", 5}}, "Box")}));
        many.push_back(thing("Box", {0, -9, 5}, {1, 1, 1}, Body::Dynamic));
        Game full(many);
        CHECK(full.level.objects.size() == maxObjects);
    }
}
void crowds() {
    const auto closest = [](Game& g, size_t from) {
        float least = 99;
        for (size_t i = from; i < g.level.objects.size(); i++)
            for (size_t k = from; k < i; k++)
                least = std::min(least, length(flat(g.at(i) - g.at(k))));
        return least;
    };
    const auto closestIn = [&](Game& g, size_t from, int rounds) { // While they walk.
        float least = 99;
        for (int i = 0; i < rounds; i++)
            g.play(10), least = std::min(least, closest(g, from));
        return least;
    };
    const auto floor = rules({part("Navigation", {{"width", 30}, {"depth", 30}})});
    const auto walker = [](Vec3 at, const char* goal) { return thing("Bean", at, {.8f, 1.8f, .8f}, Body::None, {part("Agent", {{"speed", 3}, {"stop", 1}, {"arrived", 5}}, goal)}); };
    const auto mark = [](const char* name, Vec3 at) { return thing(name, at, {.1f, .1f, .1f}); };
    { // Two that meet in a corridor go to the same side, and both arrive.
        Game g({thing("Left", {-2, 1, 0}, {1, 2, 10}, Body::Fixed), thing("Right", {2, 1, 0}, {1, 2, 10}, Body::Fixed), floor, mark("North", {0, 0, 9}), mark("South", {0, 0, -9}), walker({0, .9f, -8}, "North"), walker({0, .9f, 8}, "South")}, {14, 0, 14});
        const float least = closestIn(g, 6, 100);
        CHECK(least > .7f && least < 1.5f);
        CHECK(length(flat(g.at(6) - Vec3{0, 0, 9})) < 1.1f && length(flat(g.at(7) - Vec3{0, 0, -9})) < 1.1f);
    }
    for (bool avoid : {true, false}) { // Many with one goal stand around it, and are quiet.
        std::vector<Object> all{floor, mark("Flag", {0, 0, 0}), walker({-9, .9f, -9}, "Flag")};
        all.back().components[0].values["avoid"] = avoid;
        for (int i = 1; i < 16; i++)
            all.push_back(all.back()), all.back().transform.position = {-9 + float(i % 4) * 1.5f, .9f, -9 + float(i / 4) * 1.5f};
        Game g(all, {14, 0, 14});
        g.play(1100);
        std::vector<Vec3> was;
        float far = 0;
        for (size_t i = 3; i < g.level.objects.size(); i++)
            was.push_back(g.at(i)), far = std::max(far, length(flat(g.at(i))));
        CHECK(avoid ? closest(g, 3) > .7f : closest(g, 3) < .5f);
        CHECK(far < 5);
        g.play(120);
        for (size_t i = 3; avoid && i < g.level.objects.size(); i++)
            CHECK(length(g.at(i) - was[i - 3]) < .05f);
        CHECK(g.parts->on(5));
    }
    for (float gap : {4.f, 6.f, 9.f}) { // Two groups change places, between two pillars.
        std::vector<Object> all{floor, mark("East", {11, 0, 0}), mark("West", {-11, 0, 0}), thing("Pillar", {0, 1, -gap / 2}, {1.5f, 2, 1.5f}, Body::Fixed), thing("Pillar", {0, 1, gap / 2}, {1.5f, 2, 1.5f}, Body::Fixed)};
        for (int i = 0; i < 24; i++)
            all.push_back(walker({(i % 2 ? 1.f : -1.f) * (7 + float(i / 8) * 1.2f), .9f, -3 + float(i % 8 / 2) * 2}, i % 2 ? "West" : "East"));
        Game g(all, {14, 0, 14});
        g.play(2600);
        size_t left = 0;
        for (size_t i = 6; i < g.level.objects.size(); i++)
            left += g.at(i).x * (i % 2 ? -1 : 1) < 5;
        if (left)
            faults++, std::cerr << left << " are stuck with a gap of " << gap << " m\n";
    }
    { // Enemies without a map, and one that stands still in the way.
        const auto enemy = [](Vec3 at) { return thing("Foe", at, {.8f, 1.8f, .8f}, Body::Fixed, {part("EnemyAIComponent", {{"sees", 40}, {"angle", 360}, {"damage", 0}})}); };
        Game g({enemy({-4, .9f, 9}), enemy({-2, .9f, 9}), enemy({0, .9f, 9}), enemy({2, .9f, 9}), enemy({4, .9f, 9})});
        const float least = closestIn(g, 1, 80);
        CHECK(least > .7f && g.at(1).z < 4 && g.at(5).z < 6);
    }
    // Many: each looks only at those near it.
    const auto timed = [](const std::vector<Object>& all, Vec3 at, int steps) {
        Game g(all, at);
        g.play(5); // Their ways.
        std::cout << all.size() - 3 << " walkers: " << timeOf([&] { g.play(steps); }) / steps << " ms for each step\n";
    };
    std::vector<Object> wide{rules({part("Navigation", {{"width", 120}, {"depth", 120}})}), mark("East", {55, 0, 0}), mark("West", {-55, 0, 0})}, dense{floor, mark("East", {12, 0, 0}), mark("West", {-12, 0, 0})};
    for (int i = 0; i < 1000; i++)
        wide.push_back(walker({-48 + float(i % 32) * 3, .9f, -48 + float(i / 32) * 3}, i % 2 ? "West" : "East"));
    for (int i = 0; i < 200; i++)
        dense.push_back(walker({(i % 2 ? 1.f : -1.f) * (3 + float(i / 20)), .9f, -10 + float(i % 20)}, i % 2 ? "West" : "East"));
    timed(wide, {90, 0, 90}, 60), timed(dense, {14, 0, 14}, 115);
}
} // namespace
int main() {
    try {
        moves(), rides(), fights(), worlds(), many(), copies(), crowds();
    } catch (const std::exception& e) {
        std::cerr << "Unexpected exception: " << e.what() << "\n";
        return 1;
    }
    return faults != 0;
}
