#pragma once
#include <filesystem>
#include <cmath>
#include <map>
#include <string>
#include <vector>
// Deterministic 1280 x 720 input for TestStudio.ps1. Run only inside the isolated test directory.
// Widgets are found by name (see mark), so the test survives layout changes.
namespace host = engine::host;
struct EditorCheck {
    int frame = 0;
    bool director = false, recoveryTest = false;
    bool fps=false, colliderCheck=false;
    bool forest = false;
    bool course = false, campaign = false, author = false, developer = false, terrain = false, components = false, autosave = false, stopRecover = false, tabs = false, undo = false, tree = false, create = false, assets = false;
    float marbleX = 0, marbleZ = 0, targetX = 0;
    ImVec2 grip{};
    int clearedAt = 0, stage = 0;
    bool won = false, stopBig = false; // stopBig: end the component check in the big view.
    bool enabled = false, hub = false; // hub: the project hub schedule instead of the editor one.
    std::vector<std::string> steps; // From --clicks a|b|c: the marks to click, ten frames apart. "slide:<mark>" drags to the right, "type:<text>" types and presses Enter, "text:<text>" only types, "right:<mark>" clicks the right button, "ctrl:<mark>" clicks with Ctrl, "key:Tab", "key:Up", "key:Down", "key:E", "key:ctrl+C" and "key:shift+H" press that key, "box:x,y,x,y" drags from one point to another and "line:<mark>><mark>" from one mark to another, "drag:<mark>><mark>" the same without letting go, "held:<mark>" stays there with the button down, "corner:<mark>><mark>" the same with V, "close window" does what the X of the window does.
    std::string log = "ui.log";
    std::map<std::string, ImVec2> where; // Centre of each marked widget in the last frame it was drawn.
    std::string wanted; // The mark of the next step, which comes into view.
    void mark(const std::string& name) {
        if (on()) {
            auto a = ImGui::GetItemRectMin(), b = ImGui::GetItemRectMax();
            const auto mid = ImVec2((a.x + b.x) / 2, (a.y + b.y) / 2);
            const bool visible = ImGui::IsRectVisible(mid, {mid.x + 1, mid.y + 1});
            if (visible)
                area(name, a, b);
            else
                where[name] = mid;
            if (!visible && !wanted.empty() && wanted.ends_with(name))
                ImGui::SetScrollHereY(); // The next step finds it in view.
        }
    }
    // Press on frame 1, release on 3. A double click repeats that on 4 and 6.
    void press(host::MouseState& m, int t, const char* name, bool twice = false, uint8_t mods = 0, host::MouseButton::Enum button = host::MouseButton::Left) {
        auto it = where.find(name);
        if (t < 0 || t > 7 || it == where.end())
            return;
        host::setKey(host::Key::None, mods, mods != 0); // Modifiers count only while a key is down.
        m.x = int(it->second.x);
        m.y = int(it->second.y);
        m.buttons[button] = t == 1 || t == 2 || (twice && (t == 4 || t == 5));
    }
    // One of the steps, t frames after its begin. Lessons add two: "look:x,y" turns the view, and "hold:W" or "fly:W" holds a key down until its time is over.
    void act(host::MouseState& m, const std::string& s, int t) {
        const auto ctrl = uint8_t(host::Modifier::LeftCtrl), shift = uint8_t(host::Modifier::LeftShift);
        if (int x, y; std::sscanf(s.c_str(), "look:%d,%d", &x, &y) == 2) {
            const float part = float(std::clamp(t - 2, 0, 24)) / 24;
            m.x = int(where["view"].x + float(x) * part), m.y = int(where["view"].y + float(y) * part);
            m.buttons[host::MouseButton::Right] = t > 0 && t < 28;
            return;
        }
        if (s.starts_with("hold:") || s.starts_with("fly:")) {
            if (s[0] == 'f')
                m.x = int(where["view"].x), m.y = int(where["view"].y), m.buttons[host::MouseButton::Right] = t > 0 && t < lasts(s) - 1;
            host::setKey(host::Key::Enum(host::Key::KeyA + (s.back() - 'A')), 0, t > 2 && t < lasts(s) - 2);
            return;
        }
        if (s.starts_with("type:") || s.starts_with("text:")) {
            if (t == 0)
                for (char c : s.substr(5)) {
                    const uint8_t ch[4] = {uint8_t(c), 0, 0, 0};
                    host::typeLetter(1, ch);
                }
            host::setKey(host::Key::Return, 0, s[1] == 'y' && t == 5);
        } else if (s.starts_with("key:")) { // A letter, with ctrl+ or shift+, or Tab, Up or Down.
            const auto mods = s.starts_with("key:ctrl+") ? ctrl : s.starts_with("key:shift+") ? shift : uint8_t(0);
            const bool down = t > 0 && t < (mods ? 3 : 5);
            host::setKey(s == "key:Tab" ? host::Key::Tab : s == "key:Up" ? host::Key::Up : s == "key:Down" ? host::Key::Down : host::Key::Enum(host::Key::KeyA + (s.back() - 'A')), down ? mods : uint8_t(0), down);
        } else if (int a, b, c, d; std::sscanf(s.c_str(), "box:%d,%d,%d,%d", &a, &b, &c, &d) == 4) { // The left button, from one point to another.
            const int part = std::clamp(t - 2, 0, 4);
            m.x = a + (c - a) * part / 4, m.y = b + (d - b) * part / 4;
            m.buttons[host::MouseButton::Left] = t > 1 && t < 8;
        }
        else if (const auto to = s.find('>'); (s.starts_with("line:") || s.starts_with("drag:") || s.starts_with("corner:")) && to != s.npos) { // The same, between two marks.
            const size_t from = s.find(':') + 1;
            if (from == 7)
                host::setKey(host::Key::KeyV, 0, t < 9);
            const auto a = where.find(s.substr(from, to - from)), b = where.find(s.substr(to + 1));
            if (a != where.end() && b != where.end()) {
                const float part = float(std::clamp(t - 2, 0, 4)) / 4;
                m.x = int(std::lerp(a->second.x, b->second.x, part)), m.y = int(std::lerp(a->second.y, b->second.y, part));
                m.buttons[host::MouseButton::Left] = t > 1 && (t < 8 || s[0] == 'd');
            }
        }
        else if (auto it = where.find(s.substr(std::min<size_t>(5, s.size()))); s.starts_with("held:") && it != where.end())
            m.x = int(it->second.x), m.y = int(it->second.y), m.buttons[host::MouseButton::Left] = true;
        else if (s == "close window") {
            if (t == 0)
                closeWindow();
        } else if (s.starts_with("ctrl:"))
            press(m, t, s.substr(5).c_str(), false, ctrl);
        else if (s.starts_with("right:"))
            press(m, t, s.substr(6).c_str(), false, 0, host::MouseButton::Right);
        else if (!s.starts_with("slide:"))
            press(m, t, s.c_str());
        else if (auto it = where.find(s.substr(6)); it != where.end() && t < 9) {
            m.x = int(it->second.x) + std::max(0, t - 2) * 8, m.y = int(it->second.y);
            m.buttons[host::MouseButton::Left] = t > 1 && t < 8;
        }
    }
    static int lasts(const std::string& s) { return s.starts_with("look:") ? 30 : s.starts_with("hold:") ? 400 : s.starts_with("fly:") ? 50 : 10; }
    // Lessons. Marks count also without a test then, and showing has the steps that Show me does, slowly enough to follow.
    struct Spot {
        ImVec2 a, b;
        int seen; // The frame of ImGui.
    };
    bool lesson = false;
    std::map<std::string, Spot> spots;
    std::vector<std::string> showing;
    size_t shown = 0;
    int showTime = 0, showPause = 45;
    float showPart = 0;
    ImVec2 hand{}; // Where Show me has the mouse.
    bool on() const { return enabled || lesson; }
    static std::string nameIn(const std::string& s) { // The mark that a step uses. Empty: none.
        for (auto* none : {"type:", "text:", "key:", "box:"})
            if (s.starts_with(none))
                return {};
        if (s.starts_with("look:") || s.starts_with("fly:") || s.starts_with("hold:"))
            return "view";
        for (std::string way : {"ctrl:", "right:", "slide:", "line:", "drag:", "held:", "corner:"})
            if (s.starts_with(way))
                return s.substr(way.size(), s.find('>') - (s.find('>') == s.npos ? 0 : way.size()));
        return s;
    }
    void area(const std::string& name, ImVec2 a, ImVec2 b) {
        where[name] = {(a.x + b.x) / 2, (a.y + b.y) / 2};
        if (lesson)
            spots[name] = {a, b, ImGui::GetFrameCount()};
    }
    void show(std::vector<std::string> acts) { showing = std::move(acts), shown = 0, showTime = -showPause, showPart = 0, hand = ImGui::GetIO().MousePos; }
    void stopShow() {
        if (showing.empty())
            return; // The keys are those of the user.
        showing.clear();
        for (int k = 0; k < 26; k++)
            host::setKey(host::Key::Enum(host::Key::KeyA + k), 0, false);
        for (auto k : {host::Key::Return, host::Key::None, host::Key::Tab})
            host::setKey(k, 0, false);
    }
    void showStep(host::MouseState& m) {
        for (auto b : {host::MouseButton::Left, host::MouseButton::Right, host::MouseButton::Middle})
            m.buttons[b] = false;
        host::setKey(host::Key::None, 0, false); // Ctrl of the last click.
        auto& s = showing[shown];
        wanted = nameIn(s);
        m.x = int(hand.x), m.y = int(hand.y);
        if (showTime < 0) { // On its way there.
            if (auto to = where.find(wanted); to != where.end()) {
                const float part = 1.f / float(-showTime);
                m.x = int(std::lerp(hand.x, to->second.x, part)), m.y = int(std::lerp(hand.y, to->second.y, part));
            }
        } else
            act(m, s, showTime);
        hand = {float(m.x), float(m.y)};
        // At most 60 steps in a second, so that a fast screen does not make the keys shorter.
        for (showPart = enabled ? 1 : std::min(showPart + ImGui::GetIO().DeltaTime * 60, 1.f); showPart >= 1; showPart = 0)
            showTime++;
        if (showTime >= lasts(s)) {
            showTime = -showPause;
            if (++shown == showing.size())
                stopShow();
        }
    }
    static void closeWindow() { PostMessageW(HWND(host::window()), WM_CLOSE, 0, 0); }
    void input(host::MouseState& m) {
        if (!showing.empty())
            return showStep(m);
        wanted.clear();
        if (!enabled)
            return;
        ++frame;
        if (const size_t next = size_t(std::max(0, frame - 3)) / 10; next < steps.size())
            wanted = steps[next];
        m.buttons[host::MouseButton::Left] = m.buttons[host::MouseButton::Right] = false;
        m.buttons[host::MouseButton::Middle] = false;
        // Modifiers ride on key events; Key::None carries them for clicks. Keys go up unless pressed below.
        host::setKey(host::Key::None, 0, false);
        for (auto k : {host::Key::KeyK, host::Key::Space, host::Key::KeyD, host::Key::Delete, host::Key::KeyS,
                       host::Key::Return, host::Key::KeyC, host::Key::KeyV, host::Key::KeyG})
            host::setKey(k, 0, false);
        [[maybe_unused]] auto ctrl = uint8_t(host::Modifier::LeftCtrl), shift = uint8_t(host::Modifier::LeftShift);
        auto click = [&](int at, const char* name, bool twice = false, uint8_t mods = 0, host::MouseButton::Enum button = host::MouseButton::Left) {
            if (frame >= at - 4 && frame < at)
                wanted = name;
            press(m, frame - at, name, twice, mods, button);
        };
        auto make = [&](int at, const char* shape) { // With the menu below the list of objects. Takes 16 frames.
            click(at, "below the rows", false, 0, host::MouseButton::Right);
            click(at + 6, "3D object");
            click(at + 12, shape);
        };
        if (forest) {
            click(41, "full textures");
            click(45, "plant limit");
            click(50, "grass density");
            click(55, "grass height");
            click(60, "grass width");
            click(66, "reset grass");
            click(70, "auto textures");
            return;
        }
        if (developer) {
            using K = host::Key;
            auto type = [&](int start, const std::string& value) {
                if (frame >= start && frame < start + int(value.size())) {
                    const uint8_t ch[4] = {uint8_t(value[frame - start]), 0, 0, 0};
                    host::typeLetter(1, ch);
                }
            };
            for (auto k : {K::KeyW, K::Esc, K::F4, K::End})
                host::setKey(k, 0, false);
            // The command line runs a file of commands. It opens a new cutscene at the end.
            click(20, "developer");
            click(30, "open command line");
            type(42, "run commands.txt");
            host::setKey(K::Return, 0, frame == 62);
            // Cutscene editor.
            click(80, "+ Speech");
            click(90, "+ Fade");
            click(100, "+ Actor mark");
            click(110, "cut undo");
            click(120, "cut redo");
            click(130, "cut save");
            click(140, "cut play");
            click(150, "cut play"); // Now labelled Pause.
            if (frame == 158)
                grip = where["first line"];
            if (frame >= 158 && frame < 176) { // Drag the spoken line to a later time.
                m.x = int(grip.x) + std::clamp(frame - 161, 0, 10) * 12;
                m.y = int(grip.y);
                m.buttons[host::MouseButton::Left] = frame >= 160 && frame < 174;
            }
            click(180, "cut save");
            // Panels by key, then walk forward and stop with Escape.
            host::setKey(K::F4, 0, frame == 200);
            click(203, "LOD error");
            click(210, "developer");
            click(220, "walk");
            host::setKey(K::KeyW, 0, frame >= 240 && frame < 300);
            host::setKey(K::Esc, 0, frame == 310);
            if (frame > 322 && frame < 340) { // Fly: right button and W over the 3D view.
                m.x = 600, m.y = 250;
                m.buttons[host::MouseButton::Right] = frame > 323;
                host::setKey(K::KeyW, 0, frame > 324);
            }
            return;
        }
        if (autosave) {
            // Recover the start level and save it. In a new tab, rename the sound it uses, then save the first tab too.
            // Then open a level in a tab, and recover that.
            if (stopRecover)
                return;
            click(10, "Recover");
            click(22, "Save");
            click(34, "new tab");
            click(46, "asset:hum.wav", false, 0, host::MouseButton::Right);
            click(56, "rename");
            if (frame >= 66 && frame < 74) {
                const uint8_t ch[4] = {uint8_t("wind.wav"[frame - 66]), 0, 0, 0};
                host::typeLetter(1, ch);
            }
            host::setKey(host::Key::Return, 0, frame == 76);
            click(84, "tab:a.level");
            click(96, "Save");
            click(108, "asset:c.level", true);
            click(122, "Recover");
            click(134, "Save");
            return;
        }
        if (tabs) {
            auto type = [&](int start, const std::string& value) {
                if (frame >= start && frame < start + int(value.size())) {
                    const uint8_t ch[4] = {uint8_t(value[frame - start]), 0, 0, 0};
                    host::typeLetter(1, ch);
                }
            };
            // Recover a.level, which has a new color for the material it shares with b.level. Save both.
            click(10, "Recover");
            click(22, "asset:b.level", true);
            click(36, "tab:a.level");
            click(48, "Save");
            click(60, "tab:b.level");
            click(72, "Save");
            // Rename the open b.level and save it.
            click(84, "asset:b.level", false, 0, host::MouseButton::Right);
            click(94, "rename");
            type(104, "c.level");
            click(126, "Save");
            // Type a position and a mass that a scene cannot have.
            click(138, "PositionX", false, ctrl);
            type(148, "1e39");
            click(157, "material"); // Makes room for the body.
            click(164, "transform");
            click(174, "body");
            click(184, "mass", false, ctrl);
            type(194, "0");
            host::setKey(host::Key::Return, 0, frame == 114 || frame == 155 || frame == 198);
            click(206, "Save");
            // Two new scenes, next to an Untitled 1.level from an earlier day.
            click(218, "new tab");
            click(230, "Save");
            click(242, "new tab");
            click(254, "Save");
            return;
        }
        auto drag = [&](int from, const char* what, ImVec2 to) {
            if (frame >= from - 4 && frame < from)
                wanted = what;
            if (frame < from || frame > from + 30 || !where.contains(what))
                return;
            if (frame == from)
                grip = where[what];
            float t = std::clamp((frame - from - 5) / 15.f, 0.f, 1.f);
            m.x = int(grip.x + (to.x - grip.x) * t), m.y = int(grip.y + (to.y - grip.y) * t);
            m.buttons[host::MouseButton::Left] = frame > from + 2 && frame < from + 28;
        };
        if (tree) {
            // The cup goes to the table, which is later in the list, and the arm to the cup. The menu takes the arm out, Undo
            // puts it back, and dragging it below the rows takes it out again before the last Undo.
            drag(10, "row:1", where["row:3"]);
            drag(50, "row:3", where["row:2"]);
            click(90, "row:3");
            click(100, "transform");
            click(110, "body");
            click(120, "parent");
            click(132, "parent:-1");
            click(144, "Undo");
            drag(156, "row:3", where["below the rows"]);
            click(200, "Undo");
            click(212, "Save");
            return;
        }
        if (create) {
            // Two shapes, a script on each by dragging, an animation of the bean, and a picture that becomes an object.
            make(3, "+ Bean");
            make(19, "+ Ring");
            click(35, "row:2");
            click(44, "Focus");
            click(54, "tools");
            click(64, "scripts");
            drag(76, "script:AuraComponent", where["row:3"]);
            drag(112, "script:AimAssistComponent", where["view"]);
            click(148, "tools");
            click(158, "scripts"); // Closes it.
            click(168, "row:2");
            click(178, "tools");
            click(188, "animator");
            click(200, "animate object");
            drag(216, "view", {where["view"].x + 90, where["view"].y});
            click(252, "anim play");
            click(262, "tools");
            click(272, "pixel art");
            click(284, "art new");
            click(296, "swatch 8");
            drag(308, "canvas", {where["canvas"].x + 110, where["canvas"].y - 110});
            click(344, "swatch 18");
            click(354, "brush Fill");
            click(364, "canvas");
            click(376, "art undo");
            click(388, "canvas", false, 0, host::MouseButton::Right); // Clears the first pixel of the line.
            click(400, "art add");
            click(412, "Save");
            return;
        }
        if (assets) {
            // Files change while AQUA runs: another picture, no picture, and the picture again.
            namespace fs = std::filesystem;
            if (frame == 300)
                fs::rename("next.ppm", "Assets/T.ppm");
            if (frame == 600)
                fs::rename("Assets/T.ppm", "away.ppm");
            if (frame == 900)
                fs::rename("away.ppm", "Assets/T.ppm");
            // Drag a prefab to the 3D view and a picture to the Texture button of the new object.
            drag(1200, "asset:B.prefab", {640, 300});
            make(1234, "+ Box");
            drag(1262, "asset:U.ppm", where["texture"]);
            click(1300, "Save");
            return;
        }
        if (undo) {
            // The level was opened over another one: the first Undo has nothing to do. Then a box, a renamed material, and
            // Undo takes away the box only. A second tab deletes the material. At the end, an unsaved campaign edit.
            click(10, "Undo");
            make(14, "+ Box");
            click(32, "asset:M.material", false, 0, host::MouseButton::Right);
            click(42, "rename");
            if (frame >= 52 && frame < 62) {
                const uint8_t ch[4] = {uint8_t("N.material"[frame - 52]), 0, 0, 0};
                host::typeLetter(1, ch);
            }
            host::setKey(host::Key::Return, 0, frame == 64);
            click(74, "Undo");
            click(84, "Save");
            click(96, "new tab");
            click(108, "asset:N.material", false, 0, host::MouseButton::Right);
            click(118, "delete");
            click(132, "confirm delete");
            click(146, "tools");
            click(156, "campaign");
            click(168, "enable menu");
            return;
        }
        if (!steps.empty()) {
            size_t at = size_t(std::max(0, frame - 8)) / 10;
            if (at >= steps.size())
                return;
            act(m, steps[at], frame - int(at) * 10 - 8);
            return;
        }
        if (colliderCheck) {
            click(8, "row:1");
            click(13, "transform");
            click(19, "add component");
            const std::string query = "capsule collider";
            if (frame >= 28 && frame < 28 + int(query.size())) {
                const uint8_t ch[4] = {uint8_t(query[frame - 28]), 0, 0, 0};
                host::typeLetter(1, ch);
            }
            host::setKey(host::Key::Return, 0, frame == 48);
            // Exercise the real viewport handles on the capsule, then on a separate trigger.
            auto dragShape = [&](int start, bool turn = false) {
                if (frame < start || frame > start + 11)
                    return;
                if (frame == start)
                    grip = where["shape center"];
                float t = float(std::clamp(frame - start - 2, 0, 7)) / 7;
                float r = where["shape ring"].x;
                m.x = int(grip.x + (turn ? r * std::cos(t) : 36 * t));
                m.y = int(grip.y + (turn ? r * std::sin(t) : 0));
                m.buttons[host::MouseButton::Left] = frame >= start + 2 && frame <= start + 9;
            };
            dragShape(56);
            click(70, "Rotate");
            dragShape(78, true);
            click(92, "Scale");
            dragShape(100);
            click(114, "Undo");
            click(122, "Redo");
            click(132, "add trigger");
            dragShape(142);
            click(156, "Scale");
            dragShape(164);
            click(180, "shape selector");
            click(190, "edit primary");
            dragShape(200);
            click(214, "Rotate");
            dragShape(222, true);
            click(236, "Scale");
            dragShape(244);
            click(260, "Save");
            return;
        }
        if (components) {
            using K = host::Key;
            auto type = [&](int start, const std::string& value) {
                if (frame >= start && frame < start + int(value.size())) {
                    const uint8_t ch[4] = {uint8_t(value[frame - start]), 0, 0, 0};
                    host::typeLetter(1, ch);
                }
            };
            // Make room, find Spin with Enter, remove it, add the built script, make a new one, then the big view and back.
            click(8, "row:1");
            click(13, "transform");
            click(18, "material");
            click(24, "add component");
            type(33, "spi");
            click(48, "menu:Spin");
            click(58, "component remove");
            click(70, "add component");
            type(80, "bobbing");
            click(100, "add component");
            type(110, "Bounce");
            host::setKey(K::Return, 0, frame == 41 || frame == 90 || frame == 120);
            click(130, "Save");
            click(140, "big view");
            if (stopBig)
                return;
            click(160, "big view");
            return;
        }
        if (terrain) {
            // Add terrain, raise two hills with a held button, undo the second, paint, then save.
            click(8, "tools");
            click(18, "terrain");
            click(28, "add terrain");
            click(40, "terrain Raise");
            auto stroke = [&](int from, int x, int y) {
                if (frame >= from && frame < from + 40) {
                    m.x = x + std::clamp(frame - from - 4, 0, 30), m.y = y;
                    m.buttons[host::MouseButton::Left] = frame > from + 2 && frame < from + 37;
                }
            };
            stroke(50, 760, 330);
            stroke(100, 450, 330);
            click(150, "Undo");
            click(160, "terrain layer 3");
            stroke(170, 700, 250);
            click(215, "add plant");
            click(225, "plant object 0");
            stroke(240, 640, 330);
            click(290, "terrain Unplant");
            stroke(300, 640, 330);
            click(345, "Undo");
            click(360, "Save");
            return;
        }
        if (fps) {
            click(5, "new project");
            if (frame >= 12 && frame < 22) {
                const uint8_t c[4] = {uint8_t("Breakwater"[frame - 12]), 0, 0, 0};
                host::typeLetter(1, c);
            }
            click(24, "fps template");
            click(33, "create project");
            click(47, "tools");
            click(58, "match tools");
            click(70, "save match");
            click(81, "test match");
            click(94, "deploy");
            if(frame>=124&&frame<=131)m.buttons[host::MouseButton::Left]=true;
            host::setKey(host::Key::KeyW,0,frame>=134&&frame<161);
            host::setKey(host::Key::KeyR,0,frame==151);
            host::setKey(host::Key::KeyP,0,frame==170||frame==190);
            host::setKey(host::Key::F1,0,frame==275);
            return;
        }
        if (director) {
            click(8, "tools");
            click(18, "campaign");
            click(28, "course page");
            for (int i = 0; i < 4; i++) {
                int t = 40 + i * 36;
                const auto key = "edit" + std::to_string(i);
                click(t, key.c_str());
                click(t + 12, "populate");
                click(t + 24, "save active");
            }
            click(181, "animate");
            click(198, "music page");
            click(210, "enable music");
            click(223, "audition");
            click(235, "export soundtrack");
            click(247, "campaign save");
            return;
        }
        if (author) {
            click(8, "tools");
            click(18, "campaign");
            click(28, "enable menu");
            click(40, "generate1");
            click(50, "generate2");
            click(60, "generate3");
            click(70, "campaign save");
            click(82, "sound page");
            click(92, "hear pickup");
            click(102, "export wav");
            click(126, "preview menu");
            return;
        }
        if (campaign) {
            using K = host::Key;
            click(10, "next choice");
            click(25, "launch run");
            // Drive straight into a fence. Retry, pause, return to menu and wrap back to stage one.
            host::setKey(K::KeyR, 0, frame == 112);
            host::setKey(K::KeyP, 0, frame == 118 || frame == 130);
            host::setKey(K::KeyM, 0, frame == 140);
            click(150, "previous choice");
            click(162, "launch run");
            if (won && !clearedAt)
                clearedAt = frame;
            if (!won)
                clearedAt = 0;
            if (clearedAt && stage < 3)
                click(clearedAt + 10, "next course");
            if (recoveryTest && frame >= 350 && frame <= 450) {
                host::setKey(K::KeyW, 0, false);
                host::setKey(K::KeyD, 0, frame < 401);
                host::setKey(K::KeyA, 0, false);
                host::setKey(K::KeyC, 0, frame == 444);
                return;
            }
            float dx = targetX - marbleX;
            bool drive = frame >= 175 && !won;
            host::setKey(K::KeyW, 0, (frame > 40 && frame < 100) || (drive && std::abs(dx) < 3.8f));
            host::setKey(K::KeyA, 0, drive && dx < -.54f);
            host::setKey(K::KeyD, 0, drive && dx > .54f);
            return;
        }
        if (course) {
            click(5, "new project");
            if (frame >= 12 && frame < 20) {
                const uint8_t c[4] = {uint8_t("Flux Run"[frame - 12]), 0, 0, 0};
                host::typeLetter(1, c);
            }
            click(24, "time trial");
            click(33, "create project");
            click(47, "arcade");
            click(56, "Save");
            click(69, "Play");
            using K = host::Key;
            // Try straight ahead, then retry with keyboard steering toward each gap.
            float target = marbleZ < 10.5f   ? 0.f
                           : marbleZ < 23.5f ? -4.f
                           : marbleZ < 36.5f ? 4.f
                           : marbleZ < 49.5f ? 0.f
                           : marbleZ < 62.5f ? 4.f
                                             : -4.f;
            bool steer = frame > 300 && frame < 910;
            float dx = target - marbleX;
            host::setKey(K::KeyW, 0, frame >= 120 && frame < 910 && (!steer || std::abs(dx) < 6.f));
            host::setKey(K::KeyP, 0, frame == 330 || frame == 350);
            host::setKey(K::KeyR, 0, frame == 290);
            host::setKey(K::KeyA, 0, steer && dx < -.55f);
            host::setKey(K::KeyD, 0, steer && dx > .55f);
            click(920, "game stop");
            return;
        }
        if (hub) {
            // New project "Test Game" from the sample, back to the hub, reopen it, close the window, then remove it from the list.
            click(5, "new project");
            if (frame >= 12 && frame < 21) {
                const uint8_t ch[4] = {uint8_t("Test Game"[frame - 12]), 0, 0, 0};
                host::typeLetter(1, ch);
            }
            click(24, "create project");
            click(40, "projects");
            click(50, "project:Test Game");
            if (frame == 64)
                closeWindow(); // Back to the hub.
            click(72, "project:Test Game", false, 0, host::MouseButton::Right);
            click(78, "remove project");
            return;
        }
        click(5, "Clone");
        click(11, "Undo");
        click(17, "Redo");
        click(23, "Move");
        click(29, "Save");
        click(35, "Play");
        click(65, "Play");                    // Now labelled Stop.
        click(75, "asset:branch.glb", true);  // Content browser: double click imports.
        // Hold a key (with modifiers) on frames at + 1 and at + 2.
        auto key = [&](int at, host::Key::Enum k, uint8_t mods) {
            if (frame == at + 1 || frame == at + 2)
                host::setKey(k, mods, true);
        };
        click(85, "row:1");                // Plinth alone.
        click(91, "row:2", false, ctrl);   // Ctrl adds Copper.
        key(97, host::Key::KeyD, ctrl);   // Ctrl+D clones both: 14 objects, 2 selected.
        key(103, host::Key::Delete, 0);   // Delete removes both copies: 12 objects, 1 selected.
        click(109, "row:0");               // Grid floor alone.
        click(115, "row:3", false, shift); // Shift selects rows 0 to 3.
        click(121, "row:2", false, ctrl);  // Ctrl removes Copper: 3 selected.
        click(130, "search");              // Focus Content's search box and type "steel": one file left.
        if (frame >= 134 && frame < 139) {
            const uint8_t ch[4] = {uint8_t("steel"[frame - 134]), 0, 0, 0};
            host::typeLetter(1, ch);
        }
        click(142, "asset:steel.material", true);     // Links the 3 selected objects to the material file.
        key(152, host::Key::KeyS, ctrl);             // Ctrl+S saves the level and the material file.
        click(162, "asset:steel-crate.prefab", true); // Places a crate and lid: 14 objects, 5 using steel.
        // Rename the prefab to crate.prefab: right click, Rename..., type over the selected name, Enter.
        click(178, "asset:steel-crate.prefab", false, 0, host::MouseButton::Right);
        click(184, "rename");
        if (frame >= 190 && frame < 202) {
            const uint8_t ch[4] = {uint8_t("crate.prefab"[frame - 190]), 0, 0, 0};
            host::typeLetter(1, ch);
        }
        key(203, host::Key::Return, 0);
        key(208, host::Key::KeyS, ctrl); // Save: the level must now name crate.prefab.
        // Delete steel.material: the dialog lists its users, then Delete removes it and its .meta.
        click(218, "asset:steel.material", false, 0, host::MouseButton::Right);
        click(224, "delete");
        click(236, "confirm delete");
        // Scene tabs: a new tab, a box in it, back to the first tab, then close the new one without saving.
        click(250, "new tab");
        make(255, "+ Box");
        click(271, "tab:Studio.level");
        click(278, "tab:Untitled 1.level", false, 0, host::MouseButton::Middle); // Middle click closes.
        click(286, "Don't save");
        key(294, host::Key::KeyK, ctrl);
        auto type = [&](int start, const std::string& value) {
            if (frame >= start && frame < start + int(value.size())) {
                const uint8_t ch[4] = {uint8_t(value[frame - start]), 0, 0, 0};
                host::typeLetter(1, ch);
            }
        };
        type(300, "rot");
        key(306, host::Key::Return, 0);
        click(314, "commands");
        click(323, "command:Maximize viewport");
        key(335, host::Key::Space, ctrl);
        click(345, "find object");
        type(351, "PLINTH");
        click(362, "clear search");
        click(375, "settings");
        click(385, "scale150");
        click(405, "scale125");
        click(416, "settings done");
        key(428, host::Key::KeyK, ctrl); // Not from the menu Tools: its last items need scrolling at this size.
        type(434, "highland");
        key(445, host::Key::Return, 0);
        click(456, "road save");
        click(466, "road back");
        click(480, "Play");
        click(490, "tools");
        click(500, "physics debugger");
        click(511, "ray");
        click(523, "Play");
    }
    void workspace(bool maximized, int rows, int tool, float width) {
        if (enabled && !hub && (frame == 312 || frame == 332 || frame == 342 || frame == 360 || frame == 370))
            std::ofstream("workspace.log", std::ios::app)
                << frame << " " << maximized << " " << rows << " " << tool << " " << (width > 1100) << "\n";
    }
    void verify(int count, int tool, bool playing, int chosen, int listed, int linked) {
        if (!enabled)
            return;
        auto times = hub ? std::vector<int>{4, 34, 46, 60, 90}
                         : std::vector<int>{10,  16,  22,  28,  34,  40,  70,  85,  96,  102, 108,
                                            120, 127, 150, 160, 175, 215, 245, 256, 272, 277, 290};
        for (int at : times)
            if (frame == at) {
                std::ofstream out(log, std::ios::app);
                out << frame << " " << count << " " << tool << " " << playing << " " << chosen << " " << listed << " "
                    << linked << "\n";
            }
    }
};
