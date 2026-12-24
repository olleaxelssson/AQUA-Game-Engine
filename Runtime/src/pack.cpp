// One file with all the files of a game. "AQUAPAK2", the number of files, then for each its name, place, size in the pack
// and own size, then their bytes. Numbers are 64-bit, the lowest byte first. When the sizes differ, the bytes are compressed
// with Deflate. Pictures and sounds already are, so most of them stay as they were.
#include "internal.hpp"
#include <tinyexr/deps/miniz/miniz.h>
#include <fstream>
#include <map>
#include <stdexcept>
namespace engine {
namespace fs = std::filesystem;
namespace {
constexpr char magic[] = "AQUAPAK2";
struct Place {
    uint64_t at, stored, size;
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
// Whether a file belongs in the pack, and its place there. None when the pack does not have it.
static std::pair<bool, const Place*> placeOf(const fs::path& file) {
    if (pack.files.empty())
        return {};
    auto name = nameOf(fs::absolute(file).lexically_normal().lexically_relative(pack.folder));
    if (name.empty() || name.starts_with(".."))
        return {};
    auto found = pack.files.find(name);
    return {true, found == pack.files.end() ? nullptr : &found->second};
}
bool hasFile(const fs::path& file) {
    auto [inside, packed] = placeOf(file);
    std::error_code ignored;
    return inside ? packed != nullptr : fs::is_regular_file(file, ignored);
}
uint64_t fileSize(const fs::path& file) {
    auto [inside, packed] = placeOf(file);
    std::error_code gone;
    const auto size = inside ? packed ? packed->size : 0 : uint64_t(fs::file_size(file, gone));
    return gone ? 0 : size;
}
std::string readFile(const fs::path& file, bool text) {
    auto fail = [&](const char* why) { throw std::runtime_error(why + file.string()); };
    auto [inside, packed] = placeOf(file);
    if (inside && !packed)
        fail("Cannot open ");
    std::ifstream in(packed ? pack.file : file, std::ios::binary | std::ios::ate);
    if (!in)
        fail("Cannot open ");
    std::string bytes(size_t(packed ? packed->stored : uint64_t(in.tellg())), '\0');
    in.seekg(std::streamoff(packed ? packed->at : 0));
    if (!in.read(bytes.data(), std::streamsize(bytes.size())))
        fail("Cannot read ");
    if (packed && packed->stored != packed->size) {
        std::string whole(size_t(packed->size), '\0');
        if (tinfl_decompress_mem_to_mem(whole.data(), whole.size(), bytes.data(), bytes.size(), 0) != whole.size())
            fail("Damaged in the pack: ");
        bytes = std::move(whole);
    }
    if (text)
        std::erase(bytes, '\r');
    return bytes;
}
void writeFile(const fs::path& file, const std::string& bytes) {
    auto fresh = file;
    fresh += ".tmp";
    try {
        std::ofstream to(fresh, std::ios::binary);
        if (!(to << bytes) || !to.flush())
            throw std::runtime_error("Cannot write " + file.string());
        to.close();
        fs::rename(fresh, file);
    } catch (...) {
        std::error_code ignored;
        fs::remove(fresh, ignored);
        throw;
    }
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
    std::map<std::string, Place> places;
    auto list = [&] { // First without the places, to keep room for them.
        out.seekp(0);
        out.write(magic, 8);
        number(files.size());
        for (auto& [name, from] : files) {
            auto& p = places[name];
            number(name.size()), out << name, number(p.at), number(p.stored), number(p.size);
        }
    };
    list();
    std::multimap<size_t, std::string> before; // By size: equal files are stored one time.
    for (auto& [name, from] : files) {
        auto bytes = readFile(from);
        auto [first, last] = before.equal_range(bytes.size());
        if (auto same = std::find_if(first, last, [&](auto& p) { return readFile(files.at(p.second)) == bytes; }); same != last) {
            places[name] = places.at(same->second);
            continue;
        }
        before.emplace(bytes.size(), name);
        std::string small(bytes.size() / 10 * 9, '\0'); // What does not fit is not worth the work at each start.
        small.resize(tdefl_compress_mem_to_mem(small.data(), small.size(), bytes.data(), bytes.size(), int(tdefl_create_comp_flags_from_zip_params(9, -15, 0))));
        auto& stored = small.empty() ? bytes : small;
        places[name] = {uint64_t(out.tellp()), stored.size(), bytes.size()};
        out << stored;
    }
    list();
    out.flush();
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
        Place p{number(), number(), number()};
        need(p.at <= all && p.stored <= all - p.at && p.size / 1100 <= p.stored); // Deflate makes nothing smaller than that.
        files[name] = p;
    }
    pack = {fs::absolute(file), fs::absolute(folder).lexically_normal(), std::move(files)};
}
} // namespace engine
