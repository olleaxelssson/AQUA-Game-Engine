#include "common.h"
#include "bgfx_utils.h"
#include "entry/input.h"
#include "imgui/imgui.h"
#include "scene.h"
#include "sound.h"
#include <engine/log.hpp>
#include "../Runtime/host/entry_input.hpp"
using namespace slipline;
namespace ui = ImGui;
namespace {
const std::filesystem::path root = "../../.."; // The programs run from build/cmake/bgfx.
constexpr ImU32 cream = IM_COL32(246, 236, 214, 255), coral = IM_COL32(255, 96, 70, 255), teal = IM_COL32(52, 224, 190, 255),
                soft = IM_COL32(200, 205, 220, 255), panel = IM_COL32(13, 18, 36, 215), amber = IM_COL32(255, 190, 70, 255);
const char* medalNames[] = {"No medal", "Bronze", "Silver", "Gold", "Ace"};
const ImU32 medalColors[] = {IM_COL32(70, 78, 100, 255), IM_COL32(205, 127, 70, 255), IM_COL32(200, 210, 220, 255), IM_COL32(255, 205, 60, 255), IM_COL32(52, 224, 190, 255)};
struct Entry {
    std::string stem;
    Track track;
    Record ace;
    std::optional<Record> best;
};
} // namespace

class Slipline : public entry::AppI {
    enum class Mode { Menu, Race, Pause, Done };
    enum class Rival { Best, Ace, Off };
    std::optional<engine::Lighting> gpu;
    std::optional<engine::Jobs> jobs;
    std::optional<Sound> sound;
    Scenery scenery;
    engine::FixedClock<120> clock;
    FrameTime timer;
    entry::MouseState mouse{};
    uint32_t width = 0, height = 0, debug = 0, flags = BGFX_RESET_VSYNC;
    std::filesystem::path records = root / "Slipline/Records";
    std::vector<Entry> tracks;
    std::vector<std::string> problems; // Files that did not load.
    engine::Actions actions{R"(
        steer    D Right A:-1 Left:-1 PadLeftX
        gas      W Up PadTriggerR
        brake    Space S Down PadTriggerL
        choose   Down S Up:-1 W:-1 PadDown PadUp:-1 PadLeftY:-1
        enter    Enter PadA
        back     Esc PadB PadStart
        restart  R PadY
        next     N PadX
        ghost    G PadShoulderL
        camera   C PadShoulderR
        sound    M PadBack
    )"};
    int current = 0, countdown = 0, demo = -1, flash = 0;
    bool demoSaves = false, farCamera = false, respawnPressed = false, improved = false;
    Mode mode = Mode::Menu;
    Rival rival = Rival::Best;
    Run run, before, ghost, ghostBefore;
    const Record* chase = nullptr; // The ghost's record while it runs.
    Record chaseCopy;
    std::vector<Input> inputs;
    std::string message, splitText;
    ImU32 splitColor = cream;
    std::optional<double> previousBest;
    Vec3 eyeForward{0, 0, 1}, eyeUp{0, 1, 0};
    float fov = 62, spin = 0, ghostSpin = 0, menuAngle = 0;
    double seconds = 0;

