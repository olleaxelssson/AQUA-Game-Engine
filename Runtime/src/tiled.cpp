#include <charconv>
#include <engine/flat.hpp>
#include <engine/math.hpp>
#include <format>
#include <tinyexr/deps/miniz/miniz.h>
#include "internal.hpp"
// Maps of the free editor Tiled: .tmx, with .tsx for tile sets in files of their own.
namespace engine {
namespace {
struct Tag { // <name key="value">text
    std::string_view name, text;
    std::map<std::string, std::string, std::less<>> values;
    bool ends = false, alone = false; // </name> and <name/>
    std::string of(std::string_view key) const {
        const auto it = values.find(key);
        return it == values.end() ? std::string() : it->second;
    }
    template <class T = int> T number(std::string_view key, T otherwise = 0) const {
        const auto it = values.find(key);
        if (it == values.end())
            return otherwise;
        T out{};
        const auto& s = it->second;
        if (std::from_chars(s.data(), s.data() + s.size(), out).ec != std::errc{})
            throw std::runtime_error(std::format("{} is not a number in {}: {}", key, name, s));
        return out;
    }
};
std::string plain(std::string_view text) { // With its letters in place of &amp; and the like.
    std::string out;
    for (size_t i = 0; i < text.size(); i++) {
        bool found = false;
        if (text[i] == '&')
            for (auto [code, letter] : {std::pair{std::string_view("&amp;"), '&'}, {"&lt;", '<'}, {"&gt;", '>'}, {"&quot;", '"'}, {"&apos;", '\''}})
                if (text.substr(i).starts_with(code)) {
                    out += letter, i += code.size() - 1, found = true;
                    break;
                }
        if (!found)
            out += text[i];
    }
    return out;
}
std::vector<Tag> tagsOf(std::string_view all) { // As they stand in the file. What it does not need it leaves out: comments and <?xml?>.
    std::vector<Tag> out;
    auto broken = [] { throw std::runtime_error("The file is damaged"); };
    for (size_t at = all.find('<'); at != all.npos; at = all.find('<', at)) {
        if (all.substr(at).starts_with("<!--")) {
            if ((at = all.find("-->", at)) == all.npos)
                broken();
            continue;
        }
        Tag tag;
        at++;
        const bool skip = at < all.size() && (all[at] == '?' || all[at] == '!');
        if (at < all.size() && all[at] == '/')
            tag.ends = true, at++;
        auto word = [&] {
            const auto from = at;
            at = std::min(all.find_first_of(" \t\r\n=/>", at), all.size());
            return all.substr(from, at - from);
        };
        tag.name = word();
        while (true) {
            at = all.find_first_not_of(" \t\r\n?", at);
            if (at == all.npos)
                broken();
            if (all[at] == '>')
                break;
            if (all[at] == '/') {
                tag.alone = true, at++;
                continue;
            }
            const auto from = at;
            const auto key = word();
            at = all.find_first_not_of(" \t\r\n", at);
            if (at != all.npos && all[at] == '=')
                at = all.find_first_not_of(" \t\r\n", at + 1);
            if (at == all.npos || at == from || (all[at] != '"' && all[at] != '\''))
                broken();
            const auto end = all.find(all[at], at + 1);
            if (end == all.npos)
                broken();
            tag.values[std::string(key)] = plain(all.substr(at + 1, end - at - 1)), at = end + 1;
        }
        tag.text = all.substr(at + 1, all.find('<', at) - at - 1);
        if (!skip)
            out.push_back(std::move(tag));
    }
    return out;
}
std::vector<uint8_t> base64(std::string_view text) {
    static constexpr std::string_view letters = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::vector<uint8_t> out;
    uint32_t bits = 0;
    int have = 0;
    for (char c : text)
        if (const auto v = letters.find(c); v != letters.npos) {
            bits = bits << 6 | uint32_t(v), have += 6;
            if (have >= 8)
                have -= 8, out.push_back(uint8_t(bits >> have));
        }
    return out;
}
struct Sheet {
    uint32_t first = 1;
    std::string name, picture;
    int columns = 1, rows = 1, wide = 0, high = 0; // Of a tile, in pixels.
};
constexpr uint32_t mirrored = 0xF0000000; // The bits for tiles that are turned over.
// From Urho3D, TmxTileLayer2D::Load, MIT, (c) 2008-2023 the Urho3D project. See Docs/Borrowed-code.md.
std::vector<uint32_t> cellsOf(const std::vector<Tag>& all, size_t data, size_t count) {
    const auto& tag = all[data];
    const auto encoding = tag.of("encoding"), packed = tag.of("compression");
    std::vector<uint32_t> out;
    if (encoding.empty() || encoding == "xml") {
        for (size_t i = data + 1; i < all.size() && !(all[i].ends && all[i].name == "data"); i++)
            if (all[i].name == "tile" && !all[i].ends)
                out.push_back(all[i].number<uint32_t>("gid"));
    } else if (encoding == "csv") {
        for (auto at = tag.text.data(), end = at + tag.text.size(); at < end;) {
            if (*at < '0' || *at > '9') {
                at++;
                continue;
            }
            const auto [next, wrong] = std::from_chars(at, end, out.emplace_back());
            if (wrong != std::errc{})
                throw std::runtime_error("The file is damaged");
            at = next;
        }
    } else if (encoding == "base64" && (packed.empty() || packed == "zlib")) {
        auto bytes = base64(tag.text);
        if (!packed.empty()) {
            std::vector<uint8_t> whole(count * 4);
            mz_ulong size = mz_ulong(whole.size());
            if (mz_uncompress(whole.data(), &size, bytes.data(), mz_ulong(bytes.size())) != MZ_OK)
                throw std::runtime_error("The file is damaged");
            whole.resize(size), bytes = std::move(whole);
        }
        for (size_t i = 0; i + 4 <= bytes.size(); i += 4) // Integers of 32 bits, the lowest byte first.
            out.push_back(uint32_t(bytes[i + 3]) << 24 | uint32_t(bytes[i + 2]) << 16 | uint32_t(bytes[i + 1]) << 8 | bytes[i]);
    } else
        throw std::runtime_error("Set Tile Layer Format of the map to CSV in Tiled");
    if (out.size() != count)
        throw std::runtime_error("A layer has " + std::to_string(out.size()) + " tiles in place of " + std::to_string(count));
    return out;
}
// From Urho3D, TmxFile2D::LoadTileSet, MIT, (c) 2008-2023 the Urho3D project. See Docs/Borrowed-code.md.
Sheet sheetOf(const std::vector<Tag>& all, size_t at, const std::filesystem::path& folder) {
    const auto& set = all[at];
    Sheet out{.name = set.of("name"), .wide = set.number("tilewidth"), .high = set.number("tileheight")};
    if (set.number("spacing") || set.number("margin"))
        throw std::runtime_error(out.name + ": AQUA cannot use tile sets with a margin or spacing. Use the picture without space between its tiles");
    for (size_t i = at + 1; !set.alone && i < all.size() && all[i].name != "tileset" && all[i].name != "tile"; i++)
        if (all[i].name == "image") {
            out.picture = (folder / all[i].of("source")).lexically_normal().generic_string();
            int wide = all[i].number("width"), high = all[i].number("height");
            if (wide <= 0 || high <= 0) {
                const auto image = readImage(out.picture);
                wide = image.width, high = image.height;
            }
            if (out.wide <= 0 || out.high <= 0 || wide % out.wide || high % out.high)
                throw std::runtime_error(out.name + ": the picture must be exactly as large as its tiles");
            out.columns = wide / out.wide, out.rows = high / out.high;
            if (out.columns > 64 || out.rows > 64)
                throw std::runtime_error(out.name + ": use a picture with at most 64 x 64 tiles");
            return out;
        }
    throw std::runtime_error(out.name + ": AQUA cannot use tile sets with one picture for each tile");
}
} // namespace
TiledMap importTiled(const std::filesystem::path& file) {
    const auto text = readFile(file);
    const auto all = tagsOf(text);
    const auto folder = file.parent_path();
    const auto root = std::ranges::find(all, "map", &Tag::name);
    if (root == all.end())
        throw std::runtime_error("This is not a map of Tiled");
    if (root->of("orientation") != "orthogonal" || root->number("infinite"))
        throw std::runtime_error("AQUA reads orthogonal maps with a fixed size. Change it in Map > Map Properties in Tiled");
    const int wide = root->number("tilewidth"), high = root->number("tileheight"), rows = root->number("height");
    if (wide <= 0 || high <= 0 || rows <= 0)
        throw std::runtime_error("The file is damaged");
    const float tall = float(high) / float(wide); // A tile is 1 m wide.
    TiledMap out;
    std::vector<Sheet> sheets;
    size_t turned = 0, shapes = 0;
    auto sheet = [&](uint32_t gid) -> const Sheet* { // The last one that begins before it.
        const Sheet* found = nullptr;
        for (auto& s : sheets)
            if (s.first <= gid && (!found || s.first > found->first))
                found = &s;
        return found && gid - found->first < uint32_t(found->columns * found->rows) ? found : nullptr;
    };
    const int layers = int(std::ranges::count_if(all, [](auto& t) { return t.name == "layer" && !t.ends; }));
    int layer = -layers; // The last one is just behind the player.
    for (size_t i = 0; i < all.size(); i++) {
        auto& tag = all[i];
        if (tag.ends)
            continue;
        if (tag.name == "tileset" && tag.values.contains("firstgid")) {
            Sheet s;
            if (const auto source = tag.of("source"); !source.empty()) { // In a file of its own. Its picture is beside that one.
                const auto other = folder / source;
                const auto text_ = readFile(other);
                const auto tags = tagsOf(text_);
                const auto set = std::ranges::find(tags, "tileset", &Tag::name);
                if (set == tags.end())
                    throw std::runtime_error(source + " is not a tile set of Tiled");
                s = sheetOf(tags, size_t(set - tags.begin()), other.parent_path());
            } else
                s = sheetOf(all, i, folder);
            s.first = tag.number<uint32_t>("firstgid");
            sheets.push_back(std::move(s));
        } else if (tag.name == "layer") {
            const int width = tag.number("width"), height = tag.number("height");
            if (width < 1 || height < 1 || width > TileMap::most || height > TileMap::most / width)
                throw std::runtime_error(std::format("{}: a map can have {} tiles", tag.of("name"), TileMap::most));
            bool solid = false;
            size_t data = i + 1;
            for (; data < all.size() && all[data].name != "data" && all[data].name != "layer"; data++)
                solid |= all[data].of("name") == "solid" && all[data].of("value") == "true";
            if (data == all.size() || all[data].name != "data")
                throw std::runtime_error("The file is damaged");
            const auto cells = cellsOf(all, data, size_t(width) * size_t(height));
            std::map<const Sheet*, TileMap> maps; // One for each picture.
            for (size_t k = 0; k < cells.size(); k++) {
                const auto gid = cells[k] & ~mirrored;
                if (!gid)
                    continue;
                turned += (cells[k] & mirrored) != 0;
                const auto* from = sheet(gid);
                if (!from)
                    throw std::runtime_error("A layer uses a tile that no tile set has");
                if (from->wide != wide || from->high != high)
                    throw std::runtime_error(from->name + ": its tiles must be as large as those of the map");
                if (gid - from->first + 1 >= uint32_t(TileMap::kinds))
                    throw std::runtime_error("A map cannot hold the last picture of a sheet with 64 x 64");
                auto& map = maps[from];
                if (map.cells.empty())
                    map.width = width, map.height = height, map.bottom = rows - height, map.cells.resize(cells.size());
                map.cells[(size_t(height) - 1 - k / size_t(width)) * size_t(width) + k % size_t(width)] = uint16_t(gid - from->first + 1); // Its rows go down, and ours up.
            }
            for (auto& [from, map] : maps) {
                const auto name = tag.of("name");
                Object o{.name = name.empty() ? "Tiles" : name, .model = "@square"};
                if (maps.size() > 1)
                    o.name += " " + from->name;
                o.transform.position = {tag.number<float>("offsetx") / float(wide), -tag.number<float>("offsety") / float(wide), 0}, o.transform.scale = {1, tall, 1};
                o.material = {.metallic = 0, .roughness = 1, .texture = from->picture};
                o.visible = tag.number("visible", 1) != 0, o.body = solid ? Body::Fixed : Body::None;
                Component tiles{"Tiles", {{"layer", float(std::max(layer, -50))}, {"columns", float(from->columns)}, {"rows", float(from->rows)}, {"opacity", std::clamp(tag.number<float>("opacity", 1), 0.f, 1.f)}}};
                tiles.text = map.text();
                o.components.push_back(std::move(tiles));
                o.cast = false, out.objects.push_back(std::move(o));
            }
            layer++;
        } else if (tag.name == "object" && tag.values.contains("x")) {
            // From Urho3D, TmxObjectGroup2D::StoreObject, MIT, (c) 2008-2023 the Urho3D project. See Docs/Borrowed-code.md.
            const auto name = tag.of("name");
            const float x = tag.number<float>("x"), y = tag.number<float>("y"), w = tag.number<float>("width"), h = tag.number<float>("height");
            const uint32_t gid = tag.number<uint32_t>("gid");
            const bool picture = gid != 0; // It has its place at the lower left corner, and all others at the upper left one.
            Object o{.name = name.empty() ? "Object" : name, .model = ""};
            o.transform.position = {(x + w / 2) / float(wide), float(rows) * tall - (y + (picture ? -h : h) / 2) / float(wide), 0};
            o.visible = tag.number("visible", 1) != 0;
            const auto child = !tag.alone && i + 1 < all.size() ? all[i + 1].name : std::string_view();
            shapes += tag.number<float>("rotation") != 0 || child == "polygon" || child == "polyline" || child == "ellipse";
            if (w > 0 && h > 0)
                o.transform.scale = {w / float(wide), h / float(wide), 1};
            if (picture) {
                const auto* from = sheet(gid & ~mirrored);
                if (!from)
                    throw std::runtime_error("An object uses a tile that no tile set has");
                o.model = "@square", o.material = {.metallic = 0, .roughness = 1, .texture = from->picture};
                o.components = {{"Sprite", {{"columns", float(from->columns)}, {"rows", float(from->rows)}, {"frame", float((gid & ~mirrored) - from->first)}, {"flip_x", float(gid >> 31)}, {"flip_y", float(gid >> 30 & 1)}}}};
            } else if (w > 0 && h > 0) // A place that something comes into.
                o.model = "@box", o.visible = false, o.body = Body::Fixed, o.trigger = true;
            o.cast = false, out.objects.push_back(std::move(o));
        }
    }
    if (turned)
        out.left += std::format(". {} tiles are not turned over as in Tiled", turned);
    if (shapes)
        out.left += std::format(". {} objects lost their shape or turn", shapes);
    return out;
}
} // namespace engine
