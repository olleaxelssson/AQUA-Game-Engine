#pragma once
// Letters that the built-in font does not have: Cyrillic, Greek, Japanese, Korean, Chinese and signs, from the fonts of Windows.
#include <imgui/imgui.h>
#include <windows.h>
#include <string>
#include <utility>
#include <vector>
namespace engine {
// Call it after imguiCreate, for each font. The files are mapped, not read: only the letters that are drawn cost memory. No
// text from right to left and no joined letters, as Arabic, Hebrew and Thai need.
inline void addWindowsLetters(ImFont* font, float size) {
    static const auto files = [] {
        wchar_t folder[MAX_PATH]{};
        GetWindowsDirectoryW(folder, MAX_PATH);
        std::vector<const wchar_t*> names{L"segoeui.ttf", L"YuGothR.ttc", L"malgun.ttf", L"msyh.ttc", L"seguisym.ttf"};
        if (PRIMARYLANGID(GetUserDefaultUILanguage()) == LANG_CHINESE) // Chinese and Japanese share letters, but draw some in another way.
            std::swap(names[1], names[3]);
        std::vector<std::pair<void*, int>> out; // Open until the program ends.
        for (auto* name : names) {
            auto file = CreateFileW((std::wstring(folder) + L"\\Fonts\\" + name).c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
            if (file == INVALID_HANDLE_VALUE)
                continue;
            LARGE_INTEGER bytes{};
            GetFileSizeEx(file, &bytes);
            if (auto map = CreateFileMappingW(file, nullptr, PAGE_READONLY, 0, 0, nullptr)) {
                if (auto* view = MapViewOfFile(map, FILE_MAP_READ, 0, 0, 0))
                    out.push_back({view, int(bytes.QuadPart)});
                CloseHandle(map);
            }
            CloseHandle(file);
        }
        return out;
    }();
    ImFontConfig config;
    config.FontDataOwnedByAtlas = false, config.MergeMode = true, config.DstFont = font;
    for (auto& [data, bytes] : files)
        ImGui::GetIO().Fonts->AddFontFromMemoryTTF(data, bytes, size, &config);
}
} // namespace engine
