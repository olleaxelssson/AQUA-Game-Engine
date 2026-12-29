#include "pictures.hpp"
#include <engine/book.hpp>
#include <engine/effect.hpp>
#include "internal.hpp"
#include <atomic>
#include <cstring>
#include <engine/log.hpp>
#include <mutex>
#include <windows.h>
namespace fs = std::filesystem;
namespace engine {
namespace {
// Each prepared picture is one file with the name of the hash of its source: a header, then the pixels of all sizes, the largest first.
constexpr char magic[8]{'A', 'Q', 'P', 'I', 'C', '0', '0', '1'}; // Another way to make them needs another number.
struct Header {
    char magic[8];
    int32_t width, height, blocks;
    uint32_t bytes; // Of the pixels.
};
struct Store {
    std::mutex lock;
    fs::path folder;
    uint64_t limit = 0, used = 0;
} store;
uint64_t hashOf(std::span<const uint8_t> bytes) { // Not for safety: only to notice another picture.
    uint64_t h = 14695981039346656037u ^ bytes.size();
    size_t i = 0;
    for (; i + 8 <= bytes.size(); i += 8) {
        uint64_t v;
        std::memcpy(&v, &bytes[i], 8);
        h = (h ^ v) * 0x9E3779B97F4A7C15u, h ^= h >> 32;
    }
    for (; i < bytes.size(); i++)
        h = (h ^ bytes[i]) * 1099511628211u;
    return h ^ h >> 29;
}
size_t bytesOf(int w, int h, bool blocks) { return blocks ? size_t((w + 3) / 4) * size_t((h + 3) / 4) * 16 : size_t(w) * size_t(h) * 4; }
size_t withSmaller(int w, int h, bool blocks) { // With all smaller sizes.
    size_t all = bytesOf(w, h, blocks);
    while (w > 1 || h > 1)
        w = std::max(1, w / 2), h = std::max(1, h / 2), all += bytesOf(w, h, blocks);
    return all;
}
// Deletes the files that nobody used for the longest time. The lock is held.
void clean() {
    struct Old {
        fs::file_time_type time;
        uint64_t bytes;
        fs::path file;
    };
    std::vector<Old> all;
    std::error_code ec;
    store.used = 0;
    for (auto& e : fs::directory_iterator(store.folder, ec))
        if (e.path().extension() == ".picture" || e.path().extension() == ".kept") {
            const auto size = e.file_size(ec);
            all.push_back({e.last_write_time(ec), ec ? 0 : size, e.path()}), store.used += all.back().bytes;
        }
    std::ranges::sort(all, {}, &Old::time);
    for (auto& o : all) {
        if (store.used <= store.limit / 4 * 3) // Some room, so that this is rare.
            break;
        if (fs::remove(o.file, ec))
            store.used -= o.bytes;
    }
}
void keep(const fs::path& file, const std::string& bytes, bool instead = false) {
    std::lock_guard guard(store.lock);
    std::error_code ec;
    if (!store.limit || file.parent_path() != store.folder || (!instead && fs::exists(file, ec)))
        return;
    const auto room = fs::space(store.folder, ec);
    if (ec || room.available < bytes.size() + (uint64_t(1) << 30)) // Never the last of the disk.
        return;
    try {
        writeFile(file, bytes);
        if ((store.used += bytes.size()) > store.limit)
            clean();
    } catch (const std::exception& e) { // It is only made again at the next start.
        warn("assets", "{}", e.what());
    }
}
fs::path keptAt(const std::string& name) {
    std::lock_guard guard(store.lock);
    return store.folder.empty() ? fs::path{} : store.folder / name;
}
void inUse(const fs::path& file) { // In a pack this fails, and does nothing.
    std::error_code ec;
    if (const auto now = fs::file_time_type::clock::now(); now - fs::last_write_time(file, ec) > std::chrono::hours(1) && !ec)
        fs::last_write_time(file, now, ec);
}
std::string stampOf(const fs::path& file) { // Another text after a change. Also for one that is not there.
    std::error_code ec;
    const auto time = fs::last_write_time(file, ec).time_since_epoch().count();
    const auto size = ec ? 0 : fs::file_size(file, ec);
    return std::format("{}|{}|{}\n", file.string(), ec ? 0 : size, ec ? 0 : time);
}
std::string nameOf(std::span<const uint8_t> source) { return std::format("{:016x}.picture", hashOf(source)); }
Image wholeBlocks(const Image& from) { // Up to 3 pixels wider and higher, as compressed pictures are made of blocks of 4 x 4.
    Image to{(from.width + 3) / 4 * 4, (from.height + 3) / 4 * 4, {}};
    to.pixels.resize(size_t(to.width) * size_t(to.height) * 4);
    for (int y = 0; y < to.height; y++)
        for (int x = 0; x < to.width; x++) {
            const float u = std::max(0.f, (x + .5f) * from.width / to.width - .5f), v = std::max(0.f, (y + .5f) * from.height / to.height - .5f);
            const int x0 = int(u), y0 = int(v), x1 = std::min(x0 + 1, from.width - 1), y1 = std::min(y0 + 1, from.height - 1);
            auto at = [&](int i, int j, int c) { return float(from.pixels[(size_t(j) * size_t(from.width) + size_t(i)) * 4 + size_t(c)]); };
            for (int c = 0; c < 4; c++)
                to.pixels[(size_t(y) * size_t(to.width) + size_t(x)) * 4 + size_t(c)] = uint8_t(std::lerp(std::lerp(at(x0, y0, c), at(x1, y0, c), u - x0), std::lerp(at(x0, y1, c), at(x1, y1, c), u - x0), v - y0) + .5f);
        }
    return to;
}
// The whole file: from the folder, or made.
std::string prepare(const std::string& key) {
    std::vector<uint8_t> source;
    const bool inModel = fileEnd(key) != key.size();
    const auto name = !inModel ? nameOf(source = imageSource(key)) : kept("picture", key, [&](auto& from) { return buffersOf(key, from), nameOf(source = imageSource(key)); });
    const auto file = keptAt(name);
    auto fits = [](const std::string& bytes) {
        Header h;
        if (bytes.size() < sizeof(h))
            return false;
        std::memcpy(&h, bytes.data(), sizeof(h));
        return !std::memcmp(h.magic, magic, 8) && h.width > 0 && h.height > 0 && h.width <= 65535 && h.height <= 65535 && h.bytes == withSmaller(h.width, h.height, h.blocks) && bytes.size() == sizeof(h) + h.bytes;
    };
    if (!file.empty() && hasFile(file))
        try {
            auto bytes = readFile(file);
            if (fits(bytes)) {
                inUse(file);
                return bytes;
            }
            std::error_code ec;
            fs::remove(file, ec); // Damaged.
        } catch (const std::exception&) { // Another program cleaned the folder.
        }
    if (source.empty())
        source = imageSource(key);
    auto image = decodeImage(source, key);
    if (std::max(image.width, image.height) >= smallestCompressed && (image.width % 4 || image.height % 4))
        image = wholeBlocks(image);
    image = mipmaps(std::move(image));
    Header h{{}, image.width, image.height, 0, 0};
    std::memcpy(h.magic, magic, 8);
    double error = 0;
    if (std::max(image.width, image.height) >= smallestCompressed)
        if (auto blocks = compress(image, &error); !blocks.empty() && error < worstCompressed)
            image.pixels = std::move(blocks), h.blocks = 1;
    h.bytes = uint32_t(image.pixels.size());
    std::string bytes(sizeof(h) + image.pixels.size(), '\0');
    std::memcpy(bytes.data(), &h, sizeof(h)), std::memcpy(bytes.data() + sizeof(h), image.pixels.data(), image.pixels.size());
    if (!file.empty() && (inModel || std::max(h.width, h.height) > 64)) // Smaller ones are as fast to make, but not to find in a model.
        keep(file, bytes);
    return bytes;
}
} // namespace
std::string kept(const char* kind, const std::string& asset, const std::function<std::string(std::vector<fs::path>&)>& make) {
    std::error_code ec;
    const auto end = fileEnd(asset);
    const auto source = fs::absolute(asset.substr(0, end), ec).lexically_normal();
    std::vector<fs::path> from;
    const auto open = [] {
        std::lock_guard guard(store.lock);
        return store.limit && !store.folder.empty();
    };
    if (!open() || !fs::is_regular_file(source, ec))
        return make(from);
    // Another build of the program can make other things.
    static const auto program = [] {
        wchar_t name[32768]{};
        GetModuleFileNameW(nullptr, name, DWORD(std::size(name)));
        return stampOf(name);
    }();
    // The file: a mark, the hash of the rest, how long the stamps are, the stamps, and what make gave.
    constexpr std::string_view mark = "AQKEPT01";
    constexpr size_t head = 24;
    auto hash = [](std::string_view s) { return hashOf({reinterpret_cast<const uint8_t*>(s.data()), s.size()}); };
    const auto name = std::string(kind) + "|" + source.string() + asset.substr(end) + "\n" + program;
    const auto file = keptAt(std::format("{:016x}.kept", hash(std::string(kind) + "|" + source.string() + asset.substr(end))));
    if (fs::exists(file, ec))
        try {
            const auto bytes = readFile(file);
            uint64_t sum = 0, long_ = 0;
            if (bytes.size() >= head && bytes.starts_with(mark)) {
                std::memcpy(&sum, &bytes[8], 8), std::memcpy(&long_, &bytes[16], 8);
                const auto rest = std::string_view(bytes).substr(head);
                if (long_ <= rest.size() && sum == hash(rest) && rest.starts_with(name)) {
                    auto stamps = rest.substr(name.size(), size_t(long_) - name.size());
                    bool same = true;
                    while (same && !stamps.empty()) {
                        const auto line = stamps.substr(0, stamps.find('\n') + 1);
                        same = line.size() > 1 && stampOf(std::string(line.substr(0, line.find('|')))) == line;
                        stamps.remove_prefix(line.size());
                    }
                    if (same) {
                        inUse(file);
                        return std::string(rest.substr(size_t(long_)));
                    }
                }
            }
        } catch (const std::exception&) { // Another program cleaned the folder.
        }
    auto stamps = name + stampOf(source); // Before it is read, as it can change meanwhile.
    auto made = make(from);
    for (auto& f : from)
        stamps += stampOf(fs::absolute(f, ec).lexically_normal());
    const uint64_t long_ = stamps.size();
    stamps += made;
    const uint64_t sum = hash(stamps);
    std::string bytes(mark);
    bytes.append(reinterpret_cast<const char*>(&sum), 8).append(reinterpret_cast<const char*>(&long_), 8).append(stamps);
    keep(file, bytes, true);
    return made;
}
Image mipmaps(Image image) {
    int w = image.width, h = image.height;
    for (size_t from = 0; w > 1 || h > 1;) {
        int nw = std::max(1, w / 2), nh = std::max(1, h / 2);
        size_t to = image.pixels.size();
        image.pixels.resize(to + size_t(nw) * nh * 4);
        auto* p = image.pixels.data();
        for (int y = 0; y < nh; y++)
            for (int x = 0; x < nw; x++)
                for (int c = 0; c < 4; c++) {
                    int x1 = std::min(2 * x + 1, w - 1), y1 = std::min(2 * y + 1, h - 1);
                    auto at = [&](int sx, int sy) { return int(p[from + (size_t(sy) * w + sx) * 4 + c]); };
                    p[to + (size_t(y) * nw + x) * 4 + c] = uint8_t((at(2 * x * (w > 1), 2 * y * (h > 1)) + at(x1, 2 * y * (h > 1)) + at(2 * x * (w > 1), y1) + at(x1, y1) + 2) / 4);
                }
        from = to, w = nw, h = nh;
    }
    return image;
}
void pictureFolder(const fs::path& folder, uint64_t limit) {
    std::lock_guard guard(store.lock);
    store.folder = folder.empty() ? folder : fs::absolute(folder).lexically_normal(), store.limit = limit;
    if (!limit || folder.empty())
        return;
    std::error_code ec;
    fs::create_directories(store.folder, ec);
    clean();
}
std::set<std::string> picturesOf(const Level& level) {
    std::set<std::string> all;
    for (auto& o : level.objects) {
        if (o.terrain)
            for (auto& l : o.terrain->layers)
                all.insert(l.texture);
        auto& m = o.material;
        for (auto* key : {&m.texture, &m.surface, &m.normal, &m.occlusion, &m.emission})
            all.insert(*key);
        for (auto& c : o.components)
            if (c.file.ends_with(".png"))
                all.insert(c.file);
            else if (c.file.ends_with(".book"))
                try {
                    for (auto& p : Book::load(c.file).pictures())
                        all.insert(p);
                } catch (const std::exception&) { // The component says it when it starts.
                }
            else if (c.type == "Effect" && !c.file.empty())
                try {
                    for (auto& p : Effect::of(c.file).parts)
                        if (p.kind == Effect::Kind::Particles)
                            all.insert(p.file);
                } catch (const std::exception&) { // The component says it when it starts.
                }
    }
    std::erase_if(all, [](auto& key) { return key.empty() || key[0] == '@'; });
    return all;
}
void packPicture(const std::string& key, const fs::path& folder) {
    std::string bytes;
    try {
        bytes = prepare(key);
    } catch (const std::exception& e) { // The game shows it as AQUA does: as missing.
        return warn("assets", "{}", e.what());
    }
    Header h;
    std::memcpy(&h, bytes.data(), sizeof(h));
    if (std::max(h.width, h.height) > 64)
        fs::create_directories(folder), writeFile(folder / nameOf(imageSource(key)), bytes);
}
Picture readPicture(const std::string& key, int most, bool canCompress) {
    if (key.empty() || key[0] == '@')
        return {mipmaps(readImage(key)), {}, false, false};
    const auto bytes = prepare(key);
    Header h;
    std::memcpy(&h, bytes.data(), sizeof(h));
    Picture out;
    out.blocks = h.blocks, out.pixelArt = std::max(h.width, h.height) <= 64;
    if (h.blocks && !canCompress) { // A graphics card without BC7, which AQUA does not know: all cards for Direct3D 11 have it.
        out.image = mipmaps(decodeImage(imageSource(key), key)), out.blocks = false;
        return out;
    }
    int w = h.width, tall = h.height;
    size_t at = sizeof(h), chosen = at;
    for (;;) {
        const int size = std::max(w, tall);
        const bool fits = !h.blocks || (w % 4 == 0 && tall % 4 == 0); // The largest size of blocks must be whole ones.
        if (fits && (at == sizeof(h) || size >= 64))
            if (out.sizes[size] = {key, withSmaller(w, tall, h.blocks)}; out.sizes.size() == 1 || out.image.width == 0 || std::max(out.image.width, out.image.height) > most)
                out.image.width = w, out.image.height = tall, chosen = at;
        if (w == 1 && tall == 1)
            break;
        at += bytesOf(w, tall, h.blocks), w = std::max(1, w / 2), tall = std::max(1, tall / 2);
    }
    out.image.pixels.assign(bytes.begin() + ptrdiff_t(chosen), bytes.end());
    return out;
}
} // namespace engine
