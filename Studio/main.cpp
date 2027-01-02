#include "../Runtime/host/ui.hpp"
#include <dear-imgui/imgui_internal.h> // DockBuilder
#include <charconv>
#include <variant>
#include <format>
#include <engine/vertexpaint.hpp>
#include <engine/edgedecals.hpp>
#include <engine/bevel.hpp>
#include <engine/fracture.hpp>
#include <engine/cover.hpp>
#include <engine/studio.hpp>
#include <engine/channelpack.hpp>
#include <engine/component.hpp>
#include <engine/flat.hpp>
#include <engine/shading.hpp>
#include <engine/addon.hpp>
#include <engine/tool.hpp>
#include <engine/recorder.hpp>
#include <engine/states.hpp>
#include <engine/story.hpp>
#include <engine/words.hpp>
#include <engine/navigation.hpp>
#include <engine/brain.hpp>
#include <engine/simulation.hpp>
#include <engine/log.hpp>
#include <engine/math.hpp>
#include <engine/sequence.hpp>
#include <engine/typed.hpp>
#include <engine/take.hpp>
#include <engine/lesson.hpp>
#include <engine/keyframes.hpp>
#include <engine/make.hpp>
#include <engine/package.hpp>
#include <engine/explore.hpp>
#include <engine/playtest.hpp>
#include <engine/surface.hpp>
#include <engine/bounce.hpp>
#include <engine/handshape.hpp>
#include <engine/voxels.hpp>
#include <engine/animation.hpp>
#include <engine/world.hpp>
#include <bimg/bimg.h>
#include <bx/file.h>
#include <bx/math.h>
#include <windows.h>
#include <commdlg.h>
#include <shellapi.h>
#include <psapi.h>
#include <shlobj.h>
#include <algorithm>
#include <array>
#include <future>
#include <map>
#include <numeric>
#include <set>
#include <cctype>
#include <functional>
#include <optional>
#include <cmath>
#include <fstream>
#include "../Runtime/host/course_hud.hpp"
#include "../Runtime/host/film.hpp"
#include "../Runtime/host/fonts.hpp"
#include "../Runtime/host/interface.hpp"
#include "../Runtime/host/partner.hpp"
#include "../Runtime/host/poses.hpp"
#include "../Runtime/host/rumble.hpp"
#include "check.hpp"
#include "icons.hpp"
#include "flux.hpp"
#include "launch.hpp"
#include "editors.hpp"
#include "highland/scene.h"

using namespace engine;
struct Message : std::string { // What the status bar says. told: how many there were, so that the same words count again.
    using std::string::string;
    int told = 0;
    template <class T> Message& operator=(T&& text) {
        assign(std::forward<T>(text)), told++;
        return *this;
    }
};
template <> struct std::formatter<Message> : std::formatter<std::string> {};
namespace ui = ImGui;
namespace fs = std::filesystem;
#include "campaign.hpp"
#include "shooter.hpp"
namespace {
Level starter() { return starterLevel("Runtime/assets"); }
std::string pickFile(const char* filter, bool save = false, const char* defaultExtension = "level") {
    char file[4096]{};
    OPENFILENAMEA dialog{};
    dialog.lStructSize = sizeof(dialog);
    dialog.lpstrFilter = filter;
    dialog.lpstrFile = file;
    dialog.nMaxFile = sizeof(file);
    dialog.lpstrDefExt = save ? defaultExtension : nullptr;
    dialog.Flags =
        OFN_NOCHANGEDIR | OFN_EXPLORER | OFN_PATHMUSTEXIST | (save ? OFN_OVERWRITEPROMPT : OFN_FILEMUSTEXIST);
    if (save ? GetSaveFileNameA(&dialog) : GetOpenFileNameA(&dialog))
        return file;
    return {};
}
const char* levels = "Engine scene\0*.level\0";
const char* materials = "Material\0*.material\0";
const char* physicsFiles = "Physics material\0*.physics\0";
const char* prefabs = "Prefab\0*.prefab\0";
const char* models = "Models (OBJ, STL, glTF, GLB, FBX) and maps of Tiled and TrenchBroom\0*.obj;*.stl;*.gltf;*.glb;*.fbx;*.tmx;*.map\0";
const char* images = "Texture\0*.png;*.jpg;*.jpeg;*.bmp;*.tga;*.ppm\0";
const char* soundFiles = "Sound\0*.wav;*.ogg;*.mp3;*.m4a;*.flac\0";
const char* environments = "Equirectangular environment\0*.hdr;*.png;*.jpg;*.jpeg;*.bmp;*.tga;*.ppm\0";
std::string extension(const std::string& path) {
    auto e = fs::path(path).extension().string();
    std::transform(e.begin(), e.end(), e.begin(), [](unsigned char c) { return char(std::tolower(c)); });
    return e;
}
// Read before the window opens, so that a game's .aqua file does not show the editor first.
const std::vector<std::string> arguments = [] {
    try {
        return launch::arguments(__argc, __argv);
    } catch (const std::exception& e) {
        bool automated = std::any_of(__argv, __argv + __argc, [](auto a) { return !std::strcmp(a, "--screenshot"); });
        if (!automated)
            MessageBoxA(nullptr, e.what(), "AQUA cannot open this file", MB_OK | MB_ICONERROR);
        ExitProcess(1);
    }
}();
// After all other globals of the program, and before its window.
#pragma section(".CRT$XCZ", read)
extern "C" __declspec(allocate(".CRT$XCZ")) void(__cdecl* const checkPlayFirst)() = launch::alone;
#pragma comment(linker, "/include:checkPlayFirst")
struct Studio : host::App {

