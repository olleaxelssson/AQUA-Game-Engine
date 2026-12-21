#include "common.h"
#include "bgfx_utils.h"
#include "entry/input.h"
#include "imgui/imgui.h"
#include "scene.h"
#include "sound.h"
#include <engine/input.hpp>
#include <engine/log.hpp>
#include "../Runtime/host/entry_input.hpp"
#include <ctime>
using namespace firstlight;
namespace ui = ImGui;
namespace {
const std::filesystem::path root = "../../.."; // The programs run from build/cmake/bgfx.
constexpr ImU32 white = IM_COL32(240, 240, 250, 255), soft = IM_COL32(176, 182, 208, 255), dim = IM_COL32(112, 118, 148, 255), gold = IM_COL32(255, 206, 110, 255),
                blue = IM_COL32(120, 214, 255, 255), panel = IM_COL32(12, 14, 32, 205), row = IM_COL32(32, 37, 70, 235),
                rowHover = IM_COL32(50, 59, 108, 245), rowOff = IM_COL32(20, 23, 46, 220), strong = IM_COL32(214, 112, 60, 255), strongHover = IM_COL32(238, 134, 78, 255);
constexpr float panelWidth = 356;
constexpr float sunrise = 6; // Seconds.
} // namespace

class Firstlight : public entry::AppI {
    std::optional<Lighting> gpu;
    std::optional<Jobs> jobs;
    std::optional<Sound> sound;
    Scenery scene;
    State state;
    FrameTime timer;
    entry::MouseState mouse{};
    uint32_t width = 0, height = 0, debug = 0, flags = BGFX_RESET_VSYNC;
    std::filesystem::path file = root / "Firstlight/Saves/night.txt";
    Actions actions{R"(
        strike  Space Enter PadA
        buy1    1
        buy2    2
        buy3    3
        buy4    4
        buy5    5
        buy6    6
        focus   F
        amount  B
        sound   M
    )"};
    struct Rise { // A number that floats up from a strike.
        float x, y, age;
        std::string text;
        ImU32 color;
    };
    std::vector<Rise> rises;
    std::string message;
    float messageTime = 0, saveIn = 15, orbit = .6f, waking = -1, confirm = 0;
    int amount = 0, note = 0, frame = 0; // amount: 0 one, 1 ten, 2 most.
    bool saves = true, test = false, wasDown = false, savingFailed = false, rich = false;

  public:
    Firstlight(const char* n, const char* d, const char* url) : AppI(n, d, url) {}
    void init(int32_t argc, const char* const* argv, uint32_t w, uint32_t h) override {
        Args args(argc, argv);
        width = w, height = h;
        bgfx::Init init;
        init.type = args.m_type;
        init.vendorId = args.m_pciId;
        init.swapChain.nwh = entry::getNativeWindowHandle(entry::kDefaultWindowHandle);
        init.swapChain.width = w;
        init.swapChain.height = h;
        init.reset = flags;
        if (!bgfx::init(init))
            std::abort();
        bool quiet = false, star = false;
        double minutes = 0;
        std::string given;
        for (int i = 1; i < argc; i++) {
            std::string a = argv[i];
            quiet |= a == "--screenshot"; // Captures are silent and leave the player's game alone.
            test |= a == "--ui-test";
            star |= a == "--star";
            if (a == "--play" && i + 1 < argc) // Starts after this many minutes of an ordinary player.
                minutes = std::atof(argv[i + 1]);
            if (a == "--save" && i + 1 < argc)
                given = argv[i + 1];
        }
        saves = !given.empty() || (!quiet && !test && !minutes);
        if (!given.empty())
            file = given;
        jobs.emplace();
        gpu.emplace(root / "Runtime/shaders");
        sound.emplace();
        sound->muted = quiet || test;
        imguiCreate();
        try {
            actions.load(root / "Firstlight/Controls.txt");
        } catch (const std::exception& e) {
            say(e.what(), 12);
        }
        if (saves)
            resume();
        if (minutes > 0)
            autoplay(state, std::min(minutes, 600.) * 60);
        if (star)
            state.star = starTime * .55f;
        scene.build(*gpu, *jobs);
        scene.update(state, 0, true);
        timer.reset();
    }
    void say(std::string text, float seconds = 6) {
        info("firstlight", "{}", text);
        message = std::move(text), messageTime = seconds;
    }
    void resume() {
        try {
            if (auto saved = load(file)) {
                state = saved->state;
                double seconds = double(std::time(nullptr) - saved->when), won = away(state, seconds);
                if (seconds > 60 && won >= 1)
                    say("While you were away: +" + number(won) + " light", 9);
            }
        } catch (const std::exception& e) {
            error("firstlight", "{}", e.what());
            auto aside = file; // Keep the damaged file: the next save would replace it.
            aside += ".damaged";
            std::error_code failed;
            std::filesystem::rename(file, aside, failed);
            saves = !failed;
            say(failed ? "The saved game is damaged. This game will not be saved." : "The saved game was damaged. It is kept as " + aside.filename().string() + ".", 15);
        }
    }
    void keep() {
        saveIn = 15;
        if (!saves)
            return;
        try {
            save(state, std::time(nullptr), file);
            savingFailed = false;
        } catch (const std::exception& e) {
            if (!std::exchange(savingFailed, true))
                say(std::string("Saving failed: ") + e.what(), 12);
        }
    }

