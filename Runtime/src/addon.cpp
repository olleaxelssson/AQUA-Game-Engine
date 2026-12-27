#include "internal.hpp"
#include <engine/addon.hpp>
#include <engine/component.hpp>
#include <engine/log.hpp>
#include <array>
#include <cstring>
#include <fstream>
#include <iomanip>
#include <set>
#include <sstream>
#include <stdexcept>
namespace engine {
namespace fs = std::filesystem;
namespace {
constexpr uint64_t mostFile = 1ull << 30, mostMod = 1ull << 30, mostWhole = 4ull << 30;
constexpr size_t mostFiles = 20000;
constexpr char mark[] = "AQUASUM1"; // At the end of a patch or a mod, and then the sum of all before it.
struct Sum { // FNV-1a for 8 bytes at once. Not for safety: it finds damage.
    uint64_t value = 14695981039346656037u;
    void add(const char* bytes, size_t count) {
        for (; count >= 8; bytes += 8, count -= 8) {
            uint64_t v;
            std::memcpy(&v, bytes, 8);
            value = (value ^ v) * 1099511628211u, value ^= value >> 32;
        }
        for (; count; count--)
            value = (value ^ uint8_t(*bytes++)) * 1099511628211u;
    }
    std::string text() const { return std::format("{:016x}", value); }
};
Sum sumOf(const fs::path& file, uint64_t length) {
    std::ifstream in(file, std::ios::binary);
    std::string part(1 << 20, '\0');
    Sum out;
    while (length) {
        const auto count = size_t(std::min<uint64_t>(length, part.size()));
        if (!in.read(part.data(), std::streamsize(count)))
            throw std::runtime_error("Cannot read " + file.string());
        out.add(part.data(), count), length -= count;
    }
    return out;
}
} // namespace
void sealFile(const fs::path& file) {
    const auto sum = sumOf(file, fs::file_size(file));
    std::ofstream out(file, std::ios::binary | std::ios::app);
    out.write(mark, 8), out.write(reinterpret_cast<const char*>(&sum.value), 8);
    if (!out.flush())
        throw std::runtime_error("Cannot write " + file.string());
}
std::string checkSeal(const fs::path& file) { // Gives the sum.
    std::error_code gone;
    const auto size = fs::file_size(file, gone);
    std::array<char, 16> end{};
    std::ifstream in(file, std::ios::binary);
    if (gone || size < 32 || !in.seekg(std::streamoff(size - 16)) || !in.read(end.data(), 16) || std::memcmp(end.data(), mark, 8))
        throw std::runtime_error("The file is damaged, or it is not complete");
    const auto sum = sumOf(file, size - 16);
    if (std::memcmp(end.data() + 8, &sum.value, 8))
        throw std::runtime_error("The file is damaged");
    return sum.text();
}
void checkNames(const PackFiles& files) {
    uint64_t all = 0;
    if (files.size() > mostFiles)
        throw std::runtime_error("It has too many files");
    for (auto& [name, p] : files) {
        bool good = !name.empty() && name.size() < 1000 && name[0] != '/' && name.find_first_of(":\\*?\"<>|") == name.npos && std::ranges::none_of(name, [](char c) { return uint8_t(c) < 32; });
        for (auto& part : fs::path(name))
            good &= part != ".." && part != ".";
        if (!good)
            throw std::runtime_error("It has a file with a place outside the game: " + name);
        if (p.size > mostFile || (all += p.size) > mostWhole)
            throw std::runtime_error("It is too large: " + name);
    }
}
std::string oneLine(std::string text, size_t most) {
    std::erase_if(text, [](char c) { return uint8_t(c) < 32; });
    if (text.size() > most)
        for (text.resize(most); !text.empty() && (text.back() & 0xc0) == 0x80;) // Not in the middle of a letter.
            text.pop_back();
    return text;
}
PartsFolder::PartsFolder(const fs::path& file) : at(file.string() + ".parts") { fs::remove_all(at), fs::create_directories(at); }
PartsFolder::~PartsFolder() {
    std::error_code none;
    fs::remove_all(at, none);
}
std::string sumOfBytes(const std::string& bytes) {
    Sum sum;
    sum.add(bytes.data(), bytes.size());
    return sum.text();
}
void finishPack(const fs::path& parts, const fs::path& file) {
    auto fresh = file;
    fresh += ".new";
    try {
        writePack(parts, fresh), sealFile(fresh);
        fs::rename(fresh, file);
    } catch (...) {
        std::error_code none;
        fs::remove(fresh, none);
        throw;
    }
}
namespace {
std::string part(const PackFiles& files, const std::string& name) {
    auto it = files.find(name);
    if (it == files.end())
        throw std::runtime_error("It has no " + name);
    if (it->second.size > 1 << 24)
        throw std::runtime_error("It is too large: " + name);
    return readPlace(it->second, name);
}
template <class Bytes> std::string versionOfAll(const PackFiles& files, Bytes bytes) {
    Sum sum;
    for (auto& [name, p] : files)
        if (name != "version.txt") {
            const auto text = bytes(name);
            sum.add(name.data(), name.size() + 1), sum.add(text.data(), text.size());
        }
    return sum.text();
}
std::string versionOfPack(const PackFiles& files) { // Exports from before there were patches do not say it.
    return files.contains("version.txt") ? part(files, "version.txt") : versionOfAll(files, [&](auto& name) { return readPlace(files.at(name), name); });
}
std::string gameName(const PackFiles& files) {
    std::istringstream f(part(files, "game.txt"));
    std::string word, name;
    if (!(f >> word >> std::quoted(name)) || word != "GAME1")
        throw std::runtime_error("That is not a game");
    return name;
}
} // namespace
std::string versionOf(const fs::path& folder) {
    PackFiles files;
    for (auto& e : fs::recursive_directory_iterator(folder))
        if (e.is_regular_file()) {
            auto name = e.path().lexically_relative(folder).generic_string();
            std::ranges::transform(name, name.begin(), [](char c) { return c >= 'A' && c <= 'Z' ? char(c + 32) : c; });
            files[name] = {};
        }
    return versionOfAll(files, [&](auto& name) { return readFile(folder / name); });
}
void exportPatch(const fs::path& from, const fs::path& to, const fs::path& file) {
    for (auto& f : {from, to})
        if (!fs::exists(f / "data.pack"))
            throw std::runtime_error("There is no exported game in " + f.string());
    const auto old = listPack(from / "data.pack"), fresh = listPack(to / "data.pack");
    const auto name = gameName(fresh);
    if (gameName(old) != name)
        throw std::runtime_error("That is another game: " + gameName(old));
    if (readFile(from / (name + ".exe")) != readFile(to / (name + ".exe")))
        throw std::runtime_error("The program itself is new: its scripts, its icon or the version of AQUA changed. A patch has only data, so give the players the whole game.");
    const auto before = versionOfPack(old), after = versionOfPack(fresh);
    if (before == after)
        throw std::runtime_error("Nothing changed since that export");
    std::multimap<uint64_t, std::string> sizes;
    for (auto& [n, p] : old)
        sizes.emplace(p.size, n);
    fs::create_directories(fs::absolute(file).parent_path());
    PartsFolder parts(file);
    std::ostringstream list;
    list << "PATCH1 " << std::quoted(name) << " " << before << " " << after << "\n";
    for (auto& [n, p] : fresh) {
        const auto bytes = readPlace(p, n);
        if (auto it = old.find(n); it != old.end() && it->second.size == p.size && readPlace(it->second, n) == bytes)
            continue;
        auto [first, last] = sizes.equal_range(p.size); // The number in the folder of a file changes when others come before it.
        if (auto same = std::find_if(first, last, [&](auto& s) { return readPlace(old.at(s.second), s.second) == bytes; }); same != last) {
            list << "same " << std::quoted(n) << " " << std::quoted(same->second) << "\n";
            continue;
        }
        fs::create_directories((parts.at / n).parent_path());
        writeFile(parts.at / n, bytes);
    }
    for (auto& [n, p] : old)
        if (!fresh.contains(n))
            list << "gone " << std::quoted(n) << "\n";
    writeFile(parts.at / "patch.txt", list.str());
    finishPack(parts.at, file);
    info("project", "The patch {} has {} KB", file.string(), fs::file_size(file) >> 10);
}
std::vector<std::string> applyPatches(const fs::path& folder) {
    struct Patch {
        fs::path file;
        PackFiles files;
        std::string from, to, list;
    };
    std::vector<Patch> all;
    std::vector<std::string> problems;
    std::error_code none;
    for (auto& e : fs::directory_iterator(folder, none)) {
        if (extensionOf(e.path()) != ".patch")
            continue;
        try {
            Patch p{e.path()};
            checkSeal(p.file);
            p.files = listPack(p.file), checkNames(p.files);
            std::istringstream f(part(p.files, "patch.txt"));
            std::string word, name;
            if (!(f >> word >> std::quoted(name) >> p.from >> p.to) || word != "PATCH1")
                throw std::runtime_error("It is not a patch");
            if (name != gameName(openedFiles()))
                throw std::runtime_error("It is for the game " + oneLine(name, 64));
            std::getline(f, word), std::getline(f, p.list, '\0');
            all.push_back(std::move(p));
        } catch (const std::exception& e2) {
            problems.push_back(e.path().filename().string() + ": " + e2.what());
        }
    }
    std::ranges::sort(all, {}, &Patch::file);
    std::set<std::string> versions;
    if (!all.empty())
        versions.insert(versionOfPack(openedFiles()));
    for (auto now = all.empty() ? std::string{} : *versions.begin();;) {
        auto next = std::find_if(all.rbegin(), all.rend(), [&](auto& p) { return p.from == now && !versions.contains(p.to); }); // Of more, the last by name.
        if (next == all.rend())
            break;
        try {
            const auto& old = openedFiles();
            auto files = old;
            std::istringstream list(next->list);
            for (std::string word, name, other; list >> word;) {
                if (!(list >> std::quoted(name)) || (word == "same" ? !(list >> std::quoted(other)) || !old.contains(other) : word != "gone"))
                    throw std::runtime_error("The file is damaged");
                word == "gone" ? void(files.erase(name)) : void(files[name] = old.at(other));
            }
            for (auto& [name, p] : next->files)
                if (name != "patch.txt")
                    files[name] = p;
            openedFiles() = std::move(files);
            versions.insert(now = next->to);
            info("project", "Patched with {}", next->file.filename().string());
        } catch (const std::exception& e) {
            problems.push_back(next->file.filename().string() + ": " + e.what());
            versions.insert(next->to);
        }
    }
    for (auto& p : all)
        if (!versions.contains(p.from))
            problems.push_back(p.file.filename().string() + ": It is for another version of the game");
    return problems;
}
std::string Mod::id() const { return shortName(name, "mod"); }
std::string shortName(const std::string& name, const char* what) {
    std::string out;
    for (char c : name)
        if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z'))
            out += c >= 'A' && c <= 'Z' ? char(c + 32) : c;
        else if (!out.empty() && out.back() != '-')
            out += '-';
    while (!out.empty() && out.back() == '-')
        out.pop_back();
    if (out.empty() || out.size() > 40)
        throw std::runtime_error(std::format("Give the {} a name of 1 to 40 letters from A to Z or digits", what));
    return out;
}
bool isProgram(const std::string& name) { // The game starts none of them. But they have no use in a mod, so somebody is up to something.
    static const std::set<std::string> kinds{".exe", ".dll", ".com", ".scr", ".bat", ".cmd", ".ps1", ".vbs", ".js", ".msi", ".lnk", ".sys", ".cpp", ".hpp", ".h", ".sc", ".sh"};
    return kinds.contains(extensionOf(name));
}
void exportMod(std::optional<Level> level, const fs::path& levelFile, Mod mod, const fs::path& replace, const fs::path& file) {
    const auto id = mod.id();
    fs::create_directories(fs::absolute(file).parent_path());
    PartsFolder parts(file);
    if (level) {
        if (auto copy = *level; !playerStart(copy))
            throw std::runtime_error("The level of a mod needs an object named Player start");
        mod.level = "mod-" + id + ".level";
        auto levels = levelsFrom(std::move(*level), levelFile, mod.level, "mod-" + id + "-", parts.at);
        for (auto& [name, one] : levels)
            for (auto& o : one.objects)
                if (!o.material.graph.empty())
                    throw std::runtime_error(o.name + " has an own surface. That is a program for the graphics card, and a mod cannot have programs");
        packLevels(std::move(levels), parts.at, "mods/" + id + "/assets");
    }
    size_t replaced = 0;
    std::error_code none;
    for (auto& e : fs::recursive_directory_iterator(replace, none))
        if (e.is_regular_file() && extensionOf(e.path()) != ".meta") {
            fs::create_directories(parts.at / "replace");
            if (isProgram(e.path().string()))
                throw std::runtime_error("A mod cannot have programs: " + e.path().filename().string());
            if (!fs::copy_file(e.path(), parts.at / "replace" / e.path().filename(), fs::copy_options::skip_existing))
                throw std::runtime_error("Two files have the same name: " + e.path().filename().string());
            replaced++;
        }
    if (mod.level.empty() && !replaced)
        throw std::runtime_error("The mod is empty. It needs a level with a Player start, or files in " + replace.string());
    std::ostringstream f;
    f << "MOD1\n" << std::quoted(oneLine(mod.name, 60)) << "\n" << std::quoted(oneLine(mod.maker, 60)) << "\n" << std::quoted(oneLine(mod.about, 300)) << "\n" << std::quoted(mod.level) << "\n";
    writeFile(parts.at / "mod.txt", f.str());
    finishPack(parts.at, file);
    readMod(file); // Players would get the same problem.
    info("project", "Exported the mod {} to {}", mod.name, file.string());
}
Mod readMod(const fs::path& file) {
    std::error_code gone;
    if (const auto size = fs::file_size(file, gone); !gone && size > mostMod)
        throw std::runtime_error("It is too large");
    Mod mod;
    mod.file = file, mod.sum = checkSeal(file);
    const auto files = listPack(file);
    checkNames(files);
    std::istringstream f(part(files, "mod.txt"));
    std::string word;
    if (!(f >> word >> std::quoted(mod.name) >> std::quoted(mod.maker) >> std::quoted(mod.about) >> std::quoted(mod.level)) || word != "MOD1")
        throw std::runtime_error("It is not a mod");
    mod.name = oneLine(mod.name, 60), mod.maker = oneLine(mod.maker, 60), mod.about = oneLine(mod.about, 300);
    const auto id = mod.id(), own = "mod-" + id;
    for (auto& [name, p] : files) {
        if (isProgram(name))
            throw std::runtime_error("It has a program: " + name);
        const bool level = name == own + ".level" || (name.starts_with(own + "-") && name.ends_with(".level") && name.find('/') == name.npos);
        const bool picture = name.starts_with(".pictures/") && name.find('/', 10) == name.npos && name.ends_with(".picture"); // See pictureFolder.
        if (name != "mod.txt" && !level && !picture && !name.starts_with("mods/" + id + "/") && !(name.starts_with("replace/") && name.find('/', 8) == name.npos))
            throw std::runtime_error("It has a file that a mod cannot have: " + name);
    }
    if (!mod.level.empty() && (mod.level != own + ".level" || !files.contains(mod.level)))
        throw std::runtime_error("Its level is missing");
    return mod;
}
std::vector<std::string> addMod(const Mod& mod) {
    const auto before = openedFiles(), files = listPack(mod.file);
    const auto root = openedFolder();
    std::vector<std::string> unused;
    try {
        auto& all = openedFiles();
        for (auto& [name, p] : files)
            if (name.starts_with("replace/")) {
                const auto own = name.substr(8), stem = fs::path(own).stem().string();
                size_t count = 0;
                for (auto it = all.begin(); it != all.end();) {
                    const fs::path at = it->first;
                    if (!it->first.starts_with("assets/"))
                        ++it;
                    else if (at.filename() == own)
                        it->second = p, count++, ++it;
                    else if (at.parent_path().filename() == ".sizes" && at.stem().stem() == stem && all.contains((at.parent_path().parent_path() / own).generic_string()))
                        it = all.erase(it); // A smaller one of the old picture.
                    else
                        ++it;
                }
                if (!count)
                    unused.push_back(own);
            } else if (name.starts_with(".pictures/"))
                all.try_emplace(name, p); // A mod cannot change the pictures of the game by their prepared ones.
            else if (name != "mod.txt")
                all[name] = p;
        for (auto& [name, p] : files) {
            if (!name.ends_with(".level"))
                continue;
            auto level = Level::load(root / name);
            for (auto& o : level.objects) {
                if (!o.material.graph.empty())
                    throw std::runtime_error("It has an own surface, which is a program");
                for (auto& c : o.components)
                    if (!findComponent(c.type))
                        throw std::runtime_error("It needs the script " + c.type + ", which this game does not have");
            }
            mapFiles(level, [&](const fs::path& f) {
                const auto inside = fs::absolute(f).lexically_normal().lexically_relative(root).generic_string();
                if (inside.empty() || inside.starts_with("..") || !hasFile(f))
                    throw std::runtime_error("A level uses a file that is not in the mod: " + f.filename().string());
                return f.string();
            });
        }
    } catch (...) {
        openedFiles() = before;
        throw;
    }
    info("project", "Added the mod {}", mod.name);
    return unused;
}
std::string sumOf(const std::vector<Mod>& mods) {
    Sum sum;
    for (auto& m : mods)
        sum.add(m.sum.data(), m.sum.size());
    return sum.text();
}
ModList ModList::load(const fs::path& file, const fs::path& folder) {
    ModList out;
    std::set<std::string> here;
    std::error_code none;
    for (auto& e : fs::directory_iterator(folder, none))
        if (e.is_regular_file(none) && extensionOf(e.path()) == ".mod")
            here.insert(e.path().filename().string());
    std::istringstream f(fs::exists(file, none) ? readText(file) : "");
    One one;
    for (std::string word; f >> word >> std::quoted(one.file);)
        if (here.erase(one.file)) // It is there, and not two times.
            one.on = word == "on", out.mods.push_back(one);
    for (auto& name : here)
        out.mods.push_back({name, false});
    return out;
}
void ModList::save(const fs::path& file) const {
    std::ostringstream f;
    for (auto& m : mods)
        f << (m.on ? "on " : "off ") << std::quoted(m.file) << "\n";
    if (file.has_parent_path())
        fs::create_directories(file.parent_path());
    writeFile(file, f.str());
}
} // namespace engine
