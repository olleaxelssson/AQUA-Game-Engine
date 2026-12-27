#include "internal.hpp"
#include <engine/animation.hpp>
#include <engine/component.hpp>
#include <engine/log.hpp>
#include <engine/package.hpp>
#include <fstream>
#include <iomanip>
#include <sstream>
namespace engine {
namespace fs = std::filesystem;
namespace {
constexpr int mostVersion = 1000000;
void need(bool good, const std::string& problem) {
    if (!good)
        throw std::runtime_error(problem);
}
std::string lower(std::string text) {
    std::ranges::transform(text, text.begin(), [](char c) { return c >= 'A' && c <= 'Z' ? char(c + 32) : c; });
    return text;
}
std::string inPack(const Package::File& f) { return lower((f.script ? "scripts/" : "files/") + f.name); }
std::string textOf(const Package& p) {
    std::ostringstream f;
    f << "PACKAGE1 " << p.version << "\n" << std::quoted(p.name) << "\n" << std::quoted(p.maker) << "\n" << std::quoted(p.about) << "\n" << p.files.size() << "\n";
    for (auto& one : p.files)
        f << (one.script ? "script " : "file ") << (one.ours ? "1 " : "0 ") << (one.id.empty() ? "-" : one.id) << " " << one.sum << " " << std::quoted(one.name) << "\n";
    return f.str();
}
// Windows gives some names another meaning: "CON", and a dot or a space at the end.
void checkPlace(const Package::File& f) {
    static const std::set<std::string> devices{"con", "prn", "aux", "nul", "com1", "com2", "com3", "com4", "com5", "com6", "com7", "com8", "com9", "lpt1", "lpt2", "lpt3", "lpt4", "lpt5", "lpt6", "lpt7", "lpt8", "lpt9"};
    const auto bad = "It has a file with a place that it cannot have: " + f.name;
    need(!f.name.empty() && f.name.size() < 200 && f.name[0] != '/' && f.name.find_first_of(":\\*?\"<>|") == f.name.npos && std::ranges::none_of(f.name, [](char c) { return uint8_t(c) < 32; }), bad);
    size_t at = 0;
    for (int part = 0; at <= f.name.size(); part++) {
        const auto end = std::min(f.name.find('/', at), f.name.size());
        const auto one = lower(f.name.substr(at, end - at));
        need(!one.empty() && one.back() != '.' && one.back() != ' ' && (one[0] != '.' || one == ".sizes") && !devices.contains(one.substr(0, one.find('.'))) && (part || one != "packages"), bad);
        at = end + 1;
    }
    const auto kind = extensionOf(f.name);
    if (f.script)
        need((kind == ".cpp" || kind == ".hpp") && f.name.find('/') == f.name.npos && validComponentName(fs::path(f.name).stem().string()), bad);
    else
        need(!isProgram(f.name) && !kind.starts_with(".aqua") && kind != ".meta" && kind != ".engine", "It has a file that a package cannot have: " + f.name);
}
Package parse(const std::string& text) {
    std::istringstream f(text);
    std::string word;
    Package p;
    size_t count = 0;
    need(f >> word >> p.version >> std::quoted(p.name) >> std::quoted(p.maker) >> std::quoted(p.about) >> count && word == "PACKAGE1" && p.version > 0 && p.version <= mostVersion && count <= 20000,
         "It is not a package");
    p.name = oneLine(p.name, 60), p.maker = oneLine(p.maker, 60), p.about = oneLine(p.about, 300);
    p.id();
    std::set<std::string> names;
    for (; count; count--) {
        Package::File one;
        need(f >> word >> one.ours >> one.id >> one.sum >> std::quoted(one.name) && (word == "file" || word == "script"), "The list of its files is damaged");
        one.script = word == "script";
        if (one.id == "-")
            one.id.clear();
        need((one.id.empty() || one.id.size() == 32) && one.id.find_first_not_of("0123456789abcdef") == one.id.npos, "The list of its files is damaged");
        checkPlace(one);
        need(names.insert(inPack(one)).second, "Two of its files have the same name: " + one.name);
        p.files.push_back(std::move(one));
    }
    return p;
}
const Package* takenOf(const std::vector<Package>& all, const std::string& id) {
    auto it = std::ranges::find(all, id, &Package::id);
    return it == all.end() ? nullptr : &*it;
}
const Package::File* fileOf(const Package* p, const Package::File& f) {
    if (p)
        for (auto& one : p->files)
            if (inPack(one) == inPack(f))
                return &one;
    return nullptr;
}
struct Finder { // Where a file of a package is now. The user can move it: its id tells.
    const PackagePlaces& places;
    std::optional<std::map<std::string, fs::path>> ids;
    fs::path operator()(const Package::File& f, bool taken) {
        const auto at = (f.script ? places.scripts : places.project) / f.name;
        std::error_code none;
        if (!taken || f.id.empty() || fs::exists(at, none))
            return at;
        if (!ids)
            ids = findAssets(places.project);
        auto it = ids->find(f.id);
        return it == ids->end() ? at : it->second;
    }
};
std::string sumNow(const fs::path& file) {
    std::error_code none;
    return fs::is_regular_file(file, none) ? sumOfBytes(readFile(file)) : "";
}
fs::path listOf(const fs::path& project, const std::string& id) { return project / "Packages" / (id + ".package"); }
bool inside(const fs::path& file, const fs::path& folder) {
    const auto way = file.lexically_normal().lexically_relative(folder.lexically_normal()).generic_string();
    return !way.empty() && !way.starts_with("..") && way != ".";
}
} // namespace
std::string Package::id() const { return shortName(name, "package"); }
std::vector<Package::File> gather(const PackagePlaces& places, const std::vector<fs::path>& files, const std::vector<std::string>& scripts) {
    std::vector<Package::File> out;
    std::set<std::string> have;
    auto put = [&](std::string name, bool script) {
        Package::File f{std::move(name), script};
        checkPlace(f);
        if (!have.insert(inPack(f)).second)
            return false;
        out.push_back(std::move(f));
        return true;
    };
    std::function<void(const std::string&)> addScript = [&](const std::string& name) { // And what it includes from beside it.
        const auto file = places.scripts / name;
        need(fs::exists(file), "The script " + name + " is missing");
        if (!put(name, true))
            return;
        std::istringstream code(readText(file));
        for (std::string line; std::getline(code, line);)
            if (const auto at = line.find_first_not_of(" \t"); at != line.npos && line[at] == '#' && line.find("include") != line.npos)
                if (const auto from = line.find('"'), to = line.find('"', from + 1); from != line.npos && to != line.npos)
                    if (const auto other = line.substr(from + 1, to - from - 1); other.find_first_of("/\\") == other.npos && fs::exists(places.scripts / other))
                        addScript(other);
    };
    std::function<void(const fs::path&)> add = [&](const fs::path& p) {
        const auto file = fs::absolute(p).lexically_normal();
        need(fs::is_regular_file(file), "Missing " + file.string());
        need(inside(file, places.project), file.string() + " is outside the project. Bring it into the project first");
        if (!put(file.lexically_relative(places.project).generic_string(), false))
            return;
        for (auto& more : assetDependencies(file))
            add(more);
        for (auto& more : sizeFiles(file))
            add(more);
        if (const auto clips = Rig::borrowedFile(file.string()); fs::exists(clips))
            add(clips);
        if (const auto kind = extensionOf(file); kind == ".level" || kind == ".prefab")
            for (auto& o : Level::load(file).objects)
                for (auto& c : o.components)
                    if (fs::exists(places.scripts / (c.type + ".cpp")))
                        addScript(c.type + ".cpp");
                    else
                        need(findComponent(c.type), o.name + " needs the script " + c.type + ", which is missing");
    };
    for (auto& f : files)
        add(f);
    for (auto& name : scripts)
        addScript(name + ".cpp");
    return out;
}
void exportPackage(const PackagePlaces& places, Package package, const fs::path& file) {
    need(!package.files.empty(), "Choose what goes into the package");
    package.name = oneLine(package.name, 60), package.maker = oneLine(package.maker, 60), package.about = oneLine(package.about, 300);
    fs::create_directories(fs::absolute(file).parent_path());
    PartsFolder parts(file);
    for (auto& f : package.files) {
        const auto from = (f.script ? places.scripts : places.project) / f.name;
        if (const auto kind = extensionOf(f.name); !f.script && kind != ".clips" && fs::path(f.name).parent_path().filename() != ".sizes")
            f.id = assetId(from);
        const auto bytes = readFile(from);
        f.sum = sumOfBytes(bytes), f.ours = true;
        const auto to = parts.at / (f.script ? "scripts" : "files") / f.name;
        fs::create_directories(to.parent_path());
        writeFile(to, bytes);
    }
    writeFile(parts.at / "package.txt", textOf(package));
    finishPack(parts.at, file);
    readPackage(file); // Others would get the same problem.
    info("project", "Made the package {} {}", package.name, package.version);
}
Package readPackage(const fs::path& file) {
    checkSeal(file);
    const auto files = listPack(file);
    checkNames(files);
    const auto list = files.find("package.txt");
    need(list != files.end() && list->second.size < 1 << 24, "It is not a package");
    auto p = parse(readPlace(list->second, list->first));
    need(p.files.size() + 1 == files.size(), "The list of its files is damaged");
    for (auto& f : p.files)
        need(files.contains(inPack(f)), "It has no " + f.name);
    p.from = file;
    return p;
}
std::string readPackageFile(const Package& package, const Package::File& file) {
    const auto name = inPack(file);
    const auto files = listPack(package.from);
    const auto it = files.find(name);
    need(it != files.end(), "It has no " + file.name);
    auto bytes = readPlace(it->second, name);
    need(sumOfBytes(bytes) == file.sum, "It is damaged: " + file.name);
    return bytes;
}
std::vector<Package> packagesIn(const fs::path& project) {
    std::vector<Package> all;
    std::error_code none;
    for (auto& e : fs::directory_iterator(project / "Packages", none))
        if (extensionOf(e.path()) == ".package")
            try {
                all.push_back(parse(readText(e.path())));
                all.back().from = e.path();
            } catch (const std::exception& problem) {
                warn("project", "{}: {}", e.path().string(), problem.what());
            }
    std::ranges::sort(all, {}, &Package::name);
    return all;
}
std::vector<PackageChange> comparePackage(const Package& package, const PackagePlaces& places) {
    const auto all = packagesIn(places.project);
    const auto* taken = takenOf(all, package.id());
    need(!taken || taken->maker == package.maker, "The project has another package with this name, by " + (taken && !taken->maker.empty() ? taken->maker : "somebody else"));
    Finder where{places, {}};
    std::vector<PackageChange> out;
    for (auto& f : package.files) {
        const auto* old = fileOf(taken, f);
        const auto now = sumNow(where(old ? *old : f, old));
        out.push_back({now.empty() ? PackageChange::New : now == f.sum ? PackageChange::Same : !old ? PackageChange::Other : now == old->sum ? PackageChange::Newer : PackageChange::Changed, f});
    }
    if (taken)
        for (auto& f : taken->files)
            if (!fileOf(&package, f) && f.ours && sumNow(where(f, true)) == f.sum)
                out.push_back({PackageChange::Gone, f});
    return out;
}
namespace {
// Not in the folders that each project has: Assets/Models and the others.
void removeEmpty(fs::path folder, const fs::path& project) {
    std::error_code none;
    while (inside(folder, project) && folder.lexically_relative(project).generic_string().find('/') != std::string::npos && fs::is_empty(folder, none) && !none) {
        const auto up = folder.parent_path();
        if (up.lexically_relative(project) == "Assets" && std::set<std::string>{"Models", "Textures", "Materials", "Prefabs", "Audio"}.contains(folder.filename().string()))
            return;
        fs::remove(folder, none);
        folder = up;
    }
}
void takeAway(const fs::path& file, const PackagePlaces& places, const Discard& discard) {
    discard(file);
    std::error_code none;
    fs::remove(file.string() + ".meta", none);
    removeEmpty(file.parent_path(), places.project);
}
} // namespace
void addPackage(const Package& package, const PackagePlaces& places, const std::set<std::string>& replace, const Discard& discard) {
    const auto changes = comparePackage(package, places);
    const auto all = packagesIn(places.project);
    const auto* taken = takenOf(all, package.id());
    Finder where{places, {}};
    struct Work { // Goes away at the end, also when it fails.
        fs::path at;
        ~Work() {
            std::error_code none;
            fs::remove_all(at, none);
        }
    } work{places.project / "Packages/.new"};
    fs::remove_all(work.at);
    struct Step {
        fs::path from, to, old; // old: a copy of what was there. Empty: nothing.
        std::string id;
        bool byUser;
    };
    std::vector<Step> steps;
    auto list = package;
    list.files.clear(), list.from.clear();
    for (auto& [what, f] : changes) {
        if (what == PackageChange::Gone)
            continue;
        const auto* old = fileOf(taken, f);
        const bool byUser = what == PackageChange::Changed || what == PackageChange::Other;
        if (byUser && !replace.contains(f.name)) {
            if (old) // Its old sum says also later that the user changed it.
                list.files.push_back(*old);
        } else {
            list.files.push_back(f);
            list.files.back().ours = what != PackageChange::Same || (old && old->ours);
        }
        const auto bytes = readPackageFile(package, f);
        const auto from = work.at / (f.script ? "scripts" : "files") / f.name;
        fs::create_directories(from.parent_path());
        writeFile(from, bytes);
        if (!f.id.empty())
            writeFile(from.string() + ".meta", "ASSET1 " + f.id + "\n");
        if (what != PackageChange::Same && (!byUser || replace.contains(f.name)))
            steps.push_back({from, where(old ? *old : f, old), {}, f.id, byUser});
    }
    for (auto& f : package.files) // Before anything changes: nothing in it can point outside.
        if (!f.script)
            for (auto& more : assetDependencies(work.at / "files" / f.name))
                need(inside(more, work.at / "files") && fs::exists(more), f.name + " uses a file that is not in the package: " + more.filename().string());
    releaseImports();
    size_t done = 0;
    try {
        for (auto& s : steps) {
            std::error_code none;
            if (fs::exists(s.to, none))
                s.old = work.at / "old" / std::to_string(done), fs::create_directories(s.old.parent_path()), fs::copy_file(s.to, s.old);
            done++;
            if (s.byUser)
                discard(s.to);
            fs::create_directories(s.to.parent_path());
            fs::rename(s.from, s.to);
            if (!s.id.empty() && !fs::exists(s.to.string() + ".meta"))
                writeFile(s.to.string() + ".meta", "ASSET1 " + s.id + "\n");
        }
        writeFile(listOf(places.project, package.id()), textOf(list));
    } catch (...) {
        for (size_t k = 0; k < done; k++) {
            std::error_code none;
            if (auto& s = steps[k]; !s.old.empty())
                fs::copy_file(s.old, s.to, fs::copy_options::overwrite_existing, none);
            else
                fs::remove(s.to, none), fs::remove(s.to.string() + ".meta", none);
        }
        throw;
    }
    for (auto& [what, f] : changes) // It is in the new version no more.
        if (what == PackageChange::Gone)
            takeAway(where(f, true), places, discard);
    info("project", "Added the package {} {}", package.name, package.version);
}
std::vector<std::string> removePackage(const Package& taken, const PackagePlaces& places, bool scripts, const Discard& discard) {
    auto others = packagesIn(places.project);
    std::erase_if(others, [&](auto& p) { return p.id() == taken.id(); });
    Finder where{places, {}};
    std::vector<std::string> stay;
    for (auto& f : taken.files) {
        const auto at = where(f, true);
        const auto now = sumNow(at);
        if (now.empty() || !f.ours)
            continue;
        bool shared = false;
        for (auto& p : others)
            for (auto& other : p.files)
                if (!shared && inPack(other) == inPack(f))
                    shared = other.ours = true, writeFile(p.from, textOf(p));
        if (shared)
            continue;
        if (now != f.sum || (f.script && !scripts))
            stay.push_back(f.name);
        else
            takeAway(at, places, discard);
    }
    fs::remove(listOf(places.project, taken.id()));
    std::error_code none;
    if (fs::is_empty(places.project / "Packages", none))
        fs::remove(places.project / "Packages", none);
    info("project", "Removed the package {}", taken.name);
    return stay;
}
} // namespace engine
