// Projects for editors: the project file, new-project templates and the recent-projects list.
#include <engine/log.hpp>
#include <engine/studio.hpp>
#include <algorithm>
#include <chrono>
#include <fstream>
#include <iomanip>
#include <stdexcept>
namespace engine {
namespace fs = std::filesystem;
std::string assetFolder(const std::filesystem::path& file) {
    auto ext = file.extension().string();
    std::transform(ext.begin(), ext.end(), ext.begin(), [](unsigned char c) { return char(std::tolower(c)); });
    for (auto [type, exts] : {std::pair{"Models", ".obj .gltf .glb .bin"}, {"Textures", ".png .jpg .jpeg .tga .bmp .ppm .hdr"},
                              {"Materials", ".material"}, {"Prefabs", ".prefab"}, {"Levels", ".level"}})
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
Project Project::load(const fs::path& folder) {
    std::ifstream f(folder / "project.engine");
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
    return p;
}
void Project::save() const {
    checkName(name);
    std::ofstream f(folder / "project.engine");
    f.exceptions(std::ios::failbit | std::ios::badbit);
    f << "PROJECT1\n" << std::quoted(name) << "\n" << std::quoted(level) << "\n";
}
Project createProject(const fs::path& folder, const std::string& name, bool starter, const fs::path& engineAssets) {
    checkName(name);
    std::error_code ec;
    if (fs::exists(folder) && !fs::is_empty(folder, ec))
        throw std::runtime_error("Choose an empty or new folder: " + folder.string());
    for (auto sub : {"Assets/Models", "Assets/Textures", "Assets/Materials", "Assets/Prefabs", "Levels"})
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
std::vector<RecentProject> readRecent(const fs::path& file) {
    std::vector<RecentProject> list;
    std::ifstream f(file);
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
