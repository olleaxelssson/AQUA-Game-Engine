// Runs a game's levels without Studio: with their physics and components. Studio's Export game copies this
// program beside a "data.pack" (see engine::exportGame), and gives it the name of the game.
#include "common.h"
#include "bgfx_utils.h"
#include "entry/input.h"
#include "imgui/imgui.h"
#include <engine/animation.hpp>
#include <engine/flat.hpp>
#include <engine/input.hpp>
#include <engine/log.hpp>
#include <engine/math.hpp>
#include <engine/simulation.hpp>
#include <engine/world.hpp>
#include "../Runtime/host/entry_input.hpp"
#include "../Runtime/host/film.hpp"
#include "../Runtime/host/fonts.hpp"
#include "../Runtime/host/graphics_api.hpp"
#include "../Runtime/host/interface.hpp"
#include "../Runtime/host/partner.hpp"
#include "../Runtime/host/poses.hpp"
#include "../Runtime/host/rumble.hpp"
#include <chrono>
#include <ctime>
#include <fstream>
#include <iomanip>
#include <numeric>
#include <sys/stat.h>
#include <windows.h>
#include <shlobj.h>
#include <psapi.h>
using namespace engine;
namespace ui = ImGui;
namespace fs = std::filesystem;
namespace {
fs::path here() {
    wchar_t path[32768]{};
    GetModuleFileNameW(nullptr, path, DWORD(std::size(path)));
    return fs::path(path).parent_path();
}
constexpr const char* defaults = R"(
    ahead  W Up S:-1 Down:-1 PadLeftY
    side   D Right A:-1 Left:-1 PadLeftX
    turn   PadRightX
    tilt   PadRightY
    run    Shift PadThumbL PadTriggerL
    jump   Space PadA
    use    E PadX
    attack MouseLeft PadTriggerR
    dash   Q PadShoulderL
    crouch C PadB
    reload R PadY
    aim    MouseRight PadShoulderR
    menu   Esc PadStart
    accept Enter Space PadA
    back   Esc PadB
    screen Tab PadBack
)";
struct Settings { // Of the player, in Settings.txt.
    float sound = 1, mouse = 1, view = 70, vibration = 1;
    float language = -1;                         // Of the component Language. -1: the player has not chosen one.
    bool best = true, sync = true, full = false; // best: as the game was made.
    int textures = normalTextures;               // Of textureQualities.
    float text = 1, shake = 1;                   // Size of letters, and how much the camera shakes.
    int sight = 0;                               // As PostSettings::sight.
    bool blur = true;                            // Of what moves.
    GraphicsSettings graphics;
    int api = 0; // Of graphicsApis. For the next start.
    void load(const fs::path& file) {
        std::ifstream f(file);
        float v;
        for (std::string name; f >> name >> v;)
            if (name == "sound")
                sound = std::clamp(v, 0.f, 1.f);
            else if (name == "mouse")
                mouse = std::clamp(v, .1f, 4.f);
            else if (name == "view")
                view = std::clamp(v, 50.f, 110.f);
            else if (name == "vibration")
                vibration = std::clamp(v, 0.f, 1.f);
            else if (name == "language")
                language = std::clamp(v, -1.f, 63.f);
            else if (name == "quality")
                best = v != 0;
            else if (name == "textures")
                textures = int(std::clamp(v, 0.f, float(std::size(textureQualities) - 1)));
            else if (name == "sync")
                sync = v != 0;
            else if (name == "full")
                full = v != 0;
            else if (name == "text")
                text = std::clamp(v, 1.f, 1.75f);
            else if (name == "shake")
                shake = std::clamp(v, 0.f, 1.f);
            else if (name == "sight")
                sight = int(std::clamp(v, 0.f, 3.f));
            else if (name == "blur")
                blur = v != 0;
            else if (name == "api")
                api = knownApi(int(std::clamp(v, -1.f, 99.f)));
            else
                for (auto& o : graphicsOptions)
                    if (name == std::string("graphics.") + o.key)
                        graphics.*o.value = int(std::clamp(v, 0.f, 3.f));
    }
    bool save(const fs::path& file) const {
        std::error_code ignored;
        if (file.has_parent_path())
            fs::create_directories(file.parent_path(), ignored);
        std::ofstream f(file);
        f << "sound " << sound << "\nmouse " << mouse << "\nview " << view << "\nvibration " << vibration << "\nlanguage " << language << "\nquality " << best << "\ntextures " << textures << "\nsync " << sync << "\nfull " << full << "\n";
        f << "text " << text << "\nshake " << shake << "\nsight " << sight << "\nblur " << blur << "\napi " << api << "\n";
        for (auto& o : graphicsOptions)
            f << "graphics." << o.key << " " << graphics.*o.value << "\n";
        return bool(f.flush());
    }
};
struct Choice { // A row of the Controls menu.
    const char *label, *action;
    int direction;
};
constexpr Choice choices[]{{"Forward", "ahead", 1}, {"Back", "ahead", -1}, {"Left", "side", -1}, {"Right", "side", 1}, {"Run", "run", 1}, {"Jump", "jump", 1}, {"Use", "use", 1}, {"Attack", "attack", 1}, {"Dash", "dash", 1}, {"Reload", "reload", 1}, {"Aim", "aim", 1}, {"Crouch", "crouch", 1}};
constexpr const char* acts[]{"use", "attack", "jump", "dash", "reload", "aim", "crouch"}; // By Act.
static_assert(std::size(acts) == size_t(Act::Count));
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
    Level level;
    std::optional<Animations> animations;
    std::optional<Physics> physics;
    std::vector<Matrix> places;
    std::optional<Components> parts; // Declared after physics, so they are destroyed first.
    std::optional<Sounds> sounds;
    std::optional<Regions> regions;
    bool loading = true;
    size_t toLoad = 0; // Files that this level waited for, at most. // Everything that the start of a level needs. Regions load while the game goes on.
    std::vector<Vec3> route; // For --route: the player goes from point to point, and route.log gets the time of each frame.
    size_t routeAt = 0;
    int posesAt = 0; // For --poses: each frame is 1/60 s, and poses.txt gets the places of the objects in this frame.
    Air air;
    std::optional<Character> body;
    std::optional<FlatPlayer> flatly; // In a 2D level.
    Vec3 velocity{};
    float yaw = 0, pitch = 0;
    bool jump = false, paused = false, focused = false, locked = false, quit = false, automated = false, test = false, failed = false;
    int frame = 0;
    FixedClock<> clock;
    FrameTime timer;
    RawMouse mouse;
    entry::MouseState pointer{};
    int32_t lastWheel = 0;
    uint32_t width = 0, height = 0, debug = 0, flags = BGFX_RESET_VSYNC;
    Actions actions{defaults};
    fs::path controls; // The player's own keys. Not in the game's folder, which can be read-only.
    Settings settings;
    bool choosing = false;            // The Controls menu is open.
    bool setting = false;             // The Settings menu is open.
    bool detailed = false;            // And its page Graphics.
    const Choice* waiting = nullptr;  // For the next key.
    bool taken = false;               // The mouse button that goes down became a key, so it is not a click.
    std::string problem;              // With the controls file.
    Vec3 home{};                      // Where the player came into the level.
    fs::path progress;                // Where the player stopped. Empty: a test that does not ask for it.
    std::string levelFile, notSaved;  // notSaved: why the progress is not saved.
    size_t own = 0;                   // Objects of the level itself. Those of regions come after them.
    float unsaved = 0;                // Seconds.
    std::future<void> saving;
    bool wasPaused = false, again = false; // again: begin a new game in the next frame.
    bool asking = false;              // About a new game.
    std::vector<std::string> games;   // The menu of saved games is open: what it says about each.
    int slot = 1, another = 0;        // The saved game that is played, and the one to play from the next frame.
    Interface screens;                // Of the level.
    std::vector<ScreenShape> shapes;
    float along = 0, across = 0;      // The movement keys in the frame before.
    std::vector<std::string> presses; // --press, for tests: keys, and x,y to click there in parts of the window. 20 frames apart.
    std::map<std::string, ImVec2> where; // The centre of each button, for --ui-test.

  public:
    Player(const char* n, const char* d, const char* url) : AppI(n, d, url) {}
    void init(int32_t argc, const char* const* argv, uint32_t w, uint32_t h) override {
        Args args(argc, argv);
        width = w, height = h;
        bool keeps = false;
        for (int i = 1; i < argc; i++) {
            automated |= std::string(argv[i]) == "--screenshot";
            test |= std::string(argv[i]) == "--ui-test";
            keeps |= std::string(argv[i]) == "--progress"; // For tests: also with --screenshot.
            if (std::string(argv[i]) == "--poses" && i + 1 < argc)
                posesAt = std::atoi(argv[i + 1]);
            if (std::string(argv[i]) == "--press" && i + 1 < argc)
                for (std::istringstream list(argv[i + 1]); list.good();)
                    std::getline(list, presses.emplace_back(), '|');
            if (std::string(argv[i]) == "--size" && i + 2 < argc)
                entry::setWindowSize(entry::kDefaultWindowHandle, uint32_t(std::atoi(argv[i + 1])), uint32_t(std::atoi(argv[i + 2])));
            if (std::string(argv[i]) == "--route" && i + 1 < argc) {
                std::ifstream points(argv[i + 1]);
                for (Vec3 p{}; points >> p.x >> p.z >> p.y;) // y: meters per second.
                    route.push_back(p);
                flags = 0; // No waiting for the screen.
            }
        }
        std::exception_ptr missing; // attempt shows it, when there is a window to draw in.
        const auto data = here() / "data";
        try {
            if (auto pack = here() / "data.pack"; fs::exists(pack))
                openPack(pack, data);
            game = Game::load(data);
            auto folder = _wgetenv(L"APPDATA");
            controls = automated || !folder ? fs::path("Controls.txt") : fs::path(folder) / game.name / "Controls.txt";
            settings.load(controls.parent_path() / "Settings.txt");
        } catch (...) {
            missing = std::current_exception();
        }
        bgfx::Init init;
        init.type = args.m_type == bgfx::RendererType::Count ? graphicsApis[settings.api].second : args.m_type;
        init.vendorId = args.m_pciId;
        init.swapChain.nwh = entry::getNativeWindowHandle(entry::kDefaultWindowHandle);
        init.swapChain.width = w;
        init.swapChain.height = h;
        init.reset = flags;
        if (!bgfx::init(init)) // It uses another API when the computer does not have this one.
            std::abort();
        imguiCreate();
        addWindowsLetters(ui::GetIO().Fonts->Fonts[0], ui::GetIO().Fonts->Sources[0].SizePixels);
        attempt([&] {
            if (missing)
                std::rethrow_exception(missing);
            entry::setWindowTitle(entry::kDefaultWindowHandle, game.name.c_str());
            for (auto& problem : scriptProblems())
                error("player", "{}", problem);
            reportCrashes(controls.parent_path() / "Crashes", game.name, !automated);
            try {
                actions.load(controls);
            } catch (const std::exception& e) {
                problem = e.what();
                warn("player", "{}", problem);
            }
            jobs.emplace();
            gpu.emplace(data / "shaders");
            auto window = HWND(entry::getNativeWindowHandle(entry::kDefaultWindowHandle));
            if (auto icon = LoadIconW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(1)))
                for (WPARAM size : {ICON_BIG, ICON_SMALL})
                    PostMessageW(window, WM_SETICON, size, LPARAM(icon));
            apply();
            if (settings.full && !automated)
                entry::toggleFullscreen(entry::kDefaultWindowHandle);
            if (!automated || keeps)
                for (int n = 1; n <= slots; n++) { // The one that was played last.
                    std::error_code none;
                    const auto when = fs::last_write_time(slotFile(n), none);
                    if (n == 1 || (!none && when > fs::last_write_time(progress, none))) // A missing file is older than all.
                        progress = slotFile(slot = n);
                }
            if (progress.empty() || !fs::exists(progress) || !goOn())
                begin({});
            mouse.open();
        });
    }
    void apply() {
        flags = settings.sync && route.empty() ? BGFX_RESET_VSYNC : 0;
        gpu->detail(settings.best ? 1.f : 4.f);
        gpu->textureQuality(textureQualities[settings.textures].size);
        gpu->graphics(settings.graphics);
        if (sounds)
            sounds->volume(settings.sound);
        if (parts)
            parts->shaking(settings.shake);
    }
    PostSettings look() const {
        auto l = level.look;
        if (!settings.best)
            l.ssao = l.antialias = false, l.bloom = 0;
        l = parts ? parts->mood(l) : l;
        l.sight = settings.sight;
        if (!settings.blur || photo)
            l.motion = 0;
        return l;
    }
    std::vector<Progress> left; // Levels that stay as the player left them.
    void begin(std::map<std::string, float> kept) { // The first level.
        left.clear();
        auto first = Level::load(here() / "data/game.level");
        playerStart(first); // Hides the marks.
        levelFile = "game.level";
        enter(std::move(first), game.start, game.yaw, std::move(kept));
    }
    bool goOn() { // Where the player stopped. A file that does not work must not keep the game from starting.
        try {
            auto p = Progress::load(progress);
            if (p.game != game.stamp) { // An update has other levels: places and numbers of objects mean nothing now.
                info("player", "The levels are new since the last time. The game begins at the start, with the kept values.");
                begin(std::move(p.kept));
                return true;
            }
            if (fs::path(p.level).filename() != p.level)
                throw std::runtime_error("Not a level of this game: " + p.level);
            auto next = Level::load(here() / "data" / p.level);
            playerStart(next);
            addCopies(next, p);
            levelFile = p.level, left = p.left;
            enter(std::move(next), p.feet, p.yaw, p.kept, &p);
            home = p.home;
            info("player", "Going on in {}", p.level);
            return true;
        } catch (const std::exception& e) {
            auto aside = progress;
            aside += ".broken";
            std::error_code ignored;
            fs::rename(progress, aside, ignored);
            error("player", "{}. The game begins at the start. The old file is now {}", e.what(), aside.string());
            return false;
        }
    }
    std::string said(const std::string& words) const { return parts ? parts->say(words) : words; } // In the language of the game, see menuWords.
    static constexpr int slots = 3;
    fs::path slotFile(int n) const { return controls.parent_path() / (n == 1 ? "Progress.txt" : std::format("Progress {}.txt", n)); }
    std::string slotText(int n) const {
        const auto file = slotFile(n);
        struct _stat64 info;
        tm when{};
        if (_wstat64(file.c_str(), &info) || localtime_s(&when, &info.st_mtime))
            return std::format("{}   {}", n, said("Empty: begin a new game"));
        char time[32]{};
        std::strftime(time, sizeof(time), "%Y-%m-%d %H:%M", &when);
        std::ifstream in(file);
        std::string word, stamp, where;
        in >> word >> std::quoted(stamp) >> std::quoted(where);
        where = where == "game.level" ? said("First level") : fs::path(where).stem().string();
        return std::format("{}   {}   {}{}", n, where, time, n == slot ? "   " + said("(now)") : "");
    }
    void playSlot(int n) {
        saveProgress();
        saved();
        if (!notSaved.empty()) // Else what the player did here is lost.
            return;
        progress = slotFile(slot = n);
        if (fs::exists(progress) && goOn()) {
            std::error_code ignored; // The next start goes on with this one.
            fs::last_write_time(progress, fs::file_time_type::clock::now(), ignored);
        } else {
            begin({});
            saveProgress();
        }
        paused = false;
    }
    void saveProgress() {
        unsaved = 0;
        if (progress.empty() || !body)
            return;
        saved();
        auto p = progressOf(levelFile, own, *physics, *parts, &*regions);
        p.game = game.stamp, p.feet = body->feet(), p.home = home, p.yaw = yaw, p.kept = parts->kept(), p.left = left;
        saving = jobs->run([p = std::move(p), file = progress] { p.save(file); }); // A file can take 20 ms.
    }
    void saved() { // Waits for the file.
        if (!saving.valid())
            return;
        try {
            saving.get();
            notSaved.clear();
        } catch (const std::exception& e) {
            notSaved = std::string("Your progress is not saved: ") + e.what();
            warn("player", "{}", notSaved);
        }
    }
    void enter(Level next, Vec3 feet, float look, std::map<std::string, float> kept, const Progress* from = nullptr) {
        body.reset();
        regions.reset();
        sounds.reset();
        parts.reset();
        physics.reset();
        level = std::move(next);
        animations.emplace();
        physics.emplace(level);
        own = level.objects.size();
        if (from)
            placeBodies(*physics, level, *from);
        for (auto [name, value] : levelSettings()) // A Slider can change them.
            if (value == &settings.language ? settings.language >= 0 : hasSlider(level, name)) // Each level has words.
                kept[name] = *value;
        spoken.reset();
        came = {feet, look, kept};
        parts.emplace(*physics, std::move(kept), from ? &from->own.memory : nullptr);
        parts->shaking(settings.shake);
        sounds.emplace(level, !automated);
        sounds->volume(settings.sound);
        regions.emplace(level, *physics, *parts, *sounds, *jobs);
        if (from)
            regions->restoreCopies(from->copies), regions->restore(from->regions);
        regions->update(feet, true);
        if (automated)
            gpu->prepare(level, *jobs);
        else
            gpu->request(level, *jobs);
        loading = true, toLoad = 0;
        followAir();
        flatly.reset();
        if (level.plane != Plane::None)
            flatly.emplace(level), flatly->enter(body, *physics, home = feet);
        else
            body.emplace(*physics, home = feet);
        velocity = {}, yaw = look, jump = false;
        clock = {};
    }
    std::array<std::pair<const char*, float*>, 5> levelSettings() {
        return {{{"setting.sound", &settings.sound}, {"setting.mouse", &settings.mouse}, {"setting.view", &settings.view}, {"setting.vibration", &settings.vibration}, {"setting.language", &settings.language}}};
    }
    void followSliders() { // Settings that a screen of the level changed.
        bool changes = false;
        for (auto [name, value] : levelSettings())
            if (auto it = parts->kept().find(name); it != parts->kept().end() && it->second != *value) {
                if (value == &settings.language && settings.language < 0 && spoken.value_or(it->second) == it->second) {
                    spoken = it->second; // The level's own first language is not a choice of the player.
                    continue;
                }
                *value = it->second, changes = true;
            }
        settings.sound = std::clamp(settings.sound, 0.f, 1.f), settings.mouse = std::clamp(settings.mouse, .1f, 4.f), settings.view = std::clamp(settings.view, 50.f, 110.f), settings.vibration = std::clamp(settings.vibration, 0.f, 1.f);
        unsavedSettings |= changes;
        if (changes)
            apply();
        if (unsavedSettings && !pointer.m_buttons[entry::MouseButton::Left]) // Not at each move of the mouse.
            unsavedSettings = false, settings.save(controls.parent_path() / "Settings.txt");
    }
    PadRumble motors;
    PartnerInput pads; // For two players.
    void vibrate(bool on) {
        const auto r = on ? parts->rumble() : Rumble{};
        if (automated && (r.strong > 0 || r.weak > 0)) // Tests do not turn the motors.
            std::ofstream("rumble.log", std::ios::app) << frame << " " << r.strong << " " << r.weak << "\n";
        const float force = automated || !actions.gamepad() ? 0 : settings.vibration; // Not when the player uses the keys.
        motors.set({r.strong * force, r.weak * force});
    }
    Partners together; // Of the players besides the first.
    bool unsavedSettings = false;
    std::optional<float> spoken; // The language that the level began with.
    void followAir() { // The sun, the sky and the lamps of this moment.
        auto now = parts->light(level);
        gpu->air(air = now.value_or(Air{}));
        gpu->particles(parts->particles());
        if (now)
            gpu->sky(level, *jobs);
    }
    struct { // How the player came to this level, for Ask::Again.
        Vec3 feet;
        float yaw;
        std::map<std::string, float> kept;
    } came;
    void follow() { // To the next level, when an exit asked for it, or to the begin.
        switch (parts->asked()) {
        case Components::Ask::New: again = true; return;
        case Components::Ask::Quit: saveProgress(), quit = true; return;
        case Components::Ask::Again: {
            auto next = Level::load(here() / "data" / levelFile);
            playerStart(next); // Hides the marks.
            auto kept = came.kept;
            for (auto [name, value] : levelSettings())
                kept.erase(name); // They are of the player, not of the level.
            enter(std::move(next), came.feet, came.yaw, std::move(kept));
            body->place(home = physics->standing(came.feet));
            saveProgress();
            return;
        }
        default: break;
        }
        if (!parts->leaving())
            return;
        auto exit = *parts->leaving();
        auto kept = parts->kept();
        auto next = Level::load(exit.level);
        auto start = playerStart(next, exit.start);
        if (!start)
            throw std::runtime_error(fs::path(exit.level).filename().string() + " has no Player start " + std::to_string(exit.start));
        info("player", "Entering {}", exit.level);
        const auto name = fs::path(exit.level).filename().string();
        std::erase_if(left, [&](auto& l) { return l.level == levelFile; });
        if (exit.stay)
            left.push_back(progressOf(levelFile, own, *physics, *parts, &*regions));
        std::optional<Progress> back;
        if (auto it = std::ranges::find(left, name, &Progress::level); it != left.end())
            back = std::move(*it), left.erase(it), addCopies(next, *back);
        levelFile = name;
        enter(std::move(next), start->position, start->yaw, std::move(kept), back ? &*back : nullptr);
        body->place(home = physics->standing(start->position));
        saveProgress();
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
        wish = wish * (actions.down("run") ? parts->stride().run : parts->stride().speed);
        if (routeAt < route.size()) {
            auto way = flat(route[routeAt] - body->feet());
            wish = unit(way) * route[routeAt].y, yaw = yawOf(way);
            routeAt += length(way) < 2;
        }
        if (screens.menu())
            wish = {}, jump = false;
        if (parts->film()) {
            wish = {};
            if (std::exchange(jump, false))
                parts->skip();
        }
        const bool still = screens.menu() || parts->film(), jumps = std::exchange(jump, false);
        velocity = flatly ? flatly->walk(*body, velocity, still ? 0 : actions.value("side"), still ? 0 : actions.value("ahead"), actions.down("run"), jumps, actions.down("jump"), dt)
                          : walk(*body, velocity, wish, jumps, dt, parts->stride());
        if (body->feet().y < (flatly ? flatly->bottom : home.y - 60)) // Fell out of the level.
            parts->sendBack();
        for (size_t i = 0; i < std::size(acts); i++)
            parts->press(Act(i), !still && actions.down(acts[i]), actions.label(acts[i]));
        parts->steer(flatly && !still ? Vec3{actions.value("side"), actions.value("ahead"), 0} : wish, heading(yaw) * std::cos(pitch) + Vec3{0, std::sin(pitch), 0});
        parts->step(dt, &*body);
        parts->settle(*body, velocity, home, flatly ? &*flatly : nullptr);
        const auto [side, up] = parts->turned();
        yaw += side, pitch = std::clamp(pitch + up, -1.45f, 1.45f);
        parts->contacts(); // Empties the list. Nothing here uses it.
    }
    bool button(const char* name, const char* id = nullptr, float wide = 220) {
        bool clicked = ui::Button((said(name) + "###" + (id ? id : name)).c_str(), {wide * settings.text, 0});
        auto a = ui::GetItemRectMin(), b = ui::GetItemRectMax();
        where[id ? id : name] = {(a.x + b.x) / 2, (a.y + b.y) / 2};
        return clicked;
    }
    void controlsMenu() {
        for (auto& c : choices) {
            ui::AlignTextToFramePadding();
            ui::TextUnformatted(said(c.label).c_str());
            ui::SameLine(140 * settings.text);
            auto key = actions.label(c.action, c.direction);
            if (button(waiting == &c ? "Press a key" : key.empty() ? "None" : key.c_str(), c.label))
                waiting = &c;
        }
        if (button("Default controls")) {
            actions = Actions(defaults);
            saveControls();
        }
        if (button("Back", "Close controls"))
            choosing = false, waiting = nullptr;
        if (!problem.empty())
            ui::TextWrapped("%s", problem.c_str());
    }
    void settingsMenu() {
        auto old = settings;
        bool done = false;
        if (detailed) {
            for (auto& o : graphicsOptions)
                if (int& now = settings.graphics.*o.value; button((std::string(o.label) + ": " + o.levels[now]).c_str(), o.key, 270))
                    now = (now + 1) % 4;
            if (!(old.graphics == settings.graphics)) {
                apply();
                problem = settings.save(controls.parent_path() / "Settings.txt") ? "" : "These settings are not saved.";
            }
            if (button((std::string("Graphics API: ") + graphicsApis[settings.api].first).c_str(), "API", 270)) {
                settings.api = (settings.api + 1) % int(std::size(graphicsApis));
                problem = settings.save(controls.parent_path() / "Settings.txt") ? said("The new API starts the next time.") : "These settings are not saved.";
            }
            if (button("Back", "Close graphics", 270))
                detailed = false;
            if (!problem.empty())
                ui::TextWrapped("%s", problem.c_str());
            return;
        }
        auto slider = [&](const char* name, const char* id, float& v, float low, float high, float shown, const char* format) {
            float x = v * shown;
            ui::SetNextItemWidth(220 * settings.text);
            if (ui::SliderFloat((said(name) + "###" + id).c_str(), &x, low * shown, high * shown, format, ImGuiSliderFlags_AlwaysClamp))
                v = x / shown;
            done |= ui::IsItemDeactivatedAfterEdit();
            auto a = ui::GetItemRectMin();
            where[id] = {a.x + 110, a.y + ui::GetFrameHeight() / 2};
        };
        slider("Sound", "Sound", settings.sound, 0, 1, 100, "%.0f %%");
        slider("Mouse speed", "Mouse", settings.mouse, .1f, 4, 100, "%.0f %%");
        slider("Field of view", "View", settings.view, 50, 110, 1, "%.0f\xC2\xB0");
        slider("Vibration", "Vibration", settings.vibration, 0, 1, 100, "%.0f %%");
        slider("Size of texts", "Text", nextText, 1, 1.75f, 100, "%.0f %%");
        if (!ui::IsItemActive()) // The slider must not grow under the mouse.
            settings.text = nextText;
        slider("Camera shake", "Shake", settings.shake, 0, 1, 100, "%.0f %%");
        constexpr const char* sights[]{"Colors: As made", "Colors: Help for red", "Colors: Help for green", "Colors: Help for blue"};
        if (button(sights[settings.sight], "Colors"))
            settings.sight = (settings.sight + 1) % int(std::size(sights));
        if (button(settings.blur ? "Motion blur: On" : "Motion blur: Off", "Blur"))
            settings.blur = !settings.blur;
        if (button(settings.best ? "Quality: High" : "Quality: Low", "Quality"))
            settings.best = !settings.best;
        if (button((std::string("Textures: ") + textureQualities[settings.textures].name).c_str(), "Textures"))
            settings.textures = (settings.textures + 1) % int(std::size(textureQualities));
        if (button("Graphics", "Graphics"))
            detailed = true;
        if (button(settings.sync ? "Follow the screen's rate: On" : "Follow the screen's rate: Off", "Sync"))
            settings.sync = !settings.sync;
        if (button(settings.full ? "Full screen: On" : "Full screen: Off", "Full")) {
            settings.full = !settings.full;
            entry::toggleFullscreen(entry::kDefaultWindowHandle);
        }
        for (auto [name, value] : levelSettings())
            if (parts->kept().contains(name))
                parts->keep(name, *value);
        done |= old.best != settings.best || old.textures != settings.textures || old.sync != settings.sync || old.full != settings.full || old.sight != settings.sight || old.blur != settings.blur || old.text != settings.text;
        apply();
        if (done)
            problem = settings.save(controls.parent_path() / "Settings.txt") ? "" : "These settings are not saved.";
        if (button("Back", "Close settings"))
            setting = false;
        if (!problem.empty())
            ui::TextWrapped("%s", problem.c_str());
    }
    void saveControls() { // The new keys work also when they cannot be saved.
        problem.clear();
        std::error_code ignored;
        if (controls.has_parent_path())
            fs::create_directories(controls.parent_path(), ignored);
        std::ofstream out(controls);
        if (!(out << actions.text()) || !out.flush())
            problem = "These controls are not saved: cannot write " + controls.string();
    }
    // The next key goes to the chosen row. True while the menu uses the keys.
    bool rebind() {
        if (!waiting)
            return false;
        auto key = actions.pushed();
        if (key == Button::None)
            return true;
        if (!actions.pressed("menu")) { // That one keeps its key, so that players can always get here.
            actions.bind(waiting->action, waiting->direction, key);
            saveControls();
            taken = key == Button::MouseLeft;
        }
        waiting = nullptr;
        return true;
    }
    // A free camera while the game stands still, see the component PhotoMode.
    struct Photo {
        Vec3 home, eye;
        float yaw, pitch, fov, distance;
        float said = 0; // Seconds that the message still shows.
        bool saved = false;
    };
    std::optional<Photo> photo;
    bool menuHeld = false; // The click on the button Photo mode is not a picture.
    float nextText = 1;
    fs::path shot;     // The picture that bgfx writes, and the frame when it began.
    int shotAt = -1;
    const Component* photoMode() const {
        for (auto& o : level.objects)
            if (auto* c = findComponent(o, "PhotoMode"); c && !flatly)
                return c;
        return nullptr;
    }
    void takePhotos(const Camera& from) {
        const auto way = unit(from.target - from.eye);
        photo = Photo{from.eye, from.eye, yawOf(way), std::asin(std::clamp(way.y, -1.f, 1.f)), from.fov, valueOf(*photoMode(), "distance", 15)};
    }
    Camera photoCamera() const {
        Camera c;
        c.eye = photo->eye, c.target = c.eye + heading(photo->yaw) * std::cos(photo->pitch) + Vec3{0, std::sin(photo->pitch), 0};
        c.fov = photo->fov, c.nearPlane = .05f;
        return c;
    }
    void photoFrame(float dt, Vec3 turn, float wheel, bool accepts) {
        auto& p = *photo;
        const float slow = p.fov / 70; // A long lens turns slower.
        if (locked && !automated)
            p.yaw += turn.x * .0022f * settings.mouse * slow, p.pitch -= turn.y * .0022f * settings.mouse * slow;
        p.yaw += actions.value("turn") * 2 * dt * slow, p.pitch = std::clamp(p.pitch + actions.value("tilt") * 1.6f * dt * slow, -1.45f, 1.45f);
        p.fov = std::clamp(p.fov - wheel * 4, 12.f, 110.f);
        const auto ahead = unit(photoCamera().target - p.eye), side = heading(p.yaw + pi / 2);
        const Vec3 way = (ahead * actions.value("ahead") + side * actions.value("side") + Vec3{0, float(actions.down("jump")) - float(actions.down("crouch")), 0}) * ((actions.down("run") ? 9.f : 3.f) * dt);
        if (const float far_ = length(way); far_ > 0)
            if (auto to = p.eye + way; length(to - p.home) < p.distance && !physics->raycast(p.eye, way, far_ + .2f)) // Not through walls.
                p.eye = to;
        p.said = std::max(0.f, p.said - dt);
        if (accepts && shotAt < 0)
            attempt([&] {
                PWSTR known = nullptr;
                fs::path folder = "Photos";
                if (!automated && SUCCEEDED(SHGetKnownFolderPath(FOLDERID_Pictures, 0, nullptr, &known)))
                    folder = fs::path(known) / game.name;
                CoTaskMemFree(known);
                fs::create_directories(folder);
                int n = 1;
                while (fs::exists(folder / std::format("{} {:03}.png", game.name, n)))
                    n++;
                shot = folder / std::format("{} {:03}", game.name, n), shotAt = frame;
                bgfx::requestScreenShot(BGFX_INVALID_HANDLE, shot.string().c_str()); // Of this frame, which has no words. Adds .tga.
            }, "The picture is not saved");
    }
    void keepPhoto() { // As PNG, when bgfx is ready.
        if (shotAt < 0 || frame < shotAt + 5)
            return;
        const auto raw = fs::path(shot.string() + ".tga");
        bool good = false;
        try {
            auto image = readImage(raw.string());
            for (size_t i = 3; i < image.pixels.size(); i += 4)
                image.pixels[i] = 255;
            savePng(image, shot.string() + ".png");
            good = true;
            info("player", "Saved {}.png", shot.string());
        } catch (const std::exception& e) {
            error("player", "{}", e.what());
        }
        std::error_code ignored;
        if (good)
            fs::remove(raw, ignored);
        shotAt = -1;
        if (photo)
            photo->said = 2, photo->saved = good;
    }
    void photoWords() {
        if (shotAt == frame) // Not in the picture.
            return;
        const auto text = photo->said > 0 ? said(photo->saved ? "The picture is saved" : "The picture is not saved")
                                          : said("Save a picture") + ": " + actions.label("attack", 1) + "     " + said("Back") + ": " + actions.label("menu", 1);
        auto* font = ui::GetFont();
        const float size = std::max(ui::GetFontSize(), height / 40.f) * settings.text;
        const auto box = font->CalcTextSizeA(size, FLT_MAX, 0, text.c_str());
        const ImVec2 at{(width - box.x) / 2, height * .95f - box.y};
        auto* d = ui::GetForegroundDrawList();
        d->AddRectFilled({at.x - 12, at.y - 6}, {at.x + box.x + 12, at.y + box.y + 6}, IM_COL32(0, 0, 0, 150), 5);
        d->AddText(font, size, at, IM_COL32(255, 255, 255, 235), text.c_str());
    }
    void menu() {
        ui::PushFont(nullptr, ui::GetStyle().FontSizeBase * settings.text);
        ui::SetNextWindowSizeConstraints({0, 0}, {float(width), float(height)}); // Then it scrolls.
        menuRows();
        ui::PopFont();
    }
    void menuRows() {
        ui::SetNextWindowPos({width * .5f, height * .5f}, 0, {.5f, .5f});
        ui::Begin(game.name.c_str(), nullptr, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings);
        if (choosing) {
            controlsMenu();
            ui::End();
            return;
        }
        if (setting) {
            settingsMenu();
            ui::End();
            return;
        }
        if (asking) {
            ui::TextUnformatted(said("Begin again? This game's progress is lost.").c_str());
            if (button("Begin again"))
                asking = paused = false, again = true;
            if (button("Back", "Keep my progress"))
                asking = false;
            ui::End();
            return;
        }
        if (!games.empty()) {
            for (int n = 1; n <= slots; n++)
                if (button(games[size_t(n - 1)].c_str(), std::format("Saved game {}", n).c_str(), 380)) {
                    if (n == slot)
                        paused = false;
                    else
                        another = n;
                    games.clear();
                    break;
                }
            if (button("Back", "Close saved games", 380))
                games.clear();
            ui::End();
            return;
        }
        if (button("Resume"))
            paused = false;
        if (button("Controls"))
            choosing = true;
        if (button("Settings"))
            setting = true, nextText = settings.text;
        if (photoMode() && button("Photo mode"))
            takePhotos(*parts->view(&*body, yaw, pitch, settings.view, float(width) / float(height))), menuHeld = true;
        if (!progress.empty() && button("Saved games")) {
            saved(); // Opening the menu saved this one.
            for (int n = 1; n <= slots; n++)
                games.push_back(slotText(n));
        }
        if (!progress.empty() && button("New game"))
            asking = true;
        if (button("Quit"))
            quit = true;
        if (!notSaved.empty())
            ui::TextWrapped("%s", notSaved.c_str());
        ui::End();
    }
    bool update() override {
        bool more = false;
        attempt([&] { more = play(); }, "The game stopped");
        return more;
    }
    static double gpuTime() { // Milliseconds, of a frame some frames ago.
        auto s = bgfx::getStats();
        return s->gpuTimerFreq > 0 ? double(s->gpuTimeEnd - s->gpuTimeBegin) * 1000 / double(s->gpuTimerFreq) : 0;
    }
    bool play() {
        if (failed || quit || entry::processEvents(width, height, debug, flags, &pointer))
            return false;
        if (std::exchange(again, false)) {
            begin({});
            saveProgress();
        }
        if (int n = std::exchange(another, 0))
            playSlot(n);
        timer.frame();
        float dt = posesAt ? 1 / 60.f : std::min(.1f, bx::toSeconds<float>(timer.getDeltaTime()));
        const auto began = std::chrono::steady_clock::now();
        const size_t waits = gpu->poll();
        loading &= waits > 0, toLoad = std::max(toLoad, waits);
        const bool ready = !loading;
        if (test && ready) { // Forward from the start, then the menu, a new key for Forward, on with that key, a new game, the settings, and another saved game and back.
            inputSetKeyState(entry::Key::KeyW, 0, frame >= 30 && frame < 90);
            inputSetKeyState(entry::Key::Esc, 0, frame == 150 || frame == 230 || frame == 350 || frame == 430 || frame == 620);
            inputSetKeyState(entry::Key::KeyI, 0, frame == 210 || (frame >= 240 && frame < 350) || (frame >= 402 && frame < 425) || (frame >= 540 && frame < 600));
            pointer.m_buttons[entry::MouseButton::Left] = false;
            for (auto [at, name] : {std::pair{170, "Controls"}, {190, "Forward"}, {220, "Close controls"}, {360, "New game"}, {372, "Begin again"}, {440, "Settings"}, {446, "Sound"}, {451, "Quality"}, {456, "Sync"}, {461, "Textures"}, {466, "Graphics"}, {472, "bloom"}, {477, "API"}, {482, "Close graphics"}, {488, "Close settings"}, {500, "Saved games"}, {512, "Saved game 2"}, {630, "Saved games"}, {642, "Saved game 1"}})
                if (frame >= at && frame < at + 5 && where.contains(name)) {
                    pointer.m_mx = int32_t(where[name].x), pointer.m_my = int32_t(where[name].y);
                    pointer.m_buttons[entry::MouseButton::Left] = frame == at + 2 || frame == at + 3;
                }
            if (frame % 20 == 0)
                std::ofstream("levels.log", std::ios::app) << frame << " " << body->feet().x << " " << body->feet().y << " " << body->feet().z << " " << yaw << " "
                                                           << level.objects.size() << " " << parts->kept().size() << " " << actions.label("ahead") << " " << parts->hidden().size() << "\n";
            if (frame == 25 || frame == 120 || frame == 160)
                std::ofstream("player.log", std::ios::app) << frame << " " << body->feet().x << " " << body->feet().y << " " << body->feet().z << " "
                                                           << body->grounded() << " " << parts->running() << " " << paused << " " << sounds->playing() << "\n";
        }
        if (!presses.empty() && ready) {
            const int at = (frame - 30) / 20, part = (frame - 30) % 20;
            using K = entry::Key;
            const std::pair<const char*, K::Enum> keys[]{{"Tab", K::Tab}, {"Up", K::Up}, {"Down", K::Down}, {"Left", K::Left}, {"Right", K::Right}, {"Enter", K::Return}, {"Esc", K::Esc}, {"E", K::KeyE}};
            for (auto [name, key] : keys)
                inputSetKeyState(key, 0, frame >= 30 && at < int(presses.size()) && part < 5 && presses[at] == name);
            pointer.m_buttons[entry::MouseButton::Left] = false;
            float x, y;
            if (frame >= 30 && at < int(presses.size()) && sscanf(presses[at].c_str(), "%f,%f", &x, &y) == 2)
                pointer.m_mx = int32_t(x * width), pointer.m_my = int32_t(y * height), pointer.m_buttons[entry::MouseButton::Left] = part >= 3 && part < 8;
        }
        frame += ready;
        const auto others = partnersOf(level);
        readEntryInput(actions, &pointer, others ? [&] { together = pads.poll(others, level.plane != Plane::None, &actions); } : std::function<void()>{});
        if (parts && others)
            parts->partners(automated || !focused || paused ? Partners{} : together);
        bool front = GetForegroundWindow() == HWND(entry::getNativeWindowHandle(entry::kDefaultWindowHandle));
        if (std::exchange(focused, front) && !front && !test && !automated)
            paused = true;
        bool screenClosed = false;
        const int32_t wheel = pointer.m_mz - std::exchange(lastWheel, pointer.m_mz);
        if (ready && !paused) {
            auto edge = [&](const char* name, float& before) {
                const float now = actions.value(name) > .5f ? 1.f : actions.value(name) < -.5f ? -1.f : 0.f;
                return now != std::exchange(before, now) ? int(now) : 0;
            };
            ScreenInput in{float(pointer.m_mx), float(pointer.m_my), pointer.m_buttons[entry::MouseButton::Left] != 0};
            in.wheel = float(wheel);
            in.along = -edge("ahead", along), in.across = edge("side", across);
            while (auto* letter = inputGetChar())
                in.typed.append(reinterpret_cast<const char*>(letter), strnlen(reinterpret_cast<const char*>(letter), 4));
            const bool typing = screens.typing();
            if (typing)
                in.along = in.across = 0; // W, A, S and D are letters.
            in.accept = typing ? in.typed.find('\r') != std::string::npos : actions.pressed("accept"), in.back = actions.pressed("back"), in.screen = actions.pressed("screen");
            screenClosed = in.back && screens.closes(); // This press of Esc is for the screen.
            auto controlList = parts->controls();
            shapes = controlList.empty() ? (screens = {}, std::vector<ScreenShape>{})
                                         : screens.frame(controlList, [&](size_t i) { return level.objects[i].parent; }, parts->kept(), in, float(width), float(height));
        }
        bool covered = false;
        if (!ready && !paused) {
            const auto parent = [&](size_t i) { return level.objects[i].parent; };
            const auto list = loadingScreen(parts->controls(), parent);
            auto numbers = parts->kept();
            numbers["loading"] = toLoad ? 1 - float(waits) / float(toLoad) : 1;
            covered = !list.empty();
            screens = {};
            shapes = covered ? screens.frame(list, parent, numbers, {}, float(width), float(height)) : std::vector<ScreenShape>{};
            screens = {};
        }
        if (!rebind() && actions.pressed("menu") && !screenClosed)
            photo ? photo.reset() : void(paused = !paused), choosing = setting = detailed = asking = false, games.clear();
        if ((paused && !std::exchange(wasPaused, paused)) || unsaved > 60)
            saveProgress();
        if (saving.valid() && saving.wait_for(std::chrono::seconds(0)) == std::future_status::ready)
            saved();
        wasPaused = paused;
        if (bool lock = focused && !flatly && (!paused || photo) && !test && !screens.menu(); lock != locked)
            entry::setMouseLock(entry::kDefaultWindowHandle, locked = lock);
        auto turn = mouse.moved();
        keepPhoto();
        if (photo && !menuHeld)
            photoFrame(dt, turn, float(wheel), actions.pressed("attack") || actions.pressed("accept"));
        menuHeld = photo && pointer.m_buttons[entry::MouseButton::Left] && menuHeld;
        if (ready && !paused) {
            if (!parts->film() && !screens.menu()) {
                if (locked && !automated) // A test must not feel the real mouse.
                    yaw += turn.x * .0022f * settings.mouse, pitch -= turn.y * .0022f * settings.mouse;
                yaw += actions.value("turn") * 2.6f * dt, pitch += actions.value("tilt") * 2 * dt;
            }
            pitch = std::clamp(pitch, -1.45f, 1.45f);
            jump |= actions.pressed("jump");
            clock.advance(dt * parts->slowed(), [&] { step(float(clock.step)); });
            unsaved += dt;
            followSliders();
            follow();
            if (regions->update(body->feet()))
                gpu->request(level, *jobs);
            followAir();
        }
        vibrate(ready && !paused);
        if (!width || !height) { // Minimized.
            bgfx::frame();
            return true;
        }
        const float aspect = partAspect(&*parts, float(width) / height);
        const Camera camera = photo ? photoCamera() : *parts->view(&*body, yaw, pitch, settings.view, aspect);
        physics->matrices(places);
        gpu->sprites(parts->pictures(places, camera, aspect));
        gpu->lamps(parts->lamps(places));
        gpu->push(parts->pushing(camera.eye));
        gpu->meshes(parts->meshes());
        if (posesAt && frame == posesAt)
            writePoses("poses.txt", level, places);
        if (ready)
            sounds->update(*parts, places, camera, paused);
        auto shown = animations->shown(*gpu, level, parts->motions(), parts->hidden(), parts->tints());
        renderAll(*gpu, photo ? nullptr : &*parts, shown ? *shown : level, places, camera, uint16_t(width), uint16_t(height), look());
        taken &= pointer.m_buttons[entry::MouseButton::Left] != 0;
        imguiBeginFrame(pointer.m_mx, pointer.m_my, paused && !taken && pointer.m_buttons[entry::MouseButton::Left] ? IMGUI_MBUT_LEFT : 0, pointer.m_mz, uint16_t(width),
                        uint16_t(height));
        if (!ready && !covered)
            ui::GetForegroundDrawList()->AddText({24, height - 40.f}, IM_COL32(255, 255, 255, 220), "Loading...");
        if (!photo)
            drawInterface(*ui::GetBackgroundDrawList(), shapes, *gpu, 0, 0, settings.text);
        if (parts->film() && !photo)
            drawFilm(*ui::GetBackgroundDrawList(), *parts->film(), 0, 0, float(width), float(height), "Skip: " + actions.label("jump", 1), settings.text);
        if (photo)
            photoWords();
        else if (paused)
            menu();
        imguiEndFrame();
        const float spent = std::chrono::duration<float, std::milli>(std::chrono::steady_clock::now() - began).count();
        bgfx::frame();
        if (!route.empty() && ready) {
            PROCESS_MEMORY_COUNTERS memory{};
            GetProcessMemoryInfo(GetCurrentProcess(), &memory, sizeof(memory));
            std::ofstream("route.log", std::ios::app)
                << frame << " " << spent << " " << std::chrono::duration<float, std::milli>(std::chrono::steady_clock::now() - began).count() << " " << body->feet().x << " " << body->feet().y
                << " " << body->feet().z << " " << regions->loaded() << " " << regions->waits() << " " << level.objects.size() << " " << memory.WorkingSetSize / 1048576 << " "
                << bgfx::getStats()->numVertexBuffers << " " << parts->hidden().size() << " " << routeAt << " " << gpuTime() << " " << sounds->playing() << " " << air.hour << " " << air.rain << "\n";
            quit |= routeAt == route.size();
        }
        return true;
    }
    int shutdown() override {
        motors.set({});
        if (!failed)
            saveProgress();
        saved();
        body.reset();
        regions.reset();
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
