// Runs a game's levels without Studio: with their physics and components. Studio's Export game copies this
// program beside a "data.pack" (see engine::exportGame), and gives it the name of the game.
#include "../Runtime/host/ui.hpp"
#include <dear-imgui/imgui_internal.h> // NavInitWindow
#include <engine/addon.hpp>
#include <engine/animation.hpp>
#include <engine/flat.hpp>
#include <engine/input.hpp>
#include <engine/match.hpp>
#include <engine/movie.hpp>
#include <engine/navigation.hpp>
#include <engine/log.hpp>
#include <engine/math.hpp>
#include <engine/simulation.hpp>
#include <engine/take.hpp>
#include <engine/voice.hpp>
#include <engine/world.hpp>
#include "../Runtime/host/entry_input.hpp"
#include "../Runtime/host/course_hud.hpp"
#include "../Runtime/host/debug_panel.hpp"
#include "../Runtime/host/powered_by.hpp"
#include "../Runtime/host/film.hpp"
#include "../Runtime/host/fonts.hpp"
#include "../Runtime/host/graphics_api.hpp"
#include "../Runtime/host/interface.hpp"
#include "../Runtime/host/partner.hpp"
#include "../Runtime/host/poses.hpp"
#include "../Runtime/host/rumble.hpp"
#include <bimg/bimg.h>
#include <bx/file.h>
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
    ahead  W Up S:-1 Down:-1 PadLeftY PadUp PadDown:-1
    side   D Right A:-1 Left:-1 PadLeftX PadRight PadLeft:-1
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
    speak  F2
)";
struct Settings { // Of the player, in Settings.txt.
    float sound = 1, music = 1, effects = 1, voices = 1; // sound: of everything.
    float mouse = 1, view = 70, vibration = 1;
    float language = -1;                         // Of the component Language. -1: the player has not chosen one.
    bool best = true, sync = true, full = false; // best: as the game was made.
    int textures = normalTextures;               // Of textureQualities.
    float text = 1, shake = 1;                   // Size of letters, and how much the camera shakes.
    int sight = 0;                               // As PostSettings::sight.
    bool blur = true;                            // Of what moves.
    float captions = 1, plate = .67f;            // Subtitles: their size, compared with the other texts, and how dark it is behind them.
    bool once = false;                           // One press of the keys to run, aim and crouch holds them until the next.
    bool headphones = false;                     // Sounds have a direction for ears.
    bool speak = false, speakLines = false;      // The menus, and the lines of cutscenes too.
    GraphicsSettings graphics;
    int api = 0; // Of graphicsApis. For the next start.
    int level() const { // Of graphicsLevels. -1: none of them, as when a game or a file sets its own.
        for (int i = 0; i < int(std::size(graphicsLevels)); i++)
            if (auto& l = graphicsLevels[i]; l.best == best && l.textures == textures && l.graphics == graphics)
                return i;
        return -1;
    }
    void choose(int i) { best = graphicsLevels[i].best, textures = graphicsLevels[i].textures, graphics = graphicsLevels[i].graphics; }
    void load(const fs::path& file) {
        std::ifstream f(file);
        float v;
        for (std::string name; f >> name >> v;)
            if (name == "sound")
                sound = std::clamp(v, 0.f, 1.f);
            else if (name == "music")
                music = std::clamp(v, 0.f, 1.f);
            else if (name == "effects")
                effects = std::clamp(v, 0.f, 1.f);
            else if (name == "voices")
                voices = std::clamp(v, 0.f, 1.f);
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
            else if (name == "captions")
                captions = std::clamp(v, 1.f, 2.f);
            else if (name == "plate")
                plate = std::clamp(v, 0.f, 1.f);
            else if (name == "once")
                once = v != 0;
            else if (name == "headphones")
                headphones = v != 0;
            else if (name == "speak")
                speak = v != 0;
            else if (name == "lines")
                speakLines = v != 0;
            else if (name == "api")
                api = knownApi(int(std::clamp(v, -1.f, 99.f)));
            else
                for (auto& o : graphicsOptions)
                    if (name == std::string("graphics.") + o.key)
                        graphics.*o.value = int(std::clamp(v, 0.f, float(o.highest())));
    }
    bool save(const fs::path& file) const {
        std::error_code ignored;
        if (file.has_parent_path())
            fs::create_directories(file.parent_path(), ignored);
        std::ofstream f(file);
        f << "sound " << sound << "\nmusic " << music << "\neffects " << effects << "\nvoices " << voices << "\nmouse " << mouse << "\nview " << view << "\nvibration " << vibration << "\nlanguage " << language << "\nquality " << best << "\ntextures " << textures << "\nsync " << sync << "\nfull " << full << "\n";
        f << "text " << text << "\nshake " << shake << "\nsight " << sight << "\nblur " << blur << "\ncaptions " << captions << "\nplate " << plate << "\nonce " << once << "\nheadphones " << headphones << "\nspeak " << speak << "\nlines " << speakLines << "\napi " << api << "\n";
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

// Makes a movie of all pictures that the game draws, see --movie.
struct Filming : bgfx::CallbackI {
    fs::path file;
    size_t most = 0; // Pictures.
    std::set<size_t> stills; // --stills, for tests: these pictures, from 0, also as still-<number>.tga.
    std::mutex lock; // The pictures come from the thread that draws.
    std::optional<Movie> movie;
    std::vector<float> waits; // Sound from before the first picture.
    std::string problem;
    uint32_t wide = 0, high = 0, pitch = 0;
    bool flipped = false, whole = false;
    template <class F> void attempt(F&& f) {
        std::scoped_lock hold(lock);
        try {
            if (problem.empty())
                f();
        } catch (const std::exception& e) {
            problem = e.what();
        }
    }
    void captureBegin(uint32_t w, uint32_t h, uint32_t bytes, bgfx::TextureFormat::Enum format, bool flip) override {
        attempt([&] {
            if (movie && (w != wide || h != high))
                throw std::runtime_error("The window got another size during the movie");
            if (format != bgfx::TextureFormat::BGRA8)
                throw std::runtime_error("This graphics API cannot make movies. Use Direct3D 11");
            wide = w, high = h, pitch = bytes, flipped = flip;
            if (!movie)
                movie.emplace(file, w & ~1u, h & ~1u);
        });
    }
    void captureFrame(const void* data, uint32_t) override {
        attempt([&] {
            if (!movie || movie->pictures() >= most)
                return;
            if (const auto n = movie->pictures(); stills.contains(n)) {
                bx::FileWriter out;
                if (!bx::open(&out, std::format("still-{}.tga", n).c_str()))
                    throw std::runtime_error("Cannot write a still");
                bimg::imageWriteTga(&out, wide, high, pitch, data, false, flipped);
                bx::close(&out);
            }
            movie->picture(data, pitch, flipped);
        });
    }
    // Of one picture. speed: of the play. At half of it the sound is twice as long and lower, and when the play stands still there is none.
    void sound(Sounds& from, float speed = 1, bool keeps = true) {
        constexpr size_t one = AudioStream::rate / Movie::rate;
        const size_t frames = size_t(std::lround(one * speed));
        std::vector<float> heard(frames * 2), now(one * 2);
        if (frames)
            from.mix(heard.data(), int(frames));
        for (size_t i = 0; frames && i < one; i++) {
            const size_t begin = i * frames / one, end = std::max(begin + 1, (i + 1) * frames / one);
            for (size_t side = 0; side < 2; side++) {
                for (size_t k = begin; k < end; k++) // Faster: the middle of those that go into one.
                    now[i * 2 + side] += heard[k * 2 + side] / float(end - begin);
                if (frames < one) { // Slower: between two.
                    const float part = float(i * frames % one) / one;
                    now[i * 2 + side] = mix(heard[begin * 2 + side], heard[std::min(begin + 1, frames - 1) * 2 + side], part);
                }
            }
        }
        if (!keeps)
            return;
        attempt([&] {
            waits.insert(waits.end(), now.begin(), now.end());
            if (movie)
                movie->sound(waits.data(), int(waits.size() / 2)), waits.clear();
        });
    }
    bool done() { // The file is whole, or it failed.
        attempt([&] {
            if (movie && movie->pictures() >= most && !std::exchange(whole, true))
                movie->finish();
        });
        if (!problem.empty())
            throw std::runtime_error(problem);
        return whole;
    }
    void fatal(const char*, uint16_t, bgfx::Fatal::Enum, const char* text) override {
        std::ofstream("player-error.txt") << text;
        std::abort();
    }
    void traceVargs(const char*, uint16_t, const char*, va_list) override {}
    void screenShot(const char*, uint32_t, uint32_t, uint32_t, bgfx::TextureFormat::Enum, const void*, uint32_t, bool) override {}
};
class Player : public host::App {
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
    static constexpr float markLeaves = .2f, coverLeaves = .3f; // Seconds.
    float brandLeast = 2, brandTime = 0, brandLeft = 0; // "Powered by AQUA": how long it shows at the start at least, how long it did, and how long it still goes away.
    bool starting = false;                     // The game reads its first level.
    double brandBegan = 0;
    float brandShown = 0; // The bar.
    float brandRead = 0;                       // The part of the bar that this took.
    std::optional<Level> opening;              // game.level, which the start reads to know if it is a title screen.
    // At the start, another thread does the work and the bar moves. work must not use bgfx.
    template <class Fn> auto behindBrand(Fn work) {
        if (!starting)
            return work();
        auto done = std::async(std::launch::async, std::move(work));
        while (done.wait_for(std::chrono::milliseconds(8)) != std::future_status::ready) {
            quit |= host::processEvents(width, height, flags, &pointer);
            if (!width || !height) // Minimized.
                continue;
            brandRead = .6f * float(1 - std::exp((brandBegan - seconds()) / 4)); // Nothing knows how far it is, so the bar gets slower and does not end.
            drawBrand(brandShown = brandRead);
        }
        return done.get();
    }
    void drawBrand(float loaded) {
        host::uiBegin(pointer, width, height);
        drawPoweredBy(*ui::GetBackgroundDrawList(), float(width), float(height), loaded);
        host::uiEnd();
        bgfx::frame();
    }
    Level readLevel(const std::string& name) { // Of the game's own folder.
        if (name == "game.level" && opening)
            return *std::exchange(opening, {});
        return behindBrand([file = here() / "data" / name] { return Level::load(file); });
    }
    std::vector<Vec3> route; // For --route: the player goes from point to point, and route.log gets the time of each frame.
    size_t routeAt = 0;
    float spacing = 0; // For --places with --movie: the player stands on each place of a grid that Navigation reaches, in meters.
    std::vector<Vec3> places_;
    size_t placeFrame = 0;
    void findPlaces() { // Eight pictures at each one. The seventh is still-<number>.tga, and places.txt says where it is.
        std::ofstream list("places.txt");
        std::set<std::array<int, 3>> known;
        const auto& ways = *parts->navigation();
        for (auto& [object, map] : ways.maps()) {
            const auto reached = ways.reached(*map, body->feet());
            for (int cell = 0; cell < int(map->size()); cell++) {
                const auto at = map->center(cell);
                const std::array<int, 3> square{int(std::floor(at.x / spacing)), int(std::floor(at.y)), int(std::floor(at.z / spacing))};
                if (known.contains(square) || !reached[size_t(cell)])
                    continue;
                known.insert(square), filming->stills.insert(places_.size() * 8 + 6);
                list << places_.size() * 8 + 6 << " " << at.x << " " << at.y << " " << at.z << "\n";
                places_.push_back(at);
            }
        }
        if (places_.empty())
            throw std::runtime_error("--places: Navigation reaches no place");
        filming->most = places_.size() * 8;
    }
    std::optional<Filming> filming; // For --movie: each frame is 1/60 s.
    PlayRecord played;              // For --play: what the player does in it.
    size_t playedAt = 0;
    bool filmed = false; // It has begun.
    std::optional<Sequence> film; // For --film: this shows the recorded play, in place of the player's eyes.
    std::string filmFile;
    TakeFigure figure;
    TakeStep before, after, take; // take: what this picture shows, between the two steps.
    Sequence::Frame filmFrame;
    size_t filmPictures = 0;
    double filmPlayed = 0;
    float filmSpeed = 1;
    int shotSeen = -1; // Of a film or a cutscene.
    bool filmWaits = false; // It plays up to where the film begins.
    TakeStep takeNow(float aspect) {
        TakeStep out{.motions = parts->motions(), .eye = *parts->view(&*body, yaw, pitch, settings.view, aspect)};
        physics->matrices(out.poses);
        return out;
    }
    void followFilm(float aspect) { // One picture of it.
        constexpr double rate = PlayRecord::rate;
        const size_t lead = size_t(std::lround(film->from * Movie::rate)), n = filmPictures++;
        filmWaits = n < lead;
        const float time = filmWaits ? 0 : float(n - lead) / Movie::rate;
        const auto end = double(played.moments.size()) / rate;
        const auto was = std::exchange(filmPlayed, std::min(filmWaits ? double(n) / Movie::rate : film->played(time), end));
        filmSpeed = float((filmPlayed - was) * Movie::rate);
        const double at = filmPlayed * rate;
        const auto steps = size_t(std::ceil(at - 1e-6));
        if (!n)
            after = takeNow(aspect), after.walk.feet = body->feet(), after.walk.yaw = yaw;
        for (; playedAt < steps; ) {
            step(float(clock.step));
            before = std::move(after), after = takeNow(aspect), after.walk = before.walk.next(body->feet(), yaw, float(clock.step));
        }
        take = steps ? between(before, after, float(1 - (double(steps) - at))) : after;
        figure.put(level, take, float(filmPlayed));
        filmFrame = film->sample(time, placesOf(level, take));
    }
    int posesAt = 0; // For --poses: each frame is 1/60 s, and poses.txt gets the places of the objects in this frame.
    Air air;
    std::optional<Character> body;
    std::optional<FlatPlayer> flatly; // In a 2D level.
    Vec3 velocity{};
    float yaw = 0, pitch = 0;
    bool jump = false, paused = false, focused = false, locked = false, quit = false, automated = false, test = false, failed = false;
    int frame = 0;
    FixedClock<> clock;
    host::FrameClock timer;
    FrameFilter evenTime;
    RawMouse mouse;
    host::MouseState pointer{};
    int32_t lastWheel = 0;
    uint32_t width = 0, height = 0, flags = BGFX_RESET_VSYNC;
    Actions actions{defaults};
    fs::path controls; // The player's own keys. Not in the game's folder, which can be read-only.
    Settings settings;
    bool choosing = false;            // The Controls menu is open.
    bool setting = false;             // The Settings menu is open.
    DebugPanel debug;
    Stats drawn;                      // Of the last picture.
    bool helping = false;             // And its page with help for eyes and hands.
    const Choice* waiting = nullptr;  // For the next key.
    bool clickTaken = false;
    bool taken = false;               // The mouse button that goes down became a key, so it is not a click.
    std::string problem;              // With the controls file.
    Vec3 home{};                      // Where the player came into the level.
    fs::path progress;                // Where the player stopped. Empty: a test that does not ask for it.
    std::optional<Match> match;       // With players at other computers.
    std::optional<MatchFinder> finder;
    std::vector<ScreenTouch> touches; // For the next step of a match.
    char address[256]{};
    std::string ended;                // Why the match is over.
    bool joining = false, turnTo = false, together_ = false; // together_: its menu is open. turnTo: look where the own figure looks.
    double touchedAt = -100;
    size_t early = 0; // Steps that a guest still has to make.
    Vec3 guess{};     // How far a guest is ahead of what has come from the host.
    bool logs = false; // --match-log, for tests.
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
    struct Given {
        std::string name;
        float value, after; // Seconds of play.
    };
    std::vector<Given> given; // --keep, for tests: kept numbers.
    std::vector<std::string> presses; // --press, for tests: keys, controller buttons, x,y to click there in parts of the window, and stick:x,y to hold the left stick. 20 frames apart.
    std::map<std::string, ImVec2> where; // The centre of each button, for --ui-test.

  public:
    void init(int32_t argc, const char* const* argv, uint32_t w, uint32_t h) override {
        nameProfileThread("Main");
        host::GraphicsArguments args(argc, argv);
        width = w, height = h;
        bool keeps = false, brand = false;
        for (int i = 1; i < argc; i++) {
            automated |= std::string(argv[i]) == "--screenshot";
            test |= std::string(argv[i]) == "--ui-test";
            brand |= std::string(argv[i]) == "--brand"; // For tests: "Powered by AQUA", also with --screenshot.
            keeps |= std::string(argv[i]) == "--progress"; // For tests: also with --screenshot.
            if (std::string(argv[i]) == "--poses" && i + 1 < argc)
                posesAt = std::atoi(argv[i + 1]);
            if (std::string(argv[i]) == "--press" && i + 1 < argc)
                for (std::istringstream list(argv[i + 1]); list.good();)
                    std::getline(list, presses.emplace_back(), '|');
            if (std::string(argv[i]) == "--keep" && i + 3 < argc) // A name, a value and when, in seconds of play.
                given.push_back({argv[i + 1], float(std::atof(argv[i + 2])), float(std::atof(argv[i + 3]))});
            if (std::string(argv[i]) == "--movie" && i + 2 < argc) // A file and seconds.
                filming.emplace(), filming->file = argv[i + 1], filming->most = size_t(std::max(1., std::atof(argv[i + 2]) * Movie::rate)), automated = true, flags = 0;
            if (std::string(argv[i]) == "--film" && i + 1 < argc) // With --movie and --play.
                filmFile = argv[i + 1];
            if (std::string(argv[i]) == "--stills" && i + 1 < argc && filming)
                for (std::istringstream list(argv[i + 1]); list.good();)
                    if (std::string number; std::getline(list, number, ','))
                        filming->stills.insert(size_t(std::atoi(number.c_str())));
            if (std::string(argv[i]) == "--places" && i + 1 < argc && filming)
                spacing = std::max(.25f, float(std::atof(argv[i + 1])));
            if (std::string(argv[i]) == "--play" && i + 1 < argc)
                playFile = argv[i + 1];
            logs |= std::string(argv[i]) == "--match-log";
            speechLog |= std::string(argv[i]) == "--speech-log"; // For tests: what it says goes into speech.log, without sound.
            if (std::string(argv[i]) == "--join" && i + 1 < argc)
                joinAt = argv[i + 1];
            hostNow |= std::string(argv[i]) == "--host";
            if (std::string(argv[i]) == "--trouble" && i + 2 < argc) // The part that gets lost, and seconds of delay.
                trouble = {float(std::atof(argv[i + 1])), std::atof(argv[i + 2]), std::atof(argv[i + 2]) / 4};
            if (std::string(argv[i]) == "--size" && i + 2 < argc)
                host::setWindowSize(uint32_t(std::atoi(argv[i + 1])), uint32_t(std::atoi(argv[i + 2])));
            if (std::string(argv[i]) == "--route" && i + 1 < argc) {
                std::ifstream points(argv[i + 1]);
                for (Vec3 p{}; points >> p.x >> p.z >> p.y;) // y: meters per second.
                    route.push_back(p);
                flags = 0; // No waiting for the screen.
            }
        }
        if ((automated || test || !route.empty()) && !brand)
            brandLeast = 0;
        std::exception_ptr missing; // attempt shows it, when there is a window to draw in.
        const auto data = here() / "data";
        try {
            if (auto pack = here() / "data.pack"; fs::exists(pack))
                openPack(pack, data), notes = applyPatches(here());
            pictureFolder(data / ".pictures", 0);
            game = Game::load(data);
            auto folder = _wgetenv(L"APPDATA");
            controls = automated || !folder ? fs::path("Controls.txt") : fs::path(folder) / game.name / "Controls.txt";
            settings.speak = !automated && !test && readsScreen(); // Until the player chooses.
            settings.load(data / "Settings.txt"); // What the maker of the game chose for new players.
            settings.load(controls.parent_path() / "Settings.txt");
            if (game.mods)
                openMods();
        } catch (...) {
            missing = std::current_exception();
        }
        bgfx::Init init;
        init.type = args.api == bgfx::RendererType::Count ? graphicsApis[settings.api].second : args.api;
        init.callback = &graphicsCallback(init.type == bgfx::RendererType::Direct3D12);
        if (filming)
            init.type = bgfx::RendererType::Direct3D11, init.callback = &*filming, init.swapChain.formatColor = bgfx::TextureFormat::RGBA8; // bgfx swaps red and blue of any window that it captures.
        init.vendorId = args.vendor;
        init.swapChain.nwh = host::window();
        init.swapChain.width = w;
        init.swapChain.height = h;
        init.reset = flags;
        if (!bgfx::init(init)) // It uses another API when the computer does not have this one.
            std::abort();
        host::uiCreate();
        ui::GetIO().BackendFlags |= ImGuiBackendFlags_HasGamepad; // Else the menu does not hear a controller.
        addWindowsLetters(ui::GetIO().Fonts->Fonts[0], ui::GetIO().Fonts->Sources[0].SizePixels);
        attempt([&] {
            if (missing)
                std::rethrow_exception(missing);
            host::setWindowTitle(game.name.c_str());
            if (brandLeast > 0) { // The level is not read yet, and that can take seconds.
                drawBrand(0), brandBegan = seconds();
                starting = host::fixedStep() <= 0; // A test must have the same pictures each time.
            }
            for (auto& problem : scriptProblems())
                error("player", "{}", problem);
            for (auto& note : notes)
                warn("player", "{}", note);
            reportCrashes(controls.parent_path() / "Crashes", game.name, !automated);
            try {
                actions.load(controls);
            } catch (const std::exception& e) {
                problem = e.what();
                warn("player", "{}", problem);
            }
            jobs.emplace();
            gpu.emplace(data / "shaders");
            auto window = HWND(host::window());
            if (auto icon = LoadIconW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(1)))
                for (WPARAM size : {ICON_BIG, ICON_SMALL})
                    PostMessageW(window, WM_SETICON, size, LPARAM(icon));
            apply();
            if (settings.full && !automated)
                host::toggleFullscreen();
            if (!automated || keeps)
                for (int n = 1; n <= slots; n++) { // The one that was played last.
                    std::error_code none;
                    const auto when = fs::last_write_time(slotFile(n), none);
                    if (n == 1 || (!none && when > fs::last_write_time(progress, none))) // A missing file is older than all.
                        progress = slotFile(slot = n);
                }
            if (!playFile.empty())
                played = PlayRecord::load(playFile), playByNumbers();
            try {
                opening = readLevel("game.level");
                title = std::ranges::any_of(opening->objects, [](auto& o) { auto* c = findComponent(o, "Canvas"); return c && valueOf(*c, "title", 0) > 0; });
                if (title || progress.empty() || !fs::exists(progress) || !goOn()) // A title screen comes first, also when there is a saved game.
                    begin({});
            } catch (const std::exception& e) {
                if (modsOn.empty())
                    throw;
                for (auto& m : mods.mods) // Else the player never gets to the menu to do it.
                    m.on = false;
                mods.save(fs::absolute(controls).parent_path() / "Mods.txt");
                throw std::runtime_error(std::string(e.what()) + "\nAll mods are off now. Start the game again.");
            }
            if (!played.moments.empty()) {
                auto first = level;
                if (!filmFile.empty())
                    film = Sequence::load(filmFile), TakeFigure(first, film->figure, [](size_t) { return std::vector<std::string>{}; }); // It shows.
                played.fit(first), enter(std::move(first), played.start, played.yaw, {});
                if (film)
                    figure = TakeFigure(level, film->figure, [&](size_t i) { return parts->clips(i); });
            }
            starting = false, opening.reset();
            mouse.open();
            if (hostNow)
                hostMatch();
            if (!joinAt.empty())
                joinMatch(joinAt);
        });
    }
    std::string joinAt, playFile; // From the command line.
    bool hostNow = false;
    Match::Trouble trouble;
    void apply() {
        flags = settings.sync && route.empty() && !filming ? BGFX_RESET_VSYNC : 0;
        gpu->detail(settings.best ? 1.f : 4.f);
        gpu->textureQuality(textureQualities[settings.textures].size);
        auto graphics = settings.graphics;
        if (filming || !route.empty())
            graphics.size = 0;
        gpu->graphics(graphics);
        gpu->reuseFarSun(!filming); // A film is exact.
        DEVMODEW screen{.dmSize = sizeof(DEVMODEW)};
        if (EnumDisplaySettingsW(nullptr, ENUM_CURRENT_SETTINGS, &screen))
            gpu->hold(std::clamp(float(screen.dmDisplayFrequency), 30.f, 360.f));
        loudness();
        if (parts)
            parts->shaking(settings.shake);
    }
    void loudness() {
        if (!sounds)
            return;
        sounds->volume(settings.sound), sounds->headphones(settings.headphones);
        for (auto [bus, volume] : {std::pair{SoundBus::Music, settings.music}, {SoundBus::Voices, settings.voices}, {SoundBus::Effects, settings.effects}, {SoundBus::Surroundings, settings.effects}})
            sounds->volume(bus, volume);
    }
    PostSettings look() const {
        auto l = level.look;
        if (!settings.best)
            l.ssao = l.antialias = false, l.bloom = 0;
        l = parts ? parts->mood(l) : l;
        l.sight = settings.sight;
        if (!settings.blur || photo)
            l.motion = 0;
        if (roundAt >= 0) // What knows the edge of the picture or its middle would show where the sides meet.
            l.vignette = l.fringe = l.flare = l.shafts = l.contact = l.mirrors = l.adapt = l.bloom = l.grain = l.screen = l.focus = 0, l.rows = 0, l.steady = false;
        if (film && filmFrame.camera)
            l.focus = filmFrame.blur > 0 ? length(filmFrame.camera->target - filmFrame.camera->eye) : level.look.focus, l.blur = filmFrame.blur > 0 ? filmFrame.blur : level.look.blur;
        return l;
    }
    std::vector<Progress> left; // Levels that stay as the player left them.
    void begin(std::map<std::string, float> kept, const std::string& name = "game.level") { // name: that of the first level, or of a mod.
        left.clear();
        auto first = readLevel(name);
        const auto start = playerStart(first); // Hides the marks.
        levelFile = name;
        if (name == "game.level" || !start)
        {
            std::error_code none;
            for (int n = 1; n <= slots && title && !progress.empty(); n++)
                kept["saved " + std::to_string(n)] = fs::exists(slotFile(n), none);
            return enter(std::move(first), game.start, game.yaw, std::move(kept));
        }
        enter(std::move(first), start->position, start->yaw, std::move(kept));
        body->place(home = physics->standing(start->position));
    }
    // --- Mods.
    std::vector<std::string> notes; // Why a patch or a mod does not work.
    ModList mods, modsNow;          // As the menu shows them, and as they were at the start.
    std::vector<Mod> modsOn;
    std::vector<std::pair<Mod, std::string>> modsKnown; // For the menu: as in mods. And why it does not work.
    std::string modsFolder;                             // For saved games: they need the same mods.
    std::string first = "game.level", beginIn = first;  // Where this saved game began, and for Begin again.
    bool title = false;                                 // The first level is a title screen.
    bool titled() const { return title && levelFile == "game.level"; }
    bool modding = false;                               // The page is open.
    fs::path photoFolder() const {
        PWSTR known = nullptr;
        fs::path folder = "Photos";
        if (!automated && SUCCEEDED(SHGetKnownFolderPath(FOLDERID_Pictures, 0, nullptr, &known)))
            folder = fs::path(known) / game.name;
        CoTaskMemFree(known);
        return folder;
    }
    void openMods() {
        const auto own = fs::absolute(controls).parent_path();
        mods = modsNow = ModList::load(own / "Mods.txt", own / "Mods");
        for (auto& m : mods.mods) {
            if (!m.on)
                continue;
            keepInside({own, photoFolder()});
            try {
                auto mod = readMod(own / "Mods" / m.file);
                for (auto& name : addMod(mod))
                    notes.push_back(m.file + ": the game has no " + name);
                modsOn.push_back(std::move(mod));
            } catch (const std::exception& e) {
                notes.push_back(m.file + ": " + e.what());
            }
        }
        if (!modsOn.empty())
            modsFolder = "Mods " + sumOf(modsOn), game.stamp += "-" + sumOf(modsOn);
    }
    void modsMenu() {
        const auto own = fs::absolute(controls).parent_path();
        const auto old = mods;
        for (size_t i = 0; i < mods.mods.size(); i++) {
            auto& [mod, why] = modsKnown[i];
            auto& m = mods.mods[i];
            const auto name = why.empty() ? mod.name : m.file;
            if (button(std::format("{}: {}", name, said(m.on ? "On" : "Off")).c_str(), m.file.c_str(), 300) && (m.on || why.empty()))
                m.on = !m.on;
            if (i) {
                ui::SameLine();
                if (button("Up", ("Up " + m.file).c_str(), 60)) {
                    std::swap(mods.mods[i], mods.mods[i - 1]), std::swap(modsKnown[i], modsKnown[i - 1]);
                    break;
                }
            }
            tell(why.empty() ? mod.about + (mod.maker.empty() || mod.about.empty() ? "" : "  ") + (mod.maker.empty() ? "" : "(" + mod.maker + ")") : why);
            if (!mod.level.empty() && !match && std::ranges::any_of(modsOn, [&](auto& on) { return on.sum == mod.sum; }))
                if (button("Play its level", ("Play " + m.file).c_str(), 300))
                    beginIn = mod.level, modding = false, asking = true;
        }
        if (mods.mods != old.mods)
            try {
                mods.save(own / "Mods.txt");
            } catch (const std::exception& e) {
                problem = e.what();
            }
        if (mods.mods.empty())
            tell(said("Put files with the ending .mod in this folder"));
        if (button("Open the folder", nullptr, 300) && !automated) {
            std::error_code none;
            fs::create_directories(own / "Mods", none);
            ShellExecuteW(nullptr, L"open", (own / "Mods").c_str(), nullptr, nullptr, SW_SHOWNORMAL);
        }
        if (mods.mods != modsNow.mods) {
            tell(said("Start the game again to use what you changed"));
            if (button("Start again now", nullptr, 300)) {
                saveProgress(), saved();
                wchar_t path[32768]{};
                GetModuleFileNameW(nullptr, path, DWORD(std::size(path)));
                if (automated || reinterpret_cast<intptr_t>(ShellExecuteW(nullptr, L"open", path, nullptr, here().c_str(), SW_SHOWNORMAL)) > 32)
                    quit = true;
            }
        }
        for (auto& note : notes)
            tell(note);
        tell(problem);
        if (button("Back", "Close mods", 300))
            modding = false;
    }
    bool goOn() { // Where the player stopped. A file that does not work must not keep the game from starting.
        try {
            auto p = Progress::load(progress);
            if (p.game != game.stamp) // An update has other levels.
                try {
                    if (p.own.rows.empty())
                        throw std::runtime_error("The saved game is of an older version of AQUA");
                    resume(p, true);
                    info("player", "The levels are new since the last time. Going on in {}", p.level);
                    return true;
                } catch (const std::exception& e) {
                    info("player", "The levels are new since the last time. The game begins at the start, with the kept values. {}", e.what());
                    begin(std::move(p.kept), first);
                    return true;
                }
            resume(p, true);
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
    fs::path slotFile(int n) const { return controls.parent_path() / modsFolder / (n == 1 ? "Progress.txt" : std::format("Progress {}.txt", n)); }
    std::string slotText(int n) const {
        const auto text = savedText(slotFile(n));
        return std::format("{}   {}{}", n, text.empty() ? said("Empty: begin a new game") : text, n == slot && !text.empty() ? "   " + said("(now)") : "");
    }
    std::string savedText(const fs::path& file) const { // Its level and time. Empty: no file.
        struct _stat64 info;
        tm when{};
        if (_wstat64(file.c_str(), &info) || localtime_s(&when, &info.st_mtime))
            return {};
        char time[32]{};
        std::strftime(time, sizeof(time), "%Y-%m-%d %H:%M", &when);
        std::ifstream in(file);
        std::string word, stamp, where;
        in >> word >> std::quoted(stamp) >> std::quoted(where);
        where = where == "game.level" ? said("First level") : fs::path(where).stem().string();
        return std::format("{}   {}", where, time);
    }
    // Saved by hand: a file and a picture of the place for each.
    static constexpr int mostByHand = 12;
    struct ByHand {
        int n;
        std::string text;
        bgfx::TextureHandle picture = BGFX_INVALID_HANDLE;
        float wide = 0, high = 0;
    };
    std::vector<ByHand> byHand; // While the menu of saved games is open.
    int saveHere = 0, fromHand = 0; // The number to save in the next picture, which has no menu, and the one to go back to.
    fs::path handFile(int n) const { return controls.parent_path() / modsFolder / "Saves" / std::format("Save {}.txt", n); }
    fs::path handPicture(int n) const { return handFile(n).replace_extension(".png"); }
    void closeGames() {
        for (auto& s : byHand)
            if (bgfx::isValid(s.picture))
                bgfx::destroy(s.picture);
        byHand.clear(), games.clear();
    }
    void openGames() {
        closeGames();
        for (int n = 1; n <= slots; n++)
            games.push_back(slotText(n));
        for (int n = 1; n <= mostByHand; n++) {
            ByHand s{n, savedText(handFile(n))};
            if (s.text.empty())
                continue;
            std::error_code none;
            if (fs::exists(handPicture(n), none))
                try {
                    auto image = readImage(handPicture(n).string());
                    s.wide = float(image.width), s.high = float(image.height);
                    s.picture = bgfx::createTexture2D(uint16_t(image.width), uint16_t(image.height), false, 1, bgfx::TextureFormat::RGBA8, 0, bgfx::copy(image.pixels.data(), uint32_t(image.pixels.size())));
                } catch (const std::exception& e) {
                    warn("player", "{}", e.what());
                }
            byHand.push_back(std::move(s));
        }
    }
    void saveByHand() { // Before this frame is drawn.
        const int n = std::exchange(saveHere, 0);
        if (!n)
            return;
        attempt([&] {
            progressNow().save(handFile(n));
            shot = handFile(n).replace_extension(), shotAt = frame, shotSmall = true;
            bgfx::requestScreenShot(BGFX_INVALID_HANDLE, shot.string().c_str());
        }, "The game is not saved");
    }
    void playByHand(int n) {
        saved();
        try {
            fs::copy_file(handFile(n), progress, fs::copy_options::overwrite_existing);
        } catch (const std::exception& e) {
            notSaved = e.what();
            return;
        }
        if (!goOn())
            begin({});
        paused = false;
    }
    void playSlot(int n) {
        saveProgress();
        first = beginIn = "game.level";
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
    void openGame(int n, const std::string& in) { // From the title screen.
        first = beginIn = in, slot = n;
        if (!progress.empty())
            progress = slotFile(n);
        std::error_code none;
        if (progress.empty() || !fs::exists(progress, none) || !goOn())
            begin({}, in);
        saveProgress();
    }
    void toTitle() {
        saveProgress(), saved();
        if (!notSaved.empty()) // Else what the player did here is lost.
            return;
        begin({}), paused = false;
    }
    void saveProgress() {
        unsaved = 0;
        if (progress.empty() || !body || titled())
            return;
        saved();
        auto p = progressNow();
        saving = jobs->run([p = std::move(p), file = progress] { p.save(file); }); // A file can take 20 ms.
    }
    Progress progressNow() {
        auto p = progressOf(levelFile, own, *physics, *parts, &*regions);
        p.game = game.stamp, p.feet = body->feet(), p.home = home, p.yaw = yaw, p.kept = parts->kept(), p.left = left;
        return p;
    }
    void resume(Progress p, bool room = false) { // room: see below. Not for players who play together, who must be in the same place.
        if (fs::path(p.level).filename() != p.level)
            throw std::runtime_error("Not a level of this game: " + p.level);
        if (title && p.level == "game.level") // Before the game had a title screen, its first level had this name.
            throw std::runtime_error("The saved game is of the title screen");
        auto next = readLevel(p.level);
        const auto start = playerStart(next);
        if (Course::in(next)) { // A time trial has no saved half. It begins again.
            levelFile = p.level, left = p.left;
            return enter(std::move(next), start->position, start->yaw, p.kept);
        }
        p = fit(next, std::move(p));
        const Level fresh = next;
        addCopies(next, p);
        levelFile = p.level, left = p.left;
        enter(std::move(next), p.feet, p.yaw, p.kept, &p);
        home = p.home;
        if (!room)
            return;
        // Where the player stood can be a wall now, or have no ground below it. A game that was saved in a fall falls without an end.
        const auto free_ = [&](Vec3 feet) {
            return (p.game == game.stamp || !physics->filled(feet + Vec3{0, 1, 0}, {.4f, 1.2f, .4f})) &&
                (level.plane != Plane::None || physics->raycast(feet + Vec3{0, .3f, 0}, {0, -1, 0}, 1000));
        };
        if (free_(p.feet))
            return;
        const Vec3 begins = start ? start->position : game.start;
        p.feet = p.home = free_(home) ? home : begins;
        for (size_t i = 0; i < fresh.objects.size(); i++) // The cameras come along, as far away as at the start of the level.
            if (auto* c = findComponent(fresh.objects[i], "Camera"); c && c->text == "player" && valueOf(*c, "follow", 0) > 0) {
                auto at = fresh.objects[i].transform;
                at.position = at.position + p.feet - begins;
                p.own.memory.moved[i] = at;
            }
        next = fresh;
        addCopies(next, p);
        enter(std::move(next), p.feet, p.yaw, p.kept, &p);
        home = p.home;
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
    // --- A time trial. The menu of the game is its pause.
    std::optional<Progress> courseKept; // The level as it was at the last checkpoint.
    std::map<std::string, float> bests; // Seconds, by level, since the game began.
    void courseFrame() {
        auto* run = parts->course();
        if (!run)
            return;
        if (std::exchange(run->saves, false))
            courseKept = progressNow();
        if (run->state == Course::State::Finished)
            if (auto [it, first] = bests.try_emplace(levelFile, run->elapsed); !first)
                it->second = std::min(it->second, run->elapsed);
        if (!paused && actions.pressed("reload"))
            anew();
        else if (!paused && actions.pressed("crouch") && run->canResume() && courseKept) {
            const Course was = *run;
            const Progress p = *courseKept;
            auto next = Level::load(here() / "data" / levelFile);
            playerStart(next), addCopies(next, p);
            enter(std::move(next), was.checkpoint.spawn, 0, p.kept, &p);
            *parts->course() = was, parts->course()->resume(level, *physics), courseKept = p;
        }
    }
    void anew() { // This level, from its start.
        auto next = Level::load(here() / "data" / levelFile);
        playerStart(next); // Hides the marks.
        auto kept = came.kept;
        for (auto [name, value] : levelSettings())
            kept.erase(name); // They are of the player, not of the level.
        enter(std::move(next), came.feet, came.yaw, std::move(kept));
        body->place(home = physics->standing(came.feet));
        saveProgress();
    }
    void enter(Level next, Vec3 feet, float look, std::map<std::string, float> kept, const Progress* from = nullptr) {
        courseKept.reset();
        body.reset();
        regions.reset();
        sounds.reset();
        parts.reset();
        physics.reset();
        level = std::move(next);
        if (gpu)
            gpu->cut();
        animations.emplace();
        behindBrand([&] { physics.emplace(level); });
        own = level.objects.size();
        if (from)
            placeBodies(*physics, level, *from);
        for (auto [name, value] : levelSettings()) // A Slider can change them.
            if (value == &settings.language ? settings.language >= 0 : hasSlider(level, name)) // Each level has words.
                kept[name] = *value;
        spoken.reset();
        for (auto& g : given)
            if (g.after <= 0)
                kept[g.name] = g.value;
        came = {feet, look, kept};
        parts.emplace(*physics, std::move(kept), from ? &from->own.memory : nullptr);
        parts->shaking(settings.shake);
        parts->apart(bool(match));
        if (match)
            playByNumbers(), turnTo = !match->hosts();
        sounds.emplace(level, !automated);
        loudness();
        regions.emplace(level, *physics, *parts, *sounds, *jobs);
        if (from)
            regions->restoreCopies(from->copies), regions->restore(from->regions);
        behindBrand([&] { regions->update(feet, true); });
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
    std::array<std::pair<const char*, float*>, 8> levelSettings() {
        return {{{"setting.sound", &settings.sound}, {"setting.music", &settings.music}, {"setting.effects", &settings.effects}, {"setting.voices", &settings.voices}, {"setting.mouse", &settings.mouse}, {"setting.view", &settings.view}, {"setting.vibration", &settings.vibration}, {"setting.language", &settings.language}}};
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
        for (float* v : {&settings.sound, &settings.music, &settings.effects, &settings.voices})
            *v = std::clamp(*v, 0.f, 1.f);
        settings.mouse = std::clamp(settings.mouse, .1f, 4.f), settings.view = std::clamp(settings.view, 50.f, 110.f), settings.vibration = std::clamp(settings.vibration, 0.f, 1.f);
        unsavedSettings |= changes;
        if (changes)
            apply();
        if (unsavedSettings && !pointer.buttons[host::MouseButton::Left]) // Not at each move of the mouse.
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
        case Components::Ask::New: again = true, beginIn = first; return;
        case Components::Ask::Quit: saveProgress(), quit = true; return;
        case Components::Ask::Again: anew(); return;
        default: break;
        }
        if (!parts->leaving())
            return;
        auto exit = *parts->leaving();
        if (exit.game)
            return openGame(exit.game, fs::path(exit.level).filename().string());
        if (title && fs::path(exit.level).filename() == "game.level") { // The game ended: next time it begins anew.
            std::error_code none;
            if (!progress.empty())
                fs::remove(progress, none);
            return begin({});
        }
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
            back = fit(next, std::move(*it)), left.erase(it), addCopies(next, *back);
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
                host::lockMouse(false);
                MessageBoxA(HWND(host::window()), e.what(), title, MB_ICONERROR);
            }
        }
    }
    // --- Players at other computers.
    void hostMatch() {
        match.emplace(game.stamp, game.name, partnersOf(level)), match->trouble(trouble);
        parts->apart(true), ended.clear(), touches.clear();
        paused = false;
    }
    void joinMatch(const std::string& at) {
        saveProgress(), saved();
        match.emplace(game.stamp, at), match->trouble(trouble);
        progress.clear(); // What the host plays does not go over the player's own game.
        joining = true, ended.clear(), touches.clear();
    }
    void leaveMatch(const std::string& why) {
        const bool guest = !match->hosts();
        match.reset(), ended = why, guess = {}, early = 0, joining = false;
        parts->apart(false);
        if (!guest)
            return;
        progress = automated ? fs::path() : slotFile(slot);
        if (progress.empty() || !fs::exists(progress) || !goOn())
            begin({});
        paused = true;
    }
    static double seconds() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
    void followMatch() { // Before the steps of a frame.
        match->update(seconds());
        if (const auto why = match->problem(); !why.empty())
            return leaveMatch(why);
        std::optional<std::string> state;
        if (match->hosts() ? match->somebodyWaits() : false) {
            auto p = progressNow();
            std::erase_if(p.kept, [](auto& k) { return k.first.starts_with("setting."); });
            state = p.text(), match->state(*state);
        } else if (!match->hosts())
            state = match->begin();
        if (!state)
            return;
        const float was = yaw;
        resume(Progress::read(*state));
        if (match->hosts())
            yaw = was;
        joining = false, matchPlayed = 0, early = 0, paused = paused && match->hosts();
    }
    void matchSteps(size_t steps) { // The host makes them. A guest does what has come.
        for (size_t i = 0; i < steps; i++) {
            auto m = wanted();
            if (match->hosts())
                matchStep(match->turn(m, std::exchange(touches, {})));
            else
                match->say(m, std::exchange(touches, {}));
        }
        if (match->hosts())
            return;
        early += steps;
        if (match->ready() > early + 3) // The host's clock is ahead.
            early += match->ready() > 30 ? 10 : 1;
        for (; early > 0; early--)
            if (auto t = match->next())
                matchStep(*t);
            else
                early = 1; // It comes later. Then not all at once.
    }
    void matchStep(const PlayTurn& t) {
        constexpr float dt = float(FixedClock<>::step);
        const auto turned = playTurn({*physics, *parts, *body, flatly ? &*flatly : nullptr, velocity, home}, t, dt, keyNames());
        if (match->hosts())
            yaw += turned[0], pitch = std::clamp(pitch + turned[1], -1.45f, 1.45f);
        parts->contacts(); // Empties the list.
        if (parts->asked() == Components::Ask::New)
            begin({});
        else if (parts->asked() != Components::Ask::Quit || seconds() - touchedAt < 2) // Another player does not end the game here.
            follow();
        if (regions->update(body->feet(), true))
            gpu->request(level, *jobs);
        if (++matchPlayed % PlayRecord::rate == 0)
            match->check(sumOf(*physics, *parts));
        if (logs && matchPlayed % 20 == 0) {
            std::ofstream out("match.log", std::ios::app);
            out << matchPlayed << " " << match->number() << " " << match->players() << " " << sumOf(*physics, *parts) << " " << body->feet().x << " " << body->feet().z;
            for (auto& o : parts->others())
                out << " " << o.middle.x << " " << o.middle.z;
            out << " " << length(guess) << "\n";
        }
    }
    size_t matchPlayed = 0; // Since everybody began.
    const Components::Second* me() const { // This player, when it is a guest.
        if (match && !match->hosts())
            for (auto& o : parts->others())
                if (o.number + 1 == match->number())
                    return &o;
        return nullptr;
    }
    // A guest sees its own steps at once: what it did, and what the host has not answered yet. Walls stop it.
    void guessAhead(float dt) {
        Vec3 way{};
        const auto* own = me();
        if (own && !flatly && !parts->film()) {
            for (auto& m : match->unused()) {
                const auto forward = heading(m.yaw);
                Vec3 wish = forward * m.ahead + Vec3{forward.z, 0, -forward.x} * m.side;
                if (length(wish) > 1)
                    wish = unit(wish);
                way = way + wish * ((m.keys & PlayMoment::Run ? parts->stride().run : parts->stride().speed) * float(FixedClock<>::step));
            }
            if (const float far_ = length(way); far_ > .001f)
                if (auto wall = physics->raycast(own->middle, way, far_ + .35f, 0xffff, own->object))
                    way = unit(way) * std::max(0.f, wall->distance - .35f);
        }
        guess = guess + (way - guess) * std::min(1.f, dt * 15);
        if (!own || length(guess) < .001f)
            return;
        for (size_t i = own->object; i < places.size(); i++) {
            int up = int(i);
            while (up >= 0 && size_t(up) != own->object)
                up = level.objects[size_t(up)].parent;
            if (up >= 0)
                places[i].m[12] += guess.x, places[i].m[14] += guess.z;
        }
    }
    std::optional<Camera> guestEye() {
        const auto* own = me();
        if (!own || flatly || parts->eye() || (parts->film() && parts->film()->camera))
            return {};
        if (std::exchange(turnTo, false))
            yaw = own->yaw, pitch = 0;
        auto eye = parts->eyeOf(*own, yaw, pitch);
        eye.eye = eye.eye + guess, eye.target = eye.target + guess, eye.fov = settings.view;
        return eye;
    }
    PlayExtra keyNames() const {
        PlayExtra out;
        for (auto* a : acts)
            out.keys.push_back(actions.label(a));
        return out;
    }
    std::map<std::string, bool> latched; // For Settings::once.
    bool held(const char* action) const {
        auto it = latched.find(action);
        return settings.once && it != latched.end() ? it->second : actions.down(action);
    }
    PlayMoment wanted() { // What this player does in the next step.
        PlayMoment m{.yaw = yaw, .pitch = pitch};
        const bool jumps = std::exchange(jump, false);
        if (parts->film())
            m.keys = jumps ? PlayMoment::Skip : 0;
        if (parts->film() || screens.menu() || paused)
            return m;
        m.side = actions.value("side"), m.ahead = actions.value("ahead");
        for (size_t i = 0; i < std::size(acts); i++)
            m.keys |= uint16_t(held(acts[i])) << i;
        m.keys |= (held("run") ? PlayMoment::Run : 0) | (actions.down("jump") ? PlayMoment::Hold : 0) | (jumps ? PlayMoment::Jump : 0);
        return led(m, *parts);
    }
    void step(float dt) {
        if (auto* run = parts->course(); run && (run->over() || run->saves)) // courseFrame() goes on.
            return;
        for (auto& g : given) // Those of 0 were there when the level began.
            if (g.after > 0 && (g.after -= dt) <= 0)
                parts->keep(g.name, g.value);
        auto extra = keyNames();
        if (playedAt < played.moments.size()) {
            const auto turn = played.turn(playedAt);
            playedAt++, yaw = turn.who[0].yaw, pitch = turn.who[0].pitch;
            playTurn({*physics, *parts, *body, flatly ? &*flatly : nullptr, velocity, home}, turn, dt, extra);
            if (regions->update(body->feet(), true)) // A movie waits for the pictures: each time it is the same.
                gpu->prepare(level, *jobs);
            parts->contacts();
            return;
        }
        if (spacing > 0) {
            if (places_.empty())
                findPlaces(); // From the start, where a camera measures how far it is from the player.
            else
                body->place(places_[std::min(placeFrame / 8, places_.size() - 1)] + Vec3{0, .02f, 0}), velocity = {};
        }
        if (routeAt < route.size()) {
            auto way = flat(route[routeAt] - body->feet());
            extra.way = unit(way) * route[routeAt].y, yaw = yawOf(way);
            routeAt += length(way) < 2;
        }
        const auto [side, up] = playMoment({*physics, *parts, *body, flatly ? &*flatly : nullptr, velocity, home}, wanted(), dt, extra);
        yaw += side, pitch = std::clamp(pitch + up, -1.45f, 1.45f);
        parts->contacts(); // Empties the list. Nothing here uses it.
    }
    // --- The menu speaks.
    std::optional<Voice> voice;
    MenuReader reader;
    MenuWords rows;     // Of the menu of this frame.
    std::string page;   // Of the frame before.
    ImVec2 mouseWas{};
    std::vector<std::string> hinted;
    bool speechLog = false;
    void row(const std::string& name, const char* kind, const std::string& value) { // Just after its widget.
        rows.of++;
        const auto now = ui::GetIO().MousePos;
        if (ui::IsItemHovered() && (now.x != mouseWas.x || now.y != mouseWas.y))
            pointed = rows.of;
        if (pointed ? pointed == rows.of : ui::IsItemFocused())
            rows.name = name, rows.kind = said(kind), rows.value = value, rows.at = rows.of;
    }
    int pointed = 0; // The part under the mouse, until a key chooses another one.
    void tell(const std::string& text) {
        if (text.empty())
            return;
        ui::TextWrapped("%s", text.c_str());
        rows.texts.push_back(text);
    }
    void say(const std::string& text, bool waits = false) {
        if (text.empty())
            return;
        if (!voice)
            voice.emplace(speechLog ? 0.f : 1.f);
        voice->say(text, waits);
        if (speechLog)
            std::ofstream("speech.log", std::ios::app) << text << "\n";
    }
    void speak(bool ready) { // At the end of each frame.
        if (actions.pressed("speak") && !waiting) {
            settings.speak = !settings.speak, reader.again();
            settings.save(controls.parent_path() / "Settings.txt");
            say(said(settings.speak ? "Speak menus: On" : "Speak menus: Off"));
        }
        const bool own = paused && !photo;
        const auto words = [&](const std::string& w) { return said(w); };
        silent = own && rows.of && rows.name.empty() ? silent + 1 : 0; // A new page chooses its first part one frame later. Then both are one text.
        if (settings.speak && ready && (silent == 0 || silent > 3)) {
            const auto text = reader.next(own ? rows : screens.words(parts->kept(), words), said("of"));
            say(text, actions.pressed("speak"));
            auto hints = own ? std::vector<std::string>{} : screens.hints(parts->kept());
            for (auto& h : hints)
                if (std::ranges::none_of(hinted, [&](auto& before) { return withoutDigits(before) == withoutDigits(h); }))
                    say(h, true);
            hinted = std::move(hints);
        }
        const auto film = parts->film();
        if (const auto text = !own && film && film->line ? film->line->speaker + ": " + readMarks(film->line->text) : std::string{}; text != lineText) {
            if (settings.speakLines)
                say(text);
            lineText = text;
        }
        if (!own)
            page.clear(), pointed = 0;
        mouseWas = ui::GetIO().MousePos;
    }
    std::string lineText;
    int silent = 0;
    bool slider(const char* name, const char* id, float& v, float low, float high, float shown = 100, const char* format = "%.0f %%") { // True when the player is done with it.
        float x = v * shown;
        ui::SetNextItemWidth(220 * settings.text);
        const bool moved = ui::SliderFloat((said(name) + "###" + id).c_str(), &x, low * shown, high * shown, format, ImGuiSliderFlags_AlwaysClamp);
        bool done = ui::IsItemDeactivatedAfterEdit();
        if (moved)
            v = x / shown;
        if (ui::IsItemFocused() && !ui::IsItemActive()) {
            if (const int by = int(ui::IsKeyPressed(ImGuiKey_RightArrow) || ui::IsKeyPressed(ImGuiKey_GamepadDpadRight)) - int(ui::IsKeyPressed(ImGuiKey_LeftArrow) || ui::IsKeyPressed(ImGuiKey_GamepadDpadLeft)))
                v = std::clamp(v + float(by) * (high - low) * .05f, low, high), done = true, ui::NavMoveRequestCancel(); // Else the keys also go to what is beside it.
        }
        auto a = ui::GetItemRectMin();
        where[id] = {a.x + 110, a.y + ui::GetFrameHeight() / 2};
        char value[32];
        snprintf(value, sizeof(value), format, double(v * shown));
        row(said(name), "slider", value);
        return done;
    }
    bool button(const char* name, const char* id = nullptr, float wide = 220) {
        const auto shown = said(name);
        bool clicked = ui::Button((shown + "###" + (id ? id : name)).c_str(), {wide * settings.text, 0});
        const auto colon = shown.find(": ");
        row(shown.substr(0, colon), "button", colon == shown.npos ? "" : shown.substr(colon + 2));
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
            if (rows.at == rows.of)
                rows.value = rows.name, rows.name = said(c.label); // The row, and then its key.
        }
        if (button("Default controls")) {
            actions = Actions(defaults);
            saveControls();
        }
        if (button("Back", "Close controls"))
            choosing = false, waiting = nullptr;
        tell(problem);
    }
    void settingsMenu() {
        auto old = settings;
        bool done = false;
        if (helping) {
            done |= slider("Size of texts", "Text", nextText, 1, 1.75f);
            if (!ui::IsItemActive()) // The slider must not grow under the mouse.
                settings.text = nextText;
            done |= slider("Size of subtitles", "Captions", settings.captions, 1, 2);
            done |= slider("Dark behind subtitles", "Plate", settings.plate, 0, 1);
            done |= slider("Camera shake", "Shake", settings.shake, 0, 1);
            constexpr const char* sights[]{"Colors: As made", "Colors: Help for red", "Colors: Help for green", "Colors: Help for blue"};
            if (button(sights[settings.sight], "Colors", 270))
                settings.sight = (settings.sight + 1) % int(std::size(sights));
            if (button(settings.once ? "Run, aim, crouch: Press once" : "Run, aim, crouch: Hold the key", "Once", 270))
                settings.once = !settings.once, latched.clear();
            if (button(settings.speak ? "Speak menus: On" : "Speak menus: Off", "Speak", 270))
                settings.speak = !settings.speak, voice.reset(), reader.again();
            if (button(settings.speakLines ? "Speak subtitles: On" : "Speak subtitles: Off", "Lines", 270))
                settings.speakLines = !settings.speakLines;
            apply();
            if (done || old.sight != settings.sight || old.once != settings.once || old.speak != settings.speak || old.speakLines != settings.speakLines || old.text != settings.text)
                problem = settings.save(controls.parent_path() / "Settings.txt") ? "" : "These settings are not saved.";
            if (button("Back", "Close help", 270))
                helping = false;
            tell(problem);
            return;
        }
        done |= slider("Sound", "Sound", settings.sound, 0, 1);
        done |= slider("Music", "Music", settings.music, 0, 1);
        done |= slider("Effects", "Effects", settings.effects, 0, 1);
        done |= slider("Voices", "Voices", settings.voices, 0, 1);
        if (button(settings.headphones ? "Listen with: Headphones" : "Listen with: Speakers", "Headphones"))
            settings.headphones = !settings.headphones;
        done |= slider("Mouse speed", "Mouse", settings.mouse, .1f, 4);
        done |= slider("Field of view", "View", settings.view, 50, 110, 1, "%.0f\xC2\xB0");
        done |= slider("Vibration", "Vibration", settings.vibration, 0, 1);
        if (button("Easier to see and play", "Help"))
            helping = true;
        if (button(settings.blur ? "Motion blur: On" : "Motion blur: Off", "Blur"))
            settings.blur = !settings.blur;
        const int level = settings.level();
        if (button((std::string("Graphics: ") + (level < 0 ? "Custom" : graphicsLevels[level].name)).c_str(), "Graphics"))
            settings.choose((level + 1) % int(std::size(graphicsLevels)));
        if (button(settings.sync ? "Follow the screen's rate: On" : "Follow the screen's rate: Off", "Sync"))
            settings.sync = !settings.sync;
        if (button(settings.full ? "Full screen: On" : "Full screen: Off", "Full")) {
            settings.full = !settings.full;
            host::toggleFullscreen();
        }
        for (auto [name, value] : levelSettings())
            if (parts->kept().contains(name))
                parts->keep(name, *value);
        done |= old.headphones != settings.headphones || level != settings.level() || old.sync != settings.sync || old.full != settings.full || old.blur != settings.blur;
        apply();
        if (done)
            problem = settings.save(controls.parent_path() / "Settings.txt") ? "" : "These settings are not saved.";
        if (button((std::string("Graphics API: ") + graphicsApis[settings.api].first).c_str(), "API")) {
            settings.api = (settings.api + 1) % int(std::size(graphicsApis));
            problem = settings.save(controls.parent_path() / "Settings.txt") ? said("The new API starts the next time.") : "These settings are not saved.";
        }
        if (button("Back", "Close settings"))
            setting = false;
        tell(problem);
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
    bool shotSmall = false; // For the menu of saved games.
    static constexpr int sideFrames = 3;
    int roundAt = -1; // The frame when a picture all around began. Each of its six sides stays for some frames.
    int roundSide() const { return roundAt < 0 ? -1 : (frame - roundAt) / sideFrames; }
    fs::path sideFile(int side) const { return shot.string() + std::format(" side {}", side); }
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
        if (roundAt >= 0)
            return roundCamera(photo->eye, photo->yaw, size_t(std::clamp(roundSide(), 0, 5)), float(width) / float(height));
        Camera c;
        c.eye = photo->eye, c.target = c.eye + heading(photo->yaw) * std::cos(photo->pitch) + Vec3{0, std::sin(photo->pitch), 0};
        c.fov = photo->fov, c.nearPlane = .05f;
        return c;
    }
    void photoFrame(float dt, Vec3 turn, float wheel, bool accepts, bool around) {
        auto& p = *photo;
        if (roundAt >= 0) {
            const int side = roundSide(), of = (frame - roundAt) % sideFrames;
            if (side < 6 && !of)
                gpu->cut();
            else if (side < 6 && of == sideFrames - 1)
                bgfx::requestScreenShot(BGFX_INVALID_HANDLE, sideFile(side).string().c_str()), shotAt = frame;
            return;
        }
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
        if ((accepts || around) && shotAt < 0)
            attempt([&] {
                const auto folder = photoFolder();
                fs::create_directories(folder);
                int n = 1;
                while (fs::exists(folder / std::format("{} {:03}.png", game.name, n)))
                    n++;
                shot = folder / std::format("{} {:03}", game.name, n), shotSmall = false;
                if (around)
                    return void(roundAt = frame + 1);
                shotAt = frame;
                bgfx::requestScreenShot(BGFX_INVALID_HANDLE, shot.string().c_str()); // Of this frame, which has no words. Adds .tga.
            }, "The picture is not saved");
    }
    void keepPhoto() { // As PNG, when bgfx is ready.
        if (shotAt < 0 || frame < shotAt + 5)
            return;
        std::vector<fs::path> raws{shot.string() + ".tga"};
        if (std::exchange(roundAt, -1) >= 0) {
            raws.clear();
            for (int i = 0; i < 6; i++)
                raws.push_back(sideFile(i).string() + ".tga");
        }
        bool good = false;
        try {
            Image image;
            if (raws.size() == 6) {
                std::array<Image, 6> sides;
                for (size_t i = 0; i < 6; i++)
                    sides[i] = readImage(raws[i].string());
                image = roundPicture(sides);
            } else
                image = readImage(raws[0].string());
            for (size_t i = 3; i < image.pixels.size(); i += 4)
                image.pixels[i] = 255;
            savePng(shotSmall ? thumbnail(image, 320) : image, shot.string() + ".png", raws.size() == 6);
            good = true;
            info("player", "Saved {}.png", shot.string());
        } catch (const std::exception& e) {
            error("player", "{}", e.what());
        }
        std::error_code ignored;
        if (good || raws.size() == 6)
            for (auto& raw : raws)
                fs::remove(raw, ignored);
        shotAt = -1;
        if (shotSmall && !games.empty())
            openGames();
        if (photo)
            photo->said = 2, photo->saved = good;
    }
    void photoWords() {
        if (shotAt == frame || roundAt >= 0) // Not in the picture.
            return;
        const auto text = photo->said > 0 ? said(photo->saved ? "The picture is saved" : "The picture is not saved")
                                          : said("Save a picture") + ": " + actions.label("attack", 1) + "     " + said("Save a picture all around") + ": " + actions.label("use", 1) + "     " + said("Back") + ": " + actions.label("menu", 1);
        auto* font = ui::GetFont();
        float size = std::max(ui::GetFontSize(), height / 40.f) * settings.text;
        size *= std::min(1.f, width * .95f / font->CalcTextSizeA(size, FLT_MAX, 0, text.c_str()).x);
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
    void togetherMenu() {
        if (match) {
            finder.reset();
            tell(std::format("{}: {}", said("Players"), match->players()));
            if (match->hosts())
                tell(said("The others can join at") + " " + localAddress_);
            if (button("Leave"))
                leaveMatch({});
        } else {
            if (!finder)
                finder.emplace(game.stamp), localAddress_ = localAddress();
            finder->update(seconds());
            if (button("Host this game", nullptr, 300))
                tryMatch([&] { hostMatch(); });
            std::string to;
            const auto found = finder->found();
            for (auto& f : found)
                if (button(std::format("{} {}   {}/{}", said("Join"), f.address, f.players, f.seats).c_str(), f.address.c_str(), 300))
                    to = f.address;
            if (found.empty())
                tell(said("Looking for games in this network"));
            ui::SetNextItemWidth(200 * settings.text);
            const bool enter = ui::InputTextWithHint("##address", said("Address").c_str(), address, sizeof(address), ImGuiInputTextFlags_EnterReturnsTrue);
            row(said("Address"), "line to write", address);
            ui::SameLine();
            if ((button("Join", nullptr, 92) || enter) && address[0])
                to = address;
            if (!to.empty())
                tryMatch([&] { joinMatch(to); });
        }
        if (button("Back", "Close together", 300))
            together_ = false, finder.reset();
        tell(ended);
    }
    std::string localAddress_;
    template <class F> void tryMatch(F start) {
        try {
            start(), together_ = false, finder.reset();
        } catch (const std::exception& e) {
            ended = e.what();
        }
    }
    void menuRows() {
        ui::SetNextWindowPos({width * .5f, height * .5f}, 0, {.5f, .5f});
        ui::Begin(game.name.c_str(), nullptr, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings);
        const auto title = choosing ? said("Controls") : setting ? said(helping ? "Easier to see and play" : "Settings") : together_ ? said("Play together") : modding ? said("Mods") : asking ? said("New game") : !games.empty() ? said("Saved games") : game.name;
        rows = {title, {title}};
        if (title != page && !page.empty())
            ui::NavInitWindow(ui::GetCurrentWindow(), true), pointed = 0; // The keys begin with the first part of the new page.
        page = title;
        for (auto key : {ImGuiKey_UpArrow, ImGuiKey_DownArrow, ImGuiKey_LeftArrow, ImGuiKey_RightArrow, ImGuiKey_Tab, ImGuiKey_GamepadDpadUp, ImGuiKey_GamepadDpadDown})
            pointed = ui::IsKeyPressed(key) ? 0 : pointed;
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
        if (together_) {
            togetherMenu();
            ui::End();
            return;
        }
        if (modding) {
            modsMenu();
            ui::End();
            return;
        }
        if (asking) {
            tell(said("Begin again? This game's progress is lost."));
            if (button("Begin again"))
                asking = paused = false, again = true;
            if (button("Back", "Keep my progress"))
                asking = false, beginIn = first;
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
                    closeGames();
                    ui::End();
                    return;
                }
            int free_ = 1;
            for (auto& s : byHand)
                free_ += s.n == free_;
            if (free_ > mostByHand)
                tell(said("There is no more room. Remove a save first."));
            else if (shotAt < 0 && button("Save this place", nullptr, 380))
                saveHere = free_;
            int gone = 0;
            for (auto& s : byHand) {
                if (bgfx::isValid(s.picture))
                    ui::Image(host::uiPicture(s.picture, false), {160 * settings.text, 160 * settings.text * s.high / s.wide}), ui::SameLine();
                ui::BeginGroup();
                if (button(s.text.c_str(), std::format("Save {}", s.n).c_str(), 212))
                    fromHand = s.n;
                if (button("Remove", std::format("Remove {}", s.n).c_str(), 212))
                    gone = s.n;
                ui::EndGroup();
            }
            if (gone) {
                std::error_code none;
                fs::remove(handFile(gone), none), fs::remove(handPicture(gone), none);
                openGames();
            }
            if (fromHand || button("Back", "Close saved games", 380))
                closeGames();
            ui::End();
            return;
        }
        if (button("Resume"))
            paused = false;
        if (button("Controls"))
            choosing = true;
        if (button("Settings"))
            setting = true, nextText = settings.text;
        if ((match || partnersOf(level)) && button("Play together"))
            together_ = true;
        if (!match && photoMode() && button("Photo mode"))
            takePhotos(*parts->view(&*body, yaw, pitch, settings.view, float(width) / float(height))), menuHeld = true;
        if (!match && !progress.empty() && !titled() && button("Saved games")) {
            saved(); // Opening the menu saved this one.
            openGames();
        }
        if (!match && !progress.empty() && !titled() && button("New game"))
            asking = true;
        if (!match && this->title && !titled() && button("Main menu"))
            toTitle();
        if (game.mods && !match && button("Mods")) {
            modding = true, problem.clear(), modsKnown.clear();
            const auto own = fs::absolute(controls).parent_path();
            for (auto& m : mods.mods)
                try {
                    modsKnown.emplace_back(readMod(own / "Mods" / m.file), "");
                } catch (const std::exception& e) {
                    modsKnown.emplace_back(Mod{}, e.what());
                }
        }
        if (button("Quit"))
            quit = true;
        for (auto& words : {notSaved, ended})
            tell(words);
        if (!game.mods)
            for (auto& note : notes)
                tell(note);
        if (!game.version.empty())
            ui::TextDisabled("%s %s", said("Version").c_str(), game.version.c_str());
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
        if (failed || quit || host::processEvents(width, height, flags, &pointer))
            return false;
        if (std::exchange(again, false)) {
            begin({}, std::exchange(beginIn, first));
            saveProgress();
        }
        if (int n = std::exchange(another, 0))
            playSlot(n);
        if (int n = std::exchange(fromHand, 0))
            playByHand(n);
        timer.frame();
        float dt = posesAt || filming ? 1 / 60.f : std::min(.1f, float(timer.delta()));
        if (!posesAt && !filming && host::fixedStep() <= 0)
            dt = float(evenTime.filter(dt));
        const auto began = std::chrono::steady_clock::now();
        const size_t waits = gpu->poll();
        loading &= waits > 0 || brandTime < brandLeast, toLoad = std::max(toLoad, waits);
        const bool ready = !loading;
        const bool starts = brandTime < brandLeast; // The game's own loading screen comes after it.
        brandTime += float(timer.delta()); // Not dt: that is at most a tenth of a second, and frames are slow while files load.
        if (match)
            followMatch();
        if (test && ready) { // Forward from the start, then the menu, a new key for Forward, on with that key, a new game, the settings, and another saved game and back.
            host::setKey(host::Key::KeyW, 0, frame >= 30 && frame < 90);
            host::setKey(host::Key::Esc, 0, frame == 150 || frame == 230 || frame == 350 || frame == 430 || frame == 620 || frame == 710 || frame == 770 || frame == 900);
            host::setKey(host::Key::KeyI, 0, frame == 210 || (frame >= 240 && frame < 350) || (frame >= 402 && frame < 425) || (frame >= 540 && frame < 600) || (frame >= 780 && frame < 870));
            pointer.buttons[host::MouseButton::Left] = false;
            for (auto [at, name] : {std::pair{170, "Controls"}, {190, "Forward"}, {220, "Close controls"}, {360, "New game"}, {372, "Begin again"}, {440, "Settings"}, {446, "Sound"}, {456, "Sync"}, {466, "Graphics"}, {477, "API"}, {488, "Music"}, {493, "Close settings"}, {500, "Saved games"}, {512, "Saved game 2"}, {630, "Saved games"}, {642, "Saved game 1"}, {720, "Saved games"}, {730, "Save this place"}, {910, "Saved games"}, {920, "Save 1"}})
                if (frame >= at && frame < at + 5 && where.contains(name)) {
                    pointer.x = int32_t(where[name].x), pointer.y = int32_t(where[name].y);
                    pointer.buttons[host::MouseButton::Left] = frame == at + 2 || frame == at + 3;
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
            using K = host::Key;
            const std::pair<const char*, K::Enum> keys[]{{"Tab", K::Tab}, {"Up", K::Up}, {"Down", K::Down}, {"Left", K::Left}, {"Right", K::Right}, {"Enter", K::Return}, {"Esc", K::Esc}, {"E", K::KeyE}, {"R", K::KeyR}, {"F2", K::F2}, {"F8", K::F8},
                {"PadA", K::GamepadA}, {"PadB", K::GamepadB}, {"PadX", K::GamepadX}, {"PadY", K::GamepadY}, {"PadShoulderL", K::GamepadShoulderL}, {"PadUp", K::GamepadUp}, {"PadDown", K::GamepadDown},
                {"PadLeft", K::GamepadLeft}, {"PadRight", K::GamepadRight}, {"PadBack", K::GamepadBack}, {"PadStart", K::GamepadStart}};
            for (auto [name, key] : keys)
                host::setKey(key, 0, frame >= 30 && at < int(presses.size()) && part < 5 && presses[at] == name);
            pointer.buttons[host::MouseButton::Left] = false;
            float x = 0, y = 0;
            if (frame < 30 || at >= int(presses.size()) || sscanf(presses[at].c_str(), "stick:%f,%f", &x, &y) != 2)
                x = y = 0;
            host::setPadAxis(0, host::GamepadAxis::LeftX, int(x * 32767)), host::setPadAxis(0, host::GamepadAxis::LeftY, int(y * -32767));
            if (frame >= 30 && at < int(presses.size()) && sscanf(presses[at].c_str(), "%f,%f", &x, &y) == 2)
                pointer.x = int32_t(x * width), pointer.y = int32_t(y * height), pointer.buttons[host::MouseButton::Left] = part >= 3 && part < 8;
        }
        frame += ready;
        const auto others = partnersOf(level);
        readEntryInput(actions, &pointer, others && !match ? [&] { together = pads.poll(others, level.plane != Plane::None, &actions); } : std::function<void()>{});
        if (ready && !paused)
            for (auto* a : {"run", "aim", "crouch"})
                latched[a] ^= actions.pressed(a);
        if (parts)
            parts->letters(settings.text);
        if (parts && others && !match)
            parts->partners(automated || !focused || paused ? Partners{} : together);
        bool front = GetForegroundWindow() == HWND(host::window());
        if (std::exchange(focused, front) && !front && !test && !automated)
            paused = true;
        bool screenClosed = false;
        const int32_t wheel = pointer.wheel - std::exchange(lastWheel, pointer.wheel);
        if (ready && !paused) {
            auto edge = [&](const char* name, float& before) {
                const float now = actions.value(name) > .5f ? 1.f : actions.value(name) < -.5f ? -1.f : 0.f;
                return now != std::exchange(before, now) ? int(now) : 0;
            };
            ScreenInput in{float(pointer.x), float(pointer.y), pointer.buttons[host::MouseButton::Left] != 0};
            in.wheel = float(wheel);
            in.along = -edge("ahead", along), in.across = edge("side", across);
            while (auto* letter = host::nextLetter())
                in.typed.append(reinterpret_cast<const char*>(letter), strnlen(reinterpret_cast<const char*>(letter), 4));
            const bool typing = screens.typing();
            std::erase_if(in.typed, [](char c) { return (uint8_t(c) < 32 && c != '\b' && c != '\r') || c == Control::Delete; }); // What Windows sends for keys with Ctrl.
            if (typing) {
                for (auto [key, sign] : {std::pair{ImGuiKey_LeftArrow, Control::Left}, {ImGuiKey_RightArrow, Control::Right}, {ImGuiKey_Home, Control::Home}, {ImGuiKey_End, Control::End}, {ImGuiKey_Delete, Control::Delete}})
                    if (ui::IsKeyPressed(key))
                        in.typed += char(sign);
                if (ui::GetIO().KeyCtrl && ui::IsKeyPressed(ImGuiKey_V)) {
                    auto text = host::copiedText();
                    std::erase_if(text, [](char c) { return uint8_t(c) < 32 || c == Control::Delete; });
                    size_t end = std::min<size_t>(text.size(), 200); // More does not go over the network at once.
                    while (end < text.size() && (text[end] & 0xc0) == 0x80)
                        end--;
                    in.typed += text.substr(0, end);
                }
            }
            if (typing)
                in.along = in.across = 0; // W, A, S and D are letters.
            in.accept = typing ? in.typed.find('\r') != std::string::npos : actions.pressed("accept"), in.back = actions.pressed("back"), in.screen = actions.pressed("screen");
            screenClosed = in.back && screens.closes(); // This press of Esc is for the screen.
            auto controlList = parts->controls();
            std::optional<ScreenTouches> before;
            if (match)
                before.emplace(controlList);
            shapes = controlList.empty() ? (screens = {}, std::vector<ScreenShape>{})
                                         : screens.frame(controlList, [&](size_t i) { return level.objects[i].parent; }, parts->kept(), in, float(width), float(height));
            if (before)
                for (auto& t : before->take(in.typed))
                    touches.push_back(std::move(t)), touchedAt = seconds();
        }
        bool covered = false;
        const float loaded = toLoad ? 1 - float(waits) / float(toLoad) : 1;
        if (!ready && !paused) {
            const auto parent = [&](size_t i) { return level.objects[i].parent; };
            const auto list = loadingScreen(parts->controls(), parent);
            auto numbers = parts->kept();
            numbers["loading"] = loaded;
            covered = !list.empty();
            screens = {};
            shapes = covered ? screens.frame(list, parent, numbers, {}, float(width), float(height)) : std::vector<ScreenShape>{};
            screens = {};
        }
        if (!rebind() && actions.pressed("menu") && !screenClosed && roundAt < 0)
            photo ? photo.reset() : void(paused = !paused), choosing = setting = asking = together_ = modding = false, beginIn = first, finder.reset(), closeGames();
        if ((paused && !std::exchange(wasPaused, paused)) || unsaved > 60)
            saveProgress();
        if (saving.valid() && saving.wait_for(std::chrono::seconds(0)) == std::future_status::ready)
            saved();
        wasPaused = paused;
        if (bool lock = focused && !flatly && (!paused || photo) && !test && !screens.menu() && !(parts->cursorShows() && !photo); lock != locked)
            host::lockMouse(locked = lock);
        auto turn = mouse.moved();
        keepPhoto();
        if (photo && !menuHeld)
            photoFrame(dt, turn, float(wheel), actions.pressed("attack") || actions.pressed("accept"), actions.pressed("use"));
        menuHeld = photo && pointer.buttons[host::MouseButton::Left] && menuHeld;
        clickTaken = pointer.buttons[host::MouseButton::Left] && (clickTaken || paused || screens.menu()); // The click that closes a menu is not for the world.
        if (ready && (!paused || match) && !joining) {
            if (!parts->film() && !screens.menu() && !paused) {
                if (locked && !automated) // A test must not feel the real mouse.
                    yaw += turn.x * .0022f * settings.mouse, pitch -= turn.y * .0022f * settings.mouse;
                yaw += actions.value("turn") * 2.6f * dt, pitch += actions.value("tilt") * 2 * dt;
            }
            pitch = std::clamp(pitch, -1.45f, 1.45f);
            jump |= !paused && actions.pressed("jump");
            if (match) {
                size_t steps = 0;
                clock.advance(dt * (match->hosts() ? parts->slowed() : 1), [&] { steps++; });
                matchSteps(steps);
            } else if (film)
                followFilm(partAspect(&*parts, float(width) / height));
            else {
                parts->point({});
                if (parts->cursorShows() && !paused && !screens.menu() && !parts->film() && width && height) {
                    const float aspect = partAspect(&*parts, float(width) / height);
                    auto at = pointAt(*parts->view(&*body, yaw, pitch, settings.view, aspect), 2.f * pointer.x / width - 1, 1 - 2.f * pointer.y / height, aspect);
                    at.held = pointer.buttons[host::MouseButton::Left] && !clickTaken;
                    parts->point(at);
                }
                clock.advance(dt * parts->slowed(), [&] { step(float(clock.step)); });
            }
            unsaved += dt;
            followSliders();
            if (!match && !film) { // A recording ends where the level does.
                courseFrame();
                follow();
                if (regions->update(body->feet()))
                    gpu->request(level, *jobs);
            }
            followAir();
        }
        vibrate(ready && !paused);
        if (!width || !height) { // Minimized.
            bgfx::frame();
            return true;
        }
        const float aspect = partAspect(&*parts, float(width) / height);
        const bool filmsNow = film && filmPictures;
        filmsNow ? void(places = take.poses) : physics->matrices(places);
        if (auto* run = parts->course(); run && !filmsNow)
            run->pose(level, places);
        guessAhead(dt);
        const auto guest = guestEye();
        const Camera camera = photo ? photoCamera() : guest ? *guest : filmsNow ? filmFrame.camera.value_or(take.eye) : *parts->view(&*body, yaw, pitch, settings.view, aspect);
        gpu->sprites(parts->pictures(places, camera, aspect));
        gpu->lamps(parts->lamps(places));
        gpu->push(parts->pushing(camera.eye));
        gpu->voxels(parts->voxels());
        gpu->meshes(parts->meshes());
        if (posesAt && frame == posesAt)
            writePoses("poses.txt", level, places);
        if (ready)
            sounds->update(*parts, places, camera, paused);
        const auto& motions = filmsNow ? take.motions : parts->motions();
        auto worn = animations->dress(*gpu, level, motions, parts->hidden(), parts->tints());
        if (const int now = filmsNow ? filmFrame.shot : parts->film() ? parts->film()->shot : -1; now != std::exchange(shotSeen, now))
            gpu->cut();
        drawn = renderAll(*gpu, photo ? nullptr : &*parts, level, places, camera, uint16_t(width), uint16_t(height), look());
        worn.undress(level);
        taken &= pointer.buttons[host::MouseButton::Left] != 0;
        auto forMenu = pointer;
        forMenu.buttons[host::MouseButton::Left] &= paused && !taken;
        forMenu.buttons[host::MouseButton::Right] = forMenu.buttons[host::MouseButton::Middle] = 0;
        host::uiBegin(forMenu, width, height);
        if (joining)
            ui::GetForegroundDrawList()->AddText({24, height - 40.f}, IM_COL32(255, 255, 255, 220), "Joining...");
        if (!photo && !(filmsNow && filmFrame.camera))
            drawInterface(*ui::GetBackgroundDrawList(), shapes, *gpu, 0, 0, settings.text);
        if (auto* run = parts->course(); run && !photo && !filming)
            drawCourse(ui::GetBackgroundDrawList(), *run, level,
                       {"TIME TRIAL", game.name, actions.label("reload"), actions.label("crouch"), actions.label("ahead", 1) + ", " + actions.label("side", -1) + ", " + actions.label("ahead", -1) + ", " + actions.label("side", 1), "", bests.contains(levelFile) ? bests.at(levelFile) : 0, paused},
                       length(flat(physics->velocity(run->player))), float(width), float(height), std::clamp(std::min(width / 1152.f, height / 648.f), .65f, 2.f) * settings.text);
        if (parts->film() && !photo)
            drawFilm(*ui::GetBackgroundDrawList(), *parts->film(), 0, 0, float(width), float(height), filming ? "" : "Skip: " + actions.label("jump", 1), settings.text * settings.captions, settings.plate);
        if (filmsNow)
            drawFilm(*ui::GetBackgroundDrawList(), filmFrame, 0, 0, float(width), float(height), "", settings.text * settings.captions, settings.plate);
        if (!ready && !joining && (!covered || starts)) {
            brandLeft = brandLeast > 0 ? markLeaves + coverLeaves : 0;
            const float files = std::pow(loaded, 8.f); // The small files, which are most of them, come first. The last ones take the time.
            brandShown = std::min(brandShown + .6f * dt, brandRead + (1 - brandRead) * (starts ? std::min(files, brandTime / brandLeast) : files));
            drawPoweredBy(*ui::GetBackgroundDrawList(), float(width), float(height), brandShown);
        } else if (ready && brandLeft > 0) {
            brandLeft -= dt, brandRead = brandShown = 0;
            drawPoweredBy(*ui::GetBackgroundDrawList(), float(width), float(height), 1, std::max(0.f, (brandLeft - coverLeaves) / markLeaves), std::clamp(brandLeft / coverLeaves, 0.f, 1.f));
        } else
            brandLeft = 0;
        if (photo)
            photoWords();
        else if (saveHere) // Without the menu in its picture.
            saveByHand();
        else if (paused)
            menu();
        speak(ready);
        const float spent = std::chrono::duration<float, std::milli>(std::chrono::steady_clock::now() - began).count();
        debug.draw(drawn, width, height, std::clamp(height / 1080.f, .65f, 2.f), spent, [&] {
            const auto at = body->feet();
            return std::vector{std::format("Objects in the level  {}   sectors loaded {}   waits {}", level.objects.size(), regions->loaded(), regions->waits()),
                               std::format("Place  {:.1f}  {:.1f}  {:.1f}   sounds {}   hour {:.1f}   rain {:.0f} %", at.x, at.y, at.z, sounds->playing(), air.hour, air.rain * 100)};
        });
        host::uiEnd();
        if (filming && ready && filmWaits)
            filming->sound(*sounds, 1, false);
        else if (filming && ready) {
            if (!std::exchange(filmed, true)) { // Not with flags: processEvents only looks at them when there is an event.
                bgfx::SwapChain same;
                same.nwh = host::window(), same.width = width, same.height = height, same.formatColor = bgfx::TextureFormat::RGBA8;
                bgfx::reset(BGFX_RESET_CAPTURE, &same);
            }
            filming->sound(*sounds, film ? std::max(filmSpeed, 0.f) : 1);
            placeFrame++;
            quit |= filming->done();
        }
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
        closeGames();
        motors.set({});
        if (!failed)
            saveProgress();
        saved();
        body.reset();
        regions.reset();
        sounds.reset();
        parts.reset();
        physics.reset();
        host::uiDestroy();
        gpu.reset();
        jobs.reset();
        bgfx::shutdown();
        return failed;
    }
};
int main(int argc, char** argv) { return host::run<Player>(argc, argv, "Player"); }
