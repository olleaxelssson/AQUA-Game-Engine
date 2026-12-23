// The code editors on this computer, to open scripts with.
#pragma once
#include <filesystem>
#include <shlobj.h>
#include <string>
#include <vector>
#include <windows.h>
namespace editors {
namespace fs = std::filesystem;
struct Editor {
    std::string name;
    fs::path program;
};
inline fs::path known(const KNOWNFOLDERID& id) {
    wchar_t* text = nullptr;
    fs::path out;
    if (SUCCEEDED(SHGetKnownFolderPath(id, 0, nullptr, &text)))
        out = text;
    CoTaskMemFree(text);
    return out;
}
inline std::vector<Editor> find() {
    std::vector<Editor> out;
    std::error_code ec;
    auto add = [&](const std::string& name, const fs::path& program) {
        if (fs::is_regular_file(program, ec) && std::none_of(out.begin(), out.end(), [&](auto& e) { return e.name == name; }))
            out.push_back({name, program.lexically_normal()});
    };
    const auto mine = known(FOLDERID_LocalAppData) / "Programs", all = known(FOLDERID_ProgramFiles), old = known(FOLDERID_ProgramFilesX86);
    for (auto& root : {mine, all, old}) {
        add("Visual Studio Code", root / "Microsoft VS Code/Code.exe");
        add("VS Code Insiders", root / "Microsoft VS Code Insiders/Code - Insiders.exe");
        add("Cursor", root / "cursor/Cursor.exe");
        add("Windsurf", root / "Windsurf/Windsurf.exe");
        add("VSCodium", root / "VSCodium/VSCodium.exe");
        add("Zed", root / "Zed/bin/Zed.exe");
        add("Notepad++", root / "Notepad++/notepad++.exe");
        add("Sublime Text", root / "Sublime Text/sublime_text.exe");
        for (auto& ide : fs::directory_iterator(root == mine ? root : root / "JetBrains", ec)) { // The folder has the version in its name.
            add("CLion", ide.path() / "bin/clion64.exe");
            add("Rider", ide.path() / "bin/rider64.exe");
        }
    }
    for (auto& root : {all, old})
        for (auto& version : fs::directory_iterator(root / "Microsoft Visual Studio", ec))
            for (auto& edition : fs::directory_iterator(version.path(), ec))
                add("Visual Studio " + version.path().filename().string(), edition.path() / "Common7/IDE/devenv.exe");
    return out;
}
// What to start the program with. Those that work with folders also get the engine's, so that they know its headers.
inline std::wstring arguments(const fs::path& program, const fs::path& folder, const fs::path& file) {
    const auto name = program.stem().wstring();
    const auto quoted = [](const fs::path& p) { return L"\"" + p.wstring() + L"\""; };
    for (auto* like : {L"Code", L"Code - Insiders", L"Cursor", L"Windsurf", L"VSCodium"})
        if (!_wcsicmp(name.c_str(), like))
            return quoted(folder) + L" --goto " + quoted(file);
    if (!_wcsicmp(name.c_str(), L"Zed"))
        return quoted(folder) + L" " + quoted(file);
    if (!_wcsicmp(name.c_str(), L"devenv"))
        return L"/Edit " + quoted(file); // In the window that is open, if there is one.
    return quoted(file);
}
} // namespace editors
