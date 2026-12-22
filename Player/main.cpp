// Runs a level without Studio: first person, with the level's physics and components. Studio's Export game copies this
// program beside a "data" folder (see engine::exportGame), and gives it the name of the game.
#include "common.h"
#include "bgfx_utils.h"
#include "entry/input.h"
#include "imgui/imgui.h"
#include <engine/component.hpp>
#include <engine/input.hpp>
#include <engine/log.hpp>
#include <engine/math.hpp>
#include <engine/simulation.hpp>
#include <engine/sound.hpp>
#include "../Runtime/host/entry_input.hpp"
#include <fstream>
#include <windows.h>
using namespace engine;
namespace ui = ImGui;
namespace fs = std::filesystem;
namespace {
fs::path here() {
    wchar_t path[32768]{};
    GetModuleFileNameW(nullptr, path, DWORD(std::size(path)));
    return fs::path(path).parent_path();
}
// Mouse movement straight from the device. The host's locked mouse keeps only the last movement of each frame.
class RawMouse {
    HWND window = nullptr;

  public:
    ~RawMouse() {
        if (window)
            DestroyWindow(window);
    }
    void open() {
        window = CreateWindowExW(0, L"STATIC", nullptr, 0, 0, 0, 0, 0, HWND_MESSAGE, nullptr, nullptr, nullptr);
        RAWINPUTDEVICE mouse{1, 2, RIDEV_INPUTSINK, window};
        if (!window || !RegisterRawInputDevices(&mouse, 1, sizeof(mouse)))
            warn("player", "No raw mouse input");
    }
    Vec3 moved() { // Counts since the last call, in x and y.
        Vec3 sum{};
        for (MSG m; window && PeekMessageW(&m, window, 0, 0, PM_REMOVE);) {
            RAWINPUT input{};
            UINT size = sizeof(input);
            if (m.message == WM_INPUT && GetRawInputData(HRAWINPUT(m.lParam), RID_INPUT, &input, &size, sizeof(RAWINPUTHEADER)) != UINT(-1) &&
                input.header.dwType == RIM_TYPEMOUSE && !(input.data.mouse.usFlags & MOUSE_MOVE_ABSOLUTE))
                sum.x += float(input.data.mouse.lLastX), sum.y += float(input.data.mouse.lLastY);
            DefWindowProcW(m.hwnd, m.message, m.wParam, m.lParam);
        }
        return sum;
    }
};
} // namespace

class Player : public entry::AppI {
    std::optional<Lighting> gpu;
    std::optional<Jobs> jobs;
    Game game;
    Level level, shown; // shown: without the objects that components hid.
    std::set<size_t> hidden;
    std::optional<Physics> physics;
    std::optional<Components> parts; // Declared after physics, so they are destroyed first.
    std::optional<Sounds> sounds;
    std::optional<Character> body;
    Vec3 velocity{};
    float yaw = 0, pitch = 0;
    bool jump = false, paused = false, focused = false, locked = false, quit = false, automated = false, test = false, failed = false;
    int frame = 0;
    FixedClock<> clock;
    FrameTime timer;
    RawMouse mouse;
    entry::MouseState pointer{};
    uint32_t width = 0, height = 0, debug = 0, flags = BGFX_RESET_VSYNC;
    Actions actions{R"(
        ahead  W Up S:-1 Down:-1 PadLeftY
        side   D Right A:-1 Left:-1 PadLeftX
        turn   PadRightX
        tilt   PadRightY
        run    Shift PadThumbL PadTriggerL
        jump   Space PadA
        menu   Esc PadStart
    )"};

