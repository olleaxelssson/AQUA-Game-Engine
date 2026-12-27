// Projects for editors: the project file, new-project templates and the recent-projects list.
#include "internal.hpp"
#include <engine/flat.hpp>
#include <engine/addon.hpp>
#include <engine/log.hpp>
#include <engine/shading.hpp>
#include <engine/math.hpp>
#include <engine/world.hpp>
#include <algorithm>
#include <chrono>
#include <fstream>
#include <set>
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
    std::string text;
    try {
        text = readFile(file, true);
    } catch (const std::exception&) {
        return {};
    }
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
    for (auto [type, exts] : {std::pair{"Models", ".obj .stl .gltf .glb .fbx .bin"}, {"Textures", ".png .jpg .jpeg .tga .bmp .ppm .hdr"},
                              {"Materials", ".material .physics"}, {"Prefabs", ".prefab"}, {"Audio", ".wav .ogg .mp3 .m4a .flac"}, {"Levels", ".level"}})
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
        appendObjects(l, std::move(beacon));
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
static void checkVersion(const std::string& version) {
    if (version.size() > 24 || std::ranges::any_of(version, [](unsigned char c) { return c < ' '; }))
        throw std::runtime_error("Use a version of at most 24 characters");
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
    std::string magic;
    Project p;
    if (!(f >> magic) || magic != "PROJECT1")
        throw std::runtime_error("Not an engine project: " + folder.string());
    if (!(f >> std::quoted(p.name) >> std::quoted(p.level)))
        throw std::runtime_error("Invalid project file in " + folder.string());
    for (std::string word, name; f >> word;)
        if (float value = 0; word == "mods")
            p.mods = true;
        else if (word == "version" && f >> std::quoted(p.version))
            checkVersion(p.version);
        else if (word == "first" && f >> name >> value && std::isfinite(value))
            p.first[name] = value;
        else
            throw std::runtime_error("Invalid project file in " + folder.string());
    checkName(p.name);
    if (p.level.empty() || fs::path(p.level).is_absolute() || p.level.find("..") != p.level.npos)
        throw std::runtime_error("The start level must be inside the project: " + p.level);
    p.folder = fs::absolute(folder).lexically_normal();
    p.file = fs::absolute(file).lexically_normal();
    return p;
}
void Project::save() {
    checkName(name), checkVersion(version);
    auto target = file.extension() == ".aqua-proj" ? file : folder / (name + ".aqua-proj");
    std::ostringstream f;
    f << "PROJECT1\n" << std::quoted(name) << "\n" << std::quoted(level) << (mods ? "\nmods\n" : "\n");
    if (!version.empty())
        f << "version " << std::quoted(version) << "\n";
    for (auto& [setting, value] : first)
        f << "first " << setting << " " << value << "\n";
    writeFile(target, f.str());
    file = target;
    fs::remove(folder / "project.engine"); // Only after the new file is complete.
}
Project copyProject(const Project& from, const fs::path& folder, const std::string& name) {
    checkName(name);
    std::error_code ec;
    const bool there = fs::exists(folder);
    if (there && !fs::is_empty(folder, ec))
        throw std::runtime_error("Choose an empty or new folder: " + folder.string());
    const auto source = fs::weakly_canonical(from.folder), target = fs::weakly_canonical(fs::absolute(folder));
    if (std::ranges::mismatch(source, target).in1 == source.end())
        throw std::runtime_error("A copy of a project cannot be in the project: " + folder.string());
    try {
        fs::create_directories(target);
        for (auto& e : fs::directory_iterator(source)) {
            const auto file = e.path().filename().string();
            if (e.is_directory() ? file.starts_with(".") || file == "Exports" : e.path().extension() == ".aqua-proj" || file == "project.engine")
                continue;
            fs::copy(e.path(), target / e.path().filename(), fs::copy_options::recursive);
        }
        std::vector<fs::path> lost;
        for (auto& e : fs::recursive_directory_iterator(target))
            if (e.path().extension() == ".autosave")
                lost.push_back(e.path());
        for (auto& f : lost)
            fs::remove(f);
        auto to = from;
        to.name = name, to.folder = target.lexically_normal(), to.file.clear();
        to.save();
        return to;
    } catch (...) { // No half of a project.
        for (auto& e : fs::directory_iterator(target, ec))
            fs::remove_all(e.path(), ec);
        if (!there)
            fs::remove(target, ec);
        throw;
    }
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
Project createProject(const fs::path& folder, const std::string& name, bool starter, const fs::path& engineAssets, const fs::path& start) {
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
    auto add = [](auto& copies, const fs::path& from, const fs::path& to) {
        copies.push_back({from, to / from.filename()});
        for (auto& file : sizeFiles(from))
            if (std::pair copy{file, to / ".sizes" / file.filename()}; std::find(copies.begin(), copies.end(), copy) == copies.end()) // Two models can share a picture.
                copies.push_back(std::move(copy));
    };
    if (starter) { // Copies the sample assets, with their IDs, so the project stands alone.
        std::vector<std::pair<fs::path, fs::path>> copies;
        for (auto& e : fs::directory_iterator(engineAssets))
            if (auto type = assetFolder(e.path()); e.is_regular_file() && !type.empty())
                add(copies, e.path(), p.folder / "Assets" / type);
        copyAssets(copies);
        level = starterLevel(p.folder / "Assets/Models", p.folder / "Assets/Textures");
    }
    if (start.empty())
        level.save(p.folder / p.level);
    else {
        std::vector<std::pair<fs::path, fs::path>> copies{{start, p.folder / p.level}};
        for (auto& e : fs::directory_iterator(start.parent_path()))
            if (auto type = assetFolder(e.path()); e.is_regular_file() && !type.empty() && type != "Levels")
                add(copies, e.path(), p.folder / "Assets" / type);
        copyAssets(copies);
    }
    p.save();
    return p;
}
float footOf(const Object& o) {
    float low = 0;
    if (!o.model.empty())
        for (auto& v : readModel(o.model))
            low = std::min(low, v.pos.y);
    return -low * o.transform.scale.y;
}
std::optional<PlayerStart> playerStart(Level& level, int number) {
    std::optional<PlayerStart> found;
    auto wanted = number > 1 ? "Player start " + std::to_string(number) : "Player start";
    auto poses = level.matrices();
    for (size_t i = 0; i < level.objects.size(); i++) {
        auto& o = level.objects[i];
        if (o.name != "Player start" && !o.name.starts_with("Player start "))
            continue;
        o.visible = false, o.body = Body::None, o.trigger = false;
        o.joints.clear(), o.components.clear();
        auto& m = poses[i].m;
        if (o.name == wanted && !found)
            found = {{m[12], m[13], m[14]}, yawOf({m[8], 0, m[10]})};
    }
    removeInvalidJoints(level);
    if (level.plane == Plane::None && number <= 1 && !found) // An object that is the player begins where it is.
        for (size_t i = 0; i < level.objects.size() && !found; i++)
            if (isPlayer(level.objects[i])) {
                auto& m = poses[i].m;
                found = {{m[12], m[13] - footOf(level.objects[i]), m[14]}, yawOf({m[8], 0, m[10]})};
            }
    if (number <= 1 && !found) // A time trial begins at its ball.
        if (auto it = std::ranges::find(level.objects, GameRole::Player, &Object::role); it != level.objects.end())
            found = {it->transform.position, 0};
    if (level.plane != Plane::None && number <= 1 && !found) // The same in 2D.
        for (size_t i = 0; i < level.objects.size() && !found; i++)
            if (auto* c = findComponent(level.objects[i], "Player2D"))
                found = {{poses[i].m[12], poses[i].m[13] - overFeet(level.objects[i], *c, level.plane), 0}};
    return found;
}
Game Game::load(const fs::path& data) {
    std::istringstream f(readText(data / "game.txt"));
    std::string magic;
    Game g;
    if (!(f >> magic) || magic != "GAME1")
        throw std::runtime_error("No game in " + data.string());
    if (!(f >> std::quoted(g.name) >> g.start.x >> g.start.y >> g.start.z >> g.yaw >> g.stamp))
        throw std::runtime_error("Invalid file " + (data / "game.txt").string());
    for (std::string word; f >> word;)
        if (word == "mods")
            g.mods = true;
        else if (word != "version" || !(f >> std::quoted(g.version)))
            throw std::runtime_error("Invalid file " + (data / "game.txt").string());
    checkName(g.name);
    return g;
}
// Puts a picture into a program file as its icon, resource 1.
static void setIcon(const fs::path& program, Image image) {
    const int side = std::max(image.width, image.height); // Clear edges make it square.
    Image square{side, side, std::vector<uint8_t>(size_t(side) * side * 4)};
    for (int y = 0; y < image.height; y++)
        std::copy_n(&image.pixels[size_t(y) * image.width * 4], size_t(image.width) * 4,
                    &square.pixels[(size_t(y + (side - image.height) / 2) * side + (side - image.width) / 2) * 4]);
    std::string list;
    std::vector<std::string> pictures;
    auto put = [](std::string& to, uint32_t v, int bytes) {
        for (int i = 0; i < bytes; i++)
            to += char(v >> i * 8);
    };
    int last = 0;
    for (int size : {256, 48, 32, 16}) {
        auto t = thumbnail(square, size);
        if (t.width == std::exchange(last, t.width)) // The picture is smaller than this size.
            continue;
        const uint32_t w = uint32_t(t.width), mask = (w + 31) / 32 * 4;
        std::string p; // A bitmap from the bottom up, and an empty mask: the pixels have their own transparency.
        put(p, 40, 4), put(p, w, 4), put(p, w * 2, 4), put(p, 1, 2), put(p, 32, 2);
        for (int i = 0; i < 6; i++)
            put(p, 0, 4);
        for (uint32_t y = w; y--;)
            for (uint32_t x = 0; x < w; x++) {
                auto* c = &t.pixels[(size_t(y) * w + x) * 4];
                p += {char(c[2]), char(c[1]), char(c[0]), char(c[3])};
            }
        p.append(mask * w, '\0');
        put(list, w & 255, 1), put(list, w & 255, 1), put(list, 0, 2), put(list, 1, 2), put(list, 32, 2);
        put(list, uint32_t(p.size()), 4), put(list, uint32_t(pictures.size() + 1), 2);
        pictures.push_back(std::move(p));
    }
    std::string group;
    put(group, 0, 2), put(group, 1, 2), put(group, uint32_t(pictures.size()), 2), group += list;
    for (int tries = 0;; tries++) { // A virus scanner can hold a new program for a moment.
        HANDLE h = BeginUpdateResourceW(program.c_str(), FALSE);
        bool good = h != nullptr;
        for (size_t i = 0; good && i < pictures.size(); i++)
            good = UpdateResourceW(h, MAKEINTRESOURCEW(3), MAKEINTRESOURCEW(i + 1), 0, pictures[i].data(), DWORD(pictures[i].size())); // RT_ICON
        good = good && UpdateResourceW(h, MAKEINTRESOURCEW(14), MAKEINTRESOURCEW(1), 0, group.data(), DWORD(group.size())); // RT_GROUP_ICON
        if (h && EndUpdateResourceW(h, !good) && good)
            return;
        if (tries == 20)
            throw std::runtime_error("Cannot put the icon into " + program.string());
        Sleep(100);
    }
}
// The licenses ask that their text goes with every copy of the program.
static void writeLicenses(const fs::path& libraries, const fs::path& file) {
    std::ofstream out(file, std::ios::binary);
    out.exceptions(std::ios::failbit | std::ios::badbit);
    out << "This program contains the libraries below. Its interface fonts are Droid Sans and Roboto (Apache License 2.0,\n"
           "https://www.apache.org/licenses/LICENSE-2.0), Font Awesome (SIL Open Font License 1.1, https://openfontlicense.org)\n"
           "and Kenney Icon Font (CC0).\n";
    for (auto [name, path] : {std::pair{"bgfx", "bgfx/LICENSE"}, {"bx", "bx/LICENSE"}, {"bimg", "bimg/LICENSE"}, {"Jolt Physics", "JoltPhysics/LICENSE"},
                              {"tinyobjloader", "tinyobjloader/LICENSE"}, {"MikkTSpace", "MikkTSpace/LICENSE"}, {"Lumix Engine (parts of)", "Lumix/LICENSE"},
                              {"FidelityFX CAS", "FidelityFX-CAS/LICENSE"}, {"Parts of shaders", "ShaderParts/LICENSE"}, {"Dear ImGui", "bgfx/3rdparty/dear-imgui/LICENSE.txt"},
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
    // Other engines with parts in this one, see Docs/Borrowed-code.md. Each file is LICENSE-<name>.txt.
    std::set<fs::path> engines;
    for (auto& e : fs::directory_iterator(libraries / "Engines"))
        engines.insert(e.path());
    for (auto& path : engines)
        out << "\n\n==== " << path.stem().string().substr(8) << " (parts of) ====\n\n" << readFile(path);
}
// The level and all that its exits and regions lead to, with new names. file: its own, or empty.
std::vector<std::pair<std::string, Level>> levelsFrom(Level level, const fs::path& file, const std::string& first, const std::string& others, const fs::path& fresh) {
    std::vector<std::pair<std::string, Level>> levels;
    levels.emplace_back(first, std::move(level));
    auto place = [](const fs::path& p) { return fs::weakly_canonical(fs::absolute(p)); };
    std::map<fs::path, std::string> names;
    std::vector<std::string> regions;
    if (!file.empty())
        names[place(file)] = first;
    for (size_t k = 0; k < levels.size(); k++) { // Grows while exits lead to more.
        auto from = levels[k].second; // A copy: the list moves.
        auto where = k ? "The level " + levels[k].first : std::string("The first level");
        for (auto& [path, name] : names)
            if (name == levels[k].first)
                where = path.filename().string();
        from.validate();
        const bool part = std::find(regions.begin(), regions.end(), levels[k].first) != regions.end(); // Of another level.
        if (!part && !hasRegions(from) && std::none_of(from.objects.begin(), from.objects.end(), [](auto& o) { return o.body == Body::Fixed && !o.trigger; }))
            throw std::runtime_error("Nothing to stand on in " + where + ". Set the floor's body to Static first.");
        for (auto& o : from.objects)
            for (auto& c : o.components) {
                if (!findComponent(c.type))
                    throw std::runtime_error(o.name + " in " + where + " has the script " + c.type + ", which is not built. Build scripts first.");
                if (extensionOf(c.file) != ".level")
                    continue;
                auto target = place(c.file);
                auto& name = names[target];
                if (name.empty()) {
                    name = others + std::to_string(levels.size()) + ".level";
                    levels.emplace_back(name, Level::load(target));
                }
                if (c.type == "Region") {
                    regions.push_back(name), c.file = (fresh / name).string();
                    continue;
                }
                int number = c.values.contains("start") ? int(c.values.at("start")) : 0;
                auto to = std::find_if(levels.begin(), levels.end(), [&](auto& l) { return l.first == name; })->second;
                if (!playerStart(to, number))
                    throw std::runtime_error(target.filename().string() + " needs an object named Player start" + (number > 1 ? " " + std::to_string(number) : "") +
                                             ", because " + o.name + " in " + where + " leads there.");
                c.file = (fresh / name).string();
            }
        levels[k].second = std::move(from);
    }
    return levels;
}
void exportGame(Level level, const Game& game, const fs::path& engine, const fs::path& folder) {
    checkName(game.name);
    auto bin = engine / "build/cmake/bgfx";
    if (!fs::exists(bin / "Player.exe"))
        throw std::runtime_error("Player.exe is not built. Run Scripts/BuildStudio.cmd.");
    const auto old = folder / "data", pack = folder / "data.pack", fresh = folder / "data.new"; // old: from before there were packs.
    std::optional<Image> icon;
    if (!game.icon.empty())
        icon = readImage(game.icon.string());
    if (fs::exists(folder) && !fs::is_empty(folder) && !fs::exists(pack) && !fs::exists(old / "game.txt") && !fs::exists(fresh))
        throw std::runtime_error("This folder has other files in it: " + folder.string());
    auto levels = levelsFrom(std::move(level), game.file, "game.level", "level", fresh);
    fs::create_directories(folder);
    fs::remove_all(fresh); // Left by an export that failed.
    try {
        std::vector<std::string> files;
        for (auto& l : levels)
            files.push_back(l.first);
        for (auto& [name, one] : levels)
            for (auto& o : one.objects)
                if (auto& graph = o.material.graph; !graph.empty() && !surfaceReady(graph, engine / "Runtime/shaders"))
                    makeSurface(graph, engine / "Runtime/shaders", engine);
        packLevels(std::move(levels), fresh);
        fs::create_directories(fresh / "shaders");
        for (auto api : {"dxbc", "glsl", "spirv"})
            fs::copy(engine / "Runtime/shaders" / api, fresh / "shaders" / api, fs::copy_options::recursive);
        uint64_t stamp = 14695981039346656037u; // FNV-1a. Not for safety: only to notice other levels.
        for (auto& name : files)
            for (unsigned char c : readText(fresh / name))
                stamp = (stamp ^ c) * 1099511628211u;
        std::ofstream f(fresh / "game.txt");
        f.exceptions(std::ios::failbit | std::ios::badbit);
        f << std::setprecision(9) << "GAME1\n" << std::quoted(game.name) << "\n"
          << game.start.x << " " << game.start.y << " " << game.start.z << " " << game.yaw << "\n" << stamp << (game.mods ? " mods\n" : "\n");
        if (!game.version.empty())
            f << "version " << std::quoted(game.version) << "\n";
        f.close();
        std::ostringstream first;
        for (auto& [setting, value] : game.first)
            first << setting << " " << value << "\n";
        if (!game.first.empty())
            writeFile(fresh / "Settings.txt", first.str());
        writeFile(fresh / "version.txt", versionOf(fresh));
        writePack(fresh, folder / "data.pack.new");
        writeLicenses(engine / "ThirdParty", folder / "Licenses.txt");
        // Fails while the game runs, before the old data goes.
        fs::copy_file(bin / "Player.exe", folder / (game.name + ".exe"), fs::copy_options::overwrite_existing);
        if (icon)
            setIcon(folder / (game.name + ".exe"), std::move(*icon));
        // The parts of the C++ runtime that the program names. Not every computer has them.
        auto program = readFile(bin / "Player.exe");
        auto lower = [](std::string s) { return std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return char(std::tolower(c)); }), s; };
        program = lower(std::move(program));
        for (auto& dll : fs::directory_iterator(bin / "redist"))
            if (program.find(lower(dll.path().filename().string())) != std::string::npos)
                fs::copy_file(dll.path(), folder / dll.path().filename(), fs::copy_options::overwrite_existing);
    } catch (...) {
        std::error_code ec;
        fs::remove_all(fresh, ec);
        fs::remove(folder / "data.pack.new", ec);
        throw;
    }
    fs::rename(folder / "data.pack.new", pack);
    fs::remove_all(fresh);
    if (fs::exists(old / "game.txt"))
        fs::remove_all(old);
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
    std::ostringstream f;
    f << "RECENT1\n";
    for (auto& r : list)
        f << std::quoted(r.folder.string()) << " " << std::quoted(r.name) << " " << r.opened << "\n";
    writeFile(file, f.str());
}
std::vector<RecentProject> touchRecent(std::vector<RecentProject> list, const Project& project) {
    std::erase_if(list, [&](auto& r) { return fs::path(r.folder).lexically_normal() == project.folder; });
    auto now = std::chrono::duration_cast<std::chrono::seconds>(std::chrono::system_clock::now().time_since_epoch());
    list.insert(list.begin(), {project.folder, project.name, int64_t(now.count())});
    return list;
}
} // namespace engine
