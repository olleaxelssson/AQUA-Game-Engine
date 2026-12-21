#include "common.h"
#include "bgfx_utils.h"
#include "entry/input.h"
#include "imgui/imgui.h"
#include "scene.h"
#include "sound.h"
#include <engine/log.hpp>
#include <engine/simulation.hpp>
#include "../Runtime/host/entry_input.hpp"
using namespace ember;
namespace ui = ImGui;
namespace {
const std::filesystem::path root = "../../.."; // The programs run from build/cmake/bgfx.
constexpr ImU32 paper = IM_COL32(244, 234, 214, 255), warm = IM_COL32(255, 186, 92, 255), soft = IM_COL32(205, 200, 190, 255);
ImU32 faded(ImU32 c, float a) { return (c & 0x00ffffff) | (ImU32(std::clamp(a, 0.f, 1.f) * ((c >> 24) & 255)) << 24); }
} // namespace

class Emberline : public entry::AppI {
    std::optional<Lighting> gpu;
    std::optional<Jobs> jobs;
    std::optional<Sound> sound;
    std::optional<World> world;
    std::optional<Hero> hero;
    Stage scene;
    FixedClock<120> clock;
    FrameTime timer;
    entry::MouseState mouse{};
    uint32_t width = 0, height = 0, debug = 0, flags = BGFX_RESET_VSYNC;
    enum class Screen { Menu, Game, Pause } screen = Screen::Menu;
    bool quit = false, bot = false, muted = false;
    float jumpTo = 0; // Seconds of play to run before the first frame, for tests.
    Bot driver;
    std::string problem; // Why the player's controls did not load.
    Actions actions{R"(
        ahead    W Up S:-1 Down:-1 PadLeftY
        side     D Right A:-1 Left:-1 PadLeftX
        turn     PadRightX
        tilt     PadRightY
        jump     Space PadA
        use      E PadX
        drop     C PadB
        walk     Shift PadShoulderL
        confirm  Enter PadA
        skip     Enter PadY
        pause    Esc PadStart PadBack
        sound    M PadThumbL
    )"};
    Input pressed;   // Presses since the last tick.
    float yaw = 0, pitch = .16f, reach = 3.3f, time = 0, idleLook = 9, shake = 0, objectiveAge = 0;
    Vec3 pivot;
    std::string objective;
    int steps = 0;

