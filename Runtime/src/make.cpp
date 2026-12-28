#include "internal.hpp"
#include <engine/animation.hpp>
#include <engine/component.hpp>
#include <engine/flat.hpp>
#include <engine/make.hpp>
#include <engine/math.hpp>
#include <engine/surface.hpp>
#include <cstring>
#include <format>
#include <map>
#include <fstream>
#include <iterator>
#include <random>
#include <sstream>
#include <unordered_map>
namespace engine {
namespace {
template <size_t N> std::string written(const char* what, int kind, const std::array<float, N>& values) {
    std::string out = std::format("{} {}", what, kind);
    for (float v : values)
        out += std::format(" {}", v);
    return out;
}
template <size_t N> bool readRecipe(std::istringstream& in, const char* what, int& kind, const std::array<MakerField, N>& fields, std::array<float, N>& values) {
    std::string word;
    if (!(in >> word >> kind) || word != what)
        return false;
    for (size_t i = 0; i < N; i++)
        if (!(in >> values[i]) || !(values[i] >= fields[i].low && values[i] <= fields[i].high))
            return false;
    return true;
}
} // namespace
void keepRecipe(const std::filesystem::path& file, const std::string& recipe) {
    const auto id = assetId(file); // First: it can make the file.
    writeFile(file.string() + ".meta", "ASSET1 " + id + "\nRECIPE " + recipe + "\n");
}
std::string keptRecipe(const std::filesystem::path& file) {
    std::ifstream in(file.string() + ".meta");
    for (std::string line; std::getline(in, line);)
        if (line.starts_with("RECIPE "))
            return line.substr(7);
    return {};
}
namespace sounds {
const std::array<MakerField, Count> fields{{
    {"Rise", "Seconds until it is at its loudest", 0, 0, 2, "%.3f s"},
    {"Hold", "Seconds that it stays there", .06f, 0, 3, "%.3f s"},
    {"Punch", "Louder at the start of the hold", 0, 0, 1, "%.2f"},
    {"Fade", "Seconds until it is silent", .2f, .005f, 5, "%.3f s"},
    {"Pitch", "Of the start", 440, 20, 4000, "%.0f Hz"},
    {"Slide", "Octaves that the pitch goes up each second. Below 0: down", 0, -20, 20, "%.2f octaves/s"},
    {"Wobble", "Half tones that the pitch goes up and down", 0, 0, 12, "%.2f"},
    {"Wobble speed", "Times each second", 8, .1f, 60, "%.1f Hz"},
    {"Jump", "Half tones to another pitch, once", 0, -24, 24, "%.1f"},
    {"Jump at", "Seconds after the start", .08f, 0, 2, "%.3f s"},
    {"Width", "Of a square wave: .5 is full, less is thin", .5f, .05f, .5f, "%.2f"},
    {"Low pass", "Higher sound than this is taken away, so that it is dull", 20000, 40, 20000, "%.0f Hz"},
    {"Low pass slide", "Octaves that this goes up each second. Below 0: down", 0, -20, 20, "%.2f octaves/s"},
    {"High pass", "Lower sound than this is taken away, so that it is thin", 20, 20, 8000, "%.0f Hz"},
    {"Crush", "Fewer steps, as in old games", 0, 0, 1, "%.2f"},
    {"Loud", "", .7f, 0, 1, "%.2f"},
}};
Recipe::Recipe() { std::ranges::transform(fields, values.begin(), &MakerField::value); }
const std::array<const char*, 9> kinds{"Coin", "Laser", "Explosion", "Power up", "Hurt", "Jump", "Click", "Thunder", "Anything"};
Recipe some(size_t kind, unsigned seed) {
    std::minstd_rand random(seed + 1);
    random.discard(3);
    auto in = [&](float a, float b) { return mix(a, b, float(random() % 65536) / 65535); };
    auto wave = [&](std::initializer_list<Wave> all) { return all.begin()[random() % all.size()]; };
    Recipe r;
    auto& v = r.values;
    switch (kind) {
    case 0: r.wave = wave({Wave::Square, Wave::Triangle}), v[Pitch] = in(500, 1300), v[Hold] = in(.03f, .1f), v[Fade] = in(.15f, .4f), v[Punch] = in(.2f, .6f), v[Jump] = in(4, 12), v[JumpAt] = in(.04f, .1f); break;
    case 1: r.wave = wave({Wave::Square, Wave::Saw, Wave::Sine}), v[Pitch] = in(700, 2200), v[Slide] = in(-14, -4), v[Hold] = in(.03f, .12f), v[Fade] = in(.08f, .3f), v[Width] = in(.1f, .5f), v[High] = in(20, 300); break;
    case 2: r.wave = Wave::Noise, v[Pitch] = in(60, 400), v[Slide] = in(-3, 0), v[Hold] = in(.1f, .3f), v[Fade] = in(.3f, 1.2f), v[Punch] = in(.3f, .9f), v[Low] = in(900, 6000), v[LowSlide] = in(-4, -1); break;
    case 3: r.wave = wave({Wave::Square, Wave::Saw, Wave::Triangle}), v[Pitch] = in(250, 600), v[Slide] = in(1, 4), v[Hold] = in(.1f, .4f), v[Fade] = in(.2f, .5f), v[Wobble] = in(0, 1.5f), v[Jump] = in(0, 7), v[JumpAt] = in(.1f, .25f); break;
    case 4: r.wave = wave({Wave::Saw, Wave::Noise, Wave::Square}), v[Pitch] = in(200, 700), v[Slide] = in(-9, -3), v[Hold] = in(.02f, .08f), v[Fade] = in(.1f, .25f), v[High] = in(20, 250); break;
    case 5: r.wave = Wave::Square, v[Pitch] = in(200, 420), v[Slide] = in(2, 6), v[Hold] = in(.08f, .2f), v[Fade] = in(.1f, .25f), v[Width] = in(.2f, .5f), v[Low] = in(3000, 12000); break;
    case 6: r.wave = wave({Wave::Square, Wave::Sine}), v[Pitch] = in(500, 1500), v[Hold] = in(.01f, .04f), v[Fade] = in(.02f, .08f), v[High] = in(20, 400); break;
    case 7: r.wave = Wave::Noise, v[Pitch] = in(80, 200), v[Rise] = in(.01f, .15f), v[Hold] = in(.3f, .8f), v[Punch] = in(.5f, 1), v[Fade] = in(2, 4), v[Low] = in(250, 700), v[LowSlide] = in(-1.2f, -.4f), v[Wobble] = in(3, 8), v[WobbleSpeed] = in(2, 6), v[Loud] = 1; break;
    default:
        r.wave = Wave(random() % 5);
        v = {in(0, .2f), in(0, .3f), in(0, 1), in(.05f, .8f), 100 * std::exp2(in(0, 4.5f)), in(-6, 6), in(0, 2), in(2, 30), in(-12, 12), in(0, .3f), in(.1f, .5f), 1000 * std::exp2(in(0, 4.2f)), in(-4, 2), in(20, 500), in(0, .5f), .7f};
    }
    return r;
}
Recipe like(Recipe r, unsigned seed) {
    std::minstd_rand random(seed + 1);
    random.discard(3);
    for (size_t i = 0; i < Loud; i++) {
        const float by = float(random() % 65536) / 32768 - 1;
        r.values[i] = std::clamp(r.values[i] * (1 + .15f * by), fields[i].low, fields[i].high);
    }
    return r;
}
// After the way of sfxr by Tomas Pettersson (MIT license): a wave with a pitch that slides, between filters. The code is our own.
std::vector<short> make(const Recipe& r) {
    std::array<float, Count> v;
    for (size_t i = 0; i < Count; i++)
        v[i] = std::clamp(r.values[i], fields[i].low, fields[i].high);
    constexpr int rate = 44100, finer = 4; // finer: high notes do not get false tones.
    std::minstd_rand random(7);
    auto noise = [&] { return float(random() % 65536) / 32768 - 1; };
    const size_t count = size_t((v[Rise] + v[Hold] + v[Fade]) * rate);
    std::vector<short> out(count);
    double phase = 0;
    float hiss = noise(), low = 0, low2 = 0, under = 0, held = 0;
    int last = 0;
    for (size_t i = 0; i < count; i++) {
        const float t = float(i) / rate, after = t - v[Rise];
        const float loud = t < v[Rise] ? t / v[Rise] : after < v[Hold] ? 1 + v[Punch] * (1 - after / v[Hold]) : std::max(0.f, 1 - (after - v[Hold]) / v[Fade]);
        const float tones = v[Wobble] * std::sin(2 * pi * v[WobbleSpeed] * t) + (t >= v[JumpAt] ? v[Jump] : 0);
        const float pitch = std::clamp(v[Pitch] * std::exp2(v[Slide] * t + tones / 12), 10.f, 16000.f);
        const float open = 1 - std::exp(-2 * pi * std::clamp(v[Low] * std::exp2(v[LowSlide] * t), 20.f, 20000.f) / (rate * finer)), shut = 1 - std::exp(-2 * pi * v[High] / (rate * finer));
        float sum = 0;
        for (int k = 0; k < finer; k++) {
            phase += pitch / (rate * finer);
            const float x = float(phase - std::floor(phase));
            float s = 0;
            switch (r.wave) {
            case Wave::Square: s = x < v[Width] ? 1.f : -1.f; break;
            case Wave::Saw: s = 1 - 2 * x; break;
            case Wave::Sine: s = std::sin(2 * pi * x) * 1.3f; break;
            case Wave::Triangle: s = (std::abs(4 * x - 2) - 1) * 1.3f; break;
            case Wave::Noise:
                if (const int now = int(phase * 16); now != last)
                    last = now, hiss = noise();
                s = hiss;
            }
            low += (s - low) * open, low2 += (low - low2) * open, under += (low2 - under) * shut;
            sum += low2 - under;
        }
        if (const int hold = 1 + int(v[Crush] * 24); i % size_t(hold) == 0)
            held = v[Crush] > 0 ? std::round(sum / finer * 32) / 32 : sum / finer;
        out[i] = short(32000 * std::tanh(held * loud * v[Loud] * .8f));
    }
    return out;
}
std::string wav(std::span<const short> samples) {
    std::string out;
    auto put = [&](uint32_t v, int bytes) { out.append(reinterpret_cast<const char*>(&v), size_t(bytes)); };
    const uint32_t size = uint32_t(samples.size_bytes());
    out += "RIFF", put(36 + size, 4), out += "WAVEfmt ", put(16, 4), put(1, 2), put(1, 2), put(44100, 4), put(88200, 4), put(2, 2), put(16, 2), out += "data", put(size, 4);
    return out.append(reinterpret_cast<const char*>(samples.data()), size);
}
std::string text(const Recipe& r) { return written("sound", int(r.wave), r.values); }
std::optional<Recipe> recipe(const std::string& text) {
    Recipe r;
    int wave = 0;
    std::istringstream in(text);
    if (!readRecipe(in, "sound", wave, fields, r.values) || wave < 0 || wave > int(Wave::Noise))
        return {};
    r.wave = Wave(wave);
    return r;
}
} // namespace sounds
namespace textures {
const std::array<MakerField, Count> fields{{
    {"Across", "Pieces from side to side", 4, 1, 32, "%.0f"},
    {"Down", "Pieces from top to bottom", 8, 1, 32, "%.0f"},
    {"Gap", "Between the pieces, as a part of one", .08f, 0, .5f, "%.3f"},
    {"Round", "How soft the edges are", .06f, 0, .5f, "%.3f"},
    {"Deep", "How strong the light sees the shape", 1, 0, 4, "%.2f"},
    {"Uneven", "How much the pieces differ in color and height", .35f, 0, 1, "%.2f"},
    {"Grain", "Small spots and bumps", .35f, 0, 1, "%.2f"},
    {"Rough", "0 shines like glass", .8f, .04f, 1, "%.2f"},
    {"Metal", "The pieces are of metal", 0, 0, 1, "%.2f"},
    {"Bend", "Crooked lines, for walls and floors made by hand", 0, 0, 1, "%.2f"},
}};
Recipe::Recipe() { std::ranges::transform(fields, values.begin(), &MakerField::value); }
std::string text(const Recipe& r) { return written("texture", int(r.pattern), r.values) + std::format(" {} {} {} {} {} {} {}", r.color.r, r.color.g, r.color.b, r.gap.r, r.gap.g, r.gap.b, r.seed); }
std::optional<Recipe> recipe(const std::string& text) {
    Recipe r;
    int kind = 0;
    std::istringstream in(text), count(text);
    const std::vector<std::string> words{std::istream_iterator<std::string>(count), {}};
    if (words.size() == 18) { // From before Bend was there.
        std::string longer;
        for (size_t i = 0; i < words.size(); i++)
            longer += (i == 11 ? "0 " : "") + words[i] + " ";
        in.str(longer);
    }
    if (!readRecipe(in, "texture", kind, fields, r.values) || kind < 0 || kind > int(Pattern::Plaster))
        return {};
    r.pattern = Pattern(kind);
    for (float* v : {&r.color.r, &r.color.g, &r.color.b, &r.gap.r, &r.gap.g, &r.gap.b})
        if (!(in >> *v) || !(*v >= 0 && *v <= 1))
            return {};
    if (!(in >> r.seed))
        return {};
    return r;
}
Maps make(const Recipe& r, int size) {
    if (size < 8 || size > 4096)
        throw std::invalid_argument("A texture has 8 to 4096 pixels on each side");
    std::array<float, Count> v;
    for (size_t i = 0; i < Count; i++)
        v[i] = std::clamp(r.values[i], fields[i].low, fields[i].high);
    const int across = int(std::lround(v[Across])), down = int(std::lround(v[Down]));
    auto chance = [&](int x, int y, int what) { // 0 to 1.
        uint32_t h = uint32_t(x) * 374761393u + uint32_t(y) * 668265263u + uint32_t(what) * 2246822519u + uint32_t(r.seed) * 3266489917u;
        h = (h ^ (h >> 13)) * 1274126177u;
        return float((h ^ (h >> 16)) & 0xffff) / 65535.f;
    };
    auto wrapped = [](int a, int n) { return (a % n + n) % n; };
    auto cloud = [&](float x, float y, int wide, int high, int what, int octaves = 4) { // x and y: 0 to 1 over the texture. 0 to 1.
        float sum = 0, part = .5f, all = 0;
        for (int octave = 0; octave < octaves && std::max(wide, high) <= size / 2; octave++, wide *= 2, high *= 2, part *= .5f) {
            const float a = x * float(wide), b = y * float(high);
            const int i = int(std::floor(a)), j = int(std::floor(b));
            const float u = ease(a - float(i)), w = ease(b - float(j));
            auto at = [&](int p, int q) { return chance(wrapped(i + p, wide), wrapped(j + q, high), what + octave); };
            sum += part * mix(mix(at(0, 0), at(1, 0), u), mix(at(0, 1), at(1, 1), u), w), all += part;
        }
        return all > 0 ? sum / all : .5f;
    };
    const size_t pixels = size_t(size) * size_t(size);
    std::vector<float> height(pixels);
    Maps out;
    for (auto* image : {&out.color, &out.normal, &out.surface})
        *image = {size, size, std::vector<uint8_t>(pixels * 4, 255)};
    auto byte = [](float f) { return uint8_t(std::clamp(f, 0.f, 1.f) * 255 + .5f); };
    auto shown = [&](float f) { return byte(std::pow(std::clamp(f, 0.f, 1.f), 1 / 2.2f)); };
    for (int j = 0; j < size; j++)
        for (int i = 0; i < size; i++) {
            const float x = (float(i) + .5f) / float(size), y = (float(j) + .5f) / float(size);
            float edge = 1; // From the edge of the piece, as a part of its smaller side.
            int px = 0, py = 0;
            if (r.pattern == Pattern::Cobbles) { // The nearest two of points by chance (Worley).
                const float a = x * float(across), b = y * float(down);
                const int ci = int(a), cj = int(b);
                float one = 9, two = 9;
                for (int q = -2; q <= 2; q++)
                    for (int p = -2; p <= 2; p++) {
                        const int k = wrapped(ci + p, across), l = wrapped(cj + q, down);
                        const float d = std::hypot(float(ci + p) + .5f + .7f * (chance(k, l, 1) - .5f) - a, float(cj + q) + .5f + .7f * (chance(k, l, 2) - .5f) - b);
                        if (d < one)
                            two = one, one = d, px = k, py = l;
                        else
                            two = std::min(two, d);
                    }
                edge = (two - one) / 2;
            } else if (r.pattern != Pattern::Plaster) {
                const float b = y * float(down);
                py = std::min(int(b), down - 1);
                // Rows of bricks go half a brick aside, and planks end anywhere. An odd row at the seam would not fit, so the shift is by its place.
                const float aside = r.pattern == Pattern::Bricks ? (py % 2 ? .5f : 0) : r.pattern == Pattern::Planks ? chance(0, py, 3) : 0;
                const float a = x * float(across) + aside, ina = a - std::floor(a), inb = b - float(py);
                px = wrapped(int(std::floor(a)), across);
                const float wide = 1 / float(across), high = 1 / float(down), least = std::min(wide, high);
                edge = std::min(std::min(ina, 1 - ina) * wide, std::min(inb, 1 - inb) * high) / least;
            }
            const bool pieces = r.pattern != Pattern::Plaster;
            const float half = v[Gap] / 2, body = !pieces ? 1 : v[Round] > 0 ? ease((edge - half) / v[Round]) : edge >= half ? 1.f : 0.f;
            const int fine = std::max(4, 4 * across), finer = std::max(4, 4 * down);
            const float spots = r.pattern == Pattern::Planks ? cloud(x, y, std::max(2, across), 16 * down, 10 + 8 * (py % 4)) : cloud(x, y, fine, finer, 10);
            const float own = pieces ? chance(px, py, 4) - .5f : cloud(x, y, 3, 3, 40) - .5f;
            height[size_t(j) * size_t(size) + size_t(i)] = body * (1 + own * v[Uneven] * .5f) + (spots - .5f) * v[Grain] * .5f;
            const float bright = 1 + own * v[Uneven] + (spots - .5f) * v[Grain];
            const Color piece = r.color * std::max(bright, 0.f), joint = r.gap * std::max(1 + (spots - .5f) * v[Grain], 0.f), c = mix(joint, piece, body);
            const size_t at = (size_t(j) * size_t(size) + size_t(i)) * 4;
            out.color.pixels[at] = shown(c.r), out.color.pixels[at + 1] = shown(c.g), out.color.pixels[at + 2] = shown(c.b);
            out.surface.pixels[at] = 255, out.surface.pixels[at + 1] = byte(mix(1.f, v[Rough] + (spots - .5f) * v[Grain] * .3f, body)), out.surface.pixels[at + 2] = byte(v[Metal] * body);
        }
    if (v[Bend] > 0) {
        // From Lumix Engine, WarpNode in composite_texture.cpp, MIT, Copyright (c) 2013-9001 Mikulas Florek. Changed: the pattern is the
        // cloud from above, and each value comes from four pixels. See Docs/Borrowed-code.md.
        std::vector<float> pattern(pixels);
        for (int j = 0; j < size; j++)
            for (int i = 0; i < size; i++)
                pattern[size_t(j) * size_t(size) + size_t(i)] = cloud((float(i) + .5f) / float(size), (float(j) + .5f) / float(size), 3, 3, 50, 2);
        auto place = [&](int i, int j) { return size_t(wrapped(j, size)) * size_t(size) + size_t(wrapped(i, size)); };
        const float intensity = v[Bend] * float(size) * float(size) * .02f;
        const auto from = out;
        const auto flat = height;
        for (int j = 0; j < size; j++)
            for (int i = 0; i < size; i++) {
                const float dx = pattern[place(i + 1, j)] - pattern[place(i - 1, j)];
                const float dy = pattern[place(i, j + 1)] - pattern[place(i, j - 1)];
                const float a = float(i) + dx * intensity, b = float(j) + dy * intensity;
                const int p = int(std::floor(a)), q = int(std::floor(b));
                const size_t of[]{place(p, q), place(p + 1, q), place(p, q + 1), place(p + 1, q + 1)}, at = place(i, j);
                auto between = [&](auto value) { return mix(mix(value(of[0]), value(of[1]), a - float(p)), mix(value(of[2]), value(of[3]), a - float(p)), b - float(q)); };
                height[at] = between([&](size_t k) { return flat[k]; });
                for (size_t c = 0; c < 3; c++) {
                    out.color.pixels[at * 4 + c] = uint8_t(between([&](size_t k) { return float(from.color.pixels[k * 4 + c]); }) + .5f);
                    out.surface.pixels[at * 4 + c] = uint8_t(between([&](size_t k) { return float(from.surface.pixels[k * 4 + c]); }) + .5f);
                }
            }
    }
    const float steep = v[Deep] * float(size) / float(16 * std::max(across, down));
    auto of = [&](int i, int j) { return height[size_t(wrapped(j, size)) * size_t(size) + size_t(wrapped(i, size))]; };
    for (int j = 0; j < size; j++)
        for (int i = 0; i < size; i++) { // Green is up, as in glTF.
            const Vec3 n = unit(Vec3{(of(i - 1, j) - of(i + 1, j)) * steep, (of(i, j + 1) - of(i, j - 1)) * steep, 1});
            const size_t at = (size_t(j) * size_t(size) + size_t(i)) * 4;
            out.normal.pixels[at] = byte(n.x * .5f + .5f), out.normal.pixels[at + 1] = byte(n.y * .5f + .5f), out.normal.pixels[at + 2] = byte(n.z * .5f + .5f);
        }
    return out;
}
} // namespace textures
namespace {
std::string quoted(const std::string& s) {
    std::string out = "\"";
    for (char c : s)
        out += c == '"' || c == '\\' ? std::string("\\") + c : uint8_t(c) < 32 ? std::format("\\u{:04x}", int(c)) : std::string(1, c);
    return out + "\"";
}
Matrix acrossZ(Matrix m) { // As the import does.
    for (int i : {2, 6, 8, 9, 11, 14})
        m.m[i] = -m.m[i];
    return m;
}
} // namespace
std::string writeGlb(const Level& level, const std::vector<int>& objects) {
    std::string bin, nodes, meshes, materials, pictures, views, accessors, roots, lights, cameras, skins, clips;
    auto item = [](std::string& list, const std::string& text) { // Its index.
        const size_t index = list.empty() ? 0 : size_t(std::ranges::count(list, '\n')) + 1;
        list += (list.empty() ? "" : ",\n") + text;
        return index;
    };
    auto bytes = [&](const void* data, size_t size, const char* more) {
        const size_t at = bin.size();
        bin.append(static_cast<const char*>(data), size), bin.resize((bin.size() + 3) / 4 * 4);
        return item(views, std::format("{{\"buffer\":0,\"byteOffset\":{},\"byteLength\":{}{}}}", at, size, more));
    };
    std::map<std::string, size_t> files, looks, shapes;
    auto picture = [&](const std::string& file) {
        auto [it, fresh] = files.try_emplace(file);
        if (!fresh)
            return it->second;
        std::string data;
        auto kind = extensionOf(file);
        if (const auto hash = fileEnd(file); hash < file.size()) {
            const auto inside = readGltfImage(file);
            data.assign(inside.begin(), inside.end());
        } else
            data = readFile(file);
        const bool png = data.starts_with("\x89PNG"), jpg = data.starts_with("\xff\xd8");
        if (!png && !jpg) { // glTF knows only these two.
            const auto temp = std::filesystem::temp_directory_path() / std::format("aqua-{}.png", uintptr_t(&files));
            savePng(readImage(file), temp), data = readFile(temp);
            std::filesystem::remove(temp);
        }
        const auto view = bytes(data.data(), data.size(), "");
        return it->second = item(pictures, std::format("{{\"bufferView\":{},\"mimeType\":\"image/{}\"}}", view, jpg ? "jpeg" : "png"));
    };
    auto look = [&](const Material& m) {
        auto slot = [&](const char* name, const std::string& file, const std::string& more = "") {
            return file.empty() ? std::string() : std::format(",\"{}\":{{\"index\":{}{}}}", name, picture(file), more);
        };
        const float strength = std::max({m.emissive.r, m.emissive.g, m.emissive.b, 1.f});
        std::string more; // Of materialValues, those that glTF knows. gltf.cpp reads them.
        if (strength > 1)
            more += std::format(",\"KHR_materials_emissive_strength\":{{\"emissiveStrength\":{}}}", strength);
        if (m.coat > 0)
            more += std::format(",\"KHR_materials_clearcoat\":{{\"clearcoatFactor\":{}}}", m.coat);
        if (m.sheen > 0)
            more += std::format(",\"KHR_materials_sheen\":{{\"sheenColorFactor\":[{0},{0},{0}]}}", m.sheen);
        if (m.grain != 0)
            more += std::format(",\"KHR_materials_anisotropy\":{{\"anisotropyStrength\":{},\"anisotropyRotation\":{}}}", std::abs(m.grain), m.grain < 0 ? 1.5707964f : 0.f);
        if (m.film > 0)
            more += std::format(",\"KHR_materials_iridescence\":{{\"iridescenceFactor\":{},\"iridescenceIor\":1.33,\"iridescenceThicknessMaximum\":480}}", m.film);
        if (m.specular != 1) // The factor ends at 1, and the color does not.
            more += std::format(",\"KHR_materials_specular\":{{\"specularFactor\":{0},\"specularColorFactor\":[{1},{1},{1}]}}", std::min(m.specular, 1.f), std::max(m.specular, 1.f));
        const auto text = std::format("{{\"pbrMetallicRoughness\":{{\"baseColorFactor\":[{},{},{},1],\"metallicFactor\":{},\"roughnessFactor\":{}{}{}}}{}{}{},\"emissiveFactor\":[{},{},{}]{}}}", m.color.r, m.color.g, m.color.b, m.metallic,
                                      m.roughness, slot("baseColorTexture", m.texture), slot("metallicRoughnessTexture", m.surface), slot("normalTexture", m.normal, std::format(",\"scale\":{}", m.normalScale)),
                                      slot("occlusionTexture", m.occlusion, std::format(",\"strength\":{}", m.occlusionStrength)), slot("emissiveTexture", m.emission), m.emissive.r / strength, m.emissive.g / strength, m.emissive.b / strength,
                                      (m.cutout > 0 ? std::format(",\"alphaMode\":\"MASK\",\"alphaCutoff\":{}", m.cutout) : "") + (more.empty() ? "" : ",\"extensions\":{" + more.substr(1) + "}"));
        auto [it, fresh] = looks.try_emplace(text);
        if (fresh)
            it->second = item(materials, text);
        return it->second;
    };
    auto list = [&](const auto& data, size_t count, int kind, const char* type, int target, const std::string& more = "") { // target: 0 when it is not of a mesh.
        const auto view = bytes(data.data(), data.size() * sizeof(data[0]), target == 34963 ? ",\"target\":34963" : target ? ",\"target\":34962" : "");
        return item(accessors, std::format("{{\"bufferView\":{},\"componentType\":{},\"count\":{},\"type\":\"{}\"{}}}", view, kind, count, type, more));
    };
    auto limits = [](const std::vector<Vec3>& places) {
        Vec3 low{INFINITY, INFINITY, INFINITY}, high = low * -1;
        for (auto& p : places)
            low = {std::min(low.x, p.x), std::min(low.y, p.y), std::min(low.z, p.z)}, high = {std::max(high.x, p.x), std::max(high.y, p.y), std::max(high.z, p.z)};
        return std::format(",\"min\":[{},{},{}],\"max\":[{},{},{}]", low.x, low.y, low.z, high.x, high.y, high.z);
    };
    // A mesh that follows bones or has shapes. rest: how much of each shape.
    auto bent = [&](const RigSkin& skin, size_t material, const std::vector<std::string>& names, const std::vector<float>& rest) {
        std::vector<std::vector<std::pair<Vec3, Vec3>>> moves(skin.shapes.size(), std::vector<std::pair<Vec3, Vec3>>(skin.vertices.size()));
        for (size_t s = 0; s < skin.shapes.size(); s++)
            for (auto& m : skin.shapes[s])
                moves[s][m.vertex] = {m.pos, m.normal};
        std::unordered_map<std::string, uint32_t> seen;
        std::vector<Vec3> places, normals;
        std::vector<std::vector<Vec3>> placesTo(moves.size()), normalsTo(moves.size());
        std::vector<float> uvs;
        std::vector<std::array<uint16_t, 4>> joints;
        std::vector<std::array<float, 4>> weights;
        std::vector<uint32_t> order;
        for (size_t i = 0; i + 2 < skin.vertices.size(); i += 3)
            for (size_t k : {i, i + 2, i + 1}) {
                auto& v = skin.vertices[k];
                std::string key;
                auto add = [&](const auto& what) { key.append(reinterpret_cast<const char*>(&what), sizeof(what)); };
                const float own[]{v.pos.x, v.pos.y, v.pos.z, v.normal.x, v.normal.y, v.normal.z, v.u, v.v};
                add(own), add(skin.joints[k]), add(skin.weights[k]);
                for (auto& m : moves)
                    add(m[k]);
                auto [it, fresh] = seen.try_emplace(std::move(key), uint32_t(places.size()));
                if (fresh) {
                    places.push_back({v.pos.x, v.pos.y, -v.pos.z}), normals.push_back(unit(Vec3{v.normal.x, v.normal.y, -v.normal.z}, {0, 1, 0}));
                    uvs.push_back(v.u), uvs.push_back(v.v), joints.push_back(skin.joints[k]), weights.push_back(skin.weights[k]);
                    for (size_t s = 0; s < moves.size(); s++)
                        placesTo[s].push_back({moves[s][k].first.x, moves[s][k].first.y, -moves[s][k].first.z}), normalsTo[s].push_back({moves[s][k].second.x, moves[s][k].second.y, -moves[s][k].second.z});
                }
                order.push_back(it->second);
            }
        std::string text = std::format("{{\"primitives\":[{{\"attributes\":{{\"POSITION\":{}", list(places, places.size(), 5126, "VEC3", 34962, limits(places)));
        text += std::format(",\"NORMAL\":{}", list(normals, normals.size(), 5126, "VEC3", 34962));
        text += std::format(",\"TEXCOORD_0\":{}", list(uvs, places.size(), 5126, "VEC2", 34962));
        text += std::format(",\"JOINTS_0\":{}", list(joints, joints.size(), 5123, "VEC4", 34962));
        text += std::format(",\"WEIGHTS_0\":{}}}", list(weights, weights.size(), 5126, "VEC4", 34962));
        text += std::format(",\"indices\":{},\"material\":{}", list(order, order.size(), 5125, "SCALAR", 34963), material);
        std::string targets, amounts, called;
        for (size_t s = 0; s < moves.size(); s++) {
            const char* comma = s ? "," : "";
            const auto at = list(placesTo[s], placesTo[s].size(), 5126, "VEC3", 34962, limits(placesTo[s]));
            targets += std::format("{}{{\"POSITION\":{},\"NORMAL\":{}}}", comma, at, list(normalsTo[s], normalsTo[s].size(), 5126, "VEC3", 34962));
            amounts += std::format("{}{}", comma, s < rest.size() ? rest[s] : 0), called += comma + quoted(s < names.size() ? names[s] : "shape" + std::to_string(s));
        }
        if (!moves.empty())
            text += ",\"targets\":[" + targets + "]}],\"weights\":[" + amounts + "],\"extras\":{\"targetNames\":[" + called + "]}}";
        else
            text += "}]}";
        return item(meshes, text);
    };
    auto shape = [&](const std::vector<LitVertex>& mesh, size_t material) { // Each corner once.
        struct Hash {
            size_t operator()(const std::array<float, 8>& a) const { return std::hash<std::string_view>()({reinterpret_cast<const char*>(a.data()), sizeof(a)}); }
        };
        std::unordered_map<std::array<float, 8>, uint32_t, Hash> seen;
        std::vector<Vec3> places, normals;
        std::vector<float> uvs;
        std::vector<uint32_t> order;
        for (size_t i = 0; i + 2 < mesh.size(); i += 3)
            for (size_t k : {i, i + 2, i + 1}) { // The other way around, because Z is mirrored.
                auto& v = mesh[k];
                const Vec3 p{v.pos.x, v.pos.y, -v.pos.z}, n = unit(Vec3{v.normal.x, v.normal.y, -v.normal.z}, {0, 1, 0});
                auto [it, fresh] = seen.try_emplace({p.x, p.y, p.z, n.x, n.y, n.z, v.u, v.v}, uint32_t(places.size()));
                if (fresh)
                    places.push_back(p), normals.push_back(n), uvs.push_back(v.u), uvs.push_back(v.v);
                order.push_back(it->second);
            }
        const auto at = list(places, places.size(), 5126, "VEC3", 34962, limits(places));
        const auto normal = list(normals, normals.size(), 5126, "VEC3", 34962), uv = list(uvs, places.size(), 5126, "VEC2", 34962), index = list(order, order.size(), 5125, "SCALAR", 34963);
        return item(meshes, std::format("{{\"primitives\":[{{\"attributes\":{{\"POSITION\":{},\"NORMAL\":{},\"TEXCOORD_0\":{}}},\"indices\":{},\"material\":{}}}]}}", at, normal, uv, index, material));
    };
    const auto poses = level.matrices();
    const auto tops = topmost(level, objects);
    std::vector<int> node(level.objects.size(), -1);
    std::vector<std::vector<size_t>> below; // Of texts.
    std::vector<std::string> texts;
    auto newNode = [&](std::string text, int above) { // Without its end.
        const size_t index = texts.size();
        texts.push_back(std::move(text)), below.emplace_back();
        above >= 0 ? below[size_t(above)].push_back(index) : void(roots += (roots.empty() ? "" : ",") + std::to_string(index));
        return index;
    };
    // The bones and clips of a character, once for all its parts. They are below the first of them. Gives the node of each bone.
    std::map<std::string, std::pair<std::shared_ptr<const Rig>, std::vector<size_t>>> characters;
    auto character = [&](const std::string& model, const Matrix& pose, int above) -> auto& {
        const auto file = model.substr(0, fileEnd(model));
        auto key = file;
        for (float f : pose.m)
            key += std::format(" {:.4f}", f);
        auto [it, fresh] = characters.try_emplace(key);
        auto& [rig, at] = it->second;
        if (!fresh)
            return it->second;
        rig = Rig::load(file), at.resize(rig->rest.size());
        for (auto n : rig->order) {
            auto& r = rig->rest[n];
            at[n] = newNode(std::format("{{\"name\":{},\"translation\":[{},{},{}],\"rotation\":[{},{},{},{}],\"scale\":[{},{},{}]", quoted(rig->names[n]), r.move.x, r.move.y, r.move.z, r.turn.x, r.turn.y, r.turn.z, r.turn.w, r.scale.x, r.scale.y, r.scale.z),
                            rig->parents[n] < 0 ? above : int(at[size_t(rig->parents[n])]));
        }
        return it->second;
    };
    // shortcut: the clips of the file, and those that it borrowed. Those of an Animator or a state graph need their own way into glTF.
    std::map<size_t, std::vector<size_t>> shaped; // The nodes that have the shapes of a node of the rig, by the node of the bone.
    auto writeClips = [&] {
        for (auto& [key, one] : characters)
            for (auto& clip : one.first->clips) {
                std::string channels, samplers;
                auto add = [&](const Rig::Track& t, const std::vector<float>& values, size_t count, const char* type, const char* path, const std::vector<size_t>& to) {
                    const auto in = list(t.times, t.times.size(), 5126, "SCALAR", 0, std::format(",\"min\":[{}],\"max\":[{}]", t.times.front(), t.times.back()));
                    const auto sampler = item(samplers, std::format("{{\"input\":{},\"output\":{},\"interpolation\":\"{}\"}}", in, list(values, count, 5126, type, 0), t.step ? "STEP" : t.cubic ? "CUBICSPLINE" : "LINEAR"));
                    for (auto n : to)
                        item(channels, std::format("{{\"sampler\":{},\"target\":{{\"node\":{},\"path\":\"{}\"}}}}", sampler, n, path));
                };
                for (auto& t : clip.tracks) {
                    const auto bone = one.second[t.node];
                    std::vector<float> values;
                    if (t.part != Rig::Part::Shape) {
                        const bool turn = t.part == Rig::Part::Turn;
                        for (auto& v : t.values) {
                            values.insert(values.end(), {v.x, v.y, v.z});
                            if (turn)
                                values.push_back(v.w);
                        }
                        add(t, values, t.values.size(), turn ? "VEC4" : "VEC3", turn ? "rotation" : t.part == Rig::Part::Move ? "translation" : "scale", {bone});
                    } else if (t.shape == 0 && shaped.contains(bone)) { // glTF has all shapes of a mesh in one track, and so had the file.
                        const size_t all = one.first->rest[t.node].shapes.size();
                        values.resize(t.values.size() * all);
                        for (auto& other : clip.tracks)
                            if (other.node == t.node && other.part == t.part && other.values.size() == t.values.size())
                                for (size_t k = 0; k < t.values.size(); k++)
                                    values[k * all + other.shape] = other.values[k].x;
                        add(t, values, values.size(), "SCALAR", "weights", shaped[bone]);
                    }
                }
                if (!channels.empty())
                    item(clips, std::format("{{\"name\":{},\"channels\":[{}],\"samplers\":[{}]}}", quoted(clip.name), channels, samplers));
            }
    };
    // A character of glTF looks along Z, which is behind here. Then all of it turns around.
    const bool turned = std::ranges::any_of(level.objects, [&](auto& o) {
        if (!isRigModel(o.model))
            return false;
        for (int k = int(&o - level.objects.data()); k >= 0; k = level.objects[size_t(k)].parent)
            if (std::ranges::find(tops, k) != tops.end())
                return true;
        return false;
    });
    for (size_t i = 0; i < level.objects.size(); i++) {
        auto& o = level.objects[i];
        const bool top = std::ranges::find(tops, int(i)) != tops.end();
        const int above = !top && o.parent >= 0 ? node[size_t(o.parent)] : -1;
        if ((!top && above < 0) || !o.visible)
            continue;
        Matrix back, place = poses[i];
        if (above >= 0)
            bx::mtxInverse(back.m, poses[size_t(o.parent)].m), bx::mtxMul(place.m, poses[i].m, back.m);
        else if (turned)
            bx::mtxRotateY(back.m, pi), bx::mtxMul(place.m, poses[i].m, back.m);
        std::string text = std::format("{{\"name\":{},\"matrix\":[", quoted(o.name));
        const auto m = acrossZ(place);
        for (int k = 0; k < 16; k++)
            text += (k ? "," : "") + std::format("{}", k % 4 == 3 ? (k == 15 ? 1.f : 0.f) : m.m[k]);
        text += "]";
        const bool path = followsPath(o), bones = isRigModel(o.model);
        if (!bones && (path || o.terrain || !o.model.empty()) && !isHole(level, i)) {
            auto material = o.material;
            if (o.terrain) // shortcut: a terrain gets the look of its first layer, until glTF can mix them.
                material.color = o.terrain->layers[0].color, material.texture = o.terrain->layers[0].texture;
            const auto on = look(material);
            const auto key = path || o.terrain ? std::format("#{}", i) : std::format("{} {}", on, o.model);
            auto it = shapes.find(key);
            if (it == shapes.end()) {
                auto mesh = path ? pathMesh(level, poses, i) : readMesh(o);
                if (path) { // It is in the world.
                    bx::mtxInverse(back.m, poses[i].m);
                    Matrix flat; // Normals go with the transposed pose.
                    bx::mtxTranspose(flat.m, poses[i].m);
                    for (auto& v : mesh) {
                        const auto p = bx::mul(bx::Vec3{v.pos.x, v.pos.y, v.pos.z}, back.m), n = bx::mulXyz0(bx::Vec3{v.normal.x, v.normal.y, v.normal.z}, flat.m);
                        v.pos = {p.x, p.y, p.z}, v.normal = {n.x, n.y, n.z};
                    }
                }
                if (!mesh.empty())
                    it = shapes.emplace(key, shape(mesh, on)).first;
            }
            if (it != shapes.end())
                text += std::format(",\"mesh\":{}", it->second);
        }
        if (auto* c = findComponent(o, "Lamp")) { // Both shine and look along -Z there, which is +Z here.
            const bool area = valueOf(*c, "kind", 0) > 2; // glTF has none. A wide spot is the nearest.
            const int kind = area ? 1 : int(valueOf(*c, "kind", 0));
            const float range = valueOf(*c, "range", 0), outer = (area ? 140 : valueOf(*c, "angle", 50)) * pi / 360;
            text += std::format(",\"extensions\":{{\"KHR_lights_punctual\":{{\"light\":{}}}}}",
                                item(lights, std::format("{{\"type\":\"{}\",\"color\":[{},{},{}],\"intensity\":{}{}{}}}", kind == 0 ? "point" : kind == 1 ? "spot" : "directional", valueOf(*c, "red", 1), valueOf(*c, "green", .7f), valueOf(*c, "blue", .4f), valueOf(*c, "intensity", 20),
                                                         range > 0 && kind < 2 ? std::format(",\"range\":{}", range) : "", kind == 1 ? std::format(",\"spot\":{{\"innerConeAngle\":{},\"outerConeAngle\":{}}}", outer * std::min(1 - valueOf(*c, "soft", .3f), .999f), outer) : "")));
        }
        if (auto* c = findComponent(o, "Camera"))
            text += std::format(",\"camera\":{}", item(cameras, std::format("{{\"type\":\"perspective\",\"perspective\":{{\"yfov\":{},\"znear\":0.1}}}}", valueOf(*c, "angle", 58) * pi / 180)));
        node[i] = int(newNode(std::move(text), above));
        if (bones) {
            auto& [rig, at] = character(o.model, poses[i], node[i]);
            const auto skin = RigSkin::load(o.model);
            const auto mesh = bent(skin, look(o.material), rig->shapes[skin.node], rig->rest[skin.node].shapes);
            std::string joints;
            for (auto n : skin.nodes)
                joints += (joints.empty() ? "" : ",") + std::to_string(at[n]);
            const auto binds = list(skin.binds, skin.binds.size(), 5126, "MAT4", 0);
            shaped[at[skin.node]].push_back(newNode(std::format("{{\"name\":{},\"mesh\":{},\"skin\":{}", quoted(o.name + " mesh"), mesh, item(skins, std::format("{{\"inverseBindMatrices\":{},\"joints\":[{}]}}", binds, joints))), node[i]));
        }
    }
    writeClips();
    if (meshes.empty() && lights.empty() && cameras.empty())
        throw std::runtime_error("There is no shape, lamp or camera in these objects");
    for (size_t i = 0; i < texts.size(); i++) {
        for (size_t k = 0; k < below[i].size(); k++)
            texts[i] += (k ? "," : ",\"children\":[") + std::to_string(below[i][k]);
        item(nodes, texts[i] + (below[i].empty() ? "}" : "]}"));
    }
    std::string maps;
    for (size_t i = 0; i < files.size(); i++)
        item(maps, std::format("{{\"source\":{}}}", i));
    // An empty list is not allowed in glTF.
    std::string lists;
    for (auto& [name, list] : {std::pair{"meshes", &meshes}, {"materials", &materials}, {"textures", &maps}, {"images", &pictures}, {"bufferViews", &views}, {"accessors", &accessors}, {"cameras", &cameras}, {"skins", &skins}, {"animations", &clips}})
        if (!list->empty())
            lists += std::format(",\"{}\":[{}]", name, *list);
    if (!lights.empty())
        lists += ",\"extensions\":{\"KHR_lights_punctual\":{\"lights\":[" + lights + "]}}";
    if (!bin.empty())
        lists += std::format(",\"buffers\":[{{\"byteLength\":{}}}]", bin.size());
    std::string json = std::format("{{\"asset\":{{\"version\":\"2.0\",\"generator\":\"AQUA\"}},\"extensionsUsed\":[\"KHR_materials_emissive_strength\",\"KHR_materials_clearcoat\",\"KHR_materials_sheen\",\"KHR_materials_anisotropy\",\"KHR_materials_iridescence\",\"KHR_materials_specular\",\"KHR_lights_punctual\"],\"scene\":0,\"scenes\":[{{\"nodes\":[{}]}}],\"nodes\":[{}]{}}}",
                                   roots, nodes, lists);
    json.resize((json.size() + 3) / 4 * 4, ' ');
    if (json.size() + bin.size() > 0xfffffff0u - 28)
        throw std::runtime_error("The model is too large for a GLB file");
    std::string out;
    auto put = [&](uint32_t v) { out.append(reinterpret_cast<const char*>(&v), 4); };
    out += "glTF", put(2), put(uint32_t(28 + json.size() + bin.size()));
    put(uint32_t(json.size())), out += "JSON", out += json;
    put(uint32_t(bin.size())), out.append("BIN\0", 4), out += bin;
    return out;
}
// Turns the layout around that readStl in assets.cpp reads, which comes from StereoKit.
Print writeStl(const Level& level, const std::vector<int>& objects) {
    const auto poses = level.matrices();
    const auto tops = topmost(level, objects);
    std::vector<char> in(level.objects.size());
    std::vector<Vec3> corners;
    for (size_t i = 0; i < level.objects.size(); i++) { // Parents come first.
        auto& o = level.objects[i];
        in[i] = o.visible && (std::ranges::find(tops, int(i)) != tops.end() || (o.parent >= 0 && in[size_t(o.parent)]));
        const bool path = followsPath(o);
        if (!in[i] || isRigModel(o.model) || isHole(level, i) || (!path && !o.terrain && o.model.empty()))
            continue;
        const auto mesh = path ? pathMesh(level, poses, i) : readMesh(o);
        for (size_t k = 0; k + 2 < mesh.size(); k += 3) {
            // The lit side is outside: not all shapes have their corners in the same order.
            const auto &a = mesh[k], &b = mesh[k + 1], &c = mesh[k + 2];
            const bool turn = dot(cross(b.pos - a.pos, c.pos - a.pos), a.normal + b.normal + c.normal) < 0;
            for (auto* v : {&a, turn ? &c : &b, turn ? &b : &c}) {
                const auto p = path ? bx::Vec3{v->pos.x, v->pos.y, v->pos.z} : bx::mul(bx::Vec3{v->pos.x, v->pos.y, v->pos.z}, poses[i].m); // A path is in the world.
                corners.push_back({p.x, p.y, p.z});
            }
        }
    }
    if (corners.size() < 3)
        throw std::runtime_error("There is no shape in these objects");
    Vec3 low{INFINITY, INFINITY, INFINITY}, high = low * -1;
    for (auto& p : corners)
        low = {std::min(low.x, p.x), std::min(low.y, p.y), std::min(low.z, p.z)}, high = {std::max(high.x, p.x), std::max(high.y, p.y), std::max(high.z, p.z)};
    const Vec3 foot{(low.x + high.x) / 2, low.y, (low.z + high.z) / 2};
    Print out{.bytes = std::string(84, ' '), .size = high - low};
    out.bytes.replace(0, 4, "AQUA"); // Not "solid": that is how a file with text begins.
    using Place = std::array<int64_t, 3>; // In thousandths of a millimeter.
    std::map<std::pair<Place, Place>, int> edges;
    for (size_t i = 0; i + 2 < corners.size(); i += 3) {
        Vec3 v[4]; // The normal, and the corners. Z is up there, and Y and Z change places. That turns the triangle around.
        Place at[3];
        for (size_t k = 0; k < 3; k++) {
            const Vec3 p = (corners[i + (3 - k) % 3] - foot) * 1000;
            v[k + 1] = {p.x, p.z, p.y}, at[k] = {std::llround(p.x * 1000), std::llround(p.z * 1000), std::llround(p.y * 1000)};
        }
        if (at[0] == at[1] || at[1] == at[2] || at[2] == at[0])
            continue;
        v[0] = unit(cross(v[2] - v[1], v[3] - v[1]), {0, 0, 0});
        out.bytes.append(reinterpret_cast<const char*>(v), sizeof(v)).append(2, '\0');
        out.triangles++;
        for (size_t k = 0; k < 3; k++)
            at[k] < at[(k + 1) % 3] ? edges[{at[k], at[(k + 1) % 3]}]++ : edges[{at[(k + 1) % 3], at[k]}]--;
    }
    const auto count = uint32_t(out.triangles);
    std::memcpy(out.bytes.data() + 80, &count, 4);
    for (auto& [edge, n] : edges)
        out.holes += size_t(std::abs(n));
    return out;
}
} // namespace engine