  public:
    Player(const char* n, const char* d, const char* url) : AppI(n, d, url) {}
    void init(int32_t argc, const char* const* argv, uint32_t w, uint32_t h) override {
        Args args(argc, argv);
        width = w, height = h;
        for (int i = 1; i < argc; i++) {
            automated |= std::string(argv[i]) == "--screenshot";
            test |= std::string(argv[i]) == "--ui-test";
        }
        bgfx::Init init;
        init.type = args.m_type;
        init.vendorId = args.m_pciId;
        init.swapChain.nwh = entry::getNativeWindowHandle(entry::kDefaultWindowHandle);
        init.swapChain.width = w;
        init.swapChain.height = h;
        init.reset = flags;
        if (!bgfx::init(init))
            std::abort();
        imguiCreate();
        attempt([&] {
            auto data = here() / "data";
            game = Game::load(data);
            entry::setWindowTitle(entry::kDefaultWindowHandle, game.name.c_str());
            for (auto& problem : scriptProblems())
                error("player", "{}", problem);
            level = shown = Level::load(data / "game.level");
            jobs.emplace();
            gpu.emplace(data / "shaders");
            if (automated)
                gpu->prepare(level, *jobs);
            else
                gpu->request(level, *jobs);
            physics.emplace(level);
            parts.emplace(level, *physics);
            sounds.emplace(level, !automated);
            body.emplace(*physics, game.start);
            yaw = game.yaw;
            mouse.open();
        });
    }
    template <class Fn> void attempt(Fn fn, const char* title = "The game cannot start") {
        try {
            fn();
        } catch (const std::exception& e) {
            failed = true;
            error("player", "{}", e.what());
            if (automated)
                std::ofstream("player-error.txt") << e.what();
            else {
                entry::setMouseLock(entry::kDefaultWindowHandle, false);
                MessageBoxA(HWND(entry::getNativeWindowHandle(entry::kDefaultWindowHandle)), e.what(), title, MB_ICONERROR);
            }
        }
    }
    void step(float dt) {
        auto forward = heading(yaw);
        Vec3 wish = forward * actions.value("ahead") + Vec3{forward.z, 0, -forward.x} * actions.value("side");
        if (length(wish) > 1)
            wish = unit(wish);
        velocity = walk(*body, velocity, wish * (actions.down("run") ? 6.5f : 3.2f), std::exchange(jump, false), dt);
        if (body->feet().y < game.start.y - 60) { // Fell out of the level.
            body->place(game.start);
            velocity = {};
        }
        parts->step(dt, &*body);
        parts->contacts(); // Empties the list. Nothing here uses it.
    }
    void menu() {
        ui::SetNextWindowPos({width * .5f, height * .5f}, 0, {.5f, .5f});
        ui::Begin(game.name.c_str(), nullptr, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings);
        if (ui::Button("Resume", {220, 0}))
            paused = false;
        if (ui::Button("Full screen", {220, 0}))
            entry::toggleFullscreen(entry::kDefaultWindowHandle);
        if (ui::Button("Quit", {220, 0}))
            quit = true;
        ui::End();
    }
    bool update() override {
        bool more = false;
        attempt([&] { more = play(); }, "The game stopped");
        return more;
    }
    bool play() {
        if (failed || quit || entry::processEvents(width, height, debug, flags, &pointer))
            return false;
        timer.frame();
        float dt = std::min(.1f, bx::toSeconds<float>(timer.getDeltaTime()));
        const bool ready = !gpu->poll();
        if (test && ready) { // Forward from the start, then the menu.
            inputSetKeyState(entry::Key::KeyW, 0, frame >= 30 && frame < 90);
            inputSetKeyState(entry::Key::Esc, 0, frame == 150);
            if (frame == 25 || frame == 120 || frame == 160)
                std::ofstream("player.log", std::ios::app) << frame << " " << body->feet().x << " " << body->feet().y << " " << body->feet().z << " "
                                                           << body->grounded() << " " << parts->running() << " " << paused << " " << sounds->playing() << "\n";
        }
        frame += ready;
        readEntryInput(actions);
        bool front = GetForegroundWindow() == HWND(entry::getNativeWindowHandle(entry::kDefaultWindowHandle));
        if (std::exchange(focused, front) && !front && !test)
            paused = true;
        if (actions.pressed("menu"))
            paused = !paused;
        if (bool lock = focused && !paused && !test; lock != locked)
            entry::setMouseLock(entry::kDefaultWindowHandle, locked = lock);
        auto turn = mouse.moved();
        if (ready && !paused) {
            if (locked)
                yaw += turn.x * .0022f, pitch -= turn.y * .0022f;
            yaw += actions.value("turn") * 2.6f * dt, pitch += actions.value("tilt") * 2 * dt;
            pitch = std::clamp(pitch, -1.45f, 1.45f);
            jump |= actions.pressed("jump");
            clock.advance(dt, [&] { step(float(clock.step)); });
            if (hidden != parts->hidden()) {
                hidden = parts->hidden(), shown = level;
                for (auto i : hidden)
                    shown.objects[i].visible = false;
            }
        }
        if (!width || !height) { // Minimized.
            bgfx::frame();
            return true;
        }
        Camera camera;
        camera.eye = body->feet() + Vec3{0, 1.6f, 0};
        camera.target = camera.eye + heading(yaw) * std::cos(pitch) + Vec3{0, std::sin(pitch), 0};
        camera.fov = 70, camera.nearPlane = .05f;
        auto places = physics->matrices();
        if (ready)
            sounds->update(*parts, places, camera, paused);
        gpu->render(shown, places, camera, uint16_t(width), uint16_t(height), level.look);
        imguiBeginFrame(pointer.m_mx, pointer.m_my, paused && pointer.m_buttons[entry::MouseButton::Left] ? IMGUI_MBUT_LEFT : 0, pointer.m_mz, uint16_t(width),
                        uint16_t(height));
        if (!ready)
            ui::GetForegroundDrawList()->AddText({24, height - 40.f}, IM_COL32(255, 255, 255, 220), "Loading...");
        if (paused)
            menu();
        imguiEndFrame();
        bgfx::frame();
        return true;
    }
    int shutdown() override {
        body.reset();
        sounds.reset();
        parts.reset();
        physics.reset();
        imguiDestroy();
        gpu.reset();
        jobs.reset();
        bgfx::shutdown();
        return failed;
    }
};
ENTRY_IMPLEMENT_MAIN(Player, "Player", "Runs an exported level", "");