    // The engine's own files (shaders, sample assets, layout, logs) stay where Studio started. A project
    // becomes the working folder, so Content and level paths are the project's.
    const fs::path engineRoot = [] {
        if (!fs::exists("Runtime/shaders")) { // Started from another folder: use the program's own.
            fs::current_path(launch::program().parent_path());
        }
        return fs::current_path();
    }();
    std::string layoutFile = (engineRoot / "Studio.layout.ini").string();
    fs::path recentFile = engineRoot / "Studio.projects";
    bool hub = false, fromHub = false; // fromHub: closing the window closes the project and shows the hub again.
    bool closing = false, leaving = false; // The project, or AQUA. They stay true until nothing is left to ask, see settleWork.
    std::vector<RecentProject> recent;
    std::optional<Project> project;
    std::string hubMessage;
    char projectName[65] = "My Project", projectLocation[1024] = "";
    int starterTemplate = 1, flatTemplate = 1;
    int projectKind = 0; // 3D, 2D, or from a template of the person.
    uint32_t width = 0, height = 0, debug = 0, resetFlags = 0;
    float skyHaze = 3;
    std::vector<std::string> dropped; // Files from Explorer, in this frame.
    host::MouseState mouse{};
    uint64_t revision = 0, savedRevision = 0, autosavedRevision = 0;
    size_t failures = 0;
    bool snap = false, resetLayout = false;
    char search[96] = "";
    std::vector<fs::path> found; // The files of the last search, for foundFor (folder and query), until foundUntil.
    std::string foundFor;
    double foundUntil = 0;
    std::string renaming; // Asset path whose Rename box is open.
    std::string deleting; // Asset path whose Delete box is open.
    std::future<std::vector<fs::path>> users; // Saved files that use it, found on a worker.
    std::vector<fs::path> knownUsers;
    char newName[256] = "";
    int contentShown = 0; // Files listed in Content last frame, for the UI test.
    // The files that a picture in Content shows, with their times when it was made. Content makes it again after a change.
    struct Sources {
        std::map<std::string, fs::file_time_type> files;
        double checkAt = 0;
        static fs::file_time_type time(const std::string& file) {
            std::error_code ec;
            auto t = fs::last_write_time(file, ec);
            return ec ? fs::file_time_type{} : t; // A missing file has a time of its own, so its return is a change too.
        }
        bool changed() { // Looks at most once a second.
            if (ui::GetTime() < checkAt)
                return false;
            checkAt = ui::GetTime() + 1;
            return std::any_of(files.begin(), files.end(), [](auto& f) { return time(f.first) != f.second; });
        }
    };
    struct Thumb {
        Sources sources;
        int seen = 0; // The frame that drew it last.
        std::future<Image> job;
        bgfx::TextureHandle texture = BGFX_INVALID_HANDLE;
    };
    std::map<std::string, Thumb> thumbs;
    // Rendered previews for models, prefabs and materials. A separate Lighting keeps preview assets from
    // evicting the open level's. One preview loads and renders at a time.
    struct PreviewScene {
        Level level;
        Camera camera;
        std::map<std::string, fs::file_time_type> files;
    };
    struct Preview {
        Sources sources;
        int seen = 0;
        std::future<PreviewScene> job;
        bgfx::FrameBufferHandle target = BGFX_INVALID_HANDLE;
        bool wide = false;     // Of a level, for the hub.
        const char* kind = ""; // Of that level: 2D or 3D.
    };
    std::map<std::string, Preview> previews;
    void dropPictures() { // Those that were not on the screen for a while, when there are many.
        auto old = [&](auto& all, auto handle) {
            if (all.size() > 500)
                std::erase_if(all, [&](auto& entry) {
                    auto& [path, picture] = entry;
                    if (picture.seen + 300 > ui::GetFrameCount() || picture.job.valid() || path == previewing)
                        return false;
                    if (bgfx::isValid(picture.*handle))
                        bgfx::destroy(picture.*handle);
                    return true;
                });
        };
        old(thumbs, &Thumb::texture), old(previews, &Preview::target);
    }
    std::optional<Lighting> previewGpu;
    std::string previewing;
    PreviewScene previewScene;
    float vx = 0, vy = 0, vw = 1, vh = 1; // 3D viewport: the dock space's central area, in window pixels.
    bool snapGrid = false; // Moves end on the steps of the world, and not on steps from where the object was.
    float snapMove = .25f, snapAngle = 15, snapScale = .1f;
    fs::path browseDir = fs::absolute(fs::exists("Runtime/assets") ? "Runtime/assets" : ".");
    double autosaveTimer = 0, reloadTimer = 0;
    bool automated = false, showConsole = true, showProfiler = false;
    std::function<void()> pendingAction;
    std::string recovery;
    bool dirty() const { return revision != savedRevision; }
    // Scenes open in tabs. The active scene lives in Studio's own members (level, undo, file, selection,
    // camera); scenes[active] is only a placeholder until another tab is chosen.
    // An undo step that also wrote a file: Apply to prefab. Undo and redo write it again. Without a path: one of a tool, and `after` is its name.
    struct FileStep {
        size_t at; // Of the level before it, in the undo list.
        std::string path, before, after;
    };
    std::vector<FileStep> fileSteps;
    struct View { // Of the editor camera, kept under a number key.
        Vec3 target;
        float angle, elevation, distance;
        bool flat;
    };
    struct Scene {
        int id = 0;
        Level level;
        std::vector<Level> undo, redo;
        std::string file;
        int selected = 0;
        std::set<int> selection{0};
        uint64_t revision = 0, savedRevision = 0, autosavedRevision = 0;
        Camera camera;
        float angle = .32f, elevation = .38f, distance = 10;
        int plantLimit = int(Terrain::mostPlants);
        GrassSettings grass;
        std::vector<FileStep> fileSteps;
        std::array<std::optional<View>, 9> views;
        bool dirty() const { return revision != savedRevision; }
    };
    std::vector<Scene> scenes{Scene{}};
    int active = 0, nextSceneId = 1;
    // Frames left to force the active tab after code changed it. ImGui applies a tab selection one frame late,
    // so the old tab still reports itself selected for a frame.
    int selectTab = 0;
    // A name for a scene without a file: not of a file or an autosave on disk, and not of an open tab. replacing: the scene
    // takes the place of the active tab.
    std::string freeName(const std::string& stem, int number, bool replacing) const {
        for (;; number++) {
            auto name = stem + (number ? " " + std::to_string(number) : "") + ".level";
            bool taken = fs::exists(name) || fs::exists(name + ".autosave") || (!replacing && samePath(file, name));
            for (int i = 0; i < int(scenes.size()); i++)
                taken |= i != active && samePath(scenes[i].file, name);
            if (!taken)
                return name;
        }
    }
    static bool samePath(const fs::path& a, const fs::path& b) { return fs::absolute(a).lexically_normal() == fs::absolute(b).lexically_normal(); }
    std::string autosavePath() const { return file + ".autosave"; }
    // The autosave of a level that is about to open, when it is newer than the level. Empty: nothing to recover.
    std::string unsavedWork(const std::string& path) const {
        auto kept = path + ".autosave";
        if ((automated && !check.enabled) || !fs::exists(kept) || (fs::exists(path) && fs::last_write_time(kept) <= fs::last_write_time(path)))
            return {};
        info("studio", "Found unsaved changes in {}", kept);
        return kept;
    }
    // A scene that was lost before it had a name has only its autosave. Opens a tab for one of them, which asks to recover it.
    void offerLost() {
        if (!recovery.empty() || (automated && !check.enabled))
            return;
        std::error_code gone;
        std::set<std::string> lost;
        for (fs::directory_iterator it(".", gone), end; !gone && it != end; it.increment(gone))
            if (auto name = it->path().filename().string(); name.starts_with("Untitled") && name.ends_with(".level.autosave"))
                lost.insert(name.substr(0, name.size() - 9));
        for (auto& name : lost) {
            bool open = samePath(file, name);
            for (int i = 0; i < int(scenes.size()); i++)
                open |= i != active && samePath(scenes[size_t(i)].file, name);
            if (open || unsavedWork(name).empty())
                continue;
            addScene(newScene(), name, 0);
            recovery = name + ".autosave";
            return;
        }
    }
    void dropAutosave() const {
        std::error_code ignored;
        fs::remove(autosavePath(), ignored);
    }
    EditorCheck check;
    Jobs jobs;
    std::optional<Lighting> gpu;
    std::optional<Physics> sim;
    std::vector<Matrix> framePoses;
    FixedClock<> clock;
    host::FrameClock timer;
    Level level = starter(), before;
    std::vector<Level> undo, redo;
    std::string file = "Studio.level";
    Message message = "Ready";
    int selected = 2, tool = 0; // selected is the primary object: the Inspector and Focus use it.
    std::set<int> selection{2};  // Always holds selected. Clone, Delete and the gizmo act on all of it.
    bool dragging = false;
    Level dragStart;
    bool paused = false, scripted = false;
    PadRumble motors;
    Camera camera;
    float angle = .32f, elevation = .38f, distance = 10;
    Stats stats;
    void init(int, const char* const*, uint32_t w, uint32_t h) override {
        nameProfileThread("Main");
        std::vector<const char*> words;
        for (auto& a : arguments)
            words.push_back(a.c_str());
        const int argc = int(words.size());
        const char* const* argv = words.data();
        width = w;
        height = h;
        host::GraphicsArguments args(argc, argv);
        logToFile("Studio.log");
        reportCrashes("Crashes", "AQUA", std::ranges::none_of(arguments, [](auto& a) { return a == "--screenshot" || a == "--simulate" || a == "--ui-test"; }));
        info("studio", "Starting on {}", bgfx::getRendererName(bgfx::RendererType::Direct3D12));
        bgfx::Init init;
        init.type = bgfx::RendererType::Direct3D12;
        init.callback = &graphicsCallback(true);
        init.vendorId = args.vendor;
        init.swapChain.nwh = host::window();
        init.swapChain.width = w;
        init.swapChain.height = h;
        init.reset = resetFlags;
        if (!bgfx::init(init) || bgfx::getRendererType() != bgfx::RendererType::Direct3D12) {
            error("studio", "AQUA requires Direct3D 12.");
            std::abort();
        }
        host::uiCreate();
        addStrongFont();
        pictureFolder(engineRoot / "Cache");
        for (int i = 1; i < argc; i++) {
            std::string arg = argv[i];
            scripted |= arg == "--simulate";
            automated |= arg == "--screenshot" || arg == "--simulate" || arg == "--ui-test";
            arcade::muted = automated;
        }
        for (int i = 1; i < argc; i++)
            if (std::string(argv[i]) == "--ui-test" && fs::exists(".studio-test"))
                check.enabled = true;
        if (!automated)
            try {
                launch::keepLinked();
            } catch (const std::exception& e) {
                warn("studio", "{}", e.what());
            }
        // Users keep their panel layout. Automated runs always start from the default layout.
        ui::GetIO().IniFilename = automated ? nullptr : layoutFile.c_str();
        if (!automated && fs::exists(layoutFile) && oldLayout(readText(layoutFile))) // Kept beside the new one.
            fs::rename(layoutFile, layoutFile + ".old");
        loadPersonal();
        showNotices = showCube = !automated; // Tests compare pictures. A command turns them on.
        check.log = (engineRoot / "ui.log").string();
        if (auto icon = LoadIconW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(1))) // icons.rc
            for (WPARAM size : {ICON_BIG, ICON_SMALL})
                PostMessageW(HWND(init.swapChain.nwh), WM_SETICON, size, LPARAM(icon));
        attempt([&] { loadScripts(); });
        gpu.emplace(engineRoot / "Runtime/shaders");
        gpu->request(level, jobs);
        if (!scripted && fs::exists(file)) {
            try {
                auto next = Level::load(file);
                gpu->request(next, jobs);
                level = next;
                select(0);
            } catch (const std::exception& e) {
                message = e.what();
                error("studio", "Cannot open {}: {}", file, e.what());
                file = freeName("Recovered", 0, true);
            }
        }
        recovery = unsavedWork(file);
        recent = readRecent(recentFile);
        bool hubTest = false, autoPlay=false;
        std::string toOpen;
        for (int i = 1; i < argc; i++) {
            std::string arg = argv[i];
            hubTest |= arg == "--hub";
            autoPlay |= arg=="--play";
            check.fps |= check.enabled && arg=="--fps-check";
            check.course |= check.enabled && arg=="--course-check";
            check.campaign |= check.enabled && arg=="--campaign-check";
            check.recoveryTest |= check.enabled && arg=="--recovery-check";
            check.developer |= check.enabled && arg == "--developer-check";
            check.forest |= check.enabled && arg == "--forest-check";
            check.components |= check.enabled && arg == "--component-check";
            check.colliderCheck |= check.enabled && arg == "--collider-check";
            if (arg == "--clicks" && i + 1 < argc)
                for (std::istringstream list(argv[i + 1]); list.good();)
                    std::getline(list, check.steps.emplace_back(), '|');
            check.stopRecover |= arg == "--stop-recover";
            check.stopBig |= arg == "--stop-big";
            check.terrain |= check.enabled && arg == "--terrain-check";
            check.autosave |= check.enabled && arg == "--autosave-check";
            check.tabs |= check.enabled && arg == "--tabs-check";
            check.assets |= check.enabled && arg == "--assets-check";
            check.undo |= check.enabled && arg == "--undo-check";
            check.create |= check.enabled && arg == "--create-check";
            check.tree |= check.enabled && arg == "--tree-check";
            if (arg == "--open" && i + 1 < argc)
                toOpen = fs::absolute(argv[++i]).string();
            else if (arg == "--run" && i + 1 < argc)
                startupCommands = fs::absolute(argv[++i]).string();
            else if (arg == "--then" && i + 2 < argc)
                laterIn = std::atoi(argv[++i]), laterCommands = fs::absolute(argv[++i]).string();
            check.director |= check.enabled && arg=="--director-check";
            check.author |= check.enabled && arg=="--campaign-author";
            if (automated && arg == "--compact")
                host::setWindowSize(960, 600);
            if (arg == "--project" && i + 1 < argc)
                try {
                    openProject(argv[++i]);
                } catch (const std::exception& e) {
                    hubMessage = e.what();
                    error("studio", "Cannot open project: {}", e.what());
                    hub = true;
                }
        }
        if (!toOpen.empty() && !hub)
            try {
                if (fs::absolute(file).lexically_normal() != fs::path(toOpen).lexically_normal())
                    open(fs::proximate(toOpen).generic_string());
            } catch (const std::exception& e) {
                message = e.what();
                error("studio", "Cannot open {}: {}", toOpen, e.what());
            }
        if (!project && toOpen.empty() && (!automated || hubTest))
            hub = true; // Studio starts in the hub unless a project was named.
        check.hub = hubTest;
        auto location = !recent.empty() ? recent[0].folder.parent_path()
                        : automated     ? engineRoot / "Projects"
                                        : documents() / "Engine Projects";
        std::snprintf(projectLocation, sizeof(projectLocation), "%s", location.string().c_str());
        if (scripted)
            startSim();
        camera.target = {0, 1, 0};
        camera.fov = 47;
        camera.clear = 0x172230ff;
        workspaceStyle();
        originalStyle = ui::GetStyle();
        int pref = 100, before = 0;
        std::ifstream scaleFile(engineRoot / "Studio.scale");
        if ((!automated || (check.enabled && check.hub)) && (scaleFile >> pref))
            scalePercent = std::clamp(pref, smallest, largest);
        if (!automated && scaleFile >> before) // A second number: the scale to go back to from the big view.
            bigView = true, normalScale = std::clamp(before, smallest, largest);
        if (automated)
            for (int i = 1; i < argc; ++i) {
                auto arg = std::string(argv[i]);
                if (arg == "--road-preview")
                    enterRoad();
                if (arg == "--large-ui")
                    scalePercent = 150;
                if (arg == "--grid")
                    thumbnails = true;
            }
        applyScale();
        if(autoPlay && project && tactical && recovery.empty()) startMatch();
        else if(autoPlay && project && (playable() || campaign.menu) && recovery.empty()){
            try{beginCampaign(campaign.menu);}catch(const std::exception& e){message=e.what();}
        }
        timer.reset();
    }
    #include "edgedecals.inl"
    void history(Level old) {
        auto cost = [](const Level& l, const Level& next) { // About kilobytes: the objects, and the ground that the next step does not share.
            size_t all = l.objects.size();
            for (size_t i = 0; i < l.objects.size(); i++)
                if (auto& t = l.objects[i].terrain; t && !(i < next.objects.size() && next.objects[i].terrain == t)) {
                    auto* other = i < next.objects.size() ? next.objects[i].terrain.get() : nullptr;
                    for (size_t k = 0; k < t->heights.parts(); k++)
                        all += 16 * (!other || !t->heights.shares(other->heights, k)) + 16 * (!other || !t->weights.shares(other->weights, k));
                }
            return all;
        };
        size_t kept = cost(old, level);
        for (size_t i = 0; i < undo.size(); i++)
            kept += cost(undo[i], i + 1 < undo.size() ? undo[i + 1] : old);
        while (undo.size() >= 80 || (!undo.empty() && kept > 20 * 8192)) {
            kept -= cost(undo.front(), undo.size() > 1 ? undo[1] : old);
            undo.erase(undo.begin());
            std::erase_if(fileSteps, [](auto& f) { return !f.at--; });
        }
        std::erase_if(fileSteps, [&](auto& f) { return f.at >= undo.size(); }); // They could only be done again.
        undo.push_back(std::move(old));
        redo.clear();
        ++revision;
    }
    Scene stash() {
        return {scenes[active].id, std::move(level), std::move(undo), std::move(redo), file, selected, selection,
                revision, savedRevision, autosavedRevision, camera, angle, elevation, distance, plantLimit, grass, std::move(fileSteps), views};
    }
    void restore(Scene scene, bool load = true) {
        finishShapeEdit();
        folded.clear();
        sceneFilter[0]=0;
        level = std::move(scene.level), quiet = 0;
        undo = std::move(scene.undo);
        redo = std::move(scene.redo);
        file = scene.file;
        selected = scene.selected;
        selection = scene.selection;
        revision = scene.revision;
        savedRevision = scene.savedRevision;
        autosavedRevision = scene.autosavedRevision;
        camera = scene.camera;
        angle = scene.angle;
        elevation = scene.elevation;
        views = scene.views;
        distance = scene.distance;
        plantLimit = scene.plantLimit;
        grass = scene.grass;
        fileSteps = std::move(scene.fileSteps);
        if (load)
            gpu->request(level, jobs);
    }
    void switchTo(int index, bool load = true) {
        if (index == active || sim || dragging)
            return;
        auto id = scenes[index].id;
        scenes[active] = stash();
        auto next = std::move(scenes[index]);
        scenes[index].id = id; // The placeholder keeps the id for the tab label.
        active = index;
        restore(std::move(next), load);
        selectTab = 2;
    }
    // Opens a new tab with level and makes it active.
    void addScene(Level next, const std::string& path, int select) {
        scenes[active] = stash();
        scenes.push_back({nextSceneId++});
        active = int(scenes.size()) - 1;
        Scene fresh;
        fresh.level = std::move(next);
        fresh.file = path;
        fresh.selected = select;
        fresh.selection = {select};
        fresh.camera = camera; // A new tab starts from the current view.
        fresh.angle = angle;
        fresh.elevation = elevation;
        fresh.distance = distance;
        restore(std::move(fresh));
        selectTab = 2;
    }
    // Opens path in a tab, or shows its tab if it is already open.
    void openScene(const std::string& path) {
        auto wanted = fs::absolute(path).lexically_normal();
        for (int i = 0; i < int(scenes.size()); i++) {
            auto name = i == active ? file : scenes[i].file;
            if (fs::absolute(name).lexically_normal() == wanted)
                return switchTo(i);
        }
        auto loaded = Level::load(path);
        addScene(std::move(loaded), path, 0);
        recovery = unsavedWork(path);
        message = "Opened " + file;
        info("studio", "Opened {} in a new tab", file);
    }
    // Closes the active tab after guard. The last tab is replaced by an empty scene.
    void closeActive() {
        info("studio", "Closed {}", file);
        dropAutosave();
        if (scenes.size() == 1) {
            replace({}, 0);
            markSaved(freeName("Untitled", 0, true));
            return;
        }
        int keep = active == 0 ? 1 : active - 1;
        auto next = std::move(scenes[keep]);
        scenes.erase(scenes.begin() + active);
        active = keep > active ? keep - 1 : keep;
        restore(std::move(next));
        selectTab = 2;
    }
    void sceneTabs() {
        if (!ui::BeginTabBar("Scenes", ImGuiTabBarFlags_FittingPolicyScroll | ImGuiTabBarFlags_DrawSelectedOverline))
            return;
        ui::BeginDisabled(sim.has_value() || dragging);
        std::optional<int> chosen, close;
        for (int i = 0; i < int(scenes.size()); i++) {
            bool isActive = i == active;
            auto name = fs::path(isActive ? file : scenes[i].file).filename().string();
            bool unsaved = isActive ? dirty() : scenes[i].dirty();
            auto label = name + "###scene" + std::to_string(scenes[i].id);
            bool open = true;
            auto flags = selectTab > 0 && isActive ? ImGuiTabItemFlags_SetSelected : 0;
            if (unsaved)
                flags |= ImGuiTabItemFlags_UnsavedDocument;
            if (ui::BeginTabItem(label.c_str(), &open, flags)) {
                if (!isActive && selectTab == 0)
                    chosen = i;
                ui::EndTabItem();
            }
            check.mark("tab:" + name);
            if (!open)
                close = i;
        }
        if (ui::TabItemButton("+", ImGuiTabItemFlags_Trailing | ImGuiTabItemFlags_NoTooltip))
            addScene(newScene(), freeName("Untitled", 1, false), 0);
        check.mark("new tab");
        ui::EndDisabled();
        ui::EndTabBar();
        selectTab = std::max(0, selectTab - 1);
        if (chosen)
            switchTo(*chosen);
        if (close) {
            switchTo(*close); // The unsaved-changes prompt names the tab being closed.
            guard([this] { closeActive(); });
        }
    }
    static fs::path documents() {
        PWSTR path = nullptr;
        fs::path result = ".";
        if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_Documents, 0, nullptr, &path)))
            result = path;
        CoTaskMemFree(path);
        return result;
    }
    static std::string pickFolder(const wchar_t* title = L"Choose where to create the project") {
        CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
        BROWSEINFOW info{};
        info.lpszTitle = title;
        info.ulFlags = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE;
        auto item = SHBrowseForFolderW(&info);
        wchar_t path[MAX_PATH]{};
        bool ok = item && SHGetPathFromIDListW(item, path);
        CoTaskMemFree(item);
        return ok ? fs::path(path).string() : "";
    }
    // Releases cached thumbnails and previews: their keys are paths relative to the project.
    void forgetCaches() {
        for (auto& [path, p] : previews)
            if (bgfx::isValid(p.target))
                bgfx::destroy(p.target);
        for (auto& [path, t] : thumbs)
            if (bgfx::isValid(t.texture))
                bgfx::destroy(t.texture);
        if (bgfx::isValid(patternPicture))
            bgfx::destroy(patternPicture);
        patternPicture = BGFX_INVALID_HANDLE, patternShown.reset();
        previews.clear(); // Waits for running jobs.
        thumbs.clear();
        previewing.clear();
    }
    // Loads the project's start level first, so a failure leaves the editor as it was. path: the folder or the file.
    void openProject(const fs::path& path) {
        auto next = Project::load(path);
        forgetCaches(); // Content's workers use paths relative to the working folder.
        auto previous = fs::current_path();
        fs::current_path(next.folder); // Level paths resolve against the working folder.
        Level start;
        try {
            start = Level::load(next.level);
        } catch (...) {
            fs::current_path(previous);
            throw;
        }
        scenes = {Scene{}};
        active = 0;
        nextSceneId = 1;
        selectTab = 2;
        replace(std::move(start), 0);
        undo.clear();
        redo.clear();
        markSaved(next.level);
        recovery = unsavedWork(file);
        offerLost();
        if (next.file.extension() != ".aqua-proj")
            try {
                next.save(); // Gives an earlier project its .aqua-proj file.
            } catch (const std::exception& e) {
                warn("studio", "Cannot update the project file: {}", e.what());
            }
        previewGpu.reset(); // The files of the pictures in the hub.
        browseDir = fs::exists(next.folder / "Assets") ? next.folder / "Assets" : next.folder;
        project = next;
        readMatch();
        readCampaign();
        bestTime=0;
        roadLoaded=false;
        inspectAsset.clear();
        dependencies.clear();
        recent = touchRecent(readRecent(recentFile), next);
        writeRecent(recentFile, recent);
        fromHub |= std::exchange(hub, false);
        hubMessage.clear();
        if (playable()) {
            angle = 0;
            elevation = .38f;
            distance = 12;
            camera.target = {0, 1, 3};
        }
        message = "Opened project " + next.name;
        info("studio", "Opened project {} ({})", next.name, next.folder.string());
    }
    void forgetProject(const fs::path& folder) {
        std::erase_if(recent, [&](auto& r) { return r.folder == folder; });
        writeRecent(recentFile, recent);
        info("studio", "Removed {} from the project list", folder.string());
    }
    void showHub() {
        std::string unsaved;
        for (int i = 0; i < int(scenes.size()); i++)
            if (i == active ? dirty() : scenes[i].dirty())
                unsaved += (unsaved.empty() ? "" : ", ") + fs::path(i == active ? file : scenes[i].file).filename().string();
        if (!unsaved.empty()) {
            message = "Save or close these tabs first: " + unsaved;
            return;
        }
        if (!settleSettings())
            return;
        projectFilter[0]=0;
        recent = readRecent(recentFile);
        forgetCaches();
        fs::current_path(engineRoot); // The hub belongs to no project.
        hub = true;
    }
    // Ends what plays and asks about unsaved work, one thing at a time. After each answer again becomes true, so that the next frame
    // goes on here. Cancel ends it. True: nothing is left to ask.
    bool settleWork(bool& again) {
        if (auto window = HWND(host::window()); IsIconic(window))
            ShowWindowAsync(window, SW_RESTORE); // The questions must be seen.
        dragging = roadOpen = false;
        if (battle) {
            battle.reset();
            silence();
            gpu->request(level, jobs);
        }
        if (sim)
            togglePlay();
        if (cutDirty()) {
            hub = false; // It does not show the questions.
            guardCut([this, &again] { cut.reset(), again = true; });
            return false;
        }
        for (int i = 0; i < int(scenes.size()); i++)
            if (i == active ? dirty() : scenes[i].dirty()) {
                hub = false;
                switchTo(i);
                guard([this, &again] { closeActive(), again = true; });
                return false;
            }
        return true;
    }
    void closeProject() { // Then shows the hub.
        if (!settleWork(closing))
            return;
        showHub();
        if (!hub)
            return;
        info("studio", "Closed project {}", project->name);
        project.reset();
        cut.reset();
        cutOpen = artOpen = tactical = matchOpen = fromHub = false;
        rules = savedRules = {};
        readCampaign();
        savedCampaign = campaign;
        scenes = {Scene{}};
        active = 0;
        browseDir = fs::absolute("Runtime/assets");
        Level loose = starter(); // The engine folder's own level, for work without a project, as after a start.
        std::string name = "Studio.level";
        if (fs::exists(name))
            try {
                loose = Level::load(name);
            } catch (const std::exception& e) {
                error("studio", "Cannot open {}: {}", name, e.what());
                name = freeName("Recovered", 0, true);
            }
        replace(std::move(loose), 0);
        undo.clear();
        markSaved(name);
        recovery = unsavedWork(file);
    }
    void markSaved(const std::string& path) { // Keeps the autosave: it can be the only copy of lost work.
        file = path;
        savedRevision = revision;
    }
    // Copies the primary's materials to every object linked to the same file, so edits are shared.
    void shareMaterials() {
        if (sim || level.objects.empty())
            return;
        auto& source = level.objects[selected];
        for (auto& o : level.objects) {
            if (&o != &source && !o.materialFile.empty() && o.materialFile == source.materialFile)
                o.material = source.material;
            if (&o != &source && !o.physicsFile.empty() && o.physicsFile == source.physicsFile)
                o.use({source.friction, source.bounce});
        }
    }
    // Writes a shared material when it differs from its file, and gives it to the other tabs, also in their undo steps:
    // saving one of them later must not write the earlier values back.
    void shareMaterial(const Material& material, const std::string& path) {
        shareFile(material, path, loadMaterial, saveMaterial, &Object::materialFile, [](Object& o, auto& m) { o.material = m; });
    }
    void sharePhysics(const PhysicsMaterial& material, const std::string& path) {
        shareFile(material, path, loadPhysicsMaterial, savePhysicsMaterial, &Object::physicsFile, [](Object& o, auto& m) { o.use(m); });
    }
    template <class T, class Use>
    void shareFile(const T& value, const std::string& path, T (*load)(const fs::path&), void (*save)(const T&, const fs::path&), std::string Object::*link, Use use) {
        try {
            if (load(path) == value)
                return;
        } catch (const std::exception&) { // No file yet, or a bad one: write it.
        }
        save(value, path);
        auto give = [&](Level& other) {
            for (auto& o : other.objects)
                if (!(o.*link).empty() && samePath(o.*link, path))
                    use(o, value);
        };
        for (int i = 0; i < int(scenes.size()); i++)
            if (i != active) {
                give(scenes[i].level);
                for (auto* steps : {&scenes[i].undo, &scenes[i].redo})
                    for (auto& step : *steps)
                        give(step);
            }
    }
    void save(const std::string& path) {
        if (playHome) // The level on the screen is another file.
            throw std::runtime_error("Stop the simulation first");
        std::set<std::string> written; // Shared material files are saved with the level.
        for (auto& o : level.objects)
            if (!o.materialFile.empty() && written.insert(o.materialFile).second)
                shareMaterial(o.material, o.materialFile);
        for (auto& o : level.objects)
            if (!o.physicsFile.empty() && written.insert(o.physicsFile).second)
                sharePhysics({o.friction, o.bounce}, o.physicsFile);
        giveIds(level);
        level.save(path);
        dropAutosave(); // Of the earlier name, after Save as.
        markSaved(path);
        dropAutosave();
        message = "Saved " + file;
        info("studio", "Saved {}", file);
    }
    void tellRenamed(int i, const std::string& old) { // After the object got its new name.
        const auto links = followName(level, size_t(i), old);
        if (links)
            message = std::format("{} component{} now name{} it {}", links, links == 1 ? "" : "s", links == 1 ? "s" : "", level.objects[size_t(i)].name);
        for (auto& file : filesNaming(level, old))
            if (std::ranges::none_of(level.objects, [&](auto& o) { return o.name == old; }))
                message = std::format("{} still has the name {}", file.filename().string(), old), warn("studio", "{}. Change it there too", message);
    }
    // Runs the action now, or after the user saves or discards unsaved changes.
    void guard(std::function<void()> action) {
        if (!dirty())
            return action();
        pendingAction = std::move(action); // dialogs() opens the prompt at the top-level ID scope.
    }
    void open(const std::string& path) {
        replace(Level::load(path), 0);
        undo.clear(); // Steps of the scene before must not end up in this file.
        markSaved(path);
        recovery = unsavedWork(path);
        message = "Opened " + file;
        info("studio", "Opened {}", file);
    }
    void setTexture(const std::string& path) { // Of the selection. Empty: none.
        if (level.objects.empty())
            throw std::runtime_error("Select an object before dropping a texture");
        Level next = level;
        const auto keep = selection;
        for (int i : chosen())
            if (!next.objects[i].terrain)
                next.objects[i].material.texture = path;
        replace(std::move(next), selected);
        selection = keep;
        message = path.empty() ? "Removed the texture" : "Applied " + fs::path(path).filename().string();
    }
    void importModel(const std::string& path) {
        auto ext = extension(path);
        if (ext == ".aqua-pack")
            return lookAtPackage(path);
        if (ext == ".gltf" || ext == ".glb" || ext == ".fbx") {
            Level next = level;
            int first = appendObjects(next, importGltf(path));
            replace(std::move(next), first);
            message = "Imported " + fs::path(path).filename().string();
        } else if (ext == ".tmx" || ext == ".map") {
            Level next = level;
            auto map = ext == ".tmx" ? importTiled(path) : importQuake(path);
            int first = appendObjects(next, std::move(map.objects));
            replace(std::move(next), first);
            message = "Imported " + fs::path(path).filename().string() + map.left;
        } else if (ext == ".obj" || ext == ".stl")
            add(path);
        else if (ext == ".png" || ext == ".jpg" || ext == ".jpeg" || ext == ".bmp" || ext == ".tga" || ext == ".ppm") {
            if (level.plane != Plane::None)
                return addFlat("Sprite", path);
            setTexture(path);
        } else if (ext == ".hdr") {
            Level next = level;
            next.environment = path;
            replace(std::move(next), selected);
            message = "Environment " + fs::path(path).filename().string();
        } else if (ext == ".prefab") { // Places an instance at the orbit target.
            auto parts = loadPrefab(path);
            parts[0].transform.position = camera.target;
            Level next = level;
            int first = appendObjects(next, std::move(parts));
            linkPrefab(next, first, path);
            replace(std::move(next), first);
            message = "Placed " + fs::path(path).filename().string();
        } else if (ext == ".material") {
            if (level.objects.empty())
                throw std::runtime_error("Select objects before applying a material");
            auto material = loadMaterial(path);
            Level next = level;
            auto keep = selection;
            for (int i : chosen()) {
                next.objects[i].material = material;
                next.objects[i].materialFile = fs::absolute(path).lexically_normal().string();
            }
            replace(std::move(next), selected);
            selection = keep;
            message = "Applied " + fs::path(path).filename().string() + " to " + std::to_string(keep.size()) +
                      (keep.size() == 1 ? " object" : " objects");
        } else if (ext == ".physics") {
            auto material = loadPhysicsMaterial(path);
            auto ids = chosen();
            std::erase_if(ids, [&](int i) { return level.objects[i].body == Body::None; });
            if (ids.empty())
                throw std::runtime_error("Select an object with a body before applying a physics material");
            history(level);
            for (int i : ids) // In place: the Inspector holds a reference to the object.
                level.objects[i].use(material), level.objects[i].physicsFile = fs::absolute(path).lexically_normal().string();
            auto n = ids.size();
            message = std::format("Applied {} to {} object{}", fs::path(path).filename().string(), n, n == 1 ? "" : "s");
        } else if (ext == ".level")
            openScene(path); // A new tab, or the level's existing tab.
        else if (ext == ".sequence")
            openCut(path);
        else if (ext == ".anim")
            useAnimation(path), animOpen = true;
        else if (ext == ".story")
            useStory(path);
        else if (ext == ".states")
            useStates(path);
        else if (ext == ".surface")
            useSurfaceFile(path);
        else if (ext == ".brain")
            useBrain(path);
        else if (ext == ".effect")
            useEffect(path);
        else if (assetFolder(path) == "Audio")
            setSound(path);
        else
            throw std::runtime_error("Unsupported file type " + ext);
    }
    void duplicate() {
        if (sim || level.objects.empty())
            return;
        auto next = level;
        auto ids = chosen();
        auto copies = duplicateObjects(next, ids);
        nameCopies(next, copies);
        for (int c : copies)
            if (next.objects[c].parent < int(level.objects.size())) // Copies under a copied parent follow it.
                next.objects[c].transform.position.x += 1.2f;
        int primary = copies[std::find(ids.begin(), ids.end(), selected) - ids.begin()];
        replace(std::move(next), primary);
        selection = {copies.begin(), copies.end()};
    }
    void reparent(const std::vector<int>& ids, int parent) {
        if (sim || level.objects.empty())
            return;
        Level next = level;
        std::vector<int> index;
        try {
            index = reparentObjects(next, ids, parent);
            next.validate();
        } catch (const std::exception& e) {
            message = e.what();
            return;
        }
        message = parent < 0 ? "Moved out of its parent" : "Moved into " + level.objects[parent].name;
        auto moved = [&](const std::set<int>& from) {
            std::set<int> to;
            for (int i : from)
                to.insert(index[i]);
            return to;
        };
        auto chosenNow = moved(selection), foldedNow = moved(folded);
        replace(std::move(next), index[selected]);
        selection = chosenNow, folded = foldedNow;
        folded.erase(parent < 0 ? -1 : index[parent]);
    }
    void remove() {
        if (sim || level.objects.empty())
            return;
        Level next = level;
        auto ids = chosen();
        removeObjects(next, ids);
        replace(std::move(next), std::max(0, std::min(ids.front() - 1, int(next.objects.size()) - 1)));
    }
    void group() { // Puts the selection in a new, empty object at its middle.
        if (sim || level.objects.empty())
            return;
        Level next = level;
        auto ids = topmost(level, chosen());
        const auto poses = level.matrices();
        Object o;
        o.name = "Group", o.model.clear();
        o.parent = level.objects[ids[0]].parent;
        Vec3 middle{};
        for (int i : ids) {
            middle = middle + Vec3{poses[i].m[12], poses[i].m[13], poses[i].m[14]} * (1.f / ids.size());
            if (level.objects[i].parent != o.parent)
                o.parent = -1;
        }
        int made = int(next.objects.size());
        attempt([&] {
            next.objects.push_back(o);
            next.objects.back().parent = -1, next.objects.back().transform.position = middle;
            const auto to = reparentObjects(next, {made}, o.parent);
            for (int& i : ids)
                i = to[i];
            made = to[made];
            made = reparentObjects(next, ids, made)[made];
            next.validate();
            replace(std::move(next), made);
            message = std::format("Grouped {} objects", ids.size());
        });
    }
    void focus() {
        if (level.objects.empty())
            return;
        auto m = (sim ? sim->matrices() : level.matrices())[selected];
        camera.target = {m.m[12], m.m[13], m.m[14]};
        distance = selectedTerrain() ? std::min(150.f, selectedTerrain()->size * .8f) : 6;
    }
    std::array<std::optional<View>, 9> views;
    void keepView(int k) {
        views[k] = View{camera.target, angle, elevation, distance, flatLook};
        message = std::format("Kept this view. Press {} to come back", k + 1);
    }
    void goToView(int k) {
        if (!views[k])
            return void(message = std::format("No view {} yet. Press Ctrl+{} to keep this one", k + 1, k + 1));
        camera.target = views[k]->target, angle = views[k]->angle, elevation = views[k]->elevation;
        distance = views[k]->distance, flatLook = views[k]->flat;
    }
    bool viewKeys(bool keep) {
        for (int k = 0; k < 9; k++)
            if (ui::IsKeyPressed(ImGuiKey(ImGuiKey_1 + k), false)) {
                keep ? keepView(k) : goToView(k);
                return true;
            }
        return false;
    }
    void viewFrom(Vec3 eye, Vec3 look) { // Turns the editor camera to it.
        auto d = look - eye;
        distance = std::clamp(length(d), .5f, 150.f);
        elevation = std::clamp(std::asin(std::clamp(-unit(d).y, -1.f, 1.f)), -1.47f, 1.47f);
        angle = std::atan2(-d.x, d.z), flatLook = false;
        camera.target = eye + unit(d) * distance;
    }
    void viewFromObject() {
        auto m = (sim ? sim->matrices() : level.matrices()).at(selected);
        const Vec3 eye{m.m[12], m.m[13], m.m[14]};
        viewFrom(eye, eye + unit(Vec3{m.m[8], m.m[9], m.m[10]}) * 6);
    }
    void shortcuts() {
        auto& io = ui::GetIO();
        if (keyAsked >= 0)
            return; // The next key is for the list of keys.
        auto anywhere = [&](const char* id) { // F1 to F12 also while typing.
            const int key = shortcut(id).now & ~ImGuiMod_Mask_;
            return pressed(id) && (!io.WantTextInput || (key >= ImGuiKey_F1 && key <= ImGuiKey_F12));
        };
        if (anywhere("commands"))
            commandOpen ? void(commandOpen = false) : openCommands();
        if (anywhere("performance"))
            performanceOpen = !performanceOpen;
        if (!course && !tactical && anywhere("help")) // Their F1 goes back to the editor.
            helpOpen = !helpOpen;
        if (io.WantTextInput || dragging || (parts && screens.typing()) || ui::IsPopupOpen(nullptr, ImGuiPopupFlags_AnyPopup))
            return;
        if (shapeSlot >= 0 && ui::IsKeyPressed(ImGuiKey_Escape, false)) {
            finishShapeEdit();
            return;
        }
        if (posing && !sim && ui::IsKeyPressed(ImGuiKey_Escape, false)) {
            finishPosing();
            return;
        }
        if (shaping >= 0 && !sim && ui::IsKeyPressed(ImGuiKey_Escape, false)) {
            shaping = -1;
            return;
        }
        if (pressed("play"))
            return togglePlay();
        if (walker) { // The other keys walk.
            if (ui::IsKeyPressed(ImGuiKey_Escape, false))
                togglePlay();
            return;
        }
        if (ui::IsMouseDown(1))
            return; // Flying.
        bool ctrl = io.KeyCtrl;
        const bool undoKey = pressed("undo");
        const bool redoKey = pressed("redo") || pressed("redo2"), copyKey = pressed("copy"), pasteKey = pressed("paste"), saveKey = pressed("save");
        const bool deleteKey = pressed("delete");
        if (posing && !sim && (undoKey || redoKey || deleteKey || copyKey || pasteKey))
            attempt([&] { undoKey ? poseTravel(posing->undo, posing->redo) : redoKey ? poseTravel(posing->redo, posing->undo) : deleteKey ? poseRemove() : copyKey ? poseCopy() : posePaste(); });
        else if (shaping >= 0 && !sim && deleteKey)
            attempt([&] { shapeTool("delete", 0); });
        else if (animFocused && !animPath.empty() && (undoKey || redoKey))
            undoKey ? animTravel(animUndo, animRedo) : animTravel(animRedo, animUndo);
        else if (artFocused && !artPath.empty() && (undoKey || redoKey))
            undoKey ? artTravel(artUndo, artRedo) : artTravel(artRedo, artUndo);
        else if (storyFocused && !storyPath.empty() && !sim && (undoKey || redoKey))
            undoKey ? storyFile.travel(storyFile.undo, storyFile.redo) : storyFile.travel(storyFile.redo, storyFile.undo);
        else if (statesFocused && !statesFile.path.empty() && !sim && (undoKey || redoKey))
            undoKey ? statesFile.travel(statesFile.undo, statesFile.redo) : statesFile.travel(statesFile.redo, statesFile.undo);
        else if (surfaceFocused && !surfaceFile.path.empty() && !sim && (undoKey || redoKey))
            undoKey ? surfaceFile.travel(surfaceFile.undo, surfaceFile.redo) : surfaceFile.travel(surfaceFile.redo, surfaceFile.undo);
        else if (effectFocused && !effectFile.path.empty() && !sim && (undoKey || redoKey))
            undoKey ? effectFile.travel(effectFile.undo, effectFile.redo) : effectFile.travel(effectFile.redo, effectFile.undo);
        else if (effectFocused && !effectFile.path.empty() && !sim && deleteKey)
            removeEffectPart();
        else if (surfaceFocused && !sim && deleteKey)
            removeBox();
        else if (brainFocused && !brainFile.path.empty() && !sim && (undoKey || redoKey))
            undoKey ? brainFile.travel(brainFile.undo, brainFile.redo) : brainFile.travel(brainFile.redo, brainFile.undo);
        else if (brainFocused && !sim && deleteKey)
            removePart();
        else if (statesFocused && !sim && deleteKey)
            removeState();
        else if (storyFocused && !sim && deleteKey)
            removeStep();
        else if (animFocused && !animPath.empty() && !sim && deleteKey)
            removeKeys();
        else if (animFocused && !animPath.empty() && !sim && copyKey)
            copyAnimKeys();
        else if (animFocused && !animPath.empty() && !sim && pasteKey)
            pasteAnimKeys();
        else if ((animFocused || artFocused) && deleteKey) // Not the object behind the panel.
            return;
        else if (cutFocused && cut && saveKey)
            saveCut();
        else if (cutFocused && (undoKey || redoKey))
            undoKey ? cutTravel(cutUndo, cutRedo) : cutTravel(cutRedo, cutUndo);
        else if (cutFocused && cut && deleteKey)
            removeKey();
        else if (cutFocused && cut && copyKey)
            copyKeys();
        else if (cutFocused && cut && pasteKey)
            pasteKeys();
        else if (copyKey)
            copyObjects();
        else if (pasteKey)
            pasteObjects();
        else if (pressed("drop"))
            dropToFloor();
        else if (pressed("find"))
            requestCommands = true;
        else if (pressed("maximize"))
            immersive = !immersive;
        else if (saveKey && !sim)
            save(file);
        else if ((undoKey || redoKey) && !sim)
            undoKey ? travel(undo, redo) : travel(redo, undo);
        else if (pressed("clone"))
            duplicate();
        else if (pressed("group"))
            group();
        else if (pressed("all"))
            selectAll();
        else if (pressed("rename"))
            renameObject();
        else if (pressed("hide"))
            hideSelection();
        else if (pressed("solo"))
            toggleSolo();
        else if (pressed("history"))
            historyOpen = !historyOpen;
        else if (!sim && viewKeys(ctrl))
            return;
        else if (deleteKey)
            remove();
        else if (pressed("focus"))
            focus();
        else if (!sim)
            for (auto [key, index] : {std::pair{"select", 0}, {"move", 1}, {"rotate", 2}, {"scale", 3}})
                if (pressed(key))
                    tool = index;
    }
    void dialogs() {
        if (!recovery.empty() && !ui::IsPopupOpen("Recover autosave") && ui::FindWindowByName("Project")) {
            ui::SetWindowFocus("Project"); // The focus comes back here after the answer. Without this, Console gets it and comes in front.
            ui::OpenPopup("Recover autosave");
        }
        if (Dialog dialog("Recover autosave", strong, 400, false); dialog) { // Without an X: Discard deletes the file.
            ui::TextWrapped("%s has changes newer than its last save.", fs::path(file).filename().string().c_str());
            ui::TextDisabled("AQUA keeps them unsaved until you save.");
            ui::Spacing();
            switch (dialog.answers(*this, {{"Discard", "Discard"}, {"Recover", "Recover", Look::Primary}})) {
            case 0: {
                std::error_code ignored;
                fs::remove(recovery, ignored);
                recovery.clear();
                ui::CloseCurrentPopup();
                offerLost();
                break;
            }
            case 1:
                auto saved = file;
                replace(Level::load(recovery, true), 0);
                file = saved; // Keep the original destination. The level stays unsaved until Save.
                message = "Recovered unsaved changes";
                info("studio", "Recovered {}", recovery);
                recovery.clear();
                ui::CloseCurrentPopup();
                offerLost();
            }
        }
        if (pendingAction && !ui::IsPopupOpen("Unsaved changes"))
            ui::OpenPopup("Unsaved changes");
        Dialog dialog("Unsaved changes", strong);
        if (dialog.cancelled)
            pendingAction = nullptr;
        if (!dialog)
            return;
        ui::TextWrapped("Save changes to %s?", fs::path(file).filename().string().c_str());
        ui::Spacing();
        const int answer = dialog.answers(*this, {{"Cancel", "keep open"}, {"Don't save", "Don't save", Look::Filled}, {"Save", "save changes", Look::Primary}});
        if (answer < 0)
            return;
        if (answer == 2)
            save(file);
        if (answer == 1) {
            savedRevision = revision;
            dropAutosave();
        }
        auto action = std::exchange(pendingAction, nullptr);
        ui::CloseCurrentPopup();
        if (answer)
            action();
    }
    void autosave(double seconds) {
        autosaveTimer += seconds;
        if (autosaveTimer < 60 || automated)
            return;
        autosaveTimer = 0;
        for (auto& scene : scenes) // Background tabs keep their own autosave files.
            if (&scene != &scenes[active] && scene.dirty() && scene.autosavedRevision != scene.revision) {
                try {
                    scene.level.save(scene.file + ".autosave");
                    scene.autosavedRevision = scene.revision;
                } catch (const std::exception& e) {
                    error("studio", "Autosave failed: {}", e.what());
                }
            }
        if (!dirty() || autosavedRevision == revision)
            return;
        try {
            (playHome ? playHome->level : level).save(autosavePath());
            autosavedRevision = revision;
            info("studio", "Autosaved {}", autosavePath());
        } catch (const std::exception& e) {
            error("studio", "Autosave failed: {}", e.what());
        }
    }
    std::array<bool, 3> shownKinds{true, true, true}; // Messages, warnings and errors.
    char logQuery[64]{};
    double logFrom = 0; // Clear hides what is older.
    bool logOnce = true;
    void console() {
        ui::Begin("Console", nullptr, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoFocusOnAppearing); // Project is in front at the start.
        markTab("Console");
        if (page("Log", showConsole))
            showConsole = true, showProfiler = false;
        ui::SameLine();
        if (page("Profiler", showProfiler))
            showConsole = false, showProfiler = true;
        struct Line {
            const LogEntry* entry;
            int times;
        };
        const auto history = showConsole ? logHistory() : std::vector<LogEntry>{};
        std::vector<Line> lines;
        if (showConsole) {
            std::array<int, 3> counts{};
            for (auto& entry : history) {
                const size_t kind = entry.severity == Severity::Error ? 2 : entry.severity == Severity::Warning ? 1 : 0;
                if (entry.seconds < logFrom)
                    continue;
                counts[kind]++;
                if (!shownKinds[kind] || (!matches(entry.text, logQuery) && !matches(entry.channel, logQuery)))
                    continue;
                if (logOnce && !lines.empty() && lines.back().entry->text == entry.text && lines.back().entry->channel == entry.channel)
                    lines.back().times++, lines.back().entry = &entry;
                else
                    lines.push_back({&entry, 1});
            }
            static constexpr std::tuple<const char*, const char*, unsigned> kinds[]{{"list", "Messages", 0xa1afbf}, {"warning", "Warnings", 0xffcb76}, {"close", "Errors", 0xff7366}};
            for (size_t k = 0; k < 3; k++) {
                auto [picture, name, color] = kinds[k];
                const auto text = std::to_string(counts[k]);
                if (!flow(wideOf(text.c_str(), true)))
                    ui::NewLine();
                ui::PushID(name);
                if (button(text, picture, shownKinds[k] ? Look::On : Look::Flat))
                    shownKinds[k] = !shownKinds[k];
                check.mark(std::string("log ") + name);
                ui::PopID();
                ui::SetItemTooltip("%s: %s", name, shownKinds[k] ? "shown" : "hidden");
            }
            flow(150 * scaleFactor());
            ui::SetNextItemWidth(std::max(90 * scaleFactor(), std::min(220 * scaleFactor(), ui::GetContentRegionAvail().x - 3 * (ui::GetFrameHeight() + 6 * scaleFactor()))));
            searchBox("##log", "Search...", logQuery, sizeof(logQuery));
            check.mark("log search");
            flow(ui::GetFrameHeight());
            if (button("##once", "layers", logOnce ? Look::On : Look::Flat))
                logOnce = !logOnce;
            ui::SetItemTooltip("Show the same message in a row only once, with its number");
            flow(ui::GetFrameHeight());
            if (button("##copy", "copy")) {
                std::string all;
                for (auto& line : lines)
                    all += std::format("{:.2f} {} {}\n", line.entry->seconds, line.entry->channel, line.entry->text);
                ui::SetClipboardText(all.c_str());
                message = std::format("Copied {} lines", lines.size());
            }
            ui::SetItemTooltip("Copy the lines that show");
            flow(ui::GetFrameHeight());
            if (button("##clear", "trash"))
                logFrom = history.empty() ? 0 : std::nextafter(history.back().seconds, 1e30);
            check.mark("log clear");
            ui::SetItemTooltip("Clear. The file Studio.log keeps all");
        }
        ui::BeginChild("Log");
        ui::PushFont(host::uiMono(), 14);
        const float letter = ui::CalcTextSize("0").x;
        if (showProfiler)
            for (auto& sample : profileResults())
                ui::Text("%-18s %7.3f ms  %u calls", sample.name.c_str(), sample.milliseconds, sample.calls);
        if (showConsole) {
            ui::PushTextWrapPos(0);
            for (auto& [at, times] : lines) {
                auto& entry = *at;
                ui::PushID(at);
                ui::TextDisabled("%7.2f %s", entry.seconds, entry.channel.c_str());
                if (const float column = std::max(18.f, 9.f + entry.channel.size()) * letter; ui::GetContentRegionAvail().x > column + 20 * letter)
                    ui::SameLine(column); // Else the text goes below.
                ui::TextColored(rgb(entry.severity == Severity::Error ? 0xff7366 : entry.severity == Severity::Warning ? 0xffcb76 : 0xe4eaf2), "%s", entry.text.c_str());
                if (ui::IsItemClicked(1))
                    ui::SetClipboardText(entry.text.c_str()), message = "Copied the line";
                if (times > 1) {
                    ui::SameLine();
                    ui::TextDisabled("x %d", times);
                }
                ui::PopID();
            }
            ui::PopTextWrapPos();
            if (lines.empty())
                ui::TextDisabled(history.empty() || logFrom > history.back().seconds ? "No messages" : "Nothing fits the search and the kinds above");
            if (ui::GetScrollY() >= ui::GetScrollMaxY())
                ui::SetScrollHereY(1);
        }
        ui::PopFont();
        ui::EndChild();
        ui::End();
    }
    void changed() {
        fieldDone();
        if (ui::IsItemActivated())
            before = frameStart;
        if (ui::IsItemDeactivatedAfterEdit())
            history(before);
    }
    Level frameStart;
    int quiet = 0; // Frames without input.
    uint64_t keptRevision = 0;
    void replace(Level next, int index) {
        finishShapeEdit();
        folded.clear();
        sceneFilter[0]=0;
        gpu->request(next, jobs);
        history(level);
        level = std::move(next);
        select(index);
    }
    // Plain click selects one object. add (Ctrl) toggles one. range (Shift) adds the rows from the primary.
    void select(int i, bool add = false, bool range = false) {
        if (i != selected || add || range)
            finishShapeEdit();
        if (range)
            for (int j = std::min(i, selected); j <= std::max(i, selected); j++)
                selection.insert(j);
        else if (add && selection.contains(i) && selection.size() > 1) {
            selection.erase(i);
            if (i == selected)
                selected = *selection.begin();
            return;
        } else if (add)
            selection.insert(i);
        else
            selection = {i};
        selection.insert(i);
        selected = i;
    }
    std::vector<int> chosen() const { return {selection.begin(), selection.end()}; }
    void travel(std::vector<Level>& a, std::vector<Level>& b) {
        if (a.empty())
            return;
        const bool back = &a == &undo;
        for (auto& f : fileSteps)
            if (f.at == undo.size() - back && !f.path.empty())
                attempt([&] {
                    if (readFile(f.path) != (back ? f.after : f.before))
                        throw std::runtime_error(fs::path(f.path).filename().string() + " was changed later, so it stays as it is");
                    writeFile(f.path, back ? f.before : f.after);
                });
        ++revision;
        folded.clear();
        gpu->request(a.back(), jobs);
        b.push_back(level);
        level = std::move(a.back());
        a.pop_back();
        select(std::clamp(selected, 0, std::max(0, int(level.objects.size()) - 1)));
    }
    void title(const char* name) {
        ui::PushFont(strong, 0);
        ui::TextUnformatted(name);
        ui::PopFont();
    }
    // Dock space over the window. Its transparent centre shows the 3D view. Without a saved layout
    // (Studio.layout.ini), or after Reset layout, the panels go to their default places.
    float tabHeight() const { return std::floor(30 * scaleFactor()); }
    float barHeight() const { return tabHeight() + std::floor(38 * scaleFactor()); }
    void layout() {
        stripAt.reset();
        vx = vy = 0;
        vw = float(width);
        vh = float(height);
        if (!(ui::GetIO().ConfigFlags & ImGuiConfigFlags_DockingEnable))
            return; // DockBuilder needs docking; without it the panels float.
        auto* vp = ui::GetMainViewport();
        ImGuiID id = dockId = ui::GetID("StudioDock");
        if (immersive) {
            ui::DockSpaceOverViewport(id,vp,ImGuiDockNodeFlags_KeepAliveOnly | ImGuiDockNodeFlags_PassthruCentralNode);
            vx=vp->WorkPos.x; vy=vp->WorkPos.y;
            vw=vp->WorkSize.x; vh=vp->WorkSize.y;
            fitShape();
            return;
        }
        if ((resetLayout && appliedScale == scalePercent) || !ui::DockBuilderGetNode(id)) { // A new scale applies next frame.
            resetLayout = false;
            ui::DockBuilderRemoveNode(id);
            ui::DockBuilderAddNode(id, ImGuiDockNodeFlags_DockSpace | ImGuiDockNodeFlags_PassthruCentralNode);
            ui::DockBuilderSetNodeSize(id, vp->WorkSize);
            ImGuiID centre = id;
            // Panels have a size in letters and a largest share, so the 3D view gets the rest of a large window.
            const float s = scaleFactor(), w = vp->WorkSize.x, h = vp->WorkSize.y;
            // The Inspector at the right over the whole height, Project and Console as tabs below the rest, and the Hierarchy beside the 3D view.
            auto right = ui::DockBuilderSplitNode(centre, ImGuiDir_Right, std::min(.27f, 304 * s / w), nullptr, &centre);
            ImGuiID left = 0, below = 0;
            if (!bigView)
                below = ui::DockBuilderSplitNode(centre, ImGuiDir_Down, std::min(.36f, 300 * s / h), nullptr, &centre);
            left = ui::DockBuilderSplitNode(centre, ImGuiDir_Left, std::min(.25f, 256 * s / (w - std::min(.27f * w, 304 * s))), nullptr, &centre);
            if (bigView)
                below = ui::DockBuilderSplitNode(left, ImGuiDir_Down, .45f, nullptr, &left);
            auto top = ui::DockBuilderSplitNode(centre, ImGuiDir_Up, .1f, nullptr, &centre);
            ui::DockBuilderDockWindow("Hierarchy", left);
            ui::DockBuilderDockWindow("Inspector", right);
            ui::DockBuilderDockWindow("Project", below);
            ui::DockBuilderDockWindow("Console", below);
            ui::DockBuilderDockWindow("Toolbar", top);
            if (auto node = ui::DockBuilderGetNode(top))
                node->LocalFlags |= ImGuiDockNodeFlags_NoTabBar;
            if (auto node = ui::DockBuilderGetNode(below))
                node->SelectedTabId = ImHashStr("#TAB", 4, ImHashStr("Project")); // In front, also when a question opens at the start.
            ui::DockBuilderFinish(id);
        }
        if (auto* bar = ui::FindWindowByName("Toolbar"); bar && bar->DockNode) { // Always as high as its two rows, also with a saved layout.
            bar->DockNode->SizeRef.y = barHeight();
            bar->DockNode->SetLocalFlags(bar->DockNode->LocalFlags | ImGuiDockNodeFlags_NoResizeY);
        }
        ui::PushStyleVar(ImGuiStyleVar_FramePadding, {12 * scaleFactor(), (tabHeight() - ui::GetTextLineHeight()) / 2});
        ui::PushStyleColor(ImGuiCol_Separator, rgb(0x0d1117)); // The gaps between the panels.
        ui::DockSpaceOverViewport(id, vp, ImGuiDockNodeFlags_PassthruCentralNode);
        ui::PopStyleColor();
        ui::PopStyleVar();
        if (auto* centre = ui::DockBuilderGetCentralNode(id); centre && centre->Size.x >= 16 && centre->Size.y >= 16) {
            vx = std::floor(centre->Pos.x - vp->Pos.x);
            vy = std::floor(centre->Pos.y - vp->Pos.y);
            vw = std::min(std::floor(centre->Size.x), float(width) - vx);
            vh = std::min(std::floor(centre->Size.y), float(height) - vy);
            if (vw > 10 * stripWide())
                stripAt = {vp->Pos.x + vx, vp->Pos.y + vy}, vx += stripWide(), vw -= stripWide();
        }
        toolStrip();
        fitShape();
    }
    // Folders and supported files below the working folder. Double click imports; drag onto the view or a
    // texture slot.
    static const char* assetKind(const std::string& ext) {
        if (ext == ".obj" || ext == ".stl" || ext == ".gltf" || ext == ".glb" || ext == ".fbx")
            return "model";
        if (ext == ".png" || ext == ".jpg" || ext == ".jpeg" || ext == ".bmp" || ext == ".tga" || ext == ".ppm")
            return "image";
        if (ext == ".tmx" || ext == ".map")
            return "level";
        if (ext == ".hdr")
            return "environment";
        if (ext == ".material")
            return "material";
        if (ext == ".physics")
            return "physics";
        if (ext == ".prefab")
            return "prefab";
        if (ext == ".sequence")
            return "cutscene";
        if (ext == ".anim")
            return "animation";
        if (ext == ".story")
            return "story";
        if (ext == ".states")
            return "states";
        if (ext == ".surface")
            return "surface";
        if (ext == ".brain")
            return "brain";
        if (ext == ".effect")
            return "effect";
        if (assetFolder("a" + ext) == "Audio")
            return "sound";
        return ext == ".level" ? "level" : nullptr;
    }
    // Image thumbnail for path, decoded on a worker. Invalid until ready, or when decoding failed.
    bgfx::TextureHandle thumbnailFor(const std::string& path) {
        auto [it, added] = thumbs.try_emplace(path);
        auto& t = it->second;
        t.seen = ui::GetFrameCount();
        if (added || (!t.job.valid() && t.sources.changed())) {
            int running = 0;
            for (auto& [p, other] : thumbs)
                running += other.job.valid();
            if (running > 4) { // Start at most a few decodes at a time; retry next frame.
                t.sources.checkAt = 0;
                if (added)
                    thumbs.erase(it);
                return added ? bgfx::TextureHandle BGFX_INVALID_HANDLE : t.texture;
            }
            auto file = fs::absolute(path).string();
            t.sources.files = {{file, Sources::time(file)}};
            t.job = std::async(std::launch::async, [file] { return thumbnail(readImage(file), 64); });
        }
        if (t.job.valid() && t.job.wait_for(std::chrono::seconds(0)) == std::future_status::ready) {
            if (bgfx::isValid(t.texture))
                bgfx::destroy(t.texture);
            t.texture = BGFX_INVALID_HANDLE;
            try {
                auto image = t.job.get();
                t.texture = bgfx::createTexture2D(uint16_t(image.width), uint16_t(image.height), false, 1,
                                                  bgfx::TextureFormat::RGBA8, 0,
                                                  bgfx::copy(image.pixels.data(), uint32_t(image.pixels.size())));
            } catch (const std::exception& e) {
                warn("studio", "No thumbnail for {}: {}", path, e.what());
            }
        }
        return t.texture;
    }
    void checkStagePath(const fs::path& path) const {
        if(!project || extension(path.string())!=".level")return;
        auto matchesPath=[&](const std::string& p){return fs::absolute(p).lexically_normal()==fs::absolute(path).lexically_normal();};
        if(matchesPath(project->level))throw std::runtime_error("Set a different startup scene before moving this file.");
        if(!fs::exists("game.campaign"))return;
        arcade::Campaign saved;
        saved.read();
        for(auto& stage:saved.stages)
            if(matchesPath(stage.path))throw std::runtime_error("Remove this level in Campaign and save the campaign first.");
    }
    // Renames an asset with its .meta sidecar and points open references at the new path.
    void renameAsset(const fs::path& from, const std::string& name) {
        if (name.empty() || name.find_first_of("/\\:*?\"<>|") != name.npos)
            throw std::runtime_error("Use a file name without a folder");
        if (extension(name) != extension(from.string()))
            throw std::runtime_error("Keep the " + extension(from.string()) + " extension");
        auto to = from.parent_path() / name;
        checkStagePath(from);
        moveAsset(from, to);
        foundFor.clear();
        auto old = fs::absolute(from).lexically_normal();
        auto moved = fs::absolute(to).lexically_normal().string();
        std::error_code none; // Most files have no autosave.
        fs::rename(from.string() + ".autosave", to.string() + ".autosave", none);
        auto follow = [&](std::string& open) { // An open level or cutscene saves to its new name.
            if (!open.empty() && samePath(open, old))
                open = fs::path(open).replace_filename(name).string();
        };
        for (auto& scene : scenes)
            follow(scene.file);
        follow(file);
        follow(cutPath);
        bool found = false;
        std::map<std::string, bool> known; // Undo steps repeat the same paths many times.
        auto repoint = [&](const fs::path& p) {
            auto [it, added] = known.try_emplace(p.string());
            if (added)
                it->second = samePath(p, old);
            found |= it->second;
            return it->second ? moved : it->first;
        };
        // Also the undo steps: the file cannot get its old name back by Undo.
        auto repointAll = [&](Level& now, std::vector<Level>& undone, std::vector<Level>& redone, uint64_t& changes) {
            for (auto* steps : {&undone, &redone})
                for (auto& step : *steps)
                    mapFiles(step, repoint);
            found = false;
            mapFiles(now, repoint);
            changes += found;
        };
        for (auto& scene : scenes) // The other tabs. The level of the active one is not in scenes.
            if (&scene != &scenes[active])
                repointAll(scene.level, scene.undo, scene.redo, scene.revision);
        repointAll(level, undo, redo, revision);
        gpu->request(level, jobs);
        message = "Renamed to " + name;
    }
    // Moves a file, or a folder with all in it, to the Recycle Bin. Automated runs delete it, so tests leave nothing in the bin.
    void recycle(const fs::path& file) {
        if (automated) {
            fs::remove_all(file);
            return;
        }
        std::wstring from = fs::absolute(file).wstring();
        from.append(2, L'\0'); // SHFileOperation takes a list ended by two nulls.
        SHFILEOPSTRUCTW op{};
        op.wFunc = FO_DELETE;
        op.pFrom = from.c_str();
        // Windows asks when it is too large for the bin.
        op.fFlags = FOF_ALLOWUNDO | FOF_WANTNUKEWARNING | FOF_NOCONFIRMATION | FOF_SILENT | FOF_NOERRORUI;
        if (SHFileOperationW(&op) != 0 || op.fAnyOperationsAborted)
            throw std::runtime_error("Cannot move " + file.filename().string() + " to the Recycle Bin");
    }
    static bool levelUses(Level copy, const fs::path& file) {
        bool found = false;
        mapFiles(copy, [&](const fs::path& p) {
            found |= samePath(p, file);
            return p.string();
        });
        return found;
    }
    void deleteDialog() {
        if (!deleting.empty() && !ui::IsPopupOpen("Delete asset"))
            ui::OpenPopup("Delete asset");
        Dialog dialog("Delete asset", strong);
        if (dialog.cancelled)
            deleting.clear();
        if (!dialog)
            return;
        auto root = fs::current_path();
        ui::TextWrapped("Move %s to the Recycle Bin?", fs::path(deleting).filename().string().c_str());
        if (check.enabled && users.valid()) // The UI test clicks Delete at a fixed frame; make the scan finish.
            users.wait();
        bool ready = !users.valid() || users.wait_for(std::chrono::seconds(0)) == std::future_status::ready;
        if (users.valid() && ready) {
            try {
                knownUsers = users.get();
            } catch (const std::exception& e) {
                warn("studio", "Cannot check users of {}: {}", deleting, e.what());
            }
        }
        std::string usedBy;
        if (!ready)
            ui::TextDisabled("Checking which files use it...");
        else {
            std::vector<std::string> names;
            for (auto& u : knownUsers)
                names.push_back(u.lexically_proximate(root).generic_string());
            if (levelUses(level, deleting))
                names.push_back("the open level");
            for (int i = 0; i < int(scenes.size()); i++)
                if (i != active && levelUses(scenes[i].level, deleting))
                    names.push_back("the open tab " + fs::path(scenes[i].file).filename().string());
            for (auto& name : names)
                usedBy += (usedBy.empty() ? "" : ", ") + name;
            if (names.empty())
                ui::TextDisabled("No saved level, prefab, material or model uses it.");
            else {
                const int lines = 1 + std::min<int>(int(names.size()), 8) + (names.size() > 8);
                ui::PushStyleColor(ImGuiCol_ChildBg, rgb(0x10151c));
                ui::BeginChild("used by", {0, lines * ui::GetTextLineHeightWithSpacing() + 2 * ui::GetStyle().WindowPadding.y}, ImGuiChildFlags_AlwaysUseWindowPadding);
                ui::TextColored(rgb(0xffcb76), "Used by");
                for (size_t i = 0; i < names.size() && i < 8; i++)
                    ui::TextUnformatted(names[i].c_str());
                if (names.size() > 8)
                    ui::TextDisabled("and %d more", int(names.size() - 8));
                ui::EndChild();
                ui::PopStyleColor();
                smallText("They keep their saved values, or show it as missing.");
            }
        }
        ui::Spacing();
        const int answer = dialog.answers(*this, {{"Cancel", "keep asset"}, {"Delete", "confirm delete", Look::Danger, !ready}});
        if (answer == 1) {
            try {
                fs::path file = deleting, meta = deleting + ".meta";
                checkStagePath(file);
                recycle(file);
                foundFor.clear();
                if (fs::exists(meta))
                    recycle(meta);
                if (auto t = thumbs.find(deleting); t != thumbs.end() && bgfx::isValid(t->second.texture))
                    bgfx::destroy(t->second.texture);
                thumbs.erase(deleting);
                if (auto p = previews.find(deleting); p != previews.end()) {
                    if (bgfx::isValid(p->second.target))
                        bgfx::destroy(p->second.target);
                    p->second.target = BGFX_INVALID_HANDLE;
                    if (deleting != previewing) // A loading preview keeps its entry until it finishes.
                        previews.erase(p);
                }
                message = "Deleted " + file.filename().string();
                info("studio", "Deleted {}, used by: {}", file.filename().string(), usedBy.empty() ? "nothing" : usedBy);
            } catch (const std::exception& e) {
                message = e.what();
                error("studio", "Cannot delete {}: {}", deleting, e.what());
            }
            deleting.clear();
            ui::CloseCurrentPopup();
        }
        if (answer == 0) {
            deleting.clear();
            ui::CloseCurrentPopup();
        }
    }
    void renameDialog() {
        if (!renaming.empty() && !ui::IsPopupOpen("Rename asset"))
            ui::OpenPopup("Rename asset");
        Dialog dialog("Rename asset", strong);
        if (dialog.cancelled)
            renaming.clear();
        if (!dialog)
            return;
        ui::TextDisabled("%s", renaming.c_str());
        if (ui::IsWindowAppearing())
            ui::SetKeyboardFocusHere();
        ui::SetNextItemWidth(-1);
        bool enter = ui::InputText("##new name", newName, sizeof(newName),
                                   ImGuiInputTextFlags_AutoSelectAll | ImGuiInputTextFlags_EnterReturnsTrue);
        ui::Spacing();
        const int answer = dialog.answers(*this, {{"Cancel", "keep name"}, {"Rename", "rename asset", Look::Primary}});
        if (enter || answer == 1) {
            try {
                renameAsset(renaming, newName);
            } catch (const std::exception& e) {
                message = e.what();
                error("studio", "Cannot rename {}: {}", renaming, e.what());
            }
            renaming.clear();
            ui::CloseCurrentPopup();
        }
        if (answer == 0) {
            renaming.clear();
            ui::CloseCurrentPopup();
        }
    }
    bgfx::TextureHandle previewFor(const std::string& path) {
        auto [it, added] = previews.try_emplace(path);
        auto& p = it->second;
        p.seen = ui::GetFrameCount();
        auto shown = [&] { return bgfx::isValid(p.target) ? bgfx::getTexture(p.target) : bgfx::TextureHandle BGFX_INVALID_HANDLE; };
        if (added || (!p.job.valid() && path != previewing && p.sources.changed())) {
            int running = 0;
            for (auto& [name, other] : previews)
                running += other.job.valid();
            if (running > 2) { // A few scene builds at a time; retry next frame.
                p.sources.checkAt = 0;
                if (!added)
                    return shown();
                previews.erase(it);
                return BGFX_INVALID_HANDLE;
            }
            auto file = fs::absolute(path).string();
            p.sources.files.try_emplace(file);
            for (auto& [name, time] : p.sources.files) // Before reading: a change during the load counts as one.
                time = Sources::time(name);
            p.job = std::async(std::launch::async, [file, known = p.sources.files] {
                releaseImports(); // Not the glTF file as it was.
                PreviewScene scene{previewLevel(file)};
                auto use = [&](const fs::path& used) {
                    auto name = used.string();
                    auto old = known.find(name);
                    scene.files.emplace(name, old == known.end() ? Sources::time(name) : old->second);
                    return name;
                };
                use(file);
                auto copy = scene.level;
                mapFiles(copy, use);
                auto files = scene.files;
                for (auto& [name, time] : files)
                    if (extension(name) == ".gltf")
                        for (auto& buffer : assetDependencies(name))
                            use(buffer);
                scene.camera = previewCamera(scene.level);
                if (scene.level.objects.size() == 1 && scene.level.objects[0].model == "@sphere" &&
                    scene.level.objects[0].material.texture == file) {
                    // A sphere occupies only 1/sqrt(3) of its box diagonal.
                    auto& camera = scene.camera;
                    camera.eye = camera.target + (camera.eye - camera.target) * .61f;
                    camera.nearPlane = .001f;
                }
                return scene;
            });
        }
        return shown();
    }
    // Once per frame: start the next ready preview's loads, or render the one whose loads finished.
    void updatePreviews() {
        dropPictures();
        if (previews.empty() && !surfaceOpen && !effectOpen)
            return;
        if (!previewGpu)
            previewGpu.emplace(engineRoot / "Runtime/shaders");
        previewGpu->poll();
        if (previewing.empty()) {
            for (auto& [path, p] : previews) {
                if (!p.job.valid() || p.job.wait_for(std::chrono::seconds(0)) != std::future_status::ready)
                    continue;
                try {
                    previewScene = p.job.get();
                    p.sources.files = previewScene.files;
                    p.kind = previewScene.level.plane == Plane::None ? "3D" : "2D";
                    previewGpu->request(previewScene.level, jobs);
                    previewGpu->reload(previewScene.level, jobs); // Files that it still has from an earlier preview.
                    previewing = path;
                } catch (const std::exception& e) {
                    if (bgfx::isValid(p.target))
                        bgfx::destroy(p.target);
                    p.target = BGFX_INVALID_HANDLE;
                    warn("studio", "No preview for {}: {}", path, e.what());
                }
                break;
            }
        } else if (previewGpu->pending() == 0 && !previewGpu->skyWaits()) {
            auto& p = previews[previewing];
            const uint16_t wide = p.wide ? 264 : 64, high = p.wide ? 150 : 64;
            if (bgfx::isValid(p.target))
                bgfx::destroy(p.target);
            p.target = bgfx::createFrameBuffer(wide, high, bgfx::TextureFormat::RGBA8,
                                               BGFX_TEXTURE_RT | BGFX_SAMPLER_U_CLAMP | BGFX_SAMPLER_V_CLAMP);
            auto& scene = previewScene.level;
            PostSettings post = p.wide ? scene.look : PostSettings{};
            post.ssao = false;
            if (!p.wide)
                post.bloom = 0;
            if (p.wide) // Always: an empty list also takes away those of the level before.
                previewGpu->sprites(sprites(scene, scene.matrices(), previewScene.camera, float(wide) / high));
            previewGpu->render(scene, scene.matrices(), previewScene.camera, wide, high, post, 200, p.target.idx);
            info("studio", "Rendered preview {}", fs::path(previewing).filename().string());
            previewing.clear();
        }
    }
    bool thumbnails = true;
    static constexpr std::pair<const char*, std::string_view> assetGroups[]{{"All files", ""}, {"Models", " model prefab "}, {"Pictures", " image environment "}, {"Materials", " material surface physics "},
                                                                            {"Sounds", " sound "}, {"Levels", " level "}, {"Animation and story", " cutscene animation story states effect "}};
    int assetGroup = 0;
    float pictureSide = 64;
    std::vector<std::string> favorites; // Folders, of all projects.
    void markFolder(const std::string& folder) { // Adds it, or takes it away.
        if (!std::erase(favorites, folder))
            favorites.push_back(folder);
        if (automated)
            return;
        std::ofstream out(engineRoot / "Studio.favorites");
        for (auto& f : favorites)
            out << f << '\n';
    }
    void pathBar(const fs::path& root, float room) { // Each folder down to the shown one. The first ones go when there is no room.
        std::vector<fs::path> steps{browseDir.lexically_normal()};
        while (steps.back() != root && steps.back() != steps.back().parent_path())
            steps.push_back(steps.back().parent_path());
        auto name = [&](const fs::path& p) { return p == root ? std::string("Project") : p.has_filename() ? p.filename().string() : p.string(); };
        const float arrow = ui::CalcTextSize(">").x + 2 * ui::GetStyle().ItemSpacing.x;
        size_t shown = 0;
        for (float wide = 0; shown < steps.size() && (wide += wideOf(name(steps[shown]).c_str()) + arrow) < room;)
            shown++;
        for (size_t k = shown; k-- > 0;) {
            ui::PushID(int(k));
            const auto here = steps[k]; // The click changes browseDir.
            if (flatButton(name(here).c_str()))
                browseDir = here;
            check.mark("path " + name(here));
            ui::PopID();
            ui::SameLine();
            if (k) {
                ui::TextDisabled(">");
                ui::SameLine();
            }
        }
    }
    void markTab(const char* name) { // Of a docked panel, also while another one is in front.
        if (const auto& tab = ui::GetCurrentWindow()->DC.DockTabItemRect; check.on() && tab.GetWidth() > 0)
            check.area(std::string("panel ") + name, tab.Min, tab.Max);
    }
    static void folderPicture(ImDrawList* d, ImVec2 at, float size, ImU32 color) {
        const float w = size / 2, h = size * .38f, round = size * .06f;
        d->AddRectFilled({at.x - w, at.y - h}, {at.x - w * .1f, at.y}, color, round);
        d->AddRectFilled({at.x - w, at.y - h * .65f}, {at.x + w, at.y + h}, color, round);
    }
    static void pictureName(ImDrawList* d, ImVec2 a, ImVec2 b, float y, const std::string& name) { // In the middle, and cut with dots when it is long.
        const float wide = ui::CalcTextSize(name.c_str()).x, x = std::max(a.x + 3, std::floor((a.x + b.x - wide) / 2));
        ui::RenderTextEllipsis(d, {x, y}, {b.x - 2, y + ui::GetTextLineHeight()}, b.x - 2, name.c_str(), nullptr, nullptr);
    }
    // The folders at the left of the files. A folder is read when it shows, and again after two seconds.
    std::map<fs::path, std::pair<double, std::vector<fs::path>>> knownFolders;
    fs::path treeAt; // Where the tree opened its folders for.
    const std::vector<fs::path>& foldersIn(const fs::path& folder) {
        auto& [until, inside] = knownFolders[folder];
        if (ui::GetTime() >= until) {
            inside.clear();
            std::error_code ec;
            for (auto it = fs::directory_iterator(folder, fs::directory_options::skip_permission_denied, ec); !ec && it != fs::directory_iterator() && inside.size() < 1000; it.increment(ec))
                if (std::error_code unread; it->is_directory(unread) && !it->path().filename().string().starts_with("."))
                    inside.push_back(it->path());
            std::ranges::sort(inside);
            until = ui::GetTime() + 2;
        }
        return inside;
    }
    void folderTree(const fs::path& root, std::optional<fs::path>& enter) {
        const auto here = browseDir.lexically_normal();
        const bool moved = std::exchange(treeAt, here) != here;
        const float s = scaleFactor();
        ui::PushStyleVar(ImGuiStyleVar_IndentSpacing, 14 * s);
        ui::PushStyleVar(ImGuiStyleVar_ItemSpacing, {0, 0});
        ui::PushStyleVar(ImGuiStyleVar_FramePadding, {2 * s, 3 * s});
        auto row = [&](const char* id, const std::string& name, const char* picture, ImGuiTreeNodeFlags flags) {
            ui::PushStyleColor(ImGuiCol_Text, ImVec4{}); // The arrow and the name are drawn as in the Hierarchy.
            const bool open = ui::TreeNodeEx(id, flags | ImGuiTreeNodeFlags_OpenOnArrow | ImGuiTreeNodeFlags_OpenOnDoubleClick | ImGuiTreeNodeFlags_SpanAvailWidth | ImGuiTreeNodeFlags_FramePadding, "      %s", name.c_str());
            ui::PopStyleColor();
            const auto a = ui::GetItemRectMin(), b = ui::GetItemRectMax();
            const ImVec2 at{a.x + ui::GetTreeNodeToLabelSpacing() + 7 * s, (a.y + b.y) / 2};
            const auto color = ui::GetColorU32(ImGuiCol_TextDisabled);
            *picture ? icon(ui::GetWindowDrawList(), at, picture, color, 14 * s) : folderPicture(ui::GetWindowDrawList(), at, 13 * s, color);
            auto* d = ui::GetWindowDrawList();
            if (!(flags & ImGuiTreeNodeFlags_Leaf))
                foldArrow(d, {at.x - 15 * s, at.y}, open, color, s);
            d->AddText({at.x + 11 * s, std::floor(at.y - ui::GetTextLineHeight() / 2)}, ui::GetColorU32(ImGuiCol_Text), name.c_str());
            return open;
        };
        constexpr auto leaf = ImGuiTreeNodeFlags_Leaf | ImGuiTreeNodeFlags_NoTreePushOnOpen;
        std::vector<std::pair<std::string, fs::path>> liked; // Those of this project.
        for (auto& f : favorites)
            if (const auto to = fs::path(f).lexically_relative(root); !to.empty() && *to.begin() != "..")
                liked.push_back({to == "." ? "Project" : to.generic_string(), f});
        if (!liked.empty() && row("favorites", "Favorites", "star", ImGuiTreeNodeFlags_DefaultOpen)) {
            for (auto& [name, folder] : liked) {
                row(name.c_str(), name, "", leaf);
                if (ui::IsItemClicked())
                    enter = folder;
            }
            ui::TreePop();
        }
        auto show = [&](auto& self, const fs::path& folder, const std::string& name) -> void {
            const auto& inside = foldersIn(folder);
            const auto rest = here.lexically_relative(folder);
            if (moved && folder != here && !rest.empty() && *rest.begin() != "..")
                ui::SetNextItemOpen(true);
            const bool open = row(name.c_str(), name, "", (inside.empty() ? leaf : 0) | (folder == root ? ImGuiTreeNodeFlags_DefaultOpen : 0) | (folder == here ? ImGuiTreeNodeFlags_Selected : 0));
            check.mark("tree " + name);
            if (ui::IsItemClicked() && !ui::IsItemToggledOpen())
                enter = folder;
            if (open && !inside.empty()) {
                for (auto& f : inside)
                    self(self, f, f.filename().string());
                ui::TreePop();
            }
        };
        show(show, root, "Project");
        ui::PopStyleVar(3);
    }
    void content() {
        auto root = fs::current_path();
        std::error_code ec;
        if (!fs::is_directory(browseDir, ec))
            browseDir = root;
        const bool inside = browseDir.lexically_normal() != root.lexically_normal();
        ui::BeginDisabled(!inside);
        if (button("##up", "undo", Look::Filled))
            browseDir = browseDir.parent_path();
        ui::SetItemTooltip("The folder above");
        ui::EndDisabled();
        ui::SameLine();
        const float searchWide = std::clamp(ui::GetContentRegionAvail().x * .45f, 90 * scaleFactor(), 220 * scaleFactor());
        const float searchAt = ui::GetCursorPosX() + ui::GetContentRegionAvail().x - searchWide - 3 * (ui::GetFrameHeight() + ui::GetStyle().ItemSpacing.x);
        const bool narrow = ui::GetContentRegionAvail().x < 330 * scaleFactor(); // Then the search has a row of its own.
        auto searchField = [&](float wide) {
            ui::SetNextItemWidth(wide);
            searchBox("##search", "Search assets...", search, sizeof(search));
            check.mark("search");
            ui::SetItemTooltip("Search %s and subfolders", browseDir.string().c_str());
        };
        const float buttonsAt = searchAt + searchWide + ui::GetStyle().ItemSpacing.x;
        pathBar(root.lexically_normal(), (narrow ? buttonsAt : searchAt) - ui::GetCursorPosX());
        ui::SetCursorPosX(std::max(ui::GetCursorPosX(), narrow ? buttonsAt : searchAt));
        if (!narrow) {
            searchField(searchWide);
            ui::SameLine();
        }
        const auto folder = browseDir.lexically_normal().string();
        const bool marked = std::ranges::find(favorites, folder) != favorites.end();
        if (button("##favorites", "star", marked ? Look::On : Look::Filled))
            ui::OpenPopup("Favorites");
        check.mark("favorites");
        ui::SetItemTooltip("Favorite folders");
        if (Menu menu("Favorites"); menu) {
            if (ui::MenuItem(marked ? "Take this folder away" : "Add this folder"))
                markFolder(folder);
            check.mark("mark folder");
            for (auto& f : favorites) {
                const auto to = fs::path(f).lexically_relative(root);
                if (to.empty() || *to.begin() == "..") // Of another project.
                    continue;
                if (ui::MenuItem((to == "." ? "Project" : to.generic_string()).c_str(), nullptr, f == folder))
                    browseDir = f;
                check.mark("favorite " + to.generic_string());
            }
        }
        ui::SameLine();
        if (button("##kinds", "layers", assetGroup ? Look::On : Look::Filled))
            ui::OpenPopup("Kinds");
        check.mark("kinds");
        ui::SetItemTooltip("Which files show, and how large");
        if (Menu menu("Kinds"); menu) {
            for (int i = 0; i < int(std::size(assetGroups)); i++) {
                if (ui::MenuItem(assetGroups[i].first, nullptr, assetGroup == i))
                    assetGroup = i;
                check.mark(std::string("kind ") + assetGroups[i].first);
            }
            ui::Separator();
            ui::SetNextItemWidth(-1);
            if (ui::SliderFloat("##side", &pictureSide, 40, 200, "Pictures  %.0f", ImGuiSliderFlags_AlwaysClamp))
                thumbnails = true;
            check.mark("picture size");
        }
        ui::SameLine();
        if (button("##grid", thumbnails ? "list" : "tiles", Look::Filled))
            thumbnails = !thumbnails;
        ui::SetItemTooltip(thumbnails ? "Show a list" : "Show large pictures");
        if (narrow)
            searchField(-1);
        // Case-insensitive match on the file name. A query searches subfolders too.
        std::string query = search;
        auto lower = [](std::string v) {
            for (auto& c : v)
                c = char(std::tolower(uint8_t(c)));
            return v;
        };
        query = lower(query);
        std::vector<fs::path> folders, files;
        auto consider = [&](const fs::directory_entry& e) {
            auto name = e.path().filename().string();
            if (e.is_directory(ec))
                folders.push_back(e.path());
            else if (auto* kind = assetKind(extension(name)); kind && lower(name).find(query) != std::string::npos && (!assetGroup || assetGroups[assetGroup].second.find(std::format(" {} ", kind)) != std::string_view::npos))
                files.push_back(e.path());
        };
        constexpr size_t limit = 2000;
        auto options = fs::directory_options::skip_permission_denied;
        if (query.empty()) {
            for (auto& e : fs::directory_iterator(browseDir, options, ec))
                if (!e.path().filename().string().starts_with(".") && folders.size() + files.size() < limit)
                    consider(e);
        } else if (auto key = std::format("{}\n{}\n{}", browseDir.string(), query, assetGroup); key == foundFor && ui::GetTime() < foundUntil)
            files = found;
        else {
            auto start = std::chrono::steady_clock::now();
            for (auto it = fs::recursive_directory_iterator(browseDir, options, ec), end = decltype(it)();
                 !ec && it != end && files.size() < limit; it.increment(ec)) {
                if (it->path().filename().string().starts_with(".")) {
                    it.disable_recursion_pending();
                    continue;
                }
                if (!it->is_directory(ec))
                    consider(*it);
            }
            found = files;
            foundFor = key;
            // Again after a second, or later in a large folder, so that the disk gets a small part of the time.
            foundUntil = ui::GetTime() + std::max(1., 20 * std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count());
        }
        std::sort(folders.begin(), folders.end());
        std::sort(files.begin(), files.end());
        contentShown = int(files.size());
        std::optional<fs::path> enter;
        if (ui::GetContentRegionAvail().x > 520 * scaleFactor()) {
            ui::BeginChild("##folders", {190 * scaleFactor(), 0});
            folderTree(root.lexically_normal(), enter);
            ui::EndChild();
            ui::SameLine();
        }
        ui::BeginChild("##assets");
        const float s = scaleFactor(), icon = (thumbnails ? pictureSide : 28.f) * s;
        float cell = std::max(112.f, pictureSide + 16) * scaleFactor();
        int column = 0, columns = std::max(1, int(ui::GetContentRegionAvail().x / cell));
        for (auto& f : folders) {
            auto name = f.filename().string();
            if (thumbnails && column++ % columns)
                ui::SameLine();
            ui::Selectable(("##folder" + name).c_str(), false, ImGuiSelectableFlags_AllowDoubleClick,
                           thumbnails ? ImVec2{cell - ui::GetStyle().ItemSpacing.x, icon + ui::GetTextLineHeight() + 10} : ImVec2{0, 28 * s});
            const auto a = ui::GetItemRectMin(), b = ui::GetItemRectMax();
            const float middle = (a.y + b.y) / 2, y = std::floor(middle - ui::GetTextLineHeight() / 2);
            auto* draw = ui::GetWindowDrawList();
            if (thumbnails) {
                folderPicture(draw, {(a.x + b.x) / 2, a.y + 3 + icon / 2}, icon * .75f, ui::GetColorU32(ImGuiCol_TextDisabled));
                pictureName(draw, a, b, a.y + icon + 5, name);
            } else {
                folderPicture(draw, {a.x + 18 * s, middle}, 15 * s, ui::GetColorU32(ImGuiCol_TextDisabled));
                draw->AddText({a.x + 36 * s, y}, ui::GetColorU32(ImGuiCol_Text), name.c_str());
            }
            check.mark("folder:" + name);
            if (ui::IsItemHovered() && ui::IsMouseDoubleClicked(0))
                enter = f;
        }
        for (auto& f : files) {
            auto name = query.empty() ? f.filename().string() : f.lexically_proximate(browseDir).generic_string();
            auto path = f.lexically_proximate(root).generic_string();
            const char* kind = assetKind(extension(name));
            ui::PushID(path.c_str());
            if (thumbnails && column++ % columns)
                ui::SameLine();
            ImVec2 size = thumbnails
                              ? ImVec2{cell - ui::GetStyle().ItemSpacing.x, icon + ui::GetTextLineHeight() + 10}
                              : ImVec2{0, icon};
            ui::Selectable("##item", false, ImGuiSelectableFlags_AllowDoubleClick, size);
            check.mark("asset:" + name);
            if (ui::IsItemHovered() && ui::IsMouseDoubleClicked(0))
                importModel(path);
            if (ui::BeginDragDropSource()) {
                ui::SetDragDropPayload("STUDIO_ASSET", path.data(), path.size());
                ui::Text("%s", name.c_str());
                ui::EndDragDropSource();
            }
            ui::OpenPopupOnItemClick("asset menu", ImGuiPopupFlags_MouseButtonRight);
            if (Menu menu("asset menu", Menu::Mouse); menu) {
                if (ui::MenuItem("Rename...")) {
                    renaming = path;
                    snprintf(newName, sizeof(newName), "%s", f.filename().string().c_str());
                }
                check.mark("rename");
                if (std::string(kind) == "image" && ui::MenuItem("Edit pixels"))
                    attempt([&] { openArt(path); });
                check.mark("edit pixels");
                if ((extension(path) == ".wav" || extension(path) == ".material") && !keptRecipe(path).empty() && ui::MenuItem("Open in its maker"))
                    attempt([&] { openMade(path); });
                check.mark("open maker");
                if (ui::MenuItem("Select objects that use it", nullptr, false, !sim))
                    selectUsers(path);
                check.mark("select users");
                if (ui::MenuItem("Inspect dependencies"))
                    inspect(path);
                check.mark("inspect asset");
                ui::Separator();
                if (dangerItem("Delete...")) {
                    deleting = path;
                    knownUsers.clear();
                    users = std::async(std::launch::async, [root = fs::current_path(), file = fs::absolute(path)] {
                        return findDependents(root, file);
                    });
                }
                check.mark("delete");
            }
            // Thumbnails for images, rendered previews for models, prefabs and materials, only for rows in view.
            std::string type = kind;
            bool image = (type == "image" && !thumbnails) || type == "environment",
                 rendered = (type == "image" && thumbnails) || type == "model" || type == "prefab" || type == "material" || type == "surface";
            auto texture = !ui::IsItemVisible() ? bgfx::TextureHandle BGFX_INVALID_HANDLE
                           : image              ? thumbnailFor(path)
                           : rendered           ? previewFor(path)
                                                : bgfx::TextureHandle BGFX_INVALID_HANDLE;
            // Drawn over the row's Selectable, so the row stays one item for clicks, drags and layout.
            auto a = ui::GetItemRectMin(), b = ui::GetItemRectMax();
            auto* draw = ui::GetWindowDrawList();
            auto origin = thumbnails ? ImVec2{(a.x + b.x - icon) * .5f, a.y + 3} : a;
            if (thumbnails)
                draw->AddRectFilled(origin, {origin.x + icon, origin.y + icon}, ui::GetColorU32(rgb(0x242b38)), 4);
            const float inset = thumbnails ? 0 : 3 * s; // Rows of a list touch, so their pictures are smaller.
            if (!bgfx::isValid(texture))
                this->icon(draw, {origin.x + icon / 2 + (thumbnails ? 0 : 4 * s), origin.y + icon / 2}, image ? "image" : type == "sound" ? "sound" : type == "material" || type == "surface" ? "layers" : type == "model" || type == "prefab" ? "cube" : "file", ui::GetColorU32(ImGuiCol_TextDisabled), (thumbnails ? 28 : 16) * s);
            else
                // Render targets read bottom-up where the origin is bottom left (OpenGL).
                draw->AddImage(host::uiPicture(texture), {origin.x + inset + (thumbnails ? 0 : 4 * s), origin.y + inset},
                               {origin.x + icon - inset + (thumbnails ? 0 : 4 * s), origin.y + icon - inset},
                               {0, rendered && bgfx::getCaps()->originBottomLeft ? 1.f : 0.f},
                               {1, rendered && bgfx::getCaps()->originBottomLeft ? 0.f : 1.f});
            float textY = a.y + (icon - ui::GetTextLineHeight()) / 2, kindX = std::max(a.x + icon + 40, b.x - ui::CalcTextSize(kind).x - 10 * s);
            if (thumbnails)
                textY = origin.y + icon + 2;
            bool showKind = !thumbnails && b.x - a.x > 275 * scaleFactor();
            if (!showKind)
                kindX = b.x;
            ui::SetItemTooltip("%s  /  %s", path.c_str(), kind);
            if (thumbnails)
                pictureName(draw, a, b, textY, name);
            else {
                draw->PushClipRect(a, {kindX - 8, b.y}, true);
                draw->AddText({a.x + 36 * s, textY}, ui::GetColorU32(ImGuiCol_Text), name.c_str());
                draw->PopClipRect();
            }
            if (showKind)
                draw->AddText({kindX, textY}, ui::GetColorU32(ImGuiCol_TextDisabled), kind);
            ui::PopID();
        }
        if (files.empty() && !query.empty())
            ui::TextDisabled("No files match \"%s\".", search);
        else if (files.empty() && assetGroup)
            ui::TextDisabled("No %s in this folder.", assetGroups[assetGroup].first);
        ui::EndChild();
        renameDialog();
        deleteDialog();
        if (enter)
            browseDir = *enter;
    }
    static std::optional<std::string> droppedAsset(bool accept) {
        auto* p = accept ? ui::AcceptDragDropPayload("STUDIO_ASSET") : ui::GetDragDropPayload();
        if (!p || !p->IsDataType("STUDIO_ASSET"))
            return {};
        return std::string(static_cast<const char*>(p->Data), size_t(p->DataSize));
    }
    void put(Object o, int parent) { // As the last object, and selected.
        if (parent >= 0) { // At its parent, and not stretched by it.
            const auto poses = level.matrices();
            auto* m = poses[parent].m;
            auto size = [&](int k) { return std::max(length(Vec3{m[k], m[k + 1], m[k + 2]}), 1e-4f); };
            const auto s = o.transform.scale;
            o.parent = parent, o.transform = {{}, {}, {s.x / size(0), s.y / size(4), s.z / size(8)}};
        }
        Level next = level;
        next.objects.push_back(std::move(o));
        replace(std::move(next), int(level.objects.size()));
    }
    void add(std::string model, int parent = -1) {
        if (level.plane != Plane::None && extension(model) == ".png")
            return addFlat("Sprite", model);
        Object o;
        const bool picture = extension(model) == ".png";
        auto* shape = findShape(model);
        o.name = shape ? shape->name : model.empty() ? "Group" : fs::path(model).stem().string();
        o.model = model;
        o.transform.position = {0, 3.8f, 0};
        if (picture)
            o.material.texture = model, o.material.metallic = 0, o.material.roughness = 1;
        if (parent < 0 && (shape || picture)) { // On the ground where the view points, next to what is there already.
            float low = 0;
            for (auto& v : readModel(model))
                low = std::min(low, v.pos.y);
            const auto poses = level.matrices();
            const auto prop = [](const Object& other) { // Another new shape, not a floor or a wall.
                auto& s = other.transform.scale;
                return (findShape(other.model) || extension(other.model) == ".png") && std::max({s.x, s.y, s.z}) < 3;
            };
            Vec3 place = camera.target;
            for (size_t i = 0; i < poses.size(); i++)
                if (auto& m = poses[i].m; prop(level.objects[i]) && std::hypot(m[12] - place.x, m[14] - place.z) < 1.1f)
                    place.x = m[12] + 1.3f, i = size_t(-1); // Each step goes right, so this ends.
            o.transform.position = surfaceBelow(level, poses, place) - Vec3{0, low, 0};
        }
        put(std::move(o), parent);
    }
