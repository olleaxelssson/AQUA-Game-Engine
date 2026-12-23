// One file with all the files of a game. "AQUAPAK1", the number of files, then for each its name, place and size, then
// their bytes. Numbers are 64-bit, the lowest byte first. Not compressed: pictures and sounds already are.
#include "internal.hpp"
#include <fstream>
#include <map>
#include <stdexcept>
namespace engine {
namespace fs = std::filesystem;
namespace {
constexpr char magic[] = "AQUAPAK1";
struct Place {
    uint64_t at, size;
};
struct {
    fs::path file, folder;
    std::map<std::string, Place> files;
} pack; // Set once, before other threads read.
std::string nameOf(const fs::path& p) { // As in a Windows folder, big and small letters are the same.
    auto s = p.generic_u8string();
    std::string name(s.begin(), s.end());
    std::transform(name.begin(), name.end(), name.begin(), [](char c) { return c >= 'A' && c <= 'Z' ? char(c + 32) : c; });
    return name;
}
} // namespace
std::string readFile(const fs::path& file, bool text) {
    auto fail = [&](const char* why) { throw std::runtime_error(why + file.string()); };
    const Place* packed = nullptr;
    if (!pack.files.empty()) {
        auto name = nameOf(fs::absolute(file).lexically_normal().lexically_relative(pack.folder));
        if (!name.empty() && !name.starts_with("..")) {
            auto found = pack.files.find(name);
            if (found == pack.files.end())
                fail("Cannot open ");
            packed = &found->second;
        }
    }
    std::ifstream in(packed ? pack.file : file, std::ios::binary | std::ios::ate);
    if (!in)
        fail("Cannot open ");
    std::string bytes(size_t(packed ? packed->size : uint64_t(in.tellg())), '\0');
    in.seekg(std::streamoff(packed ? packed->at : 0));
    if (!in.read(bytes.data(), std::streamsize(bytes.size())))
        fail("Cannot read ");
    if (text)
        std::erase(bytes, '\r');
    return bytes;
}
void writePack(const fs::path& folder, const fs::path& file) {
    std::map<std::string, fs::path> files;
    for (auto& e : fs::recursive_directory_iterator(folder))
        if (e.is_regular_file())
            files[nameOf(e.path().lexically_relative(folder))] = e.path();
    std::ofstream out(file, std::ios::binary);
    out.exceptions(std::ios::failbit | std::ios::badbit);
    auto number = [&](uint64_t v) {
        for (int i = 0; i < 8; i++)
            out.put(char(v >> 8 * i));
    };
    uint64_t at = 16;
    for (auto& [name, from] : files)
        at += 24 + name.size();
    out.write(magic, 8);
    number(files.size());
    for (auto& [name, from] : files) {
        auto size = fs::file_size(from);
        number(name.size()), out << name, number(at), number(size);
        at += size;
    }
    for (auto& [name, from] : files)
        out << readFile(from);
    out.flush();
    if (uint64_t(out.tellp()) != at)
        throw std::runtime_error("A file changed while it was packed into " + file.string());
}
void openPack(const fs::path& file, const fs::path& folder) {
    std::ifstream in(file, std::ios::binary);
    const uint64_t all = in ? fs::file_size(file) : 0;
    auto need = [&](bool good) {
        if (!good)
            throw std::runtime_error("Missing or damaged file " + file.string());
    };
    auto number = [&] {
        unsigned char b[8]{};
        need(bool(in.read(reinterpret_cast<char*>(b), 8)));
        uint64_t v = 0;
        for (int i = 0; i < 8; i++)
            v |= uint64_t(b[i]) << 8 * i;
        return v;
    };
    std::string word(8, '\0');
    need(in.read(word.data(), 8) && word == magic);
    std::map<std::string, Place> files;
    for (auto left = number(); left; left--) {
        auto length = number();
        need(length > 0 && length < 32768);
        std::string name(size_t(length), '\0');
        need(bool(in.read(name.data(), std::streamsize(length))));
        Place p{number(), number()};
        need(p.at <= all && p.size <= all - p.at);
        files[name] = p;
    }
    pack = {fs::absolute(file), fs::absolute(folder).lexically_normal(), std::move(files)};
}
} // namespace engine