  public:
    Slipline(const char* n, const char* d, const char* url) : AppI(n, d, url) {}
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
        for (int i = 1; i + 1 < argc; i++) {
            if (std::string(argv[i]) == "--demo") // The autopilot drives this track. For tests and screenshots.
                demo = std::atoi(argv[i + 1]);
            if (std::string(argv[i]) == "--records")
                records = argv[i + 1], demoSaves = true;
        }
        jobs.emplace();
        gpu.emplace(root / "Runtime/shaders");
        sound.emplace();
        for (int i = 1; i < argc; i++)
            sound->muted |= std::string(argv[i]) == "--screenshot"; // Captures are silent.
        imguiCreate();
        try {
            actions.load(root / "Slipline/Controls.txt");
        } catch (const std::exception& e) {
            engine::error("slipline", "{}", e.what());
            problems.push_back(e.what());
        }
        std::vector<std::filesystem::path> files;
        for (auto& e : std::filesystem::directory_iterator(root / "Slipline/Tracks"))
            if (e.path().extension() == ".track")
                files.push_back(e.path());
        std::sort(files.begin(), files.end());
        for (auto& file : files)
            try {
                Entry e{file.stem().string(), Track::load(file.string())};
                auto ace = aceRun(e.track);
                if (!ace)
                    throw std::runtime_error(e.track.name + ": the autopilot cannot reach the finish");
                e.ace = *ace;
                e.best = loadRecord(e.track, records / (e.stem + ".run"));
                tracks.push_back(std::move(e));
            } catch (const std::exception& e) {
                engine::error("slipline", "{}", e.what());
                problems.push_back(e.what());
            }
        if (!tracks.empty())
            choose(std::clamp(demo - 1, 0, int(tracks.size()) - 1));
        if (demo > 0 && !tracks.empty())
            restart();
        timer.reset();
    }
    void choose(int index) {
        current = index;
        scenery.build(tracks[current].track, *gpu, *jobs);
        run = before = begin(tracks[current].track);
        chase = nullptr;
        eyeForward = run.car.f, eyeUp = run.car.u;
    }
    void restart() {
        auto& t = tracks[current];
        run = before = ghost = ghostBefore = begin(t.track);
        inputs.clear();
        countdown = 180;
        splitText.clear();
        message.clear();
        flash = 0;
        respawnPressed = false;
        clock.remaining = 0;
        eyeForward = run.car.f, eyeUp = run.car.u;
        chaseCopy = rival == Rival::Best && t.best ? *t.best : t.ace;
        chase = rival == Rival::Off ? nullptr : &chaseCopy;
        mode = Mode::Race;
    }
    Input controls() {
        Input in;
        in.steer = int8_t(std::lround(actions.value("steer") * 100));
        in.gas = uint8_t(std::lround(std::max(0.f, actions.value("gas")) * 100));
        in.brake = actions.value("brake") > .24f;
        in.respawn = std::exchange(respawnPressed, false);
        return in;
    }
    void tick120() {
        before = run;
        ghostBefore = ghost;
        if (countdown > 0) {
            if (countdown % 60 == 0)
                sound->synth.beep(440);
            if (--countdown == 0)
                sound->synth.beep(880);
            return;
        }
        auto& t = tracks[current];
        if (run.finished) { // Roll out past the line.
            step(run, t.track, {0, 0, true});
        } else {
            Input in = demo > 0 ? autopilot(run, t.track) : controls();
            inputs.push_back(in);
            int passed = run.passed, respawns = run.respawns, impacts = run.impacts;
            step(run, t.track, in);
            if (run.impacts != impacts)
                sound->synth.hit();
            if (run.respawns != respawns)
                sound->synth.beep(300);
            if (run.passed != passed || run.finished)
                split(t);
        }
        if (chase && size_t(run.ticks) <= chase->inputs.size() && !ghost.finished && ghost.ticks < run.ticks)
            step(ghost, t.track, chase->inputs[ghost.ticks]);
        else if (chase && ghost.finished)
            step(ghost, t.track, {0, 0, true});
        if (flash > 0)
            flash--;
    }
    void split(Entry& t) {
        size_t n = run.splits.size() - 1;
        const Record& target = t.best ? *t.best : t.ace;
        double delta = run.time - target.splits.at(n);
        char text[64];
        std::snprintf(text, sizeof(text), "%s%.3f  %s", delta <= 0 ? "-" : "+", std::abs(delta), t.best ? "best" : "ace");
        splitText = text;
        splitColor = delta <= 0 ? teal : coral;
        flash = 300;
        sound->synth.beep(run.finished ? 990.f : 660.f);
        if (!run.finished)
            return;
        mode = Mode::Done;
        previousBest = t.best ? std::optional(t.best->time) : std::nullopt;
        improved = !previousBest || run.time < *previousBest;
        // Demo runs count only in a records folder given for a test.
        if (!improved || (demo > 0 && !demoSaves) || inputs.size() > 120 * 3600)
            return;
        t.best = Record{run.time, inputs, run.splits};
        try {
            saveRecord(*t.best, t.track, records / (t.stem + ".run"));
        } catch (const std::exception& e) {
            message = std::string("This time is kept until you quit. Saving failed: ") + e.what();
        }
    }
    void keys() {
        engine::readEntryInput(actions);
        bool enter = actions.pressed("enter"), back = actions.pressed("back"), again = actions.pressed("restart");
        if (actions.pressed("sound"))
            sound->muted = !sound->muted;
        if (actions.pressed("camera"))
            farCamera = !farCamera;
        if (tracks.empty())
            return;
        if (actions.pressed("ghost")) {
            rival = Rival((int(rival) + 1) % 3);
            if (mode == Mode::Race)
                restart();
        }
        int count = int(tracks.size());
        if (mode == Mode::Menu) {
            if (actions.pressed("choose"))
                choose((current + (actions.value("choose") > 0 ? 1 : count - 1)) % count);
            if (enter)
                restart();
        } else if (back && mode == Mode::Race) {
            mode = Mode::Pause;
        } else if (back) {
            menu();
        } else if (again) {
            restart();
        } else if (mode == Mode::Done && actions.pressed("next")) {
            choose((current + 1) % count);
            restart();
        } else if (enter && mode == Mode::Pause) {
            mode = Mode::Race;
        } else if (enter && mode == Mode::Done) {
            restart();
        } else if (enter && countdown == 0) {
            respawnPressed = true;
        }
    }
    void menu() {
        mode = Mode::Menu;
        choose(current);
    }
    engine::Camera camera(float dt, float t) {
        engine::Camera cam;
        cam.nearPlane = .25f;
        cam.farPlane = 6000;
        if (mode == Mode::Menu) {
            menuAngle += dt * .06f;
            float r = scenery.radius * 1.15f + 60;
            cam.eye = scenery.center + Vec3{std::cos(menuAngle) * r, scenery.radius * .55f + 40, std::sin(menuAngle) * r};
            // Aim to the left of the track so that it clears the list.
            Vec3 ahead = unit(scenery.center - cam.eye);
            cam.target = scenery.center - unit(cross({0, 1, 0}, ahead)) * (scenery.radius * .45f);
            cam.fov = 50;
            return cam;
        }
        const Car &a = before.car, &b = run.car;
        bool moved = length(b.p - a.p) > 5;
        Vec3 p = moved ? b.p : mix(a.p, b.p, t);
        Vec3 forward = b.grounded ? unit(b.f + unit(b.v, b.f) * (b.speed() > 8 && dot(b.v, b.f) > 0 ? .6f : 0.f)) : unit(b.v, b.f);
        float follow = moved ? 1 : 1 - std::exp(-dt * (b.grounded ? 9.f : 3.5f));
        eyeForward = unit(mix(eyeForward, forward, follow), forward);
        eyeUp = unit(mix(eyeUp, b.u, moved ? 1 : 1 - std::exp(-dt * 8)), b.u);
        Vec3 up = unit(eyeUp - eyeForward * dot(eyeUp, eyeForward));
        float target = 60 + std::min(24.f, b.speed() * .2f) + (b.boost ? 7 : 0);
        fov += (target - fov) * (1 - std::exp(-dt * 4));
        float back = farCamera ? 9.5f : 6.3f, high = farCamera ? 3.4f : 2.25f;
        cam.eye = p - eyeForward * back + up * high;
        cam.eye.y = std::max(cam.eye.y, scenery.sea + 1.2f);
        cam.target = p + eyeForward * 8 + up * 1.1f;
        cam.up = up;
        cam.fov = fov;
        return cam;
    }

    // Drawing helpers. Positions are in a 720-line layout, scaled to the window.
    float k = 1;
    ImDrawList* draw = nullptr;
    ImVec2 measureText(const char* s, float size) { return ui::GetFont()->CalcTextSizeA(size * k, 1e9f, 0, s); }
    void text(float x, float y, float size, ImU32 color, const char* s, float align = 0) {
        ImVec2 at{x * k - measureText(s, size).x * align, y * k};
        draw->AddText(ui::GetFont(), size * k, {at.x + k, at.y + 1.5f * k}, IM_COL32(6, 9, 20, 170), s);
        draw->AddText(ui::GetFont(), size * k, at, color, s);
    }
    void plate(float x, float y, float w, float h, ImU32 color = panel) {
        draw->AddRectFilled({x * k, y * k}, {(x + w) * k, (y + h) * k}, color, 5 * k);
    }
    void badge(float x, float y, float r, Medal m) {
        draw->AddCircleFilled({x * k, y * k}, r * k, medalColors[int(m)], 28);
        if (m != Medal::None)
            draw->AddCircle({x * k, y * k}, r * .68f * k, IM_COL32(10, 14, 28, 140), 28, 1.5f * k);
    }
    std::string named(const std::string& label, const char* action) { return label + "  (" + actions.label(action) + ")"; }
    bool button(const char* id, float x, float y, float w, float h, const char* label, bool strong = false) {
        ui::SetCursorScreenPos({x * k, y * k});
        bool hit = ui::InvisibleButton(id, {w * k, h * k});
        plate(x, y, w, h, strong ? (ui::IsItemHovered() ? IM_COL32(255, 122, 96, 255) : IM_COL32(222, 68, 46, 255))
                                 : (ui::IsItemHovered() ? IM_COL32(60, 74, 118, 240) : IM_COL32(34, 43, 74, 235)));
        text(x + w / 2, y + h / 2 - 9, 17, cream, label, .5f);
        return hit;
    }
    void menuScreen(float w) {
        plate(36, 36, 440, 648);
        text(62, 56, 46, cream, "SLIPLINE");
        text(64, 106, 16, soft, "Time attack above the sea");
        for (int i = 0; i < int(tracks.size()) && i < 8; i++) { // shortcut: eight tracks fit. Add scrolling for more.
            auto& t = tracks[i];
            float y = 142 + i * 58.f;
            ui::SetCursorScreenPos({52 * k, y * k});
            ui::PushID(i);
            bool hit = ui::InvisibleButton("track", {408 * k, 52 * k}), hover = ui::IsItemHovered();
            ui::PopID();
            plate(52, y, 408, 52, i == current ? IM_COL32(222, 68, 46, 235) : hover ? IM_COL32(60, 74, 118, 200) : IM_COL32(30, 38, 66, 190));
            badge(78, y + 26, 11, t.best ? medal(t.best->time, t.ace.time) : Medal::None);
            text(102, y + 7, 20, cream, t.track.name.c_str());
            char info[64];
            std::snprintf(info, sizeof(info), "%.1f km   %d checkpoints", t.track.samples.back().s / 1000, int(t.track.gates.size()) - 1);
            text(102, y + 30, 14, i == current ? cream : soft, info);
            text(446, y + 15, 20, cream, t.best ? clockText(t.best->time).c_str() : "-:--.---", 1);
            if (hit && i == current)
                return restart();
            if (hit)
                return choose(i);
        }
        if (!tracks.empty()) {
            auto& t = tracks[current];
            for (int m = 1; m <= 4; m++) {
                float x = 64 + (m - 1) * 102.f;
                badge(x + 5, 458, 6, Medal(m));
                text(x + 17, 449, 15, soft, medalNames[m]);
                text(x, 469, 16, cream, clockText(medalTime(Medal(m), t.ace.time)).c_str());
            }
            if (button("drive", 52, 502, 408, 46, "Drive", true))
                return restart();
        } else
            text(64, 150, 18, coral, "No tracks found in Slipline/Tracks");
        auto both = [&](const char* a) {
            auto less = actions.label(a, -1), more = actions.label(a);
            return less == more ? more : less + ", " + more;
        };
        auto key = [&](const char* a) { return actions.label(a); };
        text(64, 562, 15, soft, (both("choose") + "  choose     " + key("enter") + "  drive     Ctrl+Q  quit").c_str());
        text(64, 584, 15, soft, (both("steer") + "  steer     " + key("gas") + "  gas     " + key("brake") + "  brake and drift").c_str());
        text(64, 606, 15, soft, (key("enter") + "  checkpoint     " + key("restart") + "  restart     " + key("back") + "  pause").c_str());
        text(64, 628, 15, soft, (key("ghost") + "  ghost     " + key("camera") + "  camera     " + key("sound") + "  sound").c_str());
        if (!problems.empty())
            text(64, 654, 13, coral, (std::to_string(problems.size()) + " file did not load: " + problems[0]).c_str());
        text(w - 24, 690, 13, soft, bgfx::getRendererName(bgfx::getRendererType()), 1);
    }
    void raceScreen(float w) {
        auto& t = tracks[current];
        char line[64];
        plate(w / 2 - 110, 632, 220, 60);
        text(w / 2, 638, 42, cream, clockText(run.time).c_str(), .5f);
        plate(w - 196, 604, 168, 88);
        std::snprintf(line, sizeof(line), "%.0f", run.car.speed() * 3.6f);
        text(w - 92, 606, 54, run.car.boost ? amber : cream, line, 1);
        text(w - 84, 634, 18, soft, "km/h");
        float fill = std::min(1.f, run.car.speed() / 95);
        plate(w - 184, 672, 144, 8, IM_COL32(50, 60, 92, 255));
        plate(w - 184, 672, 144 * fill, 8, run.car.boost ? amber : coral);
        plate(28, 28, 236, 86);
        text(42, 36, 22, cream, t.track.name.c_str());
        std::snprintf(line, sizeof(line), "Checkpoint %d / %d", run.passed, int(t.track.gates.size()) - 1);
        text(42, 63, 15, soft, line);
        Medal next = t.best ? Medal(std::min(4, int(medal(t.best->time, t.ace.time)) + 1)) : Medal::Bronze;
        badge(49, 97, 6, next);
        text(62, 88, 15, soft, (std::string(medalNames[int(next)]) + "  " + clockText(medalTime(next, t.ace.time))).c_str());
        text(w - 28, 30, 15, soft, (std::string("Ghost: ") + (rival == Rival::Off ? "off" : rival == Rival::Best && t.best ? "your best" : "ace")).c_str(), 1);
        if (countdown > 0) {
            std::snprintf(line, sizeof(line), "%d", (countdown + 59) / 60);
            text(w / 2, 200, 110, cream, line, .5f);
        } else if (run.ticks < 80 && !run.finished)
            text(w / 2, 200, 110, teal, "GO", .5f);
        if (flash && mode != Mode::Done) {
            plate(w / 2 - 110, 150, 220, 74);
            text(w / 2, 155, 28, cream, clockText(run.splits.back()).c_str(), .5f);
            text(w / 2, 190, 22, splitColor, splitText.c_str(), .5f);
        }
        if (mode == Mode::Pause) {
            draw->AddRectFilled({0, 0}, {w * k, 720 * k}, IM_COL32(8, 11, 24, 130));
            plate(w / 2 - 150, 220, 300, 262);
            text(w / 2, 234, 34, cream, "Paused", .5f);
            if (button("resume", w / 2 - 126, 290, 252, 44, named("Resume", "enter").c_str(), true))
                mode = Mode::Race;
            if (button("again", w / 2 - 126, 346, 252, 44, named("Restart", "restart").c_str()))
                return restart();
            if (button("menu", w / 2 - 126, 402, 252, 44, named("Track list", "back").c_str()))
                return menu();
        }
        if (mode == Mode::Done) {
            Medal m = medal(run.time, t.ace.time);
            plate(w / 2 - 230, 150, 460, 326);
            badge(w / 2 - 168, 222, 34, m);
            text(w / 2 - 112, 172, 20, soft, m == Medal::None ? "Finished" : (std::string(medalNames[int(m)]) + " medal").c_str());
            text(w / 2 - 112, 194, 54, cream, clockText(run.time).c_str());
            if (improved && previousBest)
                std::snprintf(line, sizeof(line), "New best, %.3f s faster", *previousBest - run.time);
            else if (improved)
                std::snprintf(line, sizeof(line), "First time on this track");
            else
                std::snprintf(line, sizeof(line), "%.3f s behind your best", run.time - *previousBest);
            text(w / 2 - 112, 254, 18, improved ? teal : coral, line);
            if (m != Medal::Ace) {
                Medal up = Medal(int(m) + 1);
                std::snprintf(line, sizeof(line), "%s needs %.3f s less", medalNames[int(up)], run.time - medalTime(up, t.ace.time));
                text(w / 2, 294, 17, soft, line, .5f);
            } else
                text(w / 2, 294, 17, teal, "Ace time reached", .5f);
            if (run.respawns) {
                std::snprintf(line, sizeof(line), "Respawns: %d", run.respawns);
                text(w / 2, 320, 15, soft, line, .5f);
            }
            if (button("again", w / 2 - 206, 356, 130, 44, named("Again", "restart").c_str(), true))
                return restart();
            if (button("next", w / 2 - 65, 356, 130, 44, named("Next", "next").c_str())) {
                choose((current + 1) % int(tracks.size()));
                return restart();
            }
            if (button("menu", w / 2 + 76, 356, 130, 44, named("Tracks", "back").c_str()))
                return menu();
            if (!message.empty())
                text(w / 2, 420, 14, coral, message.c_str(), .5f);
        }
    }
    void hud() {
        k = height / 720.f;
        float w = std::max(width / k, 1.f);
        ui::SetNextWindowPos({0, 0});
        ui::SetNextWindowSize({float(width), float(height)});
        ui::PushStyleVar(ImGuiStyleVar_WindowPadding, {0, 0});
        ui::Begin("HUD", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoMove);
        draw = ui::GetWindowDrawList();
        if (mode == Mode::Menu)
            menuScreen(w);
        else
            raceScreen(w);
        ui::End();
        ui::PopStyleVar();
    }
    bool update() override {
        if (entry::processEvents(width, height, debug, flags, &mouse))
            return false;
        timer.frame();
        if (!width || !height) {
            bgfx::frame();
            return true;
        }
        float dt = std::min(.1f, bx::toSeconds<float>(timer.getDeltaTime()));
        keys();
        if (mode == Mode::Race || mode == Mode::Done)
            clock.advance(dt, [&] { tick120(); });
        gpu->poll();
        float t = float(clock.alpha());
        engine::Camera cam = camera(dt, t);
        if (!tracks.empty()) {
            if (mode != Mode::Pause) {
                spin += dot(run.car.v, run.car.f) * dt / .38f;
                ghostSpin += dot(ghost.car.v, ghost.car.f) * dt / .38f;
            }
            scenery.setCar(false, before.car, run.car, t, spin, true);
            // The ghost gets out of the way when it is on top of the player.
            bool apart = length(ghost.car.p - run.car.p) > 4.5f;
            scenery.setCar(true, ghostBefore.car, ghost.car, t, ghostSpin, chase && mode != Mode::Menu && apart);
        }
        engine::PostSettings post;
        post.bloom = .08f;
        post.ssao = false; // Its half-size depth shows stripes on the sea and rocks at these distances.
        gpu->render(scenery.level, scenery.poses, cam, uint16_t(width), uint16_t(height), post);
        imguiBeginFrame(mouse.m_mx, mouse.m_my, mouse.m_buttons[entry::MouseButton::Left] ? IMGUI_MBUT_LEFT : 0, mouse.m_mz,
                        uint16_t(width), uint16_t(height));
        hud();
        imguiEndFrame();
        const Car& c = run.car;
        bool racing = mode == Mode::Race || mode == Mode::Done;
        bool gas = demo > 0 || actions.value("gas") > .1f;
        sound->update({c.speed(), gas && !run.finished ? 1.f : 0.f, c.grounded ? std::min(1.f, std::abs(c.side) / 8) : 0.f, !c.grounded, c.boost > 0}, !racing);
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
ENTRY_IMPLEMENT_MAIN(Slipline, "Slipline", "Time attack above the sea", "");
