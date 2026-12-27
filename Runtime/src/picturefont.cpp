#include <engine/picturefont.hpp>
#include <algorithm>
#include <cmath>
#include <sstream>
#include <unordered_map>
namespace engine {
namespace {
// From LÖVE, BMFontLine and BMFontRasterizer::parseConfig, zlib, (c) 2006-2026 LOVE Development Team. Changed. See Docs/Borrowed-code.md.
class BMFontLine {
    std::string tag;
    std::unordered_map<std::string, std::string> attributes;

  public:
    explicit BMFontLine(const std::string& line) {
        // The tag name should always be at the start of the line.
        tag = line.substr(0, line.find(' '));
        size_t startpos = 0;
        while (startpos < line.length()) {
            // Find the next '=', which indicates a key-value pair.
            size_t fpos = line.find('=', startpos);
            if (fpos == std::string::npos || fpos + 1 >= line.length())
                break;
            // The key should be between a space character and the '='.
            size_t keystart = line.rfind(' ', fpos);
            if (keystart == std::string::npos)
                break;
            keystart++;
            std::string key = line.substr(keystart, fpos - keystart);
            size_t valstart = fpos + 1;
            size_t valend = valstart + 1;
            if (line[valstart] == '"') {
                // Values can be surrounded by quotes (a literal string.)
                valstart++;
                valend = line.find('"', valstart) - 1;
            } else {
                // Otherwise look for the next space character after the '='.
                valend = line.find(' ', valstart + 1) - 1;
            }
            valend = std::min(valend, line.length() - 1);
            attributes[key] = line.substr(valstart, valend - valstart + 1);
            startpos = valend + 1;
        }
    }
    const std::string& getTag() const { return tag; }
    int getAttributeInt(const char* name) const {
        auto it = attributes.find(name);
        return it == attributes.end() ? 0 : int(strtol(it->second.c_str(), nullptr, 10));
    }
    std::string getAttributeString(const char* name) const {
        auto it = attributes.find(name);
        return it == attributes.end() ? "" : it->second;
    }
};
} // namespace
PictureFont PictureFont::load(const std::filesystem::path& file) {
    auto fail = [&](const std::string& why) { throw std::runtime_error(file.filename().string() + ": " + why); };
    PictureFont out;
    std::stringstream ss(readFile(file));
    std::string line;
    while (std::getline(ss, line)) {
        if (line.ends_with('\r'))
            line.pop_back();
        BMFontLine cline(line);
        const std::string& tag = cline.getTag();
        if (tag == "common") {
            out.high = cline.getAttributeInt("lineHeight");
            out.base = cline.getAttributeInt("base");
        } else if (tag == "page") {
            const auto name = cline.getAttributeString("file");
            const auto path = std::filesystem::path(name).lexically_normal();
            if (name.empty() || path.has_root_path() || path.generic_string().starts_with(".."))
                fail("keep its picture in the folder of the font");
            out.pages[cline.getAttributeInt("id")] = name;
        } else if (tag == "char") {
            Letter c{};
            c.x = cline.getAttributeInt("x");
            c.y = cline.getAttributeInt("y");
            c.page = cline.getAttributeInt("page");
            c.width = cline.getAttributeInt("width");
            c.height = cline.getAttributeInt("height");
            c.left = cline.getAttributeInt("xoffset");
            c.top = cline.getAttributeInt("yoffset");
            c.advance = cline.getAttributeInt("xadvance");
            out.letters[uint32_t(cline.getAttributeInt("id"))] = c;
        }
    }
    out.letters.erase(0);
    if (out.letters.empty())
        fail("it has no letters. Save the font as text, not as XML or binary");
    // Try to guess the line height if the lineheight attribute isn't found.
    if (out.high == 0)
        for (auto& [id, c] : out.letters)
            out.high = std::max(out.high, c.height);
    if (out.base == 0)
        out.base = out.high;
    if (out.high < 1 || out.high > 4096 || out.base < 0 || out.base > 4096)
        fail("the height of its lines is wrong");
    for (auto& [id, c] : out.letters)
        if (!out.pages.contains(c.page))
            fail("letter " + std::to_string(id) + " has no picture");
        else if (std::min({c.left, c.top, c.advance}) < -4096 || std::max({c.left, c.top, c.advance}) > 4096)
            fail("letter " + std::to_string(id) + " has a wrong place");
    return out;
}
std::map<int, Image> PictureFont::pictures(const std::filesystem::path& file) const {
    std::map<int, Image> out;
    for (auto& [id, name] : pages)
        out[id] = readImage((file.parent_path() / name).string());
    for (auto& [id, c] : letters) // Without sums: the numbers of a damaged file can be very large.
        if (auto& p = out.at(c.page); c.width < 0 || c.height < 0 || c.x < 0 || c.y < 0 || c.width > p.width || c.height > p.height || c.x > p.width - c.width || c.y > p.height - c.height)
            throw std::runtime_error(file.filename().string() + ": letter " + std::to_string(id) + " is outside of its picture");
    return out;
}
// Each pixel is the mean of what it covers, so at a size such as 1.5 all pixels of the picture stay equally large and sharp.
std::vector<uint8_t> drawLetter(const Image& page, const PictureFont::Letter& letter, int width, int height) {
    std::vector<uint8_t> out(size_t(width) * height * 4);
    const float wide = float(letter.width) / width, high = float(letter.height) / height;
    for (int y = 0; y < height; y++)
        for (int x = 0; x < width; x++) {
            const float left = x * wide, right = left + wide, top = y * high, bottom = top + high;
            float sum[4]{};
            for (int v = int(top); v < letter.height && v < bottom; v++)
                for (int u = int(left); u < letter.width && u < right; u++) {
                    const float part = (std::min(right, u + 1.f) - std::max(left, float(u))) * (std::min(bottom, v + 1.f) - std::max(top, float(v)));
                    const auto* p = &page.pixels[(size_t(letter.y + v) * page.width + letter.x + u) * 4];
                    for (int k = 0; k < 3; k++)
                        sum[k] += part * p[k] * p[3]; // Clear pixels give no color.
                    sum[3] += part * p[3];
                }
            auto* to = &out[(size_t(y) * width + x) * 4];
            for (int k = 0; k < 3; k++)
                to[k] = sum[3] > 0 ? uint8_t(std::clamp(sum[k] / sum[3] + .5f, 0.f, 255.f)) : 255;
            to[3] = uint8_t(std::clamp(sum[3] / (wide * high) + .5f, 0.f, 255.f));
        }
    return out;
}
} // namespace engine
