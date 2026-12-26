// What a double-click on an .aqua or .aqua-proj file does, and the link in Windows that makes it work.
#pragma once
#include <engine/playtest.hpp>
#include <engine/studio.hpp>
#include <windows.h>
#include <shlobj.h>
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
