// One file with all the files of a game. "AQUAPAK2", the number of files, then for each its name, place, size in the pack
// and own size, then their bytes. Numbers are 64-bit, the lowest byte first. When the sizes differ, the bytes are compressed
// with Deflate. Pictures and sounds already are, so most of them stay as they were.
#include "internal.hpp"
#include <tinyexr/deps/miniz/miniz.h>
#include <array>
#include <atomic>
#include <execution>
#include <fstream>
#include <map>
#include <stdexcept>
namespace engine {
namespace fs = std::filesystem;
namespace {
constexpr char magic[] = "AQUAPAK2";
struct {
    fs::path folder;
    PackFiles files;
    std::optional<std::vector<fs::path>> outside; // See keepInside.
} pack; // Set before other threads read.
std::string nameOf(const fs::path& p) { // As in a Windows folder, big and small letters are the same.
    auto s = p.generic_u8string();
    std::string name(s.begin(), s.end());
    std::transform(name.begin(), name.end(), name.begin(), [](char c) { return c >= 'A' && c <= 'Z' ? char(c + 32) : c; });
    return name;
}
} // namespace
// Each number less what its neighbors tell, then the same byte of all of them together: that packs well. After it Deflate, and base64.
static constexpr size_t packedAtOnce = 64; // Rows.
static constexpr char digits[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
static uint32_t guess(const uint32_t* v, size_t i, size_t row) {
    const uint32_t left = i % row ? v[i - 1] : 0, up = i >= row ? v[i - row] : 0;
    return i % row && i >= row ? left + up - v[i - row - 1] : left + up;
}
std::string packRows(std::span<const uint32_t> values, size_t row) {
    const size_t piece = row * packedAtOnce;
    std::vector<std::string> pieces((values.size() + piece - 1) / piece);
    std::for_each(std::execution::par, pieces.begin(), pieces.end(), [&](std::string& out) {
        const auto part = values.subspan(size_t(&out - pieces.data()) * piece).first(std::min(piece, values.size() - size_t(&out - pieces.data()) * piece));
        std::vector<uint8_t> bytes(part.size() * 4);
        for (size_t i = 0; i < part.size(); i++)
            for (size_t k = 0; k < 4; k++)
                bytes[k * part.size() + i] = uint8_t((part[i] - guess(part.data(), i, row)) >> (8 * k));
        mz_ulong size = mz_compressBound(mz_ulong(bytes.size()));
        std::vector<uint8_t> small_(size);
        if (mz_compress2(small_.data(), &size, bytes.data(), mz_ulong(bytes.size()), 1) != MZ_OK)
            throw std::runtime_error("Cannot pack a terrain");
        for (size_t i = 0; i < size; i += 3) {
            const uint32_t three = uint32_t(small_[i]) << 16 | (i + 1 < size ? uint32_t(small_[i + 1]) << 8 : 0) | (i + 2 < size ? small_[i + 2] : 0);
            for (size_t k = 0; k < 4; k++)
                out += k <= size - i ? digits[three >> (18 - 6 * k) & 63] : '=';
        }
    });
    std::string all;
    for (auto& p : pieces)
        all += p + ",";
    return all;
}
std::vector<uint32_t> unpackRows(std::string_view text, size_t count, size_t row) {
    const size_t piece = row * packedAtOnce;
    std::vector<std::string_view> pieces;
    for (size_t end; (end = text.find(',')) != text.npos; text.remove_prefix(end + 1))
        pieces.push_back(text.substr(0, end));
    if (pieces.size() != (count + piece - 1) / piece)
        throw std::runtime_error("Invalid terrain");
    std::vector<uint32_t> out(count);
    std::atomic<bool> bad = false; // An exception here would end the program.
    std::for_each(std::execution::par, pieces.begin(), pieces.end(), [&](std::string_view& in) {
        const size_t from = size_t(&in - pieces.data()) * piece, n = std::min(piece, count - from);
        static const auto values = [] {
            std::array<int, 256> v;
            v.fill(-1);
            for (int i = 0; i < 64; i++)
                v[uint8_t(digits[i])] = i;
            return v;
        }();
        std::vector<uint8_t> small_, bytes(n * 4);
        small_.reserve(in.size() / 4 * 3);
        uint32_t held = 0;
        int bits = 0;
        for (char c : in) {
            if (c == '=')
                break;
            if (values[uint8_t(c)] < 0)
                return void(bad = true);
            held = held << 6 | uint32_t(values[uint8_t(c)]), bits += 6;
            if (bits >= 8)
                small_.push_back(uint8_t(held >> (bits -= 8)));
        }
        mz_ulong size = mz_ulong(bytes.size());
        if (mz_uncompress(bytes.data(), &size, small_.data(), mz_ulong(small_.size())) != MZ_OK || size != bytes.size())
            return void(bad = true);
        for (size_t i = 0; i < n; i++) {
            uint32_t v = 0;
            for (size_t k = 0; k < 4; k++)
                v |= uint32_t(bytes[k * n + i]) << (8 * k);
            out[from + i] = v + guess(&out[from], i, row);
        }
    });
    if (bad)
        throw std::runtime_error("Invalid terrain");
    return out;
}
// Whether a file belongs in the pack, and its place there. None when the pack does not have it.
static std::pair<bool, const PackPlace*> placeOf(const fs::path& file) {
    if (pack.files.empty())
        return {};
    const auto whole = fs::absolute(file).lexically_normal();
    auto inside = [&](const fs::path& folder) {
        auto name = nameOf(whole.lexically_relative(folder));
        return name.empty() || name.starts_with("..") ? std::string{} : name;
    };
    auto name = inside(pack.folder);
    if (name.empty()) // Not even a look at another place: a name on a network tells its owner who looks.
        return {pack.outside && std::ranges::all_of(*pack.outside, [&](auto& f) { return inside(f).empty(); }), nullptr};
    auto found = pack.files.find(name);
    return {true, found == pack.files.end() ? nullptr : &found->second};
}
std::string readPlace(const PackPlace& p, const std::string& name) {
    std::ifstream in(*p.from, std::ios::binary);
    std::string bytes(size_t(p.stored), '\0');
    in.seekg(std::streamoff(p.at));
    if (!in.read(bytes.data(), std::streamsize(bytes.size())))
        throw std::runtime_error("Cannot read " + name);
    if (p.stored == p.size)
        return bytes;
    std::string whole(size_t(p.size), '\0');
    if (tinfl_decompress_mem_to_mem(whole.data(), whole.size(), bytes.data(), bytes.size(), 0) != whole.size())
        throw std::runtime_error("Damaged in the pack: " + name);
    return whole;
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
    std::string bytes;
    if (packed)
        bytes = readPlace(*packed, file.string());
    else {
        std::ifstream in(file, std::ios::binary | std::ios::ate);
        if (!in)
            fail("Cannot open ");
        bytes.resize(size_t(in.tellg()));
        in.seekg(0);
        if (!in.read(bytes.data(), std::streamsize(bytes.size())))
            fail("Cannot read ");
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
    std::map<std::string, PackPlace> places;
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
        places[name] = {uint64_t(out.tellp()), stored.size(), bytes.size(), {}};
        out << stored;
    }
    list();
    out.flush();
}
PackFiles listPack(const fs::path& file) {
    const auto from = std::make_shared<const fs::path>(fs::absolute(file));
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
    PackFiles files;
    for (auto left = number(); left; left--) {
        auto length = number();
        need(length > 0 && length < 32768);
        std::string name(size_t(length), '\0');
        need(bool(in.read(name.data(), std::streamsize(length))));
        PackPlace p{number(), number(), number(), from};
        need(p.at <= all && p.stored <= all - p.at && p.size / 1100 <= p.stored); // Deflate makes nothing smaller than that.
        files[name] = p;
    }
    return files;
}
void openPack(const fs::path& file, const fs::path& folder) {
    pack = {fs::absolute(folder).lexically_normal(), listPack(file), {}};
}
PackFiles& openedFiles() { return pack.files; }
const fs::path& openedFolder() { return pack.folder; }
void keepInside(std::vector<fs::path> allowed) {
    for (auto& f : allowed)
        f = fs::absolute(f).lexically_normal();
    pack.outside = std::move(allowed);
}
} // namespace engine