  public:
    Emberline(const char* n, const char* d, const char* url) : AppI(n, d, url) {}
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
        for (int i = 1; i < argc; i++) {
            muted |= std::string(argv[i]) == "--screenshot"; // Captures are silent.
            if (std::string(argv[i]) == "--bot") { // Plays by itself, starting this many seconds in. For tests.
                bot = true;
                jumpTo = i + 1 < argc ? float(std::atof(argv[i + 1])) : 0;
            }
        }
        try {
            actions.load(root / "Emberline/Controls.txt");
        } catch (const std::exception& e) {
            error("emberline", "{}", e.what());
            problem = e.what();
        }
        imguiCreate();
        jobs.emplace();
        gpu.emplace(root / "Runtime/shaders");
        world.emplace(root / "Emberline/Data");
        hero.emplace(root / "Emberline/Data/tove.clips");
        scene.build(*gpu, *jobs, *world, *hero);
        sound.emplace();
        if (bot) {
            screen = Screen::Game;
            for (float t = 0; t < jumpTo; t += tick) {
                world->step(driver.next(*world));
                if (t > jumpTo - 1 && int(t / tick) % 4 == 0)
                    hero->update(*world, tick * 4);
            }
            world->signals.clear();
            yaw = world->yaw;
            time = jumpTo;
        }
        pivot = world->feet;
        timer.reset();
    }
    void start() {
        world.emplace(root / "Emberline/Data");
        objective.clear();
        clock.remaining = 0;
        yaw = 0, pitch = .16f;
        screen = Screen::Game;
    }
    void controls(float dt) {
        readEntryInput(actions);
        bool jump = actions.pressed("jump"), enter = actions.pressed("confirm"), back = actions.pressed("pause");
        if (actions.pressed("sound"))
            muted = !muted;
        if (screen == Screen::Menu) {
            if (enter || jump)
                start();
            return;
        }
        if (world->phase == Phase::End) {
            if (enter || back)
                screen = Screen::Menu, world.emplace(root / "Emberline/Data");
            return;
        }
        if (back)
            screen = screen == Screen::Pause ? Screen::Game : Screen::Pause;
        if (screen == Screen::Pause) {
            if (enter)
                screen = Screen::Game;
            return;
        }
        if (world->sequence()) {
            if (actions.pressed("skip") || (jump && world->sceneTime > 1))
                world->skip();
            return;
        }
        pressed.jump |= jump, pressed.use |= actions.pressed("use"), pressed.drop |= actions.pressed("drop");
        float x = actions.value("side"), z = actions.value("ahead");
        Vec3 ahead = heading(yaw), right{ahead.z, 0, -ahead.x}, move = ahead * z + right * x;
        pressed.move = move * (1 / std::max(1.f, length(move)));
        pressed.walk = actions.down("walk");
        float look[3];
        inputGetMouse(look);
        float rx = actions.value("turn"), ry = actions.value("tilt");
        float dx = (inputIsMouseLocked() ? look[0] * 2.6f : 0) + rx * dt * 2.8f, dy = (inputIsMouseLocked() ? look[1] * 1.7f : 0) - ry * dt * 1.8f;
        yaw = wrap(yaw + dx);
        pitch = std::clamp(pitch + dy, -.75f, 1.1f);
        idleLook = std::abs(dx) + std::abs(dy) > 1e-4f ? 0 : idleLook + dt;
    }
    Camera camera(float dt) {
        auto& w = *world;
        Camera cam;
        cam.nearPlane = .08f;
        cam.farPlane = 4000;
        if (screen == Screen::Menu) {
            float a = time * .02f;
            cam.eye = {30 + std::sin(a) * 6, 3 + std::sin(time * .11f), -12 + std::cos(a) * 5};
            cam.target = {7, 9, 52};
            cam.fov = 44;
            return cam;
        }
        if (auto* s = w.sequence()) {
            if (auto c = s->sample(w.sceneTime).camera) {
                cam.eye = c->eye, cam.target = c->target, cam.fov = c->fov;
                // A person holds this camera.
                float k = length(cam.target - cam.eye) * .0035f;
                cam.target += Vec3{std::sin(time * 1.1f) + .5f * std::sin(time * 2.7f), std::sin(time * 1.37f + 2) + .4f * std::sin(time * 3.1f), 0} * k;
            }
            pivot = w.feet;
            yaw = w.yaw;
            return cam;
        }
        bool climbing = w.state == State::Hang || w.state == State::Leap || w.state == State::Mantle;
        pivot = mix(pivot, w.feet, approach(climbing ? 9.f : 16.f, dt));
        pivot.y = mix(pivot.y, w.feet.y, approach(3, dt));
        // Without a hand on the camera, it drifts behind her.
        float speed = length(flat(w.velocity));
        if ((idleLook > 1.2f || bot) && (speed > 1.5f || climbing))
            yaw = wrap(yaw + wrap((climbing ? yawOf(-w.ledges[w.ledge].out) : w.yaw) - yaw) * approach(bot ? 3.f : 1.1f, dt));
        if (bot)
            pitch = mix(pitch, climbing ? -.12f : .14f, approach(2, dt));
        Vec3 look = Quat::axis({0, 1, 0}, yaw).rotate(Quat::axis({1, 0, 0}, pitch).rotate({0, 0, 1}));
        Vec3 right{std::cos(yaw), 0, -std::sin(yaw)};
        Vec3 head = pivot + Vec3{0, climbing ? 1.2f : 1.45f, 0};
        float shoulder = .38f, wanted = climbing ? 4.3f : 3.1f + speed * .1f;
        if (auto side = w.ray(head, right, shoulder + .25f))
            shoulder = std::max(0.f, side->distance - .25f);
        Vec3 from = head + right * shoulder;
        if (auto wall = w.ray(from, -look, wanted + .3f))
            wanted = std::max(.6f, wall->distance - .3f);
        reach = wanted < reach ? wanted : mix(reach, wanted, approach(3, dt));
        cam.eye = from - look * reach;
        cam.target = from + look * 4;
        shake *= 1 - approach(1.6f, dt);
        cam.target += Vec3{std::sin(time * 47), std::sin(time * 39 + 1), 0} * (shake * .07f);
        cam.fov = 58 + std::clamp(speed - 3, 0.f, 3.f) * 1.6f;
        return cam;
    }

    // Drawing. Positions are in a 720-line layout, scaled to the window.
    float k = 1;
    ImDrawList* draw = nullptr;
    float textWidth(const char* s, float size) { return ui::GetFont()->CalcTextSizeA(size * k, 1e9f, 0, s).x / k; }
    void text(float x, float y, float size, ImU32 c, const std::string& s, float align = 0, float alpha = 1) {
        ImVec2 at{(x - textWidth(s.c_str(), size) * align) * k, y * k};
        draw->AddText(ui::GetFont(), size * k, {at.x + 1.5f * k, at.y + 1.5f * k}, faded(IM_COL32(0, 0, 0, 190), alpha), s.c_str());
        draw->AddText(ui::GetFont(), size * k, at, faded(c, alpha), s.c_str());
    }
    void spaced(float x, float y, float size, float gap, ImU32 c, const std::string& s, float alpha) { // Centred, letter by letter.
        float total = -gap;
        for (char ch : s)
            total += textWidth(std::string(1, ch).c_str(), size) + gap;
        x -= total / 2;
        for (char ch : s) {
            std::string one(1, ch);
            text(x, y, size, c, one, 0, alpha);
            x += textWidth(one.c_str(), size) + gap;
        }
    }
    std::string key(const char* action) { return actions.label(action); }
    std::string sides() {
        auto left = actions.label("side", -1), right = actions.label("side");
        return left == right ? left : left + ", " + right;
    }
    std::string moveKeys() { // "WASD", or the name of the stick.
        auto a = key("ahead"), b = actions.label("side", -1), c = actions.label("ahead", -1), d = key("side");
        return a == c ? a : a.size() + b.size() + c.size() + d.size() == 4 ? a + b + c + d : a + ", " + b + ", " + c + ", " + d;
    }
    std::string lookKeys() { return actions.gamepad() ? key("turn") : "Mouse"; }
    bool button(const char* id, float x, float y, float w, const char* label) {
        ui::SetCursorScreenPos({(x - w / 2) * k, y * k});
        bool click = ui::InvisibleButton(id, {w * k, 40 * k}), over = ui::IsItemHovered();
        if (over)
            draw->AddRectFilled({(x - w / 2) * k, y * k}, {(x + w / 2) * k, (y + 40) * k}, IM_COL32(255, 186, 92, 40), 4 * k);
        text(x, y + 8, 22, over ? warm : paper, label, .5f);
        return click;
    }
    void hud(float dt) {
        auto& w = *world;
        k = height / 720.f;
        float W = width / k;
        ui::SetNextWindowPos({0, 0});
        ui::SetNextWindowSize({float(width), float(height)});
        ui::PushStyleVar(ImGuiStyleVar_WindowPadding, {0, 0});
        ui::Begin("HUD", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoMove);
        draw = ui::GetWindowDrawList();
        auto cover = [&](float y0, float y1, float a) { draw->AddRectFilled({0, y0 * k}, {W * k, y1 * k}, IM_COL32(4, 5, 8, int(std::clamp(a, 0.f, 1.f) * 255))); };
        if (screen == Screen::Menu) {
            cover(0, 720, .22f);
            spaced(W / 2, 200, 78, 16, paper, "EMBERLINE", 1);
            text(W / 2, 296, 19, soft, "Chapter one: The Lantern Stair", .5f);
            if (button("start", W / 2, 400, 220, "Begin"))
                start();
            else if (button("quit", W / 2, 448, 220, "Quit"))
                quit = true;
            text(W / 2, 600, 16, soft, moveKeys() + "  move      " + lookKeys() + "  look      " + key("jump") + "  jump, climb      " + key("use") + "  use      " + key("drop") + "  let go      " + key("walk") + "  walk", .5f);
            text(W / 2, 626, 16, soft, key("pause") + "  pause      " + key("sound") + "  sound" + (actions.gamepad() ? "" : "      A gamepad works too"), .5f);
            if (!problem.empty())
                text(W / 2, 660, 15, warm, "Your controls did not load. " + problem, .5f);
        } else {
            bool scene = w.sequence();
            cover(0, 720, w.black);
            if (scene) {
                cover(0, 78, 1), cover(642, 720, 1);
                text(W - 30, 690, 14, soft, key("skip") + "  skip", 1, .6f);
            }
            if (scene && w.title && w.titleTime < 5.2f)
                spaced(W / 2, 300, 84, 18, paper, "EMBERLINE", std::min(w.titleTime / 1.2f, (5.2f - w.titleTime) / 1.2f));
            if (w.spoken) {
                std::string name = w.spoken->speaker + ":  ";
                float a = textWidth(name.c_str(), 22), total = a + textWidth(w.spoken->text.c_str(), 22), y = scene ? 664 : 636.f;
                text(W / 2 - total / 2, y, 22, warm, name);
                text(W / 2 - total / 2 + a, y, 22, paper, w.spoken->text);
            }
            if (!scene && w.phase == Phase::Play) {
                if (objective != w.objective)
                    objective = w.objective, objectiveAge = 0;
                objectiveAge += dt;
                float a = std::min(objectiveAge / .5f, 1.f) * (objectiveAge < 6 ? 1 : std::max(.45f, 1 - (objectiveAge - 6)));
                draw->AddRectFilled({34 * k, 36 * k}, {37 * k, 60 * k}, faded(warm, a));
                text(46, 36, 20, paper, objective, 0, a);
                std::string hint;
                if (int u = w.usable(); u >= 0)
                    hint = key("use") + (u == 3 ? "   Read" : "   Turn the mirror");
                else if (w.state == State::Hang)
                    hint = w.ledges[w.ledge].top ? key("jump") + "   Climb up" : key("jump") + "   Reach higher      " + sides() + " + " + key("jump") + "   Reach across      " + key("drop") + "   Let go";
                else if (w.feet.z < 13 && w.feet.y < 1 && w.deaths == 0)
                    hint = w.feet.z > 9 ? key("jump") + "   Jump" : moveKeys() + "   Move      " + lookKeys() + "   Look";
                else if (w.feet.z > 22 && w.feet.y < 1 && w.state == State::Ground)
                    hint = "Jump at a ledge to grab it";
                if (!hint.empty())
                    text(W / 2, 560, 18, soft, hint, .5f);
            }
            if (w.phase == Phase::End) {
                cover(0, 720, 1);
                spaced(W / 2, 270, 46, 10, paper, "THE LANTERN STAIR", 1);
                text(W / 2, 342, 19, soft, "The opening of Emberline ends here.", .5f);
                text(W / 2, 420, 18, warm, key("confirm") + "   Back to the title", .5f);
            }
            if (screen == Screen::Pause) {
                cover(0, 720, .55f);
                text(W / 2, 220, 40, paper, "Paused", .5f);
                if (button("resume", W / 2, 310, 260, "Resume"))
                    screen = Screen::Game;
                else if (button("again", W / 2, 358, 260, "Start again"))
                    start();
                else if (button("title", W / 2, 406, 260, "Title screen"))
                    screen = Screen::Menu, world.emplace(root / "Emberline/Data");
            }
        }
        ui::End();
        ui::PopStyleVar();
    }
    bool update() override {
        if (entry::processEvents(width, height, debug, flags, &mouse) || quit)
            return false;
        timer.frame();
        if (!width || !height) {
            bgfx::frame();
            return true;
        }
        float dt = std::min(.1f, bx::toSeconds<float>(timer.getDeltaTime()));
        controls(dt);
        inputSetMouseLock(screen == Screen::Game && !bot && world->phase != Phase::End);
        if (screen != Screen::Pause)
            time += dt;
        if (screen == Screen::Game)
            clock.advance(dt, [&] {
                Input in = bot ? driver.next(*world) : pressed;
                pressed.jump = pressed.use = pressed.drop = false;
                world->step(in);
            });
        for (auto& s : world->signals) {
            sound->play(s);
            if (s == "crack" || s == "land hard" || s == "rumble")
                shake = 1;
            if (s == "plank" || s == "door")
                shake = std::max(shake, .5f);
        }
        world->signals.clear();
        if (screen != Screen::Pause)
            hero->update(*world, dt);
        if (std::exchange(steps, hero->steps) != hero->steps && screen == Screen::Game)
            sound->play("step");
        Camera cam = camera(dt);
        bool danger = world->collapse >= 0 && world->feet.z < 64;
        sound->mood({1 - ease((cam.eye.z - 88) / 8), danger ? 1.f : 0.f, world->sequence() || screen == Screen::Menu ? .9f : .45f, muted || screen == Screen::Pause ? 0.f : .75f});
        gpu->poll();
        scene.update(*gpu, *world, *hero, cam, time);
        gpu->render(scene.level, scene.poses, cam, uint16_t(width), uint16_t(height), scene.post);
        bool pointer = !inputIsMouseLocked();
        imguiBeginFrame(pointer ? mouse.m_mx : -1, pointer ? mouse.m_my : -1, pointer && mouse.m_buttons[entry::MouseButton::Left] ? IMGUI_MBUT_LEFT : 0, mouse.m_mz, uint16_t(width), uint16_t(height));
        hud(dt);
        imguiEndFrame();
        bgfx::frame();
        return true;
    }
    int shutdown() override {
        sound.reset();
        imguiDestroy();
        gpu.reset();
        jobs.reset();
        bgfx::shutdown();
        return 0;
    }
};
ENTRY_IMPLEMENT_MAIN(Emberline, "Emberline", "The Lantern Stair", "");
