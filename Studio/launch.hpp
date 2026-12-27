// What a double-click on an .aqua or .aqua-proj file does, and the link in Windows that makes it work.
#pragma once
#include <engine/checks.hpp>
#include <engine/component.hpp>
#include <engine/explore.hpp>
#include <engine/log.hpp>
#include <engine/merge.hpp>
#include <engine/playtest.hpp>
#include <engine/studio.hpp>
#include <windows.h>
#include <shlobj.h>
#include <atomic>
#include <thread>
#include <fstream>
#include <stdexcept>
#include <string>
#include <vector>
namespace launch {
namespace fs = std::filesystem;
inline fs::path program() {
    wchar_t path[32768]{};
    GetModuleFileNameW(nullptr, path, DWORD(std::size(path)));
    return path;
}
// A path as one word for another program. The backslash at the end of D:\ would take the quote with it.
inline std::wstring quoted(const fs::path& p) { return L"\"" + p.wstring() + (p.wstring().ends_with(L'\\') ? L".\"" : L"\""); }
// Starts a game from the engine's build folder. Without options it uses Direct3D 11, as the games expect.
inline void startGame(const std::string& name, const std::vector<std::string>& options) {
    auto folder = program().parent_path() / "build/cmake/bgfx";
    auto exe = folder / (name + ".exe");
    if (!fs::exists(exe))
        throw std::runtime_error(name + " is not built. Run Scripts/BuildGames.cmd in Engine-My-Games, or Scripts/build.cmd for the original demos.");
    auto line = L"\"" + exe.wstring() + L"\"";
    for (auto& o : options.empty() ? std::vector<std::string>{"--d3d11"} : options)
        line += L" \"" + fs::path(o).wstring() + L"\"";
    STARTUPINFOW start{sizeof(start)};
    PROCESS_INFORMATION process{};
    if (!CreateProcessW(exe.c_str(), line.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, folder.c_str(), &start, &process))
        throw std::runtime_error("Cannot start " + exe.string());
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
}
// Plays recorded play in a program of its own, so that AQUA goes on and more of them play at once:
// AQUA --check-play <the scripts, or -> <folder of the project> <the .play file> <file for what differs>
inline void checkPlayAlone() {
    if (__argc != 6 || std::strcmp(__argv[1], "--check-play"))
        return;
    SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX);
    std::string result;
    try {
        if (std::strcmp(__argv[2], "-") && !LoadLibraryW(fs::path(__argv[2]).c_str()))
            throw std::runtime_error("Cannot load the scripts");
        const auto record = engine::PlayRecord::load(__argv[4]);
        result = engine::checkPlay(record, engine::Level::load(fs::path(__argv[3]) / record.level));
    } catch (const std::exception& e) {
        result = e.what();
    }
    std::ofstream out(__argv[5], std::ios::binary);
    const bool good = bool(out << result << std::flush);
    out.close();
    TerminateProcess(GetCurrentProcess(), good ? 0 : 1); // The scripts and the workers need no farewell.
}
// For Git: AQUA --merge <base> <ours> <theirs> <path of the file>. Ends with 1 when both sides changed the same thing, or the
// files cannot be joined. The result is in <ours>.
inline void mergeAlone() {
    if (__argc != 6 || std::strcmp(__argv[1], "--merge"))
        return;
    AttachConsole(ATTACH_PARENT_PROCESS);
    int code = 0;
    std::string words;
    try {
        for (auto& c : engine::mergeFiles(__argv[2], __argv[3], __argv[4], __argv[5]))
            words += "AQUA: both changed " + c + ". Your version stays.\n", code = 1;
    } catch (const std::exception& e) {
        words = std::string("AQUA: cannot join ") + __argv[5] + ": " + e.what() + "\n", code = 1;
    }
    DWORD written = 0;
    WriteFile(GetStdHandle(STD_ERROR_HANDLE), words.data(), DWORD(words.size()), &written, nullptr);
    TerminateProcess(GetCurrentProcess(), UINT(code));
}
inline HANDLE startSelf(const std::vector<fs::path>& words) { // This program again, without a window.
    auto line = L"\"" + program().wstring() + L"\"";
    for (auto& w : words)
        line += L" " + quoted(w);
    STARTUPINFOW start{sizeof(start)};
    PROCESS_INFORMATION process{};
    if (!CreateProcessW(program().c_str(), line.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW | BELOW_NORMAL_PRIORITY_CLASS, nullptr, nullptr, &start, &process))
        throw std::runtime_error("Cannot start " + program().string());
    CloseHandle(process.hThread);
    return process.hProcess;
}
// Many of them, some at once. Returns how each one ended. They stop, and it throws, when one takes too long or stop goes on.
inline std::vector<DWORD> runSelves(const std::vector<std::vector<fs::path>>& all, const std::atomic<bool>* stop = nullptr) {
    std::vector<DWORD> out(all.size());
    struct Running {
        HANDLE process;
        size_t index;
        std::chrono::steady_clock::time_point since;
    };
    std::vector<Running> running;
    const size_t most = std::clamp(std::thread::hardware_concurrency() / 4, 1u, 8u);
    for (size_t next = 0; next < all.size() || !running.empty();) {
        while (next < all.size() && running.size() < most)
            running.push_back({startSelf(all[next]), next, std::chrono::steady_clock::now()}), next++;
        std::vector<HANDLE> wait;
        for (auto& r : running)
            wait.push_back(r.process);
        const auto done = WaitForMultipleObjects(DWORD(wait.size()), wait.data(), FALSE, 200);
        const bool late = std::ranges::any_of(running, [](auto& r) { return std::chrono::steady_clock::now() - r.since > std::chrono::minutes(10); });
        if (late || (stop && *stop)) {
            for (auto h : wait)
                TerminateProcess(h, 1), WaitForSingleObject(h, 1000), CloseHandle(h);
            throw std::runtime_error(late ? "A play took more than ten minutes" : "Stopped");
        }
        if (done >= WAIT_OBJECT_0 + wait.size())
            continue;
        GetExitCodeProcess(running[done].process, &out[running[done].index]), CloseHandle(running[done].process);
        running.erase(running.begin() + ptrdiff_t(done));
    }
    return out;
}
// AQUA --explore <the scripts, or -> <folder of the project> <level> <seed> <seconds> <file for the result>, see explore.hpp.
inline void exploreAlone() {
    if (__argc != 8 || std::strcmp(__argv[1], "--explore"))
        return;
    SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX);
    bool good = true;
    try {
        if (std::strcmp(__argv[2], "-") && !LoadLibraryW(fs::path(__argv[2]).c_str()))
            throw std::runtime_error("Cannot load the scripts");
        fs::current_path(__argv[3]);
        engine::explore(engine::Level::load(fs::path(__argv[3]) / __argv[4]), __argv[4], unsigned(std::atoi(__argv[5])), float(std::atof(__argv[6]))).save(__argv[7]);
    } catch (const std::exception& e) {
        std::ofstream(__argv[7], std::ios::binary) << "! " << e.what();
        good = false;
    }
    TerminateProcess(GetCurrentProcess(), good ? 0 : 1);
}
inline std::string textOf(const fs::path& file) {
    std::ifstream f(file, std::ios::binary);
    return {std::istreambuf_iterator<char>(f), {}};
}
inline engine::Exploration testPlayers(const fs::path& folder, const fs::path& scripts, const fs::path& project, const std::string& level, int players, float seconds, const std::atomic<bool>* stop = nullptr) {
    std::vector<std::vector<fs::path>> all;
    auto result = [&](int n) { return folder / std::format("player {}.txt", n); };
    for (int n = 1; n <= players; n++)
        all.push_back({"--explore", scripts, project, level, std::to_string(n), std::format("{:.0f}", seconds), result(n)});
    const auto codes = runSelves(all, stop);
    std::vector<engine::Exploration> out;
    for (int n = 1; n <= players; n++) {
        if (const auto text = codes[size_t(n - 1)] ? textOf(result(n)) : ""; codes[size_t(n - 1)])
            throw std::runtime_error(text.starts_with("! ") ? text.substr(2) : std::format("A test player stopped with error {:x}", codes[size_t(n - 1)]));
        out.push_back(engine::Exploration::load(result(n)));
    }
    return engine::joined(out);
}
inline void buildAlone() {
    if (__argc < 2 || std::strcmp(__argv[1], "--build"))
        return;
    SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX);
    AttachConsole(ATTACH_PARENT_PROCESS);
    auto say = [](const std::string& text) {
        DWORD written = 0;
        WriteFile(GetStdHandle(STD_OUTPUT_HANDLE), text.data(), DWORD(text.size()), &written, nullptr);
    };
    std::vector<engine::CheckResult> results;
    fs::path report, scripts;
    const size_t builtIn = engine::componentTypes().size();
    HMODULE code = nullptr;
    try {
        fs::path place, out, released;
        engine::Mod mod;
        bool play = true;
        float explore = 0; // Minutes.
        for (int i = 2; i < __argc; i++) {
            const std::string arg = __argv[i];
            if (arg == "--no-play")
                play = false;
            else if ((arg == "--out" || arg == "--report") && i + 1 < __argc)
                (arg == "--out" ? out : report) = fs::absolute(__argv[++i]);
            else if (arg == "--test-players" && i + 1 < __argc)
                explore = std::clamp(float(std::atof(__argv[++i])), 0.f, 600.f);
            else if (arg == "--patch" && i + 1 < __argc)
                released = fs::absolute(__argv[++i]);
            else if ((arg == "--mod" || arg == "--maker" || arg == "--about") && i + 1 < __argc)
                (arg == "--mod" ? mod.name : arg == "--maker" ? mod.maker : mod.about) = __argv[++i];
            else if (place.empty() && !arg.starts_with("--"))
                place = fs::absolute(arg);
            else
                throw std::runtime_error("AQUA does not know " + arg);
        }
        if (place.empty())
            throw std::runtime_error("AQUA --build <folder of the project> [--out <folder for the game>] [--report <file.txt or file.xml>] [--no-play] [--test-players <minutes>]\n"
                                     "With --patch <folder of the released game>, --out is a file with what changed. With --mod <name> [--maker <name>] [--about <text>], --out is a mod.");
        if ((!released.empty() || !mod.name.empty()) && (out.empty() || (!released.empty() && !mod.name.empty())))
            throw std::runtime_error("Use --patch or --mod, with --out <file>");
        // One part of the work: what it finds, and how long it took.
        auto part = [&](const std::string& name, auto work) {
            const auto from = std::chrono::steady_clock::now();
            engine::CheckResult r{name};
            try {
                r.problems = work();
            } catch (const std::exception& e) {
                r.problems.push_back({true, "", "", e.what()});
            }
            r.seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - from).count();
            say(engine::checkText({r}));
            results.push_back(std::move(r));
            return std::ranges::none_of(results.back().problems, &engine::ProjectProblem::serious);
        };
        const auto root = fs::exists("Runtime/shaders") ? fs::current_path() : program().parent_path();
        const auto project = engine::Project::load(place);
        engine::pictureFolder(root / "Cache");
        bool good = part("Scripts", [&] {
            std::vector<engine::ProjectProblem> all;
            if (const auto dll = root / "build/GameScripts.dll"; fs::exists(dll)) { // A copy, so that they can be built meanwhile.
                scripts = fs::temp_directory_path() / std::format("AQUA-build-{}.dll", GetCurrentProcessId());
                fs::copy_file(dll, scripts, fs::copy_options::overwrite_existing);
                if (code = LoadLibraryW(scripts.c_str()); !code)
                    throw std::runtime_error("Cannot load the scripts");
            } else
                all.push_back({false, "", "", "The scripts are not built"});
            for (auto& p : engine::scriptProblems())
                all.push_back({true, "", "", p});
            return all;
        });
        fs::current_path(project.folder);
        good &= part("Levels", [&] { return engine::checkProject(project, play); });
        std::vector<fs::path> records;
        std::error_code none;
        for (auto& e : fs::directory_iterator(project.folder / "Playtests", none))
            if (play && e.path().extension() == ".play")
                records.push_back(e.path());
        if (!records.empty())
            good &= part("Recorded play", [&] {
                std::vector<engine::ProjectProblem> all;
                auto result = [&](size_t i) { return fs::temp_directory_path() / std::format("AQUA-build-{}-{}.txt", GetCurrentProcessId(), i); };
                std::vector<std::vector<fs::path>> runs;
                for (size_t i = 0; i < records.size(); i++)
                    runs.push_back({"--check-play", scripts.empty() ? "-" : scripts, project.folder, records[i], result(i)});
                const auto codes = runSelves(runs);
                for (size_t i = 0; i < records.size(); i++) {
                    if (const auto text = codes[i] ? std::format("the play stopped with error {:x}", codes[i]) : textOf(result(i)); !text.empty())
                        all.push_back({true, records[i].lexically_relative(project.folder), "", text});
                    fs::remove(result(i), none);
                }
                return all;
            });
        if (explore > 0 && good)
            good &= part("Test players", [&] { // What they find can be meant so. Only errors stop the export.
                std::vector<engine::ProjectProblem> all;
                const auto folder = fs::temp_directory_path() / std::format("AQUA-explore-{}", GetCurrentProcessId());
                for (auto it = fs::recursive_directory_iterator(project.folder); it != fs::recursive_directory_iterator(); ++it) {
                    if (it->path().filename().string().starts_with("."))
                        it.disable_recursion_pending();
                    else if (it->path().extension() == ".level") {
                        const auto level = it->path().lexically_relative(project.folder);
                        if (auto marks = engine::Level::load(it->path()); !engine::playerStart(marks) || engine::Course::in(marks))
                            continue;
                        fs::create_directories(folder);
                        try {
                            for (auto& f : testPlayers(folder, scripts.empty() ? "-" : scripts, project.folder, level.generic_string(), 4, explore * 60).found)
                                all.push_back({f.kind == engine::Finding::Kind::Error, level, f.object, std::format("{} at {:.1f} {:.1f} {:.1f}: {}", engine::findingNames[size_t(f.kind)], f.at.x, f.at.y, f.at.z, f.text)});
                        } catch (const std::exception& e) {
                            all.push_back({true, level, "", e.what()});
                        }
                        fs::remove_all(folder, none);
                    }
                }
                return all;
            });
        if (!out.empty() && good)
            good &= part("Export to " + out.string(), [&] {
                const auto first = project.folder / project.level;
                auto level = engine::Level::load(first);
                engine::Game game{project.name, {}, 0, first};
                if (!mod.name.empty()) {
                    engine::exportMod(std::move(level), first, mod, project.folder / "Replace", out);
                    return std::vector<engine::ProjectProblem>{};
                }
                game.mods = project.mods, game.version = project.version, game.first = project.first;
                if (fs::exists(project.folder / "Icon.png"))
                    game.icon = project.folder / "Icon.png";
                const auto start = engine::playerStart(level); // checkProject was sure that there is one.
                game.yaw = start->yaw, game.start = engine::Physics(level).standing(start->position);
                if (released.empty())
                    engine::exportGame(std::move(level), game, root, out);
                else {
                    const auto fresh = fs::temp_directory_path() / std::format("AQUA-patch-{}", GetCurrentProcessId());
                    std::error_code gone;
                    try {
                        engine::exportGame(std::move(level), game, root, fresh);
                        engine::exportPatch(released, fresh, out);
                    } catch (...) {
                        fs::remove_all(fresh, gone);
                        throw;
                    }
                    fs::remove_all(fresh, gone);
                }
                return std::vector<engine::ProjectProblem>{};
            });
        else if (!out.empty())
            say("Not exported, because of the errors above\n");
    } catch (const std::exception& e) {
        results.push_back({"Start", {{true, "", "", e.what()}}});
        say(engine::checkText({results.back()}));
    }
    bool good = std::ranges::none_of(results, [](auto& r) { return std::ranges::any_of(r.problems, &engine::ProjectProblem::serious); });
    if (!report.empty()) {
        std::ofstream f(report, std::ios::binary);
        if (!(f << (report.extension() == ".xml" ? engine::checkJunit(results) : engine::checkText(results)) << std::flush))
            say("Cannot write " + report.string() + "\n"), good = false;
    }
    if (code)
        engine::keepComponents(builtIn), FreeLibrary(code);
    std::error_code none;
    fs::remove(scripts, none);
    TerminateProcess(GetCurrentProcess(), good ? 0 : 1);
}
inline void alone() { // Work without a window.
    checkPlayAlone(), exploreAlone(), mergeAlone(), buildAlone();
}
// Makes this program open both file types for the current user. classes is a key under HKEY_CURRENT_USER.
inline void linkFiles(const std::wstring& classes = L"Software\\Classes\\") {
    auto set = [&](const std::wstring& key, const std::wstring& value) {
        if (RegSetKeyValueW(HKEY_CURRENT_USER, (classes + key).c_str(), nullptr, REG_SZ, value.c_str(), DWORD((value.size() + 1) * sizeof(wchar_t))))
            throw std::runtime_error("Windows did not accept the file link");
    };
    for (auto [type, id, name, icon] : {std::tuple{L".aqua", L"AQUA.Launch", L"AQUA launcher", L"-2"}, {L".aqua-proj", L"AQUA.Project", L"AQUA project", L"-3"}}) {
        set(id, name);
        set(std::wstring(id) + L"\\DefaultIcon", L"\"" + program().wstring() + L"\"," + icon); // A number in icons.rc.
        set(std::wstring(id) + L"\\shell\\open\\command", L"\"" + program().wstring() + L"\" \"%1\"");
        set(type, id);
    }
    SHChangeNotify(SHCNE_ASSOCCHANGED, SHCNF_IDLIST, nullptr, nullptr);
}
// Links the files if nothing opens them, if the linked AQUA.exe is gone, or if its link has no icon yet. Keeps the link to another copy or program.
inline void keepLinked(const std::wstring& classes = L"Software\\Classes\\") {
    auto get = [&](const std::wstring& key) {
        wchar_t value[2048]{};
        DWORD size = sizeof(value);
        return RegGetValueW(HKEY_CURRENT_USER, (classes + key).c_str(), nullptr, RRF_RT_REG_SZ, nullptr, value, &size) ? std::wstring() : std::wstring(value);
    };
    for (std::wstring type : {L".aqua", L".aqua-proj"}) {
        auto id = get(type);
        auto command = get(id + L"\\shell\\open\\command"); // "<program>" "%1"
        std::error_code ec;
        fs::path linked = command.substr(std::min<size_t>(1, command.size()), command.find(L'"', 1) - 1);
        if (id.empty() || (id.starts_with(L"AQUA.") && (!fs::exists(linked, ec) || (linked == program() && get(id + L"\\DefaultIcon").empty()))))
            return linkFiles(classes);
    }
}
// Replaces a file in the first argument with the options it stands for. Starts the game and exits for a game's file.
inline std::vector<std::string> arguments(int argc, char** argv) {
    std::vector<std::string> out(argv, argv + argc);
    if (argc < 2)
        return out;
    if (out[1] == "--link-files") { // For TestLaunch: a key other than the real one.
        keepLinked(argc > 2 ? fs::path(argv[2]).wstring() : L"Software\\Classes\\");
        ExitProcess(0);
    }
    fs::path file = argv[1];
    std::vector<std::string> rest(argv + 2, argv + argc);
    auto type = file.extension().string();
    if (_stricmp(type.c_str(), ".aqua-proj") == 0)
        out = {argv[0], "--project", fs::absolute(file).string()};
    else if (_stricmp(type.c_str(), ".aqua") == 0) {
        auto l = engine::Launch::load(file);
        if (!l.game.empty()) {
            startGame(l.game, rest);
            ExitProcess(0);
        }
        out = {argv[0]};
        if (!l.project.empty())
            out.insert(out.end(), {"--project", l.project.string()});
        if (!l.open.empty())
            out.insert(out.end(), {"--open", l.open.string()});
        if (!l.commands.empty())
            out.insert(out.end(), {"--run", l.commands.string()});
        if (l.play)
            out.push_back("--play");
    } else
        return out;
    out.insert(out.end(), rest.begin(), rest.end());
    return out;
}
} // namespace launch