    // Positions on screen are in a 720-line layout, scaled to the window.
    float k = 1;
    ImDrawList* draw = nullptr;
    void text(float x, float y, float size, ImU32 color, const std::string& s, float align = 0) {
        ImVec2 at{x * k - ui::GetFont()->CalcTextSizeA(size * k, 1e9f, 0, s.c_str()).x * align, y * k};
        draw->AddText(ui::GetFont(), size * k, {at.x + k, at.y + k}, IM_COL32(4, 5, 16, ((color >> 24) * 170) / 255), s.c_str());
        draw->AddText(ui::GetFont(), size * k, at, color, s.c_str());
    }
    void plate(float x, float y, float w, float h, ImU32 color, float round = 6) {
        draw->AddRectFilled({x * k, y * k}, {(x + w) * k, (y + h) * k}, color, round * k);
    }
    void bar(float x, float y, float w, float share, ImU32 color) {
        plate(x, y, w, 4, IM_COL32(60, 66, 104, 200), 2);
        if (share > 0)
            plate(x, y, std::max(4.f, w * std::min(share, 1.f)), 4, color, 2);
    }
    bool area(const std::string& id, float x, float y, float w, float h) {
        ui::SetCursorScreenPos({x * k, y * k});
        return ui::InvisibleButton(id.c_str(), {w * k, h * k});
    }
    // Where a point of the world is on the screen, in layout units.
    ImVec2 project(Vec3 p) const {
        Vec3 d = p - scene.eye;
        float f = 360 / std::tan(camera.fov * pi / 360) / std::max(.1f, dot(d, scene.ahead));
        return {width / k / 2 + dot(d, scene.right) * f, 360 - dot(d, scene.up) * f};
    }
    Camera camera;
    void look(float dt) {
        orbit += dt * .035f;
        camera.fov = 45;
        camera.nearPlane = .5f;
        camera.farPlane = 400;
        scene.eye = {std::sin(orbit) * 31, 14.5f, std::cos(orbit) * 31};
        Vec3 centre{0, .6f, 0};
        // The island stands in the middle of the part that the panel leaves free.
        float aspect = std::max(.5f, float(width) / height), share = panelWidth / (720 * aspect);
        Vec3 side = unit(cross({0, 1, 0}, centre - scene.eye));
        camera.eye = scene.eye;
        camera.target = centre + side * (length(centre - scene.eye) * std::tan(camera.fov * pi / 360) * aspect * share);
        scene.ahead = unit(camera.target - camera.eye);
        scene.right = unit(cross({0, 1, 0}, scene.ahead));
        scene.up = cross(scene.ahead, scene.right);
    }
    int batch(int kind) const { return amount == 0 ? 1 : amount == 1 ? 10 : std::max(1, affordable(state, kind)); }
    bool known(int kind) const { return !kind || state.count[kind] || state.count[kind - 1]; }
    void purchase(int kind) {
        int was = state.count[kind] / milestone;
        if (!known(kind) || !buy(state, kind, batch(kind)))
            return;
        sound->bell(5 + kind * 2);
        if (state.count[kind] / milestone > was) {
            sound->bell(12 + kind), sound->bell(15 + kind);
            say(std::string(kinds[kind].name) + "s now give twice as much");
        }
    }
    void focusMore() {
        if (buyFocus(state))
            sound->bell(9), sound->bell(13);
    }
    void hitCrystal(ImVec2 at) {
        double v = strike(state);
        scene.hit(state.surge > 0);
        sound->bell(5 + (note = (note * 3 + 2) % 7), .12f);
        rises.push_back({at.x + scene.uniform(-26, 26), at.y - 30, 0, "+" + number(v), state.surge > 0 ? gold : blue});
        if (rises.size() > 24)
            rises.erase(rises.begin());
    }
    // A click that no button took.
    void clickWorld(ImVec2 at) {
        auto near = [&](Vec3 p, float reach) {
            ImVec2 q = project(p);
            return std::hypot(at.x - q.x, at.y - q.y) < reach;
        };
        if (state.star > 0 && near(scene.starAt(state), 48)) {
            scene.burst(scene.starAt(state), 30, 9);
            catchStar(state);
            for (int n : {10, 12, 14})
                sound->bell(n);
            say("Starlight! Everything gives five times as much", 5);
        } else if (near(Scenery::heart, 62))
            hitCrystal(at);
    }
    void shop(float w) {
        float x = w - panelWidth + 12, wide = panelWidth - 24;
        plate(w - panelWidth, 0, panelWidth, 720, panel, 0);
        const char* labels[] = {"x1", "x10", "Max"};
        text(x, 14, 17, soft, "Buy  (B)");
        for (int i = 0; i < 3; i++) {
            float bx = x + wide - (3 - i) * 62.f + 4;
            if (area(labels[i], bx, 10, 58, 28))
                amount = i;
            plate(bx, 10, 58, 28, i == amount ? strong : ui::IsItemHovered() ? rowHover : row);
            text(bx + 29, 15, 17, white, labels[i], .5f);
        }
        double all = steadyRate(state);
        for (int i = 0; i < int(kinds.size()); i++) {
            float y = 48 + i * 76.f;
            if (!known(i)) {
                plate(x, y, wide, 70, rowOff);
                text(x + wide / 2, y + 25, 17, dim, i && known(i - 1) ? "Needs a " + std::string(kinds[i - 1].name) : "?", .5f);
                continue;
            }
            int n = batch(i);
            double cost = price(state, i, n);
            bool can = cost <= state.light && state.count[i] + n <= most;
            if (area("kind" + std::to_string(i), x, y, wide, 70))
                purchase(i);
            bool over = ui::IsItemHovered();
            plate(x, y, wide, 70, !can ? rowOff : over ? rowHover : row);
            if (can)
                plate(x, y + 8, 3, 54, gold, 1);
            text(x + 14, y + 7, 20, can ? white : soft, kinds[i].name);
            text(x + wide - 12, y + 5, 24, state.count[i] ? white : dim, std::to_string(state.count[i]), 1);
            text(x + 14, y + 33, 16, can ? gold : dim, number(cost) + (n > 1 ? "  for " + std::to_string(n) : ""));
            std::string right = state.count[i] ? number(kindRate(state, i)) + "/s" : "+" + number(kinds[i].rate * emberBonus(state)) + "/s";
            if (state.count[i] && all > 0 && !over)
                right += "   " + std::to_string(int(kindRate(state, i) / all * 100 + .5)) + "%";
            text(x + wide - 12, y + 33, 15, soft, over ? kinds[i].help : right, 1);
            bar(x + 14, y + 58, wide - 26, float(state.count[i] % milestone) / milestone, IM_COL32(120, 150, 230, 255));
        }
        float y = 48 + 6 * 76.f;
        bool can = focusCost(state) <= state.light;
        if (area("focus", x, y, wide, 56))
            focusMore();
        plate(x, y, wide, 56, !can ? rowOff : ui::IsItemHovered() ? rowHover : row);
        if (can)
            plate(x, y + 8, 3, 40, blue, 1);
        text(x + 14, y + 7, 18, can ? white : soft, "Focus  (F)");
        text(x + wide - 12, y + 7, 18, state.focus ? white : dim, std::to_string(state.focus), 1);
        text(x + 14, y + 31, 15, can ? gold : dim, number(focusCost(state)));
        text(x + wide - 12, y + 31, 15, soft, "Stronger strikes", 1);
        y += 64;
        double won = embersAtDawn(state);
        if (won >= 1) {
            if (area("dawn", x, y, wide, 74)) {
                if (confirm > 0)
                    waking = 0, confirm = 0, keep();
                else
                    confirm = 4;
            }
            plate(x, y, wide, 74, ui::IsItemHovered() ? strongHover : strong);
            text(x + wide / 2, y + 10, 23, white, confirm > 0 ? "Click again to begin" : "Call the dawn", .5f);
            text(x + wide / 2, y + 42, 15, white, confirm > 0 ? "The island starts over" : "+" + number(won) + " embers, +" + number(won * 25) + "% light for ever", .5f);
        } else {
            plate(x, y, wide, 74, rowOff);
            text(x + 14, y + 12, 18, soft, "Dawn");
            text(x + wide - 12, y + 14, 15, soft, number(state.total) + " of " + number(dawnAt), 1);
            bar(x + 14, y + 40, wide - 26, sky(state), strong);
            text(x + 14, y + 50, 14, dim, "Light the night, then start a stronger one");
        }
    }
    void status(float free) {
        text(26, 16, 54, white, number(state.light));
        text(28, 74, 20, state.surge > 0 ? gold : soft, number(rate(state)) + " light per second");
        text(28, 100, 16, soft, number(strikeValue(state)) + " for a strike");
        float y = 126;
        if (state.embers > 0) {
            text(28, y, 16, IM_COL32(255, 160, 110, 255), number(state.embers) + " embers   night " + std::to_string(state.nights + 1));
            y += 26;
        }
        if (state.surge > 0) {
            text(28, y, 18, gold, "Starlight x5");
            bar(28, y + 26, 150, state.surge / surgeTime, gold);
        }
        if (state.star > 0) {
            ImVec2 at = project(scene.starAt(state));
            float pulse = 30 + 5 * std::sin(state.star * 7);
            draw->AddCircle({at.x * k, at.y * k}, pulse * k, IM_COL32(200, 230, 255, 190), 40, 2 * k);
            text(at.x, at.y + 38, 16, white, "Catch it!", .5f);
        }
        if (state.total < 15)
            text(project(Scenery::heart).x, project(Scenery::heart).y + 118, 20, white, "Click the crystal, or press Space", .5f);
        if (messageTime > 0) {
            float wide = ui::GetFont()->CalcTextSizeA(18 * k, 1e9f, 0, message.c_str()).x / k + 36;
            plate(free / 2 - wide / 2, 652, wide, 38, panel);
            text(free / 2, 661, 18, white, message, .5f);
        }
        for (auto& r : rises)
            text(r.x, r.y - 70 * ease(r.age), 22, (r.color & 0x00ffffff) | (ImU32(255 * (1 - r.age)) << 24), r.text, .5f);
        text(28, 694, 13, dim, "M  sound " + std::string(sound->muted ? "off" : "on"));
    }
    void hud(float dt) {
        float w = width / k;
        ui::SetNextWindowPos({0, 0});
        ui::SetNextWindowSize({float(width), float(height)});
        ui::PushStyleVar(ImGuiStyleVar_WindowPadding, {0, 0});
        ui::Begin("HUD", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoBringToFrontOnFocus);
        draw = ui::GetWindowDrawList();
        bool down = mouse.m_buttons[entry::MouseButton::Left], clicked = !std::exchange(wasDown, down) && down;
        ImVec2 at{mouse.m_mx / k, mouse.m_my / k};
        if (waking < 0) {
            status(w - panelWidth);
            shop(w);
            if (clicked && at.x < w - panelWidth)
                clickWorld(at);
        } else {
            float t = waking / sunrise;
            text(w / 2, 90, 54, IM_COL32(255, 255, 255, int(255 * ease(t * 3) * (1 - ease(t * 4 - 3)))), "First light", .5f);
            draw->AddRectFilled({0, 0}, {float(width), float(height)}, IM_COL32(255, 244, 224, int(255 * ease(t * 4 - 3))));
        }
        ui::End();
        ui::PopStyleVar();
        for (auto& r : rises)
            r.age += dt * 1.1f;
        std::erase_if(rises, [](auto& r) { return r.age >= 1; });
        messageTime -= dt, confirm -= dt;
    }
    void keys() {
        readEntryInput(actions);
        if (actions.pressed("sound"))
            sound->muted = !sound->muted;
        if (waking >= 0)
            return;
        if (actions.pressed("strike"))
            hitCrystal(project(Scenery::heart));
        if (actions.pressed("amount"))
            amount = (amount + 1) % 3;
        if (actions.pressed("focus"))
            focusMore();
        for (int i = 0; i < 6; i++)
            if (actions.pressed("buy" + std::to_string(i + 1)))
                purchase(i);
    }
    // Plays through the real input for the test: strikes with the mouse, buys with the mouse and a key, catches a star.
    // With enough light it calls the dawn instead.
    void pretend() {
        if (frame == 1)
            rich = embersAtDawn(state) >= 1;
        if (rich) {
            mouse.m_mx = int32_t((width / k - panelWidth / 2) * k), mouse.m_my = int32_t(600 * k);
            mouse.m_buttons[entry::MouseButton::Left] = (frame >= 20 && frame < 22) || (frame >= 40 && frame < 42);
            return;
        }
        ImVec2 at = project(Scenery::heart);
        bool down = frame > 10 && frame < 170 && frame % 4 < 2; // 40 strikes.
        if (frame >= 180 && frame < 190)
            at = {width / k - panelWidth / 2, 80}, down = frame >= 184 && frame < 186; // A firefly.
        inputSetKeyState(entry::Key::Key1, 0, frame == 200);
        if (frame == 210)
            state.star = starTime * .6f;
        if (frame > 210 && frame < 230)
            at = project(scene.starAt(state)), down = frame >= 216 && frame < 218;
        mouse.m_mx = int32_t(at.x * k), mouse.m_my = int32_t(at.y * k);
        mouse.m_buttons[entry::MouseButton::Left] = down;
    }
    bool update() override {
        if (entry::processEvents(width, height, debug, flags, &mouse))
            return false;
        timer.frame();
        if (!width || !height) {
            bgfx::frame();
            return true;
        }
        float real = bx::toSeconds<float>(timer.getDeltaTime()), dt = std::min(.1f, real);
        k = height / 720.f;
        frame++;
        look(dt);
        if (test)
            pretend();
        keys();
        if (waking >= 0) {
            if ((waking += dt) >= sunrise) {
                dawn(state);
                waking = -1;
                scene.update(state, 0, true);
                keep();
                say("Night " + std::to_string(state.nights + 1) + ". Your embers glow: +" + number(state.embers * 25) + "% light", 9);
            }
        } else
            step(state, std::min(real, 3600.f)); // The whole time: a window that stood still still earns.
        if ((saveIn -= dt) <= 0)
            keep();
        float day = waking >= 0 ? 1 + ease(waking / sunrise * 1.4f) : sky(state);
        sound->sky = day;
        if (scene.daylight(day))
            gpu->request(scene.level, *jobs);
        scene.update(state, dt);
        gpu->poll();
        gpu->render(scene.level, scene.poses, camera, uint16_t(width), uint16_t(height), scene.level.look);
        imguiBeginFrame(mouse.m_mx, mouse.m_my, mouse.m_buttons[entry::MouseButton::Left] ? IMGUI_MBUT_LEFT : 0, mouse.m_mz, uint16_t(width), uint16_t(height));
        hud(dt);
        imguiEndFrame();
        bgfx::frame();
        return true;
    }
    int shutdown() override {
        keep();
        sound.reset();
        imguiDestroy();
        gpu.reset();
        jobs.reset();
        bgfx::shutdown();
        return 0;
    }
};
ENTRY_IMPLEMENT_MAIN(Firstlight, "Firstlight", "An island in the dark", "");
