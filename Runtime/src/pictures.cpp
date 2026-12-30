#include "pictures.hpp"
#include <engine/book.hpp>
#include <engine/effect.hpp>
#include "internal.hpp"
#include <atomic>
#include <bit>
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
// The role is in the name, with the number of the way that its smaller sizes are made: another way needs another number.
std::string nameOf(std::span<const uint8_t> source, Role role = Role::Plain) {
    return std::format("{:016x}{}.picture", hashOf(source), role == Role::Plain ? "" : std::string(1, char(role)) + "1");
}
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
std::string prepare(const std::string& named) {
    const auto [key, role] = roleOf(named);
    std::vector<uint8_t> source;
    const bool inModel = fileEnd(key) != key.size();
    const auto name = !inModel ? nameOf(source = imageSource(key), role) : kept(role == Role::Plain ? "picture" : role == Role::Color ? "color" : role == Role::Cut ? "cut" : "leaf", key, [&, &key = key, role = role](auto& from) { return buffersOf(key, from), nameOf(source = imageSource(key), role); });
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
    image = mipmaps(std::move(image), role);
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
std::string withRole(const std::string& key, Role role) { return key.empty() || key[0] == '@' || role == Role::Plain ? key : key + '\n' + char(role); }
std::pair<std::string, Role> roleOf(const std::string& key) {
    const auto at = key.size() < 2 ? std::string::npos : key.size() - 2;
    return at != std::string::npos && key[at] == '\n' ? std::pair{key.substr(0, at), Role(key.back())} : std::pair{key, Role::Plain};
}
Image mipmaps(Image image, Role role) {
    int w = image.width, h = image.height;
    static const auto light = [] { // As the shaders read a color.
        std::array<float, 256> all;
        for (int i = 0; i < 256; i++)
            all[size_t(i)] = std::pow(float(i) / 255, 2.2f);
        return all;
    }();
    for (size_t from = 0; w > 1 || h > 1;) {
        int nw = std::max(1, w / 2), nh = std::max(1, h / 2);
        size_t to = image.pixels.size();
        image.pixels.resize(to + size_t(nw) * nh * 4);
        auto* p = image.pixels.data();
        for (int y = 0; y < nh; y++)
            for (int x = 0; x < nw; x++)
                for (int c = 0; c < 4; c++) {
                    if (role != Role::Plain && c < 3) { // The same four places as below.
                        const int xs[2]{2 * x * (w > 1), std::min(2 * x + 1, w - 1)}, ys[2]{2 * y * (h > 1), std::min(2 * y + 1, h - 1)};
                        float sum = 0, all = 0, plain = 0;
                        for (int sy : ys)
                            for (int sx : xs) {
                                auto* q = p + from + (size_t(sy) * size_t(w) + size_t(sx)) * 4;
                                const float share = role == Role::Cut || role == Role::Leaf ? q[3] : 1.f;
                                sum += light[q[c]] * share, all += share, plain += light[q[c]] / 4;
                            }
                        p[to + (size_t(y) * size_t(nw) + size_t(x)) * 4 + size_t(c)] = uint8_t(std::pow(all > 0 ? sum / all : plain, 1 / 2.2f) * 255 + .5f);
                        continue;
                    }
                    int x1 = std::min(2 * x + 1, w - 1), y1 = std::min(2 * y + 1, h - 1);
                    auto at = [&](int sx, int sy) { return int(p[from + (size_t(sy) * w + sx) * 4 + c]); };
                    p[to + (size_t(y) * nw + x) * 4 + c] = uint8_t((at(2 * x * (w > 1), 2 * y * (h > 1)) + at(x1, 2 * y * (h > 1)) + at(2 * x * (w > 1), y1) + at(x1, y1) + 2) / 4);
                }
        from = to, w = nw, h = nh;
    }
    if (role == Role::Leaf) { // As many pixels of each size are more solid than one half as in the first (Castano, "Computing Alpha Mipmaps", 2010).
        const size_t first = size_t(image.width) * size_t(image.height);
        auto solid = [&](size_t from, size_t count, float times) {
            size_t n = 0;
            for (size_t i = 0; i < count; i++)
                n += float(image.pixels[(from + i) * 4 + 3]) * times >= 127.5f;
            return float(n) / float(count);
        };
        const float want = solid(0, first, 1);
        for (size_t from = first, count = 0; from < image.pixels.size() / 4; from += count) {
            w = std::max(1, (from == first ? image.width : w) / 2), h = std::max(1, (from == first ? image.height : h) / 2), count = size_t(w) * size_t(h);
            float low = 1, high = 8;
            if (count < 16 || want <= 0 || want >= 1)
                continue;
            for (int i = 0; i < 12; i++) {
                const float middle = (low + high) / 2;
                (solid(from, count, middle) < want ? low : high) = middle;
            }
            if (want - solid(from, count, low) < solid(from, count, high) - want) // One even gray is all or nothing: take what is nearer.
                high = low;
            for (size_t i = from; i < from + count; i++)
                image.pixels[i * 4 + 3] = uint8_t(std::min(float(image.pixels[i * 4 + 3]) * high, 255.f));
        }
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
    const auto color = level.look.exact ? Role::Color : Role::Plain;
    for (auto& o : level.objects) {
        if (o.terrain)
            for (auto& l : o.terrain->layers)
                all.insert(withRole(l.texture, color));
        auto& m = o.material;
        for (auto* key : {&m.surface, &m.normal, &m.occlusion})
            all.insert(*key);
        all.insert(withRole(m.texture, m.cutout > 0 && level.look.exact ? (level.look.lively ? Role::Leaf : Role::Cut) : color)), all.insert(withRole(m.emission, color));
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
        fs::create_directories(folder), writeFile(folder / nameOf(imageSource(roleOf(key).first), roleOf(key).second), bytes);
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
        const auto [file, role] = roleOf(key);
        out.image = mipmaps(decodeImage(imageSource(file), file), role), out.blocks = false;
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
// --- The maps of terrain layers.
bool hasMaps(const Terrain& t) { return std::ranges::any_of(t.layers, [](auto& l) { return !l.normal.empty() || !l.surface.empty(); }); }
size_t LayerMaps::bytes() const {
    size_t all = 0;
    for (auto& s : slices)
        all += s.size();
    return all;
}
namespace {
constexpr int largestLayer = 2048;
size_t twoBytes(int side) { return size_t((side + 3) / 4) * size_t((side + 3) / 4) * 16; }
size_t twoWhole(int side) {
    size_t all = twoBytes(side);
    while (side > 1)
        side /= 2, all += twoBytes(side);
    return all;
}
Image square(const Image& from, int side) { // The picture repeats, so the last pixel is beside the first.
    auto all = mipmaps(from);
    int w = all.width, h = all.height;
    size_t at = 0;
    while (std::min(w, h) >= side * 2)
        at += size_t(w) * size_t(h) * 4, w /= 2, h /= 2;
    if (w == side && h == side)
        return {side, side, {all.pixels.begin() + ptrdiff_t(at), all.pixels.begin() + ptrdiff_t(at + size_t(side) * size_t(side) * 4)}};
    Image to{side, side, {}};
    to.pixels.resize(size_t(side) * size_t(side) * 4);
    for (int y = 0; y < side; y++)
        for (int x = 0; x < side; x++) {
            const float u = (x + .5f) * w / side - .5f + w, v = (y + .5f) * h / side - .5f + h;
            const int x0 = int(u), y0 = int(v);
            auto one = [&](int i, int j, int c) { return float(all.pixels[at + (size_t(j % h) * size_t(w) + size_t(i % w)) * 4 + size_t(c)]); };
            for (int c = 0; c < 4; c++)
                to.pixels[(size_t(y) * size_t(side) + size_t(x)) * 4 + size_t(c)] =
                    uint8_t(std::lerp(std::lerp(one(x0, y0, c), one(x0 + 1, y0, c), u - x0), std::lerp(one(x0, y0 + 1, c), one(x0 + 1, y0 + 1, c), u - x0), v - y0) + .5f);
        }
    return to;
}
// One size of all, so that they fit in one texture: that of the largest one, as a power of two.
int layerSide(const std::array<Terrain::Layer, 4>& layers) {
    int most = 64;
    for (auto& l : layers)
        for (auto* key : {&l.normal, &l.surface})
            if (!key->empty()) {
                int w = 0, h = 0;
                imageExtent(*key, w, h);
                most = std::max({most, w, h});
            }
    return int(std::bit_ceil(unsigned(std::min(most, largestLayer))));
}
// The normals of a layer and then its roughness and shade, both with all sizes. A normal that is the mean of different ones makes the
// ground rougher (Toksvig, "Mipmapping Normal Maps", 2005): what is lost in the smaller normal map goes into the roughness.
std::string prepareLayer(const Terrain::Layer& l, int side, fs::path* place = nullptr) {
    std::vector<uint8_t> sources[2];
    uint64_t name = 0x4c41594552u;
    for (auto* key : {&l.normal, &l.surface}) {
        auto& bytes = sources[key == &l.surface];
        if (!key->empty())
            bytes = imageSource(*key);
        name = (name ^ hashOf(bytes)) * 0x9E3779B97F4A7C15u;
    }
    const auto file = std::format("{:016x}g{}v1.picture", name, side);
    if (place)
        *place = file;
    const auto kept_ = keptAt(file);
    if (!kept_.empty() && hasFile(kept_))
        try {
            auto bytes = readFile(kept_);
            if (bytes.size() == 2 * twoWhole(side)) {
                inUse(kept_);
                return bytes;
            }
        } catch (const std::exception&) { // Another program cleaned the folder.
        }
    const size_t count = size_t(side) * size_t(side);
    std::vector<std::array<float, 5>> now(count, {0, 0, 1, 1, 1}); // The normal, the roughness to the power of 4, the shade.
    if (!l.normal.empty()) {
        const auto image = square(decodeImage(sources[0], l.normal), side);
        for (size_t i = 0; i < count; i++) {
            auto* p = &image.pixels[i * 4];
            float x = (p[0] - 128.f) / 127, y = (p[1] - 128.f) / 127, z = std::max((p[2] - 128.f) / 127, .01f), long_ = std::sqrt(x * x + y * y + z * z);
            now[i][0] = x / long_, now[i][1] = y / long_, now[i][2] = z / long_;
        }
    }
    if (!l.surface.empty()) {
        const auto image = square(decodeImage(sources[1], l.surface), side);
        for (size_t i = 0; i < count; i++)
            now[i][3] = std::pow(image.pixels[i * 4 + 1] / 255.f, 4.f), now[i][4] = image.pixels[i * 4] / 255.f;
    }
    Image maps[2]{{side, side, {}}, {side, side, {}}};
    auto byte = [](float v) { return uint8_t(std::clamp(v, 0.f, 255.f) + .5f); };
    for (int s = side;; s /= 2) {
        for (auto& v : now) {
            const float long_ = std::sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]), lost = std::max(0.f, 1 - long_) / std::max(long_, .1f);
            maps[0].pixels.insert(maps[0].pixels.end(), {byte(v[0] / long_ * 127 + 128), byte(v[1] / long_ * 127 + 128), 0, 255});
            maps[1].pixels.insert(maps[1].pixels.end(), {byte(std::sqrt(std::sqrt(std::min(v[3] + 2 * lost, 1.f))) * 255), byte(v[4] * 255), 0, 255});
        }
        if (s == 1)
            break;
        std::vector<std::array<float, 5>> next(now.size() / 4);
        for (size_t y = 0; y < size_t(s / 2); y++)
            for (size_t x = 0; x < size_t(s / 2); x++)
                for (size_t k = 0; k < 5; k++)
                    next[y * size_t(s / 2) + x][k] = (now[y * 2 * size_t(s) + x * 2][k] + now[y * 2 * size_t(s) + x * 2 + 1][k] + now[(y * 2 + 1) * size_t(s) + x * 2][k] + now[(y * 2 + 1) * size_t(s) + x * 2 + 1][k]) / 4;
        now = std::move(next);
    }
    std::string bytes;
    for (auto& m : maps) {
        const auto blocks = compressTwo(m);
        bytes.append(reinterpret_cast<const char*>(blocks.data()), blocks.size());
    }
    if (!kept_.empty())
        keep(kept_, bytes);
    return bytes;
}
// Back to red and green, for a graphics card without these blocks.
std::vector<uint8_t> twoFrom(std::span<const uint8_t> blocks, int side) {
    std::vector<uint8_t> out;
    for (size_t at = 0;; side /= 2) {
        const size_t first = out.size(), wide = size_t(side + 3) / 4;
        out.resize(first + size_t(side) * size_t(side) * 2);
        for (size_t b = 0; b < wide * wide; b++)
            for (size_t c = 0; c < 2; c++, at += 8) {
                const int a = blocks[at], z = blocks[at + 1];
                uint64_t bits = 0;
                std::memcpy(&bits, &blocks[at + 2], 6);
                for (size_t i = 0; i < 16; i++) {
                    const int k = int(bits >> i * 3 & 7), v = k == 0 ? a : k == 1 ? z : a > z ? ((8 - k) * a + (k - 1) * z) / 7 : k == 6 ? 0 : k == 7 ? 255 : ((6 - k) * a + (k - 1) * z) / 5;
                    if (const size_t x = b % wide * 4 + i % 4, y = b / wide * 4 + i / 4; x < size_t(side) && y < size_t(side))
                        out[first + (y * size_t(side) + x) * 2 + c] = uint8_t(v);
                }
            }
        if (side == 1)
            return out;
    }
}
} // namespace
LayerMaps layerMaps(const std::array<Terrain::Layer, 4>& layers, int most, bool canCompress) {
    const int whole = layerSide(layers);
    LayerMaps out{.size = whole, .blocks = canCompress};
    size_t skip = 0;
    for (; out.size > std::max(most, 64); out.size /= 2)
        skip += twoBytes(out.size);
    for (size_t k = 0; k < 4; k++) {
        const auto bytes = prepareLayer(layers[k], whole);
        const std::span all(reinterpret_cast<const uint8_t*>(bytes.data()), bytes.size());
        for (size_t map = 0; map < 2; map++) {
            const auto part = all.subspan(map * bytes.size() / 2 + skip, bytes.size() / 2 - skip);
            out.slices[map * 4 + k] = canCompress ? std::vector<uint8_t>(part.begin(), part.end()) : twoFrom(part, out.size);
        }
    }
    return out;
}
void packLayerMaps(const std::array<Terrain::Layer, 4>& layers, const fs::path& folder) {
    try {
        const int side = layerSide(layers);
        for (auto& l : layers) {
            fs::path name;
            const auto bytes = prepareLayer(l, side, &name);
            fs::create_directories(folder), writeFile(folder / name, bytes);
        }
    } catch (const std::exception& e) { // The game shows it as AQUA does: as missing.
        warn("assets", "{}", e.what());
    }
}
} // namespace engine