#include "personal.inl"
#include "history.inl"
#include "project.inl"
#include "viewport.inl"
#include "help.inl"
#include "lessons.inl"
#include "director.inl"
#include "campaign.inl"
#include "shooter.inl"
#include "game.inl"
#include "collider_edit.inl"
#include "shaping.inl"
#include "posing.inl"
#include "fields.inl"
#include "tools.inl"
#include "developer.inl"
#include "terrain.inl"
#include "placing.inl"
#include "components.inl"
#include "collector.inl"
#include "maker.inl"
#include "channelpack.inl"
#include "playtest.inl"
#include "explorer.inl"
#include "details.inl"
#include "screens.inl"
#include "flat.inl"
#include "graph.inl"
#include "story.inl"
#include "states.inl"
#include "surfaces.inl"
#include "effects.inl"
#include "packages.inl"
#include "owntools.inl"
#include "mixer.inl"
#include "lookback.inl"
#include "frames.inl"
#include "addons.inl"
#include "brain.inl"
#include "walking.inl"
#include "timeline.inl"
#include "filming.inl"
#include "animator.inl"
#include "pixels.inl"
#include "look.inl"
#include "hub.inl"
#include "hierarchy.inl"
#include "workspace.inl"
    template <class Get> void vectorFields(const char* mark, const char* label, Vec3& v, float speed, bool scale, Get get, int how) {
        axes(label, &v.x, speed, scale ? .01f : 0, scale ? 10000.f : 0, "%.2f", [&](int i) {
            changed();
            check.mark(std::string(mark) + "XYZ"[i]);
            ui::SetItemTooltip("%s  /  %c", label, "XYZ"[i]);
        }, [&](int i) { shared([get, i](auto& x) -> auto& { return (&get(x).x)[i]; }, how | fieldPart); });
        Field all = fieldOf(get, how); // The name of the row: the three together.
        compareField(all);
        markField(all, rowLabel);
    }
    // What the Inspector changed on the primary object goes to the rest of the selection, field by field.
    void shareEdit(const Object& was, const std::vector<Field>& typed) { // typed: fields that differed. All get the value, also when the primary had it.
        const Object now = level.objects[selected];
        Level next = level;
        bool any = false;
        for (int i : chosen()) {
            if (i == selected)
                continue;
            auto& o = next.objects[i];
            for (auto& f : typed)
                if (f.get(o))
                    f.put(o, *f.get(now)), any = true;
            auto each = [&](auto... get) {
                (..., [&] {
                    if (!(get(was) == get(now)))
                        get(o) = get(now), any = true;
                }());
            };
            each(FIELD(visible), FIELD(cast));
            each(FIELD(transform.rotation.x), FIELD(transform.rotation.y), FIELD(transform.rotation.z));
            each(FIELD(transform.scale.x), FIELD(transform.scale.y), FIELD(transform.scale.z));
            each(FIELD(materialFile), FIELD(material.color.r), FIELD(material.color.g), FIELD(material.color.b), FIELD(material.metallic), FIELD(material.roughness));
            each(FIELD(material.texture), FIELD(material.surface), FIELD(material.normal), FIELD(material.occlusion), FIELD(material.emission), FIELD(material.graph));
            each(FIELD(material.emissive.r), FIELD(material.emissive.g), FIELD(material.emissive.b), FIELD(material.normalScale), FIELD(material.occlusionStrength));
            for (auto& v : materialValues)
                each([&](auto& x) -> auto& { return x.material.*v.value; });
            if (!o.terrain && !now.terrain)
                each(FIELD(impostor), FIELD(impostorAbove), FIELD(body), FIELD(trigger), FIELD(collider));
            each(FIELD(physicsFile), FIELD(mass), FIELD(friction), FIELD(bounce), FIELD(layer), FIELD(collides));
            if (!o.sound.file.empty())
                each(FIELD(sound.start), FIELD(sound.loop), FIELD(sound.channel), FIELD(sound.volume), FIELD(sound.reach), FIELD(sound.vary), FIELD(sound.bus));
            o.transform.scale = allowedScale(o, o.transform.scale);
            if (was.components.size() != now.components.size())
                continue; // Added or removed: that is for the primary alone.
            for (size_t k = 0; k < now.components.size(); k++) {
                auto &a = was.components[k], &b = now.components[k];
                auto same = std::ranges::find(o.components, b.type, &Component::type);
                if (a == b || a.type != b.type || same == o.components.end())
                    continue;
                for (auto& [field, value] : b.values)
                    if (auto old = a.values.find(field); old == a.values.end() || old->second != value)
                        same->values[field] = value;
                if (a.file != b.file)
                    same->file = b.file;
                if (a.text != b.text)
                    same->text = b.text;
                any = true;
            }
        }
        if (!any)
            return;
        try {
            next.validate();
            level = std::move(next);
        } catch (const std::exception& e) {
            message = "Only " + now.name + " changed: " + e.what();
        }
    }
    void inspector() {
        std::optional<Object> was;
        if (!sim && selection.size() > 1 && !level.objects.empty())
            was = level.objects[selected];
        const int primary = selected;
        fieldsOn = !sim && !level.objects.empty();
        fieldPrefab = fieldsOn ? prefabPart(level, selected) : nullptr;
        fieldsTyped.clear();
        inspectorFields();
        fieldsOn = false;
        if (was && selection.size() > 1 && selected == primary) // Else something replaced the scene.
            shareEdit(*was, fieldsTyped);
        if (!sim) {
            fieldPrefab = level.objects.empty() ? nullptr : prefabPart(level, selected);
            fieldMenu();
        }
    }
    void inspectorFields() {
        ui::PushItemWidth(-1);
        if (!level.objects.empty()) {
            auto& o = level.objects[selected];
            auto& t = o.transform;
            if (selection.size() > 1)
                ui::TextWrapped("%d selected. A change goes to all of them, but not the name or the position.", int(selection.size()));
            if (sim) {
                ui::PushFont(strong, 0);
                ui::TextUnformatted(o.name.c_str());
                ui::PopFont();
                ui::TextDisabled("Stop the game to change this object.");
                if (o.body == Body::Dynamic && ui::Button("Apply impulse"))
                    sim->impulse(selected, {1, 5, 0});
            } else {
                icon(ui::GetWindowDrawList(), {ui::GetCursorScreenPos().x + 8 * scaleFactor(), ui::GetCursorScreenPos().y + ui::GetFrameHeight() / 2}, kindOf(o).first, ui::GetColorU32(rgb(kindOf(o).second)), 16 * scaleFactor());
                ui::SetCursorPosX(ui::GetCursorPosX() + 24 * scaleFactor());
                char name[192];
                snprintf(name, sizeof(name), "%s", o.name.c_str());
                ui::SetNextItemWidth(-ui::GetFrameHeight() - ui::GetStyle().ItemSpacing.x);
                if (ui::InputText("##name", name, sizeof(name)))
                    o.name = name;
                changed();
                check.mark("object name");
                if (ui::IsItemDeactivatedAfterEdit() && size_t(selected) < before.objects.size())
                    tellRenamed(selected, before.objects[size_t(selected)].name);
                ui::SameLine();
                if (button("##object menu", "more", Look::Filled))
                    ui::OpenPopup("Object menu");
                check.mark("object menu");
                std::function<void()> run; // After the popup: it replaces the scene.
                if (Menu menu("Object menu"); menu) {
                    if (ui::MenuItem("Save as GLB..."))
                        run = [this] {
                            if (auto path = pickFile("GLB model\0*.glb\0", true, "glb"); !path.empty())
                                saveGlb(path);
                        };
                    ui::SetItemTooltip("The shapes, materials and pictures of the selection and all in it, for Blender and other programs");
                    if (ui::MenuItem("Save for a 3D printer..."))
                        run = [this] {
                            if (auto path = pickFile("STL model\0*.stl\0", true, "stl"); !path.empty())
                                saveStl(path);
                        };
                    check.mark("save stl");
                    ui::SetItemTooltip("The shapes of the selection and all in it, as one STL file in millimeters");
                    if (o.prefab.empty()) {
                        if (ui::MenuItem("Save as prefab..."))
                            run = [this] {
                                auto path = pickFile(prefabs, true, "prefab");
                                if (path.empty())
                                    return;
                                savePrefab(level, selected, path);
                                Level next = level;
                                linkPrefab(next, selected, path);
                                replace(std::move(next), selected);
                                message = "Saved prefab " + fs::path(path).filename().string();
                            };
                    } else {
                        if (ui::MenuItem("Apply to prefab"))
                            run = [this] { // Writes this instance to the file and updates all instances.
                                auto& o = level.objects[selected];
                                FileStep step{0, fs::absolute(o.prefab).string(), readFile(o.prefab)};
                                savePrefab(level, selected, o.prefab);
                                step.after = readFile(o.prefab);
                                Level next = level;
                                linkPrefab(next, selected, o.prefab);
                                refreshPrefabs(next, false);
                                auto key = std::pair{o.name, o.prefab};
                                int found = selected;
                                for (int i = 0; i < int(next.objects.size()); i++)
                                    if (std::pair{next.objects[i].name, next.objects[i].prefab} == key)
                                        found = i;
                                replace(std::move(next), found);
                                step.at = undo.size() - 1, fileSteps.push_back(std::move(step));
                                message = "Applied to " + fs::path(key.second).filename().string();
                            };
                        check.mark("apply prefab");
                        if (ui::MenuItem("Reset to prefab", nullptr, false, !prefabChanges(level, selected).empty()))
                            run = [this] { // As the file has it, without the changes of this instance.
                                Level next = level;
                                next.objects[selected].parts.reset();
                                refreshPrefabs(next, false);
                                replace(std::move(next), selected);
                            };
                        check.mark("reset prefab");
                        if (ui::MenuItem("Unlink from prefab"))
                            run = [this] {
                                Level next = level;
                                next.objects[selected].prefab.clear();
                                replace(std::move(next), selected);
                            };
                    }
                }
                if (run) {
                    run();
                    ui::PopItemWidth();
                    return;
                }
                if (!o.prefab.empty()) {
                    field("Prefab");
                    ui::TextUnformatted(fs::path(o.prefab).filename().string().c_str());
                    ui::SetItemTooltip("%s", o.prefab.c_str());
                    if (auto changes = prefabChanges(level, selected); !changes.empty()) {
                        field("Changed here");
                        ui::TextUnformatted(changes.size() == 1 ? changes[0].c_str() : std::format("{} objects", changes.size()).c_str());
                        std::string all;
                        for (auto& c : changes)
                            all += c + "\n";
                        ui::SetItemTooltip("%sThis instance keeps these when the prefab changes.", all.c_str());
                    }
                }
                if(tactical) ui::TextDisabled("FPS roles in Tools > Match Designer"); else rolePicker(o);
                shared(FIELD(visible));
                tick("Visible", &o.visible);
                changed();
                if(ui::GetContentRegionAvail().x>193*scaleFactor())ui::SameLine();
                shared(FIELD(cast));
                tick("Cast shadow", &o.cast);
                changed();
                if (!o.terrain && !o.model.empty() && o.details.empty()) {
                    shared(FIELD(impostor));
                    tick("Impostor when far", &o.impostor);
                    if (ui::IsItemHovered())
                        ui::SetTooltip("Far away, draw pictures of the object in place of its mesh.\nFor trees and rocks that repeat. Uses about 23 MB for each model.");
                    changed();
                }
                if (!o.terrain && !o.model.empty() && (o.details.empty() ? o.impostor : std::ranges::any_of(o.details, [](auto& s) { return s.show == DetailStep::Show::Impostor; }))) {
                    shared(FIELD(impostorAbove));
                    tick("Pictures from above only", &o.impostorAbove);
                    ui::SetItemTooltip("Sharper from above and from the side, with the same memory.\nFrom more than 10 degrees below, the mesh shows.\nNot for things that hang over the player.");
                    changed();
                }
                bool placing = section("Transform", true);
                check.mark("transform");
                if (placing) {
                vectorFields("Position", "Position (m)", t.position, .025f, false, FIELD(transform.position), fieldOwn | fieldPlace);
                vectorFields("Rotation", "Rotation (rad)", t.rotation, .015f, false, FIELD(transform.rotation), fieldPlace);
                if (o.model == "@sphere") {
                    field("Scale");
                    shared(FIELD(transform.scale), fieldPlace);
                    if (ui::DragFloat("##scale", &t.scale.x, .02f, .01f, 10000, "%.2f",
                                      ImGuiSliderFlags_AlwaysClamp))
                        t.scale.z = t.scale.y = t.scale.x;
                    changed();
                } else
                    vectorFields("Scale", "Scale", t.scale, .02f, true, FIELD(transform.scale), fieldPlace);
                }
                const float right = ui::GetCursorPosX() + ui::GetContentRegionAvail().x;
                bool lookShown = section("Material", true, ImGuiTreeNodeFlags_AllowOverlap);
                check.mark("material");
                if (moreButton("##material menu", right))
                    ui::OpenPopup("Material menu");
                check.mark("material menu");
                if (Menu menu("Material menu"); menu) {
                    if (edgeMenu())
                        run = [this] { addEdgeDecals(); };
                    if (o.materialFile.empty()) {
                        if (ui::MenuItem("Save as material..."))
                            run = [this] {
                                auto path = pickFile(materials, true, "material");
                                if (path.empty())
                                    return;
                                shareMaterial(level.objects[selected].material, path);
                                importModel(path); // Links every selected object to the new file.
                            };
                    } else if (ui::MenuItem("Detach from the file"))
                        run = [this] { // The selection keeps its values as its own material.
                            Level next = level;
                            auto keep = selection;
                            for (int i : chosen())
                                next.objects[i].materialFile.clear();
                            replace(std::move(next), selected);
                            selection = keep;
                        };
                }
                if (run) {
                    attempt(run);
                    ui::PopItemWidth();
                    return;
                }
                if (lookShown) {
                    auto& m = o.material;
                    if (!o.materialFile.empty()) {
                        int users = int(std::count_if(level.objects.begin(), level.objects.end(),
                                                      [&](auto& x) { return x.materialFile == o.materialFile; }));
                        field("File");
                        ui::Text("%s, %d %s", fs::path(o.materialFile).filename().string().c_str(), users,
                                 users == 1 ? "object" : "objects");
                    }
                    field("Color");
                    shared(FIELD(material.color), fieldMaterial);
                    ui::ColorEdit3("##tint", &m.color.r);
                    changed();
                    shared(FIELD(material.metallic), fieldMaterial);
                    slider("##metal", &m.metallic, 0, 1, "Metallic  %.2f", ImGuiSliderFlags_AlwaysClamp);
                    changed();
                    shared(FIELD(material.roughness), fieldMaterial);
                    slider("##rough", &m.roughness, .08f, 1, "Roughness  %.2f", ImGuiSliderFlags_AlwaysClamp);
                    changed();
                    if (o.terrain && ui::Button("Sculpt and paint..."))
                        terrainOpen = true;
                    if (!o.terrain)
                        field("Texture");
                    bool pickTexture = !o.terrain && ui::Button(m.texture.empty() ? "Choose..." : fs::path(m.texture).filename().string().c_str());
                    check.mark("texture");
                    if (!o.terrain && ui::BeginDragDropTarget()) {
                        auto tex = droppedAsset(true);
                        ui::EndDragDropTarget();
                        if (tex && std::string(assetKind(extension(*tex)) ? assetKind(extension(*tex)) : "") == "image") {
                            setTexture(*tex);
                            ui::PopItemWidth();
                            return;
                        }
                    }
                    if (pickTexture) {
                        auto tex = pickFile(images);
                        if (!tex.empty()) {
                            setTexture(tex);
                            ui::PopItemWidth();
                            return;
                        }
                    }
                    if (!o.terrain && !m.texture.empty())
                        ui::SameLine();
                    if (!o.terrain && !m.texture.empty() && flatButton("Clear")) {
                        setTexture("");
                        ui::PopItemWidth();
                        return;
                    }
                }
                if (!o.terrain && maps(o.material)) { ui::PopItemWidth(); return; }
                if (std::exchange(showBody, false))
                    ui::SetNextItemOpen(true);
                bool bodyShown = section("Body and parent");
                check.mark("body");
                if (bodyShown) {
                    if (o.role==GameRole::None && o.parent < 0 && (!o.model.empty() || holdsModel(selected))) {
                        int body = int(o.body);
                        field("Body");
                        shared(FIELD(body), fieldNoMenu);
                        if (combo("##body", &body, o.terrain ? "No body\0Static\0" : "No body\0Static\0Dynamic\0")) {
                            history(level);
                            setBody(o, Body(body));
                            dropJoints();
                        }
                        fieldDone();
                        if (body) {
                            collisionFields(o);
                            shared(FIELD(mass));
                            slider("##mass", &o.mass, .1f, 100, "Mass  %.1f kg", ImGuiSliderFlags_AlwaysClamp);
                            check.mark("mass");
                            changed();
                            physicsFields(o);
                            shared(FIELD(friction), fieldPhysics);
                            slider("##friction", &o.friction, 0, 2, "Friction  %.2f", ImGuiSliderFlags_AlwaysClamp);
                            check.mark("friction");
                            changed();
                            shared(FIELD(bounce), fieldPhysics);
                            slider("##bounce", &o.bounce, 0, 1, "Bounce  %.2f", ImGuiSliderFlags_AlwaysClamp);
                            changed();
                            if (o.body == Body::Dynamic)
                                jointFields(o);
                        }
                    }
                    if(o.role!=GameRole::None)ui::TextWrapped("Gameplay roles manage collision settings. Select None to edit the body.");
                    if (o.body == Body::None)
                        field("Parent");
                    bool parents = o.body == Body::None && beginCombo("##parent", o.parent == -1 ? "Root" : level.objects[o.parent].name.c_str());
                    check.mark("parent");
                    if (parents) {
                        std::optional<int> wanted;
                        std::vector<bool> inside(level.objects.size()); // The object and what it holds.
                        for (int i = -1; i < int(level.objects.size()); i++) {
                            if (i >= 0 && (inside[i] = i == selected || (level.objects[i].parent >= 0 && inside[level.objects[i].parent])))
                                continue;
                            ui::PushID(i);
                            if (ui::Selectable(i < 0 ? "Root" : level.objects[i].name.c_str(),
                                               i == o.parent))
                                wanted = i;
                            check.mark("parent:" + std::to_string(i));
                            ui::PopID();
                        }
                        ui::EndCombo();
                        if (wanted)
                            reparent({selected}, *wanted); // Last: o is another object after this.
                    }
                }
            }
        }
        if (!sim && !level.objects.empty())
            detailFields(level.objects[selected]);
        if (section("Scene", true))
            planeField();
        const bool lit = section("Lighting");
        check.mark("lighting");
        if (lit) {
            setting(FIELD(shadows));
            tick("Sun shadows", &level.shadows);
            changed();
            field("Sun direction");
            setting(FIELD(sun));
            if (ui::DragFloat3("##sun", &level.sun.x, .015f, -5, 5))
                level.sun.y = std::max(level.sun.y, .05f);
            changed();
            setting(FIELD(sunlight));
            slider("##power", &level.sunlight, 0, 10, "Sun  %.2f", ImGuiSliderFlags_AlwaysClamp);
            changed();
            field("Sun color");
            check.mark("sun color");
            setting(FIELD(sunColor));
            ui::ColorEdit3("##suncolor", &level.sunColor.r);
            changed();
            setting(FIELD(shadowDistance));
            slider("##distance", &level.shadowDistance, 5, 500, "Shadow distance  %.0f m",
                            ImGuiSliderFlags_Logarithmic | ImGuiSliderFlags_AlwaysClamp);
            changed();
            const char* types[] = {"Directional", "Point", "Spot"};
            for (size_t i = 0; i < level.lights.size(); i++) {
                auto& l = level.lights[i];
                ui::PushID(int(i));
                ui::Separator();
                int type = int(l.type);
                ui::SetNextItemWidth(ui::GetContentRegionAvail().x - 70);
                lightSetting(i, FIELD(type));
                if (combo("##type", &type, types, 3)) {
                    history(level);
                    l.type = Light::Type(type);
                }
                fieldDone();
                ui::SameLine();
                if (ui::Button("Remove")) {
                    history(level);
                    level.lights.erase(level.lights.begin() + i);
                    ui::PopID();
                    break;
                }
                if (l.type != Light::Type::Directional) {
                    field("Position");
                    lightSetting(i, FIELD(position), true);
                    ui::DragFloat3("##position", &l.position.x, .05f);
                    changed();
                }
                if (l.type != Light::Type::Point) {
                    field("Direction");
                    lightSetting(i, FIELD(direction), true);
                    ui::DragFloat3("##direction", &l.direction.x, .015f, -1, 1);
                    changed();
                    if (std::abs(l.direction.x) + std::abs(l.direction.y) + std::abs(l.direction.z) < 1e-3f)
                        l.direction = {0, -1, 0}; // A light needs a direction.
                }
                field("Color");
                lightSetting(i, FIELD(color));
                ui::ColorEdit3("##color", &l.color.r);
                changed();
                lightSetting(i, FIELD(intensity));
                slider("##intensity", &l.intensity, 0, l.type == Light::Type::Directional ? 10.f : 200.f,
                                "Intensity  %.2f", ImGuiSliderFlags_AlwaysClamp);
                changed();
                if (l.type != Light::Type::Directional) {
                    lightSetting(i, FIELD(range));
                    slider("##range", &l.range, 0, 100, l.range > 0 ? "Range  %.1f m" : "Range  unlimited",
                                    ImGuiSliderFlags_AlwaysClamp);
                    changed();
                }
                if (l.type == Light::Type::Spot) {
                    lightSetting(i, FIELD(outer));
                    ui::SliderAngle("##outer", &l.outer, 1, 89, named("Outer cone  %.0f deg"));
                    changed();
                    lightSetting(i, FIELD(inner));
                    ui::SliderAngle("##inner", &l.inner, 0, 89, named("Inner cone  %.0f deg"));
                    changed();
                    l.inner = std::min(l.inner, l.outer);
                }
                if (l.type != Light::Type::Directional) {
                    lightSetting(i, FIELD(shadows));
                    tick("Shadows", &l.shadows);
                    ui::SetItemTooltip("The nearest lights in view get shadows: 16 spots, or 2 points and 4 spots.");
                    changed();
                }
                lightSetting(i, FIELD(channel));
                slider("##channel", &l.channel, 0, 64, l.channel ? "On with  channel %d" : "On with  always", ImGuiSliderFlags_AlwaysClamp);
                ui::SetItemTooltip("While the scene plays, a Switch or a Day component can turn the light on.");
                changed();
                ui::PopID();
            }
            ui::Separator();
            field("Environment");
            ui::TextUnformatted(level.environment.empty() ? "Sky colors" : fs::path(level.environment).filename().string().c_str());
            setting(FIELD(ambient));
            slider("##ambient", &level.ambient, 0, 4, "Ambient  %.2f", ImGuiSliderFlags_AlwaysClamp);
            changed();
            if (level.environment.empty()) {
                // The environment is rebuilt on a job when no control is active (see frame()).
                for (auto [label, c] : {std::pair{"Zenith", &Level::zenith}, {"Horizon", &Level::horizon}, {"Ground", &Level::ground}}) {
                    field(label);
                    setting([c](auto& x) -> auto& { return x.*c; });
                    ui::ColorEdit3((std::string("##") + label).c_str(), &(level.*c).r);
                    changed();
                }
            }
            else {
                setting(FIELD(turn));
                slider("##turn", &level.turn, -180, 180, "Turned  %.0f deg", ImGuiSliderFlags_AlwaysClamp); // Built again as the colors are.
                check.mark("environment turn");
                changed();
            }
            if (level.environment.empty()) {
                slider("##haze", &skyHaze, 2, 10, "Haze  %.1f", ImGuiSliderFlags_AlwaysClamp);
                if (ui::Button("Real sky"))
                    history(level), realSky(level, skyHaze);
                check.mark("real sky");
                ui::SetItemTooltip("Gives the sun, the zenith and the horizon the colors that they have in nature when the sun stands there.");
                ui::SameLine();
            }
            if (ui::Button("Environment...")) {
                auto file = pickFile(environments);
                if (!file.empty()) {
                    Level next = level;
                    next.environment = file;
                    replace(std::move(next), selected);
                }
            }
            if (!level.environment.empty()) {
                ui::SameLine();
                if (ui::Button("Use sky")) {
                    Level next = level;
                    next.environment.clear();
                    replace(std::move(next), selected);
                }
            }
            if (level.lights.size() < 128 && ui::Button("+ Light")) {
                history(level);
                Light l;
                l.position = camera.target;
                l.position.y += 2;
                level.lights.push_back(l);
            }
        }
        const bool renderingShown = section("Rendering");
        check.mark("rendering");
        if (renderingShown) {
            auto& look = level.look; // Saved in the level.
            setting(FIELD(look.exposure));
            slider("##exposure", &look.exposure, .1f, 8, "Exposure  %.2f", ImGuiSliderFlags_Logarithmic | ImGuiSliderFlags_AlwaysClamp);
            check.mark("exposure");
            changed();
            setting(FIELD(look.bloom));
            slider("##bloom", &look.bloom, 0, 1, "Bloom  %.2f", ImGuiSliderFlags_AlwaysClamp);
            check.mark("bloom");
            changed();
            setting(FIELD(look.threshold));
            slider("##threshold", &look.threshold, 0, 8, "Bloom threshold  %.2f", ImGuiSliderFlags_AlwaysClamp);
            changed();
            setting(FIELD(look.contrast));
            slider("##contrast", &look.contrast, .5f, 2, "Contrast  %.2f", ImGuiSliderFlags_AlwaysClamp);
            changed();
            setting(FIELD(look.saturation));
            slider("##saturation", &look.saturation, 0, 2, "Saturation  %.2f", ImGuiSliderFlags_AlwaysClamp);
            changed();
            setting(FIELD(look.vignette));
            slider("##vignette", &look.vignette, 0, 1, "Dark corners  %.2f", ImGuiSliderFlags_AlwaysClamp);
            changed();
            field("Tint");
            setting(FIELD(look.tint));
            ui::ColorEdit3("##grade", &look.tint.r);
            changed();
            setting(FIELD(look.warmth));
            slider("##warmth", &look.warmth, -1, 1, "Warmth  %.2f", ImGuiSliderFlags_AlwaysClamp);
            changed();
            ui::SetItemTooltip("White balance. Left: colder light, as in winter. Right: warmer light, as in the evening.");
            setting(FIELD(look.magenta));
            slider("##magenta", &look.magenta, -1, 1, "Green to magenta  %.2f", ImGuiSliderFlags_AlwaysClamp);
            changed();
            field("Dark parts");
            setting(FIELD(look.shade));
            ui::ColorEdit3("##shade", &look.shade.r);
            changed();
            ui::SetItemTooltip("The color of the shadows, such as blue. White: as they are.");
            field("Bright parts");
            setting(FIELD(look.shine));
            ui::ColorEdit3("##shine", &look.shine.r);
            changed();
            ui::SetItemTooltip("The color of what is bright, such as orange. White: as it is.");
            setting(FIELD(look.adapt));
            slider("##adapt", &look.adapt, 0, 1, look.adapt > 0 ? "Exposure follows the scene  %.2f" : "Exposure stays", ImGuiSliderFlags_AlwaysClamp);
            changed();
            setting(FIELD(look.shafts));
            slider("##shafts", &look.shafts, 0, 10, look.shafts > 0 ? "God rays  %.2f" : "God rays  off", ImGuiSliderFlags_Logarithmic | ImGuiSliderFlags_AlwaysClamp);
            changed();
            setting(FIELD(look.focus));
            slider("##focus", &look.focus, 0, 500, look.focus > 0 ? "Sharp at  %.1f m" : "All is sharp", ImGuiSliderFlags_Logarithmic | ImGuiSliderFlags_AlwaysClamp);
            changed();
            if (look.focus > 0) {
                setting(FIELD(look.blur));
                slider("##blur", &look.blur, 0, 1, "Blur of the rest  %.2f", ImGuiSliderFlags_AlwaysClamp);
                changed();
            }
            setting(FIELD(look.motion));
            slider("##motion", &look.motion, 0, 1, look.motion > 0 ? "Motion blur  %.2f" : "Motion blur  off", ImGuiSliderFlags_AlwaysClamp);
            changed();
            setting(FIELD(look.mirrors));
            slider("##mirrors", &look.mirrors, 0, 1, look.mirrors > 0 ? "Reflections  %.2f" : "Reflections  off", ImGuiSliderFlags_AlwaysClamp);
            changed();
            ui::SetItemTooltip("Smooth things show what else is in the picture. Things outside it do not show.");
            setting(FIELD(look.contact));
            slider("##contact", &look.contact, 0, 1, look.contact > 0 ? "Contact shadows  %.2f" : "Contact shadows  off", ImGuiSliderFlags_AlwaysClamp);
            changed();
            ui::SetItemTooltip("Short shadows of the sun where things touch: under small things, feet and edges.");
            setting(FIELD(look.ink));
            slider("##ink", &look.ink, 0, 1, look.ink > 0 ? "Drawn lines  %.2f" : "Drawn lines  off", ImGuiSliderFlags_AlwaysClamp);
            changed();
            ui::SetItemTooltip("Dark lines around things and along their edges, as in a drawing.");
            setting(FIELD(look.tones));
            ui::SliderInt("##tones", &look.tones, 0, 8, look.tones ? "Steps of light  %d" : "Steps of light  off", ImGuiSliderFlags_AlwaysClamp);
            changed();
            setting(FIELD(look.grain));
            slider("##grain", &look.grain, 0, 1, look.grain > 0 ? "Film grain  %.2f" : "Film grain  off", ImGuiSliderFlags_AlwaysClamp);
            changed();
            setting(FIELD(look.fringe));
            slider("##fringe", &look.fringe, 0, 1, look.fringe > 0 ? "Color fringes  %.2f" : "Color fringes  off", ImGuiSliderFlags_AlwaysClamp);
            changed();
            setting(FIELD(look.flare));
            slider("##flare", &look.flare, 0, 1, look.flare > 0 ? "Lens flare  %.2f" : "Lens flare  off", ImGuiSliderFlags_AlwaysClamp);
            changed();
            ui::SetItemTooltip("Light that is brighter than the bloom threshold shows again on the other side of the middle.");
            setting(FIELD(look.rows));
            ui::SliderInt("##rows", &look.rows, 0, 720, look.rows ? "Big pixels  %d high" : "Big pixels  off", ImGuiSliderFlags_AlwaysClamp);
            changed();
            ui::SetItemTooltip("As on an old game machine: so many pixels from the top to the bottom.");
            setting(FIELD(look.screen));
            slider("##screen", &look.screen, 0, 1, look.screen > 0 ? "Old television  %.2f" : "Old television  off", ImGuiSliderFlags_AlwaysClamp);
            changed();
            setting(FIELD(look.steady));
            tick("Spatio-Temporal Anti-Aliasing", &look.steady);
            changed();
            ui::SetItemTooltip("Combine edge-aware filtering with reprojected frames. Always active below native render scale.");
            setting(FIELD(look.antialias));
            tick("FXAA", &look.antialias);
            changed();
            setting(FIELD(look.natural));
            if (bool on = look.natural > 0; tick("Natural light", &on))
                look.natural = on ? 32.f : 0.f;
            changed();
            ui::SetItemTooltip("It is darker under trees and roofs, bright things light what is near, and the sky is brighter on the side of the sun.");
            if (look.natural > 0) {
                setting(FIELD(look.natural));
                slider("##natural", &look.natural, 8, 96, "Natural light  %.0f m around", ImGuiSliderFlags_AlwaysClamp);
                changed();
                ui::SetItemTooltip("Farther: also distant shade, but coarser near the camera. 32 fits most levels.");
            }
            if (look.natural > 0 && look.fog > 0) {
                setting(FIELD(look.fogShade));
                slider("##fogShade", &look.fogShade, 0, 1, "Shade in the fog  %.2f", ImGuiSliderFlags_AlwaysClamp);
                changed();
                ui::SetItemTooltip("Fog under trees and roofs gets as much less light as the ground there. It needs Volumetric fog.");
            }
            setting(FIELD(look.exact));
            tick("True distance", &look.exact);
            changed();
            ui::SetItemTooltip("Textures keep their brightness far away, leaves have no dark edges, and far bumps look rough in place of smooth.\nOff in old levels, as their colors were chosen without it.");
            setting(FIELD(look.lively));
            tick("Living plants", &look.lively);
            changed();
            ui::SetItemTooltip("Plants bend in one wind over the whole land and get up slowly after somebody walked there. With True distance, far leaves stay as dense as near ones.\nOff in old levels.");
            setting(FIELD(look.ssao));
            tick("Ambient occlusion", &look.ssao);
            changed();
            if (look.ssao) {
                setting(FIELD(look.aoRadius));
                slider("##aoRadius", &look.aoRadius, .1f, 3, "AO radius  %.2f m", ImGuiSliderFlags_AlwaysClamp);
                changed();
                setting(FIELD(look.aoStrength));
                slider("##aoStrength", &look.aoStrength, 0, 4, "AO strength  %.2f", ImGuiSliderFlags_AlwaysClamp);
                changed();
            }
            setting(FIELD(look.fog));
            slider("##fog", &look.fog, 0, .3f, look.fog > 0 ? "Fog  %.4f / m" : "Fog  off",
                            ImGuiSliderFlags_Logarithmic | ImGuiSliderFlags_AlwaysClamp);
            changed();
            if (look.fog > 0) {
                setting(FIELD(look.fogBase));
                drag("##fogBase", &look.fogBase, .1f, -1000, 1000, "Fog base  %.1f m", ImGuiSliderFlags_AlwaysClamp);
                changed();
                setting(FIELD(look.fogHeight));
                slider("##fogHeight", &look.fogHeight, .5f, 500, "Fog height  %.1f m",
                                ImGuiSliderFlags_Logarithmic | ImGuiSliderFlags_AlwaysClamp);
                changed();
                setting(FIELD(look.fogStart));
                drag("##fogStart", &look.fogStart, .1f, 0, 10000, look.fogStart > 0 ? "Fog from  %.1f m" : "Fog from the eye on", ImGuiSliderFlags_AlwaysClamp);
                changed();
                ui::SetItemTooltip("What is nearer stays clear. The fog is whole at twice as far.");
                setting(FIELD(look.fogLight));
                slider("##fogLight", &look.fogLight, 0, 20, look.fogLight > 0 ? "Light in fog  %.2f" : "Light in fog  off", ImGuiSliderFlags_Logarithmic | ImGuiSliderFlags_AlwaysClamp);
                changed();
                ui::SetItemTooltip("The sun and the lamps shine into the fog, with their shadows and those of clouds. 1: as in real air.");
                setting(FIELD(look.fogSun));
                slider("##fogSun", &look.fogSun, 0, 4, "Sun glow in fog  %.2f", ImGuiSliderFlags_AlwaysClamp);
                changed();
            }
            ui::TextWrapped("Frame graph: %u passes, %u textures, %u views.", stats.passes, stats.targets, stats.views);
        }
        if (!sim && !level.objects.empty())
            soundFields(), componentFields(); // Last, just above Add component.
        else if (parts && !course && !lookStep && size_t(selected) < level.objects.size())
            playingComponents();
        ui::PopItemWidth();
    }
    void orbit() {
        auto& io = ui::GetIO();
        if (level.plane != Plane::None)
            return flatView();
        if (flatLook)
            return sideView();
        camera.ortho = 0, camera.light = 1, camera.up = {0, 1, 0}, camera.clear = 0x172230ff, camera.farPlane = sightOf(level);
        if (!io.WantCaptureMouse) {
            if (ui::IsMouseDragging(1)) {
                angle -= io.MouseDelta.x * .009f;
                elevation = std::clamp(elevation + io.MouseDelta.y * .009f, -1.47f, 1.47f);
            }
            if (ui::IsMouseDown(1) && !io.WantTextInput) { // Fly: hold the right button and use W A S D, Q and E.
                auto down = [](ImGuiKey key) { return float(ui::IsKeyDown(key)); };
                float c = std::cos(elevation);
                Vec3 ahead{-std::sin(angle) * c, -std::sin(elevation), std::cos(angle) * c}, side{std::cos(angle), 0, std::sin(angle)};
                Vec3 way = ahead * (down(ImGuiKey_W) - down(ImGuiKey_S)) + side * (down(ImGuiKey_D) - down(ImGuiKey_A)) +
                           Vec3{0, down(ImGuiKey_E) - down(ImGuiKey_Q), 0};
                if (length(way) > 0) {
                    camera.target = camera.eye + ahead * distance; // Turn around the eye, not the target.
                    camera.target += unit(way) * (io.KeyShift ? 24.f : 6.f) * io.DeltaTime;
                }
            }
            if (ui::IsMouseDragging(2)) {
                float dx = io.MouseDelta.x * distance / vh;
                camera.target.x -= std::cos(angle) * dx;
                camera.target.z -= std::sin(angle) * dx;
                camera.target.y += io.MouseDelta.y * distance / vh;
            }
            distance = std::clamp(distance * std::exp(-io.MouseWheel * .12f), .5f, 150.f);
        }
        float d = distance * std::cos(elevation);
        camera.eye = {camera.target.x + std::sin(angle) * d, camera.target.y + distance * std::sin(elevation),
                      camera.target.z - std::cos(angle) * d};
    }
    // With V, the Move tool takes a corner of the selection and puts it on a corner of something else.
    std::optional<Vec3> corner, cornerHeld; // The one that moves, as it was. Where the mouse took it, at the same distance.
    bool moveCorner(std::vector<Matrix>& poses) {
        auto& io = ui::GetIO();
        if (!corner && (dragging || tool != 1 || ImGuizmo::IsUsing() || !ui::IsKeyDown(ImGuiKey_V) || io.KeyCtrl || io.WantTextInput))
            return false;
        const auto ray = mouseRay(corner.has_value());
        const float s = scaleFactor(), reach = 14 * s * (camera.ortho > 0 ? camera.ortho : 2 * std::tan(camera.fov * .008726646f)) / vh;
        std::vector<char> mine(level.objects.size()); // The selection and all in it.
        for (size_t i = 0; i < mine.size(); i++)
            mine[i] = selection.contains(int(i)) || (level.objects[i].parent >= 0 && mine[size_t(level.objects[i].parent)]);
        auto nearest = [&](bool own) {
            return !ray ? std::nullopt : gpu->corner(level, poses, mouseEye(), *ray, reach, camera.ortho > 0, [&](size_t i) { return bool(mine[i]) == own && (solo.empty() || solo.contains(int(i))); });
        };
        auto draw = [&](Vec3 at, unsigned color) {
            const auto p = screenPoint(at - camera.eye);
            canvas()->AddRectFilled({p.x - 5 * s, p.y - 5 * s}, {p.x + 5 * s, p.y + 5 * s}, IM_COL32(0, 0, 0, 200));
            canvas()->AddRectFilled({p.x - 3 * s, p.y - 3 * s}, {p.x + 3 * s, p.y + 3 * s}, ui::GetColorU32(rgb(color)));
        };
        const Vec3 ahead = unit(camera.target - camera.eye);
        auto beside = [&](Vec3 at) { return mouseEye() + *ray * (dot(at - mouseEye(), ahead) / std::max(dot(*ray, ahead), 1e-4f)); }; // The mouse, as far away as at.
        if (!corner) {
            const auto at = nearest(true);
            if (!at)
                return false;
            draw(*at, 0x63e1cf);
            if (ui::IsMouseClicked(0))
                corner = at, cornerHeld = beside(*at), dragStart = level, dragging = true;
            return true;
        }
        if (ray && ui::IsMouseDragging(0, 3)) {
            const auto other = nearest(false);
            Vec3 to = other ? *other : *corner + beside(*corner) - *cornerHeld;
            if (level.plane != Plane::None)
                to.z = corner->z;
            for (int i : selection)
                level.objects[size_t(i)].transform = dragStart.objects[size_t(i)].transform;
            Matrix move;
            move.m[12] = to.x - corner->x, move.m[13] = to.y - corner->y, move.m[14] = to.z - corner->z;
            transformObjects(level, chosen(), move);
            level.matrices(poses);
            draw(to, other ? 0xffcb76 : 0x63e1cf);
        }
        if (!ui::IsMouseDown(0)) {
            if (level.objects[size_t(selected)].transform.position != dragStart.objects[size_t(selected)].transform.position)
                history(std::move(dragStart));
            corner.reset(), dragging = false;
        }
        return true;
    }
    bool gizmo(std::vector<Matrix>& poses) {
        auto recorded = animPose();
        if (sim || poses.empty() || recorded || animPlaying)
            finishShapeEdit();
        else
            shapePalette(level.objects[selected]);
        if (sim || tool == 0 || poses.empty() || (!level.objects[selected].visible && shapeSlot < 0) || (recorded && !animRecording) || animPlaying)
            return false;
        Matrix view, projection;
        auto& e = camera.eye;
        auto& c = camera.target;
        bx::mtxLookAt(view.m, {e.x, e.y, e.z}, {c.x, c.y, c.z}, {camera.up.x, camera.up.y, camera.up.z});
        engine::lens(projection.m, camera, vw / vh, bgfx::getCaps()->homogeneousDepth);
        ImGuizmo::SetRect(vx, vy, vw, vh);
        const bool flat = level.plane != Plane::None; // Then objects stay in their plane.
        ImGuizmo::SetOrthographic(camera.ortho > 0);
        auto operation = tool == 1 ? (flat ? ImGuizmo::TRANSLATE_X | ImGuizmo::TRANSLATE_Y : ImGuizmo::TRANSLATE) : tool == 2 ? (flat ? ImGuizmo::ROTATE_Z : ImGuizmo::ROTATE)
                                                                                                                   : (flat ? ImGuizmo::SCALE_X | ImGuizmo::SCALE_Y : ImGuizmo::SCALE);
        auto local = poses[selected];
        if (check.on()) {
            Matrix seen, world;
            bx::mtxMul(seen.m, local.m, view.m), bx::mtxMul(world.m, seen.m, projection.m);
            for (size_t i = 0; i < level.objects.size() && i < 20; i++)
                if (auto info = meshOf(level.objects[i])) { // One corner of each box.
                    const auto &m = info->center, &e = info->extent;
                    const auto at = bx::mul(bx::Vec3{m.x - e.x, m.y + e.y, m.z - e.z}, poses[i].m);
                    check.where["corner " + level.objects[i].name] = screenPoint(Vec3{at.x, at.y, at.z} - camera.eye);
                }
            check.where["gizmo"] = {vx + vw * (.5f + world.m[12] / world.m[15] / 2), vy + vh * (.5f - world.m[13] / world.m[15] / 2)};
        }
        // Snap steps: meters, degrees or scale factor. Ctrl inverts the Snap setting while dragging.
        float step = tool == 1 ? snapMove : tool == 2 ? snapAngle : snapScale, steps[3] = {step, step, step};
        bool snapping = snap != ui::GetIO().KeyCtrl;
        auto& target = level.objects[selected];
        if (auto* part = partAt(target, shapeSlot))
            return shapeGizmo(target, *part, view, projection, operation, snapping ? steps : nullptr);
        if (!recorded && moveCorner(poses))
            return true;
        // A turned object keeps its own steps with local axes, as the axes of the world are not where the user pulls.
        const bool onGrid = snapGrid && snapping && tool == 1 && (worldAxes || std::ranges::all_of(std::array{0, 4, 8}, [&](int row) {
            const float x = std::abs(local.m[row]), y = std::abs(local.m[row + 1]), z = std::abs(local.m[row + 2]);
            return std::max({x, y, z}) > .9999f * std::sqrt(x * x + y * y + z * z);
        }));
        if (ImGuizmo::Manipulate(view.m, projection.m, operation, worldAxes && tool!=3 ? ImGuizmo::WORLD : ImGuizmo::LOCAL, local.m, nullptr,
                                 snapping && !onGrid ? steps : nullptr)) {
            if (onGrid) // From ezEngine, ezSnapProvider::SnapTranslation (EditorFramework/Gizmos/Implementation/SnapProvider.cpp), MIT, (c) 2024 ezEngine Project. See Docs/Borrowed-code.md.
                for (int i = 12; i < 15; i++)
                    if (std::abs(local.m[i] - poses[selected].m[i]) > 1e-5f) // Only the axes that move.
                        local.m[i] = std::round(local.m[i] / snapMove) * snapMove;
            if (recorded) { // The object keeps its place in the scene, and the animation gets a key.
                if (int p = level.objects[selected].parent; p >= 0) {
                    Matrix inv, global = local;
                    bx::mtxInverse(inv.m, poses[p].m);
                    bx::mtxMul(local.m, global.m, inv.m);
                }
                auto next = decompose(local);
                (tool == 1 ? recorded->position : tool == 2 ? recorded->rotation : recorded->scale) = tool == 1 ? next.position : tool == 2 ? next.rotation : next.scale;
                animChange();
                pickKey(int(anim.set(level.objects[selected].transform, animTime, *recorded)));
                return true;
            }
            if (!dragging) {
                dragStart = level;
                dragging = true;
            }
            if (selection.size() > 1) { // Group: apply the primary's change to every selected object.
                Matrix inv, delta;
                bx::mtxInverse(inv.m, poses[selected].m);
                bx::mtxMul(delta.m, inv.m, local.m);
                transformObjects(level, chosen(), delta);
                level.matrices(poses);
                return true;
            }
            auto& o = level.objects[selected];
            if (o.parent >= 0) {
                Matrix inv, global = local;
                bx::mtxInverse(inv.m, poses[o.parent].m);
                bx::mtxMul(local.m, global.m, inv.m);
            }
            auto& t = o.transform;
            auto next = decompose(local);
            if (tool == 1)
                t.position = next.position;
            if (tool == 2)
                t.rotation = next.rotation;
            if (tool == 3) {
                t.scale = next.scale;
                if (o.model == "@sphere" && o.body != Body::None) {
                    float initial = dragStart.objects[selected].transform.scale.x;
                    float k = initial;
                    for (float v : {t.scale.x, t.scale.y, t.scale.z})
                        if (std::abs(v - initial) > std::abs(k - initial))
                            k = v;
                    t.scale = {k, k, k};
                }
                t.scale = allowedScale(o, t.scale);
            }
            level.matrices(poses);
        }
        if (dragging && !ui::IsMouseDown(0)) {
            history(std::move(dragStart));
            dragging = false;
        }
        return ImGuizmo::IsOver() || ImGuizmo::IsUsing();
    }
    // From the camera through the mouse. None when the mouse is outside the 3D view or over a panel.
    std::optional<Vec3> mouseRay(bool carrying = false) const { // carrying: something from a panel.
        float px = mouse.x - vx, py = mouse.y - vy;
        if ((ui::GetIO().WantCaptureMouse && !carrying) || px < 0 || py < 0 || px >= vw || py >= vh)
            return {};
        auto vec = [](Vec3 v) { return bx::Vec3{v.x, v.y, v.z}; };
        auto eye = vec(camera.eye);
        auto forward = bx::normalize(bx::sub(vec(camera.target), eye));
        auto right = bx::normalize(bx::cross(vec(camera.up), forward));
        auto up = bx::cross(forward, right);
        float k = std::tan(camera.fov * .008726646f);
        if (camera.ortho > 0) // All rays go straight ahead, see mouseEye.
            return Vec3{forward.x, forward.y, forward.z};
        auto ray = bx::add(forward, bx::add(bx::mul(right, (2 * px - vw) / vh * k), bx::mul(up, (1 - 2 * py / vh) * k)));
        return Vec3{ray.x, ray.y, ray.z};
    }
    Vec3 mouseEye() const { // Where the ray of mouseRay begins.
        if (camera.ortho <= 0)
            return camera.eye;
        const Vec3 right = unit(cross(camera.up, unit(camera.target - camera.eye)));
        return camera.eye + right * ((mouse.x - vx - vw / 2) * camera.ortho / vh) + camera.up * ((vy + vh / 2 - mouse.y) * camera.ortho / vh);
    }
    bool update() override {
        uint32_t wide = 0, high = 0;
        if (host::processEvents(wide, high, resetFlags, &mouse, &dropped)) {
            host::keepOpen(); // Until the questions have an answer.
            (fromHub && !hub ? closing : leaving) = true;
        }
        if (quitting)
            return false;
        followScripts();
        if (std::exchange(closing, false))
            closeProject();
        if (std::exchange(leaving, false) && settleWork(leaving) && settleSettings())
            return false;
        if (wide && high) // Not minimized.
            width = wide, height = high;
        timer.frame();
        profileFrame();
        ENGINE_PROFILE("Frame");
        if (!width || !height) {
            bgfx::frame();
            return true;
        }
        followTheme();
        if(appliedScale!=scalePercent){
            applyScale();
            persistScale();
        }
        if (!restoreLayout.empty()) {
            ui::LoadIniSettingsFromMemory(restoreLayout.data(), restoreLayout.size());
            restoreLayout.clear();
        }
        check.input(mouse);
        host::uiBegin(mouse, width, height);
        if(battle){matchFrame(); host::uiEnd(); bgfx::frame();return true;}
        if (auto& io = ui::GetIO(); io.KeyCtrl) {
            if (ui::IsKeyPressed(ImGuiKey_0, false))
                scalePercent = 100;
            if (ui::IsKeyPressed(ImGuiKey_Minus) || ui::IsKeyPressed(ImGuiKey_KeypadSubtract))
                zoomUi(-1);
            if (ui::IsKeyPressed(ImGuiKey_Equal) || ui::IsKeyPressed(ImGuiKey_KeypadAdd))
                zoomUi(1);
            if (io.WantCaptureMouse && io.MouseWheel != 0) // Over a panel. Over the 3D view the wheel moves the camera.
                zoomUi(io.MouseWheel > 0 ? 1 : -1);
        }
        if(course && stopCourse)togglePlay();
        if(course){
            courseFrame();
            host::uiEnd();
            bgfx::frame();
            return true;
        }
        if(roadOpen){
            roadView();
            host::uiEnd();
            bgfx::frame();
            return true;
        }
        if (hub) {
            host::setWindowTitle("Projects - AQUA");
            if(check.enabled && check.frame==4)
                std::ofstream(engineRoot/"scale.log")<<appliedScale<<"\n";
            hubScreen();
            scaleSettings();
            bgfx::setViewRect(0, 0, 0, uint16_t(width), uint16_t(height));
            bgfx::setViewClear(0, BGFX_CLEAR_COLOR | BGFX_CLEAR_DEPTH, themed(0x0d1117) << 8 | 255);
            bgfx::touch(0);
            check.verify(int(level.objects.size()), 0, false, 0, int(recent.size()), project.has_value());
            host::uiEnd();
            bgfx::frame();
            return true;
        }
        {
            ENGINE_PROFILE("Keep scene"); // For history. Not when nothing can change it: no input for a second.
            auto& io = ui::GetIO();
            bool input = check.enabled || ui::IsAnyItemActive() || io.MouseWheel != 0 || io.InputQueueCharacters.Size || revision != keptRevision;
            const bool flying = !io.WantCaptureMouse && (ui::IsMouseDown(1) || ui::IsMouseDown(2)); // The keys and the mouse move the camera then.
            for (int b = 0; b < 5; b++)
                input |= !(flying && b) && (ui::IsMouseDown(b) || ui::IsMouseReleased(b));
            for (int k = ImGuiKey_NamedKey_BEGIN; k < ImGuiKey_MouseLeft && !input && !flying; k++)
                input = ui::IsKeyDown(ImGuiKey(k)) || ui::IsKeyReleased(ImGuiKey(k));
            quiet = input ? 0 : quiet + 1, keptRevision = revision;
            const bool same = frameStart.objects.size() == level.objects.size();
            if (quiet > 60 && same)
                ;
            else if (same) { // All else goes the usual way.
                inParts(level.objects.size(), [&](size_t from, size_t to) { std::copy(level.objects.begin() + from, level.objects.begin() + to, frameStart.objects.begin() + from); });
                std::vector<Object> kept = std::move(frameStart.objects), own = std::move(level.objects);
                frameStart = level;
                level.objects = std::move(own), frameStart.objects = std::move(kept);
            } else
                frameStart = level;
        }
        for (auto& path : dropped) { // One that fails does not stop the others.
            try {
                if (!sim)
                    importModel(path);
            } catch (const std::exception& e) {
                message = e.what();
                error("studio", "{}", e.what());
            }
        }
        try {
            shortcuts();
            dialogs();
            cutDialog();
            rebuildDialog();
            saveScriptDialog();
            modDialog();
            projectDialog();
            templateDialog();
            autosave(timer.delta());
        } catch (const std::exception& e) {
            message = e.what();
            error("studio", "{}", e.what());
        }
        host::setWindowTitle((fs::path(file).filename().string() + (dirty() ? " *" : "") +
                               (project ? " - " + project->name : "") + " - AQUA")
                                  .c_str());
        workspaceBars();
        layout();
        if (!immersive) {
            ENGINE_PROFILE("Panels");
            constexpr auto docked = ImGuiWindowFlags_NoCollapse;
            ui::Begin("Hierarchy", nullptr, docked);
            try {
                ENGINE_PROFILE("Object list");
                hierarchy();
            } catch (const std::exception& e) {
                message = e.what();
                error("studio", "{}", e.what());
            }
            ui::End();
            ui::Begin("Inspector", nullptr, docked);
            const bool adds = !sim && !level.objects.empty();
            if (!sim) {
                ui::SetNextItemWidth(*rowText ? -ui::GetFrameHeight() - ui::GetStyle().ItemSpacing.x : -1.f);
                if (searchBox("##row", "Find a setting...", rowText, sizeof(rowText), ImGuiInputTextFlags_EnterReturnsTrue | ImGuiInputTextFlags_EscapeClearsAll) && rowHits)
                    rowAim = (rowAim + 1) % rowHits, rowJump = true, ui::SetKeyboardFocusHere(-1);
                if (ui::IsItemEdited())
                    rowAim = 0, rowJump = true;
                check.mark("find setting");
                ui::SetItemTooltip(*rowText ? "%d found. Enter goes to the next one" : "Opens the sections and marks the rows with this name", rowHits);
                if (*rowText) {
                    ui::SameLine();
                    if (button("##norow", "close"))
                        rowText[0] = 0;
                    if (!rowHits && !rowJump)
                        hint("This object has no setting with this name.");
                }
            }
            ui::BeginChild("Fields", {0, adds ? -ui::GetFrameHeight() - 2 * ui::GetStyle().ItemSpacing.y : 0});
            try {
                rowQuery = sim ? "" : rowText, rowHits = 0;
                inspector();
                rowQuery.clear(), rowJump = false;
            } catch (const std::exception& e) {
                message = e.what();
                error("studio", "{}", e.what());
                ui::PopItemWidth();
            }
            ui::EndChild();
            if (adds && !level.objects.empty())
                attempt([&] { addComponentButton(); });
            ui::End();
            ui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2{});
            ui::Begin("Toolbar", nullptr, docked | ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
            ui::PopStyleVar();
            const auto bar = ui::GetWindowPos();
            ui::GetWindowDrawList()->AddRectFilled(bar, {bar.x + ui::GetWindowWidth(), bar.y + tabHeight()}, ui::GetColorU32(ImGuiCol_TitleBg));
            ui::PushStyleVar(ImGuiStyleVar_FramePadding, {12 * scaleFactor(), (tabHeight() - ui::GetTextLineHeight()) / 2});
            sceneTabs();
            ui::PopStyleVar();
            ui::SetCursorPos({10 * scaleFactor(), tabHeight() + 6 * scaleFactor()});
            toolsRow();
            ui::End();
            ui::Begin("Project", nullptr, docked);
            markTab("Project");
            try {
                content();
            } catch (const std::exception& e) {
                message = e.what();
                error("studio", "{}", e.what());
            }
            ui::End();
            console();
        }
        scaleSettings();
        physicsPanel();
        assetPanel();
        terrainPanel();
        placePanel();
        historyPanel();
        comparePanel();
        checkPanel();
        keysPanel();
        helpPanel();
        learnPanel();
        viewMenu();
        viewCube();
        tilesPanel();
        developerPanels();
        cutPanel();
        animatorPanel();
        posesPanel();
        storyPanel();
        statesPanel();
        surfacePanel();
        effectPanel();
        packagesPanel();
        ownToolPanels();
        mixerPanel();
        lookPanel();
        timelinePanel();
        brainPanel();
        pixelPanel();
        soundPanel();
        texturePanel();
        packerPanel();
        playtestPanel();
        explorerPanel();
        scriptPanel();
        collectorPanel();
        if(!campaignOpen || sim){
            motionPreview=motionPlaying=false;
            if(audition)silence();
        }
        campaignEditor();
        matchPanel();
        // An asset dragged from Content and released over the 3D view imports like a dropped file.
        if (auto dropped = droppedAsset(false); dropped && ui::IsMouseReleased(0) &&
                                                !ui::IsWindowHovered(ImGuiHoveredFlags_AnyWindow)) {
            try {
                importModel(*dropped);
            } catch (const std::exception& e) {
                message = e.what();
                error("studio", "{}", e.what());
            }
        }
        // A script from the Scripts panel goes to the object under the mouse.
        if (auto script = droppedScript(false); script && ui::IsMouseReleased(0) && !ui::IsWindowHovered(ImGuiHoveredFlags_AnyWindow) && !sim)
            if (auto ray = mouseRay(true))
                if (auto hit = gpu->pick(level, level.matrices(), mouseEye(), *ray))
                    attempt([&] { addScript(int(*hit), *script); });
        screenFrame();
        if (!walker)
            orbit();
        auto shownCamera = walker ? lookStep ? past.eye : walkCamera() : camera;
        if (walker && parts)
            walkPointer(shownCamera);
        const bool sideways = !walker && flatLook && level.plane == Plane::None;
        if (sideways)
            shownCamera.nearPlane = .1f, shownCamera.farPlane = 2 * sideAway;
        if (sim && !paused && !course)
            try {
                clock.advance(laterCommands.empty() ? timer.delta() * timeScale * (parts ? parts->slowed() : 1) : 1. / 60., [&] {
                    if (!paused) // A stop in this frame.
                        playStep();
                });
                followExit();
                followRegions();
                followAir();
            } catch (const std::exception& e) { // Stop play, and keep the editor and the scene.
                if (sim)
                    togglePlay();
                backHome(); // The physics of another level can fail.
                message = std::string("Play stopped: ") + e.what();
                error("studio", "{}", message);
            }
        const bool feels = parts && walker && !paused && !automated && GetForegroundWindow() == HWND(host::window());
        const float force = feels ? playSetting("setting.vibration", 1) : 0;
        motors.set(feels ? Rumble{parts->rumble().strong * force, parts->rumble().weak * force} : Rumble{});
        auto& poses = framePoses;
        if (sim)
            sim->matrices(poses), lookPoses(poses);
        else {
            try {
                level.validate();
            } catch (const std::exception& e) {
                level = frameStart;
                level.validate();
                message = std::string("Not changed: ") + e.what();
                warn("studio", "{}", message);
            }
            if (motionPreview)
                placeObjects(level.objects, poses, [&](size_t i) -> std::optional<Matrix> {
                    auto& o = level.objects[i];
                    if (o.role != GameRole::Sweeper)
                        return {};
                    auto t = o.transform;
                    t.position = sweepPosition(o, previewTime);
                    return t.matrix();
                });
            else if (auto shown = animPose())
                placeObjects(level.objects, poses, [&](size_t i) -> std::optional<Matrix> {
                    const auto other = int(i) == selected ? std::nullopt : animPoseOf(int(i));
                    if (int(i) != selected && !other)
                        return {};
                    Matrix out = (other ? *other : *shown).matrix(), own = out;
                    if (int p = level.objects[i].parent; p >= 0)
                        bx::mtxMul(out.m, own.m, poses[p].m);
                    return out;
                });
            else
                placeObjects(level.objects, poses);
        }
        if (motionPreview && !sim) {
            pick(poses);
        } else if (auto through = cutFrame(poses))
            shownCamera = *through;
        else if (!walker && !(sim && screens.menu()) && !poseByHand(poses) && !shapeByHand(poses) && !boxSelect(poses) && !pickForStory(poses) && !placeBrush(poses) && !digBrush(poses) && !sculpt(poses, float(timer.delta())) && !paintTiles(poses) && !dragScreen() && !gizmo(poses))
            pick(poses);
        if (parts)
            if (parts->film()) {
                shownCamera = parts->view(nullptr, 0, 0, 0).value_or(shownCamera);
                canvas()->PushClipRect({vx, vy}, {vx + vw, vy + vh});
                drawFilm(*canvas(), *parts->film(), vx, vy, vw, vh, walker ? "Skip: Space" : "");
                canvas()->PopClipRect();
            }
        {
            ENGINE_PROFILE("Overlays");
            overlays(poses, shownCamera);
        }
        if (check.developer && (check.frame == 322 || check.frame == 345))
            std::ofstream(engineRoot / "fly.log", std::ios::app) << camera.eye.z << " " << length(camera.target - camera.eye) << "\n";
        if (check.developer && (check.frame == 190 || check.frame == 239 || check.frame == 305 || check.frame == 320)) {
            auto p = walker ? walker->feet() : Vec3{};
            std::ofstream(engineRoot / "developer.log", std::ios::app)
                << check.frame << " " << bool(sim) << " " << bool(walker) << " " << performanceOpen << " " << (cutTime > 0) << " "
                << (length(p - walkStart)) << " " << p.y << " " << detailError << "\n";
        }
        reloadTimer += timer.delta();
        if (reloadTimer >= 1) {
            reloadTimer = 0;
            if (auto n = gpu->reload(level, jobs))
                outlines.clear(), pictureSizes.clear(), forgetBorders(), animations.emplace(), rigNames.clear(), message = "Reloading " + std::to_string(n) + " changed assets";
        }
        gpu->poll();
        if (auto failed = gpu->failures().size(); failed != failures) {
            failures = failed;
            if (failed)
                message = std::to_string(failed) + " assets failed to load. See the console.";
        }
        // The sun and sky of the hour when play begins. Only for this picture: the scene keeps its own, also after an error.
        struct Shown {
            Level *level = nullptr, own;
            ~Shown() {
                if (level)
                    setAir(*level, own, {});
            }
        } morning;
        Air air = sim ? playAir : showAir ? startAir(level) : Air{};
        if (!sim && (air.hour >= 0 || air.rain + air.snow + air.clouds > 0)) {
            setAir(morning.own, level, {});
            morning.level = &level;
            setAir(level, morning.own, air);
            air.seconds = ui::GetTime(), air.blown = (air.wind - .6) * air.seconds;
        }
        if (!sim && surfaceOpen) // Surfaces that move.
            air.seconds = ui::GetTime();
        if (parts || !ui::IsAnyItemActive()) // While editing, not at each move of a slider.
            gpu->sky(level, jobs);
        bgfx::setViewName(0, "Window");
        // View 0 clears the whole window. The scene uses views from 1 and lands in the viewport rectangle.
        bgfx::setViewRect(0, 0, 0, uint16_t(width), uint16_t(height));
        bgfx::setViewClear(0, BGFX_CLEAR_COLOR | BGFX_CLEAR_DEPTH, themed(0x0d1117) << 8 | 255);
        bgfx::touch(0);
        shareMaterials();
        makeSurfaces();
        updatePreviews();
        if (!effectPreview())
            surfacePreview();
        gpu->show(Lighting::View(renderView));
        gpu->detail(detailError);
        gpu->occlusion(occlusion);
        gpu->horizon(terrainHorizon);
        gpu->reuseFarSun(sim && !paused);
        gpu->forceDetail(sim || shownDetail < 0 ? std::nullopt : std::optional{std::pair{size_t(selected), shownDetail}});
        std::vector<size_t> marked; // The selection, with what is below it.
        if (!sim && showOutline && !cutNow)
            for (size_t i = 0; i < level.objects.size(); i++)
                for (int up = int(i); up >= 0; up = level.objects[size_t(up)].parent)
                    if (selection.contains(up)) {
                        marked.push_back(i);
                        break;
                    }
        gpu->mark(std::move(marked));
        gpu->fullTextureDistance(textureDistance);
        gpu->textureQuality(textureQualities[textureQuality].size);
        gpu->textureMemory(size_t(textureMemory) << 20);
        gpu->graphics(graphics);
        if (check.forest && (check.frame == 40 || check.frame == 65 || check.frame == 73))
            std::ofstream(engineRoot / "texture.log", std::ios::app) << textureDistance << "\n";
        gpu->plantLimit(plantLimit);
        gpu->air(air);
        showParticles(poses);
        gpu->grass(grass, float(windSeconds), sim.has_value());
        if (check.forest && (check.frame == 40 || check.frame == 65 || check.frame == 73))
            std::ofstream(engineRoot / "grass.log", std::ios::app) << grass.density << " " << grass.height << " " << grass.width << "\n";
        if (check.forest && (check.frame == 40 || check.frame == 65))
            std::ofstream(engineRoot / "forest.log", std::ios::app) << plantLimit << " " << bool(sim) << " " << dirty() << "\n";
        if (sounds && parts)
            sounds->headphones(headphones), sounds->update(*parts, poses, shownCamera, paused);
        auto acting = std::exchange(cutMotions, {});
        const Level& base = filmed() ? cutTake->world->shown : level; // The recorded play has its own things, such as those of regions.
        const auto& basePoses = filmed() ? cutStep.poses : poses;
        auto without = parts ? animations->shown(*gpu, level, lookStep ? past.motions : parts->motions(), lookStep ? past.hidden : parts->hidden(), parts->tints()) : animations->shown(*gpu, base, acting, filmed() ? cutHidden : std::set<size_t>{});
        std::optional<Soloed> only;
        if (!sim) {
            if (soloCount != level.objects.size())
                solo.clear();
            only.emplace(level, solo);
        }
        gpu->sprites(lookStep ? sprites(level, poses, shownCamera, vw / vh, past.hidden) : parts ? parts->pictures(poses, shownCamera, vw / vh) : sprites(base, basePoses, shownCamera, vw / vh));
        auto shining = parts ? parts->lamps(poses) : lamps(base, basePoses);
        for (auto& e : shownEffects)
            e.player.lights(shining);
        gpu->lamps(std::move(shining));
        gpu->push(parts ? parts->pushing(camera.eye) : std::vector<std::array<float, 4>>{});
        gpu->voxels(parts ? parts->voxels() : digging ? std::map<size_t, std::shared_ptr<const Voxels>>{{size_t(diggingAt), digging}} : std::map<size_t, std::shared_ptr<const Voxels>>{});
        if (!sim && paintingObject == selected && selected >= 0 && size_t(selected) < poses.size() && !paintMesh.empty())
            vertexPreview(poses[selected]);
        else
            gpu->meshes(parts && !lookStep ? parts->meshes() : std::map<size_t, std::vector<LitVertex>>{});
        if (const int now = shownShot(); now != std::exchange(shotSeen, now))
            gpu->cut();
        auto post = parts ? parts->mood(level.look) : level.look;
        if (sideways) // The camera is far away, so fog would hide all.
            post.fog = 0;
        if (cutNow && cutNow->camera && cutNow->blur > 0)
            post.focus = length(cutNow->camera->target - cutNow->camera->eye), post.blur = cutNow->blur;
        stats = renderAll(*gpu, parts ? &*parts : nullptr, without ? *without : base, basePoses, shownCamera, uint16_t(vw), uint16_t(vh), post, 1, uint16_t(vx), uint16_t(vy));
        if(check.course && check.frame==930 && !sim && !level.objects.empty())
            std::ofstream(engineRoot/"course-return.log")<<level.objects.front().driveSpeed<<" "<<level.objects.front().transform.position.z<<" "<<dirty()<<"\n";
        if(check.enabled && !check.course && !check.campaign && check.frame==520)
            std::ofstream(engineRoot/"ray.log")<<bool(hit)<<" "<<!contacts.empty()<<"\n";
        if(check.enabled && !check.course && !check.campaign && check.frame==530)
            std::ofstream(engineRoot/"tools.log")<<appliedScale<<" "<<physicsOpen<<" "<<roadLoaded<<" "<<bool(sim)<<" "<<level.objects.size()<<"\n";
        check.area("view", {vx, vy}, {vx + vw, vy + vh});
        check.workspace(immersive,rowsShown,tool,vw);
        check.verify(int(level.objects.size()), tool, sim.has_value(), int(selection.size()), contentShown,
                     int(std::count_if(level.objects.begin(), level.objects.end(),
                                       [](auto& o) { return !o.materialFile.empty(); })));
        only.reset();
        noticePanel();
        followLesson();
        host::uiEnd();
        bgfx::frame();
        return true;
    }
    // Asks about edits in Campaign and Match Designer, which have their own files. False: stay here.
    bool settleSettings() {
        auto settle = [&](const char* what, auto& now, auto& saved, auto save) {
            if (now == saved)
                return true;
            warn("studio", "Unsaved changes in the {}", what);
            int answer = automated ? IDNO : MessageBoxA(nullptr, std::format("Save changes to the {}?", what).c_str(), "AQUA", MB_YESNOCANCEL | MB_ICONQUESTION);
            if (answer == IDCANCEL)
                return false;
            if (answer == IDYES)
                try {
                    save();
                } catch (const std::exception& e) {
                    MessageBoxA(nullptr, e.what(), "AQUA could not save", MB_OK | MB_ICONERROR);
                    return false;
                }
            else
                now = saved;
            return true;
        };
        bool stages = settle("campaign", campaign, savedCampaign, [&] { saveCampaign(); });
        return stages && settle("match rules", rules, savedRules, [&] { saveRules(); });
    }
    int shutdown() override {
        motors.set({});
        stopWalking();
        heard.reset();
        regions.reset();
        sounds.reset();
        parts.reset();
        sim.reset(); // Tabs cannot switch during play.
        backHome();
        dragging = false;
        settleSettings(); // A test ends without the questions in update, and finds this in the log.
        stopPlayChecks();
        stopExploring();
        unloadScripts();
        info("studio", "Exit");
        gpu.reset();
        forgetCaches();
        previewGpu.reset();
        if (bgfx::isValid(effectPicture))
            bgfx::destroy(effectPicture);
        if (bgfx::isValid(surfaceBall))
            bgfx::destroy(surfaceBall);
        roadRenderer.destroy();
        host::uiDestroy();
        bgfx::shutdown();
        return 0;
    }
};
} // namespace
int main(int argc, char** argv) { return host::run<Studio>(argc, argv, "AQUA"); }

