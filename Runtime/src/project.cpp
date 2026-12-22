// Projects for editors: the project file, new-project templates and the recent-projects list.
#include "internal.hpp"
#include <engine/log.hpp>
#include <engine/studio.hpp>
#include <algorithm>
#include <chrono>
#include <fstream>
#include <sstream>
#include <iomanip>
#include <stdexcept>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif
namespace engine {
namespace fs = std::filesystem;
std::string readText(const fs::path& file) {
    std::ifstream f(file);
    std::stringstream all;
    all << f.rdbuf();
    auto text = std::move(all).str();
#ifdef _WIN32
    if (GetACP() != CP_UTF8)
        return text; // Paths are in the code page here too.
    auto more = [&](size_t i, size_t n) { // n bytes from i continue a letter.
        for (size_t k = i; k < i + n; k++)
            if (k >= text.size() || (uint8_t(text[k]) & 0xC0) != 0x80)
                return false;
        return true;
    };
    std::string out;
    for (size_t i = 0; i < text.size();) {
        auto c = uint8_t(text[i]);
        size_t n = c < 0x80 ? 1 : c >= 0xC2 && c < 0xE0 ? 2 : c >= 0xE0 && c < 0xF0 ? 3 : c >= 0xF0 && c < 0xF5 ? 4 : 0;
        if (n && more(i + 1, n - 1))
            out.append(text, i, n), i += n;
        else { // shortcut: Western Windows only (1252), use the system's own code page when someone needs another.
            wchar_t wide = L'?';
            char utf8[4]{};
            MultiByteToWideChar(1252, 0, &text[i++], 1, &wide, 1);
            out.append(utf8, WideCharToMultiByte(CP_UTF8, 0, &wide, 1, utf8, 4, nullptr, nullptr));
        }
    }
    return out;
#else
    return text;
#endif
}
std::string assetFolder(const std::filesystem::path& file) {
    auto ext = extensionOf(file);
    for (auto [type, exts] : {std::pair{"Models", ".obj .gltf .glb .bin"}, {"Textures", ".png .jpg .jpeg .tga .bmp .ppm .hdr"},
                              {"Materials", ".material"}, {"Prefabs", ".prefab"}, {"Audio", ".wav"}, {"Levels", ".level"}})
        if (!ext.empty() && (std::string(" ") + exts + " ").find(" " + ext + " ") != std::string::npos)
            return type;
    return "";
}
Level starterLevel(const std::filesystem::path& models, const std::filesystem::path& textures) {
    auto& assets = models;
    Level l;
    auto add = [&](const char* name, const char* shape, Vec3 p, Vec3 scale, unsigned color, Body body) {
        Object o;
        o.name = name;
        o.model = shape;
        o.transform.position = p;
        o.transform.scale = scale;
        o.material.color = color;
        o.body = body;
        l.objects.push_back(o);
    };
    add("Grid floor", "@box", {0, -.18f, 0}, {14, .36f, 14}, 0x596572, Body::Fixed);
    l.objects.back().material.texture = (textures / "grid.ppm").generic_string();
    add("Plinth", "@box", {0, .38f, 0}, {2.5f, .76f, 2.5f}, 0x283142, Body::Fixed);
    add("Copper", "@sphere", {0, 1.82f, 0}, {2, 2, 2}, 0xfc6430, Body::Dynamic);
    l.objects.back().material.metallic = .72f;
    l.objects.back().material.roughness = .22f;
    add("Crystal", (assets / "crystal.obj").generic_string().c_str(), {-2.45f, 1, .1f}, {1.17f, 1.17f, 1.17f}, 0x15bdd2,
        Body::Dynamic);
    l.objects.back().transform.rotation.y = .48f;
    add("Ceramic", "@sphere", {2.35f, 2.1f, 0}, {1.42f, 1.42f, 1.42f}, 0xffedce, Body::Dynamic);
    l.objects.back().bounce = .67f;
    l.lights[0].position = {-2, 3, -3};
    l.sun = {.8f, 1, -.38f};
    try {
        auto beacon = importGltf((assets / "beacon.glb").generic_string());
        beacon[0].transform.position = {-3.4f, 0, 2.3f};
        beacon[0].transform.scale = {1.25f, 1.25f, 1.25f};
        int offset = int(l.objects.size());
        for (auto& o : beacon) {
            if (o.parent >= 0)
                o.parent += offset;
            l.objects.push_back(o);
        }
    } catch (const std::exception& e) {
        warn("assets", "Starter scene without the glTF sample: {}", e.what());
    }
    return l;
}
static void checkName(const std::string& name) {
    if (name.empty() || name.size() > 64 || name.find_first_of("/\\:*?\"<>|") != name.npos ||
        name.find_first_not_of(' ') == name.npos || name.back() == '.' || name.back() == ' ')
        throw std::runtime_error("Use a project name of 1 to 64 characters without / \\ : * ? \" < > |");
}
fs::path projectFile(const fs::path& folder) {
    std::error_code ec;
    fs::path found;
    for (fs::directory_iterator it(folder, ec), end; !ec && it != end; it.increment(ec))
        if (it->path().extension() == ".aqua-proj" && (found.empty() || it->path() < found))
            found = it->path();
    if (found.empty() && fs::exists(folder / "project.engine", ec))
        found = folder / "project.engine";
    return found;
}
Project Project::load(const fs::path& path) {
    auto file = fs::is_directory(path) ? projectFile(path) : path;
    auto folder = fs::is_directory(path) ? path : fs::absolute(path).parent_path();
    std::istringstream f(readText(file));
    std::string magic, extra;
    Project p;
    if (!(f >> magic) || magic != "PROJECT1")
        throw std::runtime_error("Not an engine project: " + folder.string());
    if (!(f >> std::quoted(p.name) >> std::quoted(p.level)) || (f >> extra))
        throw std::runtime_error("Invalid project file in " + folder.string());
    checkName(p.name);
    if (p.level.empty() || fs::path(p.level).is_absolute() || p.level.find("..") != p.level.npos)
        throw std::runtime_error("The start level must be inside the project: " + p.level);
    p.folder = fs::absolute(folder).lexically_normal();
    p.file = fs::absolute(file).lexically_normal();
    return p;
}
void Project::save() {
    checkName(name);
    auto target = file.extension() == ".aqua-proj" ? file : folder / (name + ".aqua-proj");
    auto temp = target;
    temp += ".tmp"; // The old file stays whole until the new one is complete.
    std::ofstream f(temp);
    f.exceptions(std::ios::failbit | std::ios::badbit);
    f << "PROJECT1\n" << std::quoted(name) << "\n" << std::quoted(level) << "\n";
    f.close();
    fs::rename(temp, target);
    file = target;
    fs::remove(folder / "project.engine"); // Only after the new file is complete.
}
Launch Launch::load(const fs::path& file) {
    std::istringstream f(readText(file));
    std::string word;
    if (!(f >> word) || word != "AQUA1")
        throw std::runtime_error("Not an AQUA file: " + file.string());
    Launch l;
    auto folder = fs::absolute(file).parent_path();
    auto text = [&] {
        std::string s;
        if (!(f >> std::quoted(s, '"', '\x1')) || s.empty()) // Not the usual escape character, so that a\b stays a path.
            throw std::runtime_error("Missing text after " + word + " in " + file.string());
        return s;
    };
    while (f >> word)
        if (word == "game")
            l.game = text();
        else if (word == "project")
            l.project = (folder / text()).lexically_normal();
        else if (word == "open")
            l.open = (folder / text()).lexically_normal();
        else if (word == "commands")
            l.commands = (folder / text()).lexically_normal();
        else if (word == "play")
            l.play = true;
        else
            throw std::runtime_error("Unknown word " + word + " in " + file.string());
    // A name only, so that a file from someone else cannot start any program on the computer.
    if (!std::all_of(l.game.begin(), l.game.end(), [](unsigned char c) { return std::isalnum(c) || c == '-' || c == '_'; }))
        throw std::runtime_error("Use the name of a game, without a folder, in " + file.string());
    bool editor = !l.project.empty() || !l.open.empty() || !l.commands.empty();
    if (l.game.empty() ? !editor : editor || l.play)
        throw std::runtime_error("Use either a game, or a project, level or commands, in " + file.string());
    if (l.play && l.project.empty())
        throw std::runtime_error("play needs a project in " + file.string());
    return l;
}
Project createProject(const fs::path& folder, const std::string& name, bool starter, const fs::path& engineAssets) {
    checkName(name);
    std::error_code ec;
    if (fs::exists(folder) && !fs::is_empty(folder, ec))
        throw std::runtime_error("Choose an empty or new folder: " + folder.string());
    for (auto sub : {"Assets/Models", "Assets/Textures", "Assets/Materials", "Assets/Prefabs", "Assets/Audio", "Levels"})
        fs::create_directories(folder / sub);
    Project p;
    p.name = name;
    p.folder = fs::absolute(folder).lexically_normal();
    Level level;
    if (starter) { // Copies the sample assets, with their IDs, so the project stands alone.
        std::vector<std::pair<fs::path, fs::path>> copies;
        for (auto& e : fs::directory_iterator(engineAssets)) {
            auto type = assetFolder(e.path());
            if (e.is_regular_file() && !type.empty())
                copies.push_back({e.path(), p.folder / "Assets" / type / e.path().filename()});
        }
        copyAssets(copies);
        level = starterLevel(p.folder / "Assets/Models", p.folder / "Assets/Textures");
    }
    level.save(p.folder / p.level);
    p.save();
    return p;
}
Game Game::load(const fs::path& data) {
    std::istringstream f(readText(data / "game.txt"));
    std::string magic, extra;
    Game g;
    if (!(f >> magic) || magic != "GAME1")
        throw std::runtime_error("No game in " + data.string());
    if (!(f >> std::quoted(g.name) >> g.start.x >> g.start.y >> g.start.z >> g.yaw) || (f >> extra))
        throw std::runtime_error("Invalid file " + (data / "game.txt").string());
    checkName(g.name);
    return g;
}
// The licenses ask that their text goes with every copy of the program.
static void writeLicenses(const fs::path& libraries, const fs::path& file) {
    std::ofstream out(file, std::ios::binary);
    out.exceptions(std::ios::failbit | std::ios::badbit);
    out << "This program contains the libraries below. Its interface fonts are Droid Sans and Roboto (Apache License 2.0,\n"
           "https://www.apache.org/licenses/LICENSE-2.0), Font Awesome (SIL Open Font License 1.1, https://openfontlicense.org)\n"
           "and Kenney Icon Font (CC0).\n";
    for (auto [name, path] : {std::pair{"bgfx", "bgfx/LICENSE"}, {"bx", "bx/LICENSE"}, {"bimg", "bimg/LICENSE"}, {"Jolt Physics", "JoltPhysics/LICENSE"},
                              {"tinyobjloader", "tinyobjloader/LICENSE"}, {"Dear ImGui", "bgfx/3rdparty/dear-imgui/LICENSE.txt"},
                              {"meshoptimizer", "bgfx/3rdparty/meshoptimizer/LICENSE.md"}, {"cgltf", "bgfx/3rdparty/cgltf/LICENSE"},
                              {"stb", "bgfx/3rdparty/stb/LICENSE"}, {"IconFontCppHeaders", "bgfx/3rdparty/iconfontheaders/LICENSE"},
                              {"DirectX-Headers", "bgfx/3rdparty/directx-headers/LICENSE"}, {"LodePNG", "bimg/3rdparty/lodepng/LICENSE"},
                              {"TinyEXR", "bimg/3rdparty/tinyexr/LICENSE"}, {"miniz", "bimg/3rdparty/tinyexr/deps/miniz/LICENSE"},
                              {"libsquish", "bimg/3rdparty/libsquish/LICENSE"}, {"etc1", "bimg/3rdparty/etc1/LICENSE"},
                              {"astc-encoder", "bimg/3rdparty/astc-encoder/LICENSE.txt"}, {"simplewebp", "bimg/3rdparty/simplewebp/LICENSE.md"},
                              {"dav1d", "bimg/3rdparty/dav1d/LICENSE"}, {"libavif", "bimg/3rdparty/libavif/LICENSE"}}) {
        std::ifstream in(libraries / path, std::ios::binary);
        if (!in)
            throw std::runtime_error("No license file " + (libraries / path).string());
        out << "\n\n==== " << name << " ====\n\n" << in.rdbuf();
    }
}
void exportGame(Level level, const Game& game, const fs::path& engine, const fs::path& folder) {
    checkName(game.name);
    level.validate();
    auto bin = engine / "build/cmake/bgfx";
    if (!fs::exists(bin / "Player.exe"))
        throw std::runtime_error("Player.exe is not built. Run Scripts/BuildStudio.cmd.");
    const auto data = folder / "data", fresh = folder / "data.new";
    if (fs::exists(folder) && !fs::is_empty(folder) && !fs::exists(data / "game.txt") && !fs::exists(fresh))
        throw std::runtime_error("This folder has other files in it: " + folder.string());
    fs::create_directories(folder);
    fs::remove_all(fresh); // Left by an export that failed.
    try {
        packLevel(std::move(level), fresh);
        fs::create_directories(fresh / "shaders");
        for (auto api : {"dxbc", "glsl", "spirv"})
            fs::copy(engine / "Runtime/shaders" / api, fresh / "shaders" / api, fs::copy_options::recursive);
        std::ofstream f(fresh / "game.txt");
        f.exceptions(std::ios::failbit | std::ios::badbit);
        f << std::setprecision(9) << "GAME1\n" << std::quoted(game.name) << "\n"
          << game.start.x << " " << game.start.y << " " << game.start.z << " " << game.yaw << "\n";
        f.close();
        writeLicenses(engine / "ThirdParty", folder / "Licenses.txt");
        // Fails while the game runs, before the old data goes.
        fs::copy_file(bin / "Player.exe", folder / (game.name + ".exe"), fs::copy_options::overwrite_existing);
        for (auto& dll : fs::directory_iterator(bin / "redist")) // The C++ runtime, which not every computer has.
            fs::copy_file(dll.path(), folder / dll.path().filename(), fs::copy_options::overwrite_existing);
    } catch (...) {
        std::error_code ec;
        fs::remove_all(fresh, ec);
        throw;
    }
    fs::remove_all(data);
    fs::rename(fresh, data);
    info("project", "Exported {} to {}", game.name, folder.string());
}
std::vector<RecentProject> readRecent(const fs::path& file) {
    std::vector<RecentProject> list;
    std::istringstream f(readText(file));
    std::string magic;
    if (!(f >> magic) || magic != "RECENT1")
        return list; // Missing or unknown: start empty.
    RecentProject r;
    std::string folder;
    while (list.size() < 100 && f >> std::quoted(folder) >> std::quoted(r.name) >> r.opened) {
        r.folder = folder;
        list.push_back(r);
    }
    return list;
}
void writeRecent(const fs::path& file, const std::vector<RecentProject>& list) {
    fs::create_directories(file.parent_path());
    auto temp = file;
    temp += ".tmp";
    {
        std::ofstream f(temp);
        f.exceptions(std::ios::failbit | std::ios::badbit);
        f << "RECENT1\n";
        for (auto& r : list)
            f << std::quoted(r.folder.string()) << " " << std::quoted(r.name) << " " << r.opened << "\n";
    }
    fs::rename(temp, file);
}
std::vector<RecentProject> touchRecent(std::vector<RecentProject> list, const Project& project) {
    std::erase_if(list, [&](auto& r) { return fs::path(r.folder).lexically_normal() == project.folder; });
    auto now = std::chrono::duration_cast<std::chrono::seconds>(std::chrono::system_clock::now().time_since_epoch());
    list.insert(list.begin(), {project.folder, project.name, int64_t(now.count())});
    return list;
}
} // namespace engine
