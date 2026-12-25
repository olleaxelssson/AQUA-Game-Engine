// Image-based lighting data, built on the CPU (normally on a job thread).
// Specular: an equirectangular radiance map with one prefiltered level per mip, as in the split-sum
// approximation (Karis, "Real Shading in Unreal Engine 4", 2013). Each level is convolved with a
// Phong lobe of the equivalent GGX width, assuming view = normal = reflection.
// Diffuse: irradiance as 9 spherical harmonics (Ramamoorthi and Hanrahan, 2001).
#include "internal.hpp"
#include <engine/log.hpp>
#include <engine/math.hpp>
#include <algorithm>
#include <array>
#include <filesystem>
#include <cmath>
#include <fstream>
#include <memory>
#include <stdexcept>

namespace engine {
namespace {
struct Map {
    int width = 0, height = 0;
    std::vector<float> rgb;
    const float* at(int x, int y) const { return &rgb[(size_t(y) * width + x) * 3]; }
};
// Direction of a texel centre. v = 0 is straight up (+Y). u = 0.5 looks along +X.
void direction(float u, float v, float d[3]) {
    float phi = (u - .5f) * 2 * pi, theta = v * pi;
    d[0] = std::sin(theta) * std::cos(phi);
    d[1] = std::cos(theta);
    d[2] = std::sin(theta) * std::sin(phi);
}
// Area average. Works for any size ratio; smaller sources repeat texels.
Map resample(const Map& src, int w, int h) {
    Map out{w, h, std::vector<float>(size_t(w) * h * 3)};
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            int x0 = x * src.width / w, x1 = std::max(x0 + 1, (x + 1) * src.width / w);
            int y0 = y * src.height / h, y1 = std::max(y0 + 1, (y + 1) * src.height / h);
            float sum[3]{}, weight = 0;
            for (int sy = y0; sy < y1; sy++)
                for (int sx = x0; sx < x1; sx++) {
                    for (int c = 0; c < 3; c++)
                        sum[c] += src.at(sx, sy)[c];
                    weight++;
                }
            for (int c = 0; c < 3; c++)
                out.rgb[(size_t(y) * w + x) * 3 + c] = sum[c] / weight;
        }
    return out;
}
float linear(float srgb) { return std::pow(std::clamp(srgb, 0.f, 1.f), 2.2f); }
Map sky(Color zenith, Color horizon, Color ground) {
    Map m{256, 128, std::vector<float>(256 * 128 * 3)};
    for (int y = 0; y < m.height; y++) {
        float d[3];
        direction(.5f, (y + .5f) / m.height, d);
        // Sky blends from the horizon to the zenith. The ground darkens quickly below the horizon.
        Color c = d[1] >= 0 ? mix(horizon, zenith, std::pow(d[1], .6f)) : mix(horizon, ground, std::pow(-d[1], .3f));
        float rgb[3] = {linear(c.r), linear(c.g), linear(c.b)};
        for (int x = 0; x < m.width; x++)
            std::copy(rgb, rgb + 3, &m.rgb[(size_t(y) * m.width + x) * 3]);
    }
    return m;
}
Map load(const std::string& file) {
    int w = 0, h = 0;
    auto rgb = readRadiance(file, w, h);
    if (w < 2 || h < 1)
        throw std::runtime_error("Environment image too small: " + file);
    Map m{w, h, std::move(rgb)};
    for (auto& v : m.rgb)
        v = std::isfinite(v) ? std::clamp(v, 0.f, 65000.f) : 0.f; // Half floats overflow above 65504.
    return m;
}
} // namespace
Environment buildEnvironment(const std::string& file, Color zenith, Color horizon, Color ground, float turn) {
    ENGINE_PROFILE("Build environment");
    auto source = file.empty() ? sky(zenith, horizon, ground) : load(file);
    if (const int by = ((int(std::lround(turn / 360 * float(source.width))) % source.width) + source.width) % source.width)
        for (int y = 0; y < source.height; y++) {
            auto row = source.rgb.begin() + ptrdiff_t(y) * source.width * 3;
            std::rotate(row, row + ptrdiff_t(source.width - by) * 3, row + ptrdiff_t(source.width) * 3);
        }
    Environment env;
    // Convolution source: 64 x 32, with each texel's solid angle.
    auto small = resample(source, 64, 32);
    std::vector<std::array<float, 3>> dirs(size_t(small.width) * small.height);
    std::vector<float> area(dirs.size());
    for (int y = 0; y < small.height; y++)
        for (int x = 0; x < small.width; x++) {
            auto i = size_t(y) * small.width + x;
            direction((x + .5f) / small.width, (y + .5f) / small.height, dirs[i].data());
            area[i] = std::sin((y + .5f) / small.height * pi) * (2 * pi / small.width) * (pi / small.height);
        }
    // Irradiance SH. basis() and the shader use the same polynomial order.
    auto basis = [](const float* d, float b[9]) {
        float x = d[0], y = d[1], z = d[2];
        float v[9] = {.282095f, .488603f * y, .488603f * z, .488603f * x, 1.092548f * x * y,
                      1.092548f * y * z, .315392f * (3 * z * z - 1), 1.092548f * x * z, .546274f * (x * x - y * y)};
        std::copy(v, v + 9, b);
    };
    float band[9] = {pi, 2 * pi / 3, 2 * pi / 3, 2 * pi / 3, pi / 4, pi / 4, pi / 4, pi / 4, pi / 4};
    for (size_t i = 0; i < dirs.size(); i++) {
        float b[9];
        basis(dirs[i].data(), b);
        for (int k = 0; k < 9; k++)
            for (int c = 0; c < 3; c++)
                env.sh[k][c] += small.rgb[i * 3 + c] * b[k] * area[i];
    }
    // Fold the basis constants and the cosine-lobe convolution in, so the shader evaluates bare polynomials.
    float constant[9] = {.282095f, .488603f, .488603f, .488603f, 1.092548f, 1.092548f, .315392f, 1.092548f, .546274f};
    for (int k = 0; k < 9; k++)
        for (int c = 0; c < 3; c++)
            env.sh[k][c] *= band[k] * constant[k];
    // Specular levels: 256 x 128 down to 1 x 1. Level k has roughness min(k / 5, 1).
    for (int level = 0, w = 256, h = 128; w >= 1; level++, w /= 2, h = std::max(1, h / 2)) {
        float rough = std::min(level / 5.f, 1.f);
        Map out;
        if (level == 0)
            out = resample(source, w, h);
        else {
            out = {w, h, std::vector<float>(size_t(w) * h * 3)};
            float alpha = rough * rough;
            float power = std::max(0.f, 2 / (alpha * alpha) - 2); // Phong exponent of the same GGX width.
            // Rows further than this angle contribute less than 1/1000 of the peak.
            float reach = power > 0 ? std::acos(std::exp(std::log(1e-3f) / power)) : pi;
            for (int y = 0; y < h; y++) {
                float centre = (y + .5f) / h * pi;
                int first = std::max(0, int((centre - reach) / pi * small.height) - 1);
                int last = std::min(small.height - 1, int((centre + reach) / pi * small.height) + 1);
                for (int x = 0; x < (file.empty() ? 1 : w); x++) { // The sky colors are the same all the way round.
                    float r[3];
                    direction((x + .5f) / w, (y + .5f) / h, r);
                    double sum[3]{}, total = 0;
                    for (int sy = first; sy <= last; sy++)
                        for (int sx = 0; sx < small.width; sx++) {
                            auto i = size_t(sy) * small.width + sx;
                            float c = r[0] * dirs[i][0] + r[1] * dirs[i][1] + r[2] * dirs[i][2];
                            if (c <= 0)
                                continue;
                            float weight = std::pow(c, power) * area[i];
                            for (int k = 0; k < 3; k++)
                                sum[k] += small.rgb[i * 3 + k] * weight;
                            total += weight;
                        }
                    for (int k = 0; k < 3; k++)
                        out.rgb[(size_t(y) * w + x) * 3 + k] = total > 0 ? float(sum[k] / total) : 0;
                }
                for (int i = 3; file.empty() && i < w * 3; i++)
                    out.rgb[size_t(y) * w * 3 + i] = out.rgb[size_t(y) * w * 3 + i - 3];
            }
        }
        Environment::Mip mip{w, h, {}};
        mip.rgba.reserve(size_t(w) * h * 4);
        for (size_t i = 0; i < out.rgb.size(); i += 3)
            mip.rgba.insert(mip.rgba.end(), {out.rgb[i], out.rgb[i + 1], out.rgb[i + 2], 1.f});
        env.mips.push_back(std::move(mip));
    }
    return env;
}
float sunHeight(float hour) { return std::sin((hour - 6) / 12 * pi); }
void setAir(Level& level, const Level& base, const Air& air) {
    auto smooth = [](float a, float b, float x) {
        x = std::clamp((x - a) / (b - a), 0.f, 1.f);
        return x * x * (3 - 2 * x);
    };
    level.sun = base.sun, level.sunlight = base.sunlight, level.sunColor = base.sunColor, level.environment = base.environment;
    level.zenith = base.zenith, level.horizon = base.horizon, level.ground = base.ground, level.ambient = base.ambient;
    level.look.fog = base.look.fog, level.look.fogSun = base.look.fogSun;
    if (air.hour >= 0) {
        const float height = sunHeight(air.hour), along = std::cos((air.hour - 6) / 12 * pi), side = height < 0 ? -1.f : 1.f;
        const float day = smooth(-.15f, .3f, height), dusk = 1 - smooth(0, .4f, std::abs(height));
        level.sun = {along * side, std::max(height * side, .03f), .35f}; // At night the moon stands across from the sun.
        // Neither shines when it touches the horizon, so the change from one to the other does not show.
        level.sunlight *= smooth(0, .2f, height * side) * (height < 0 ? .06f : 1.f);
        level.sunColor = height < 0 ? Color(0x9fb8ff) : mix(base.sunColor, Color(0xff8a3c), dusk);
        level.zenith = mix(mix(Color(0x0c1226), base.zenith, day), Color(0x3b4a86), dusk * .35f);
        level.horizon = mix(mix(Color(0x1b2440), base.horizon, day), Color(0xf0894a), dusk * .65f);
        level.ground = mix(Color(0x0d0f16), base.ground, day);
        level.environment.clear();
        level.look.fogSun *= day;
    }
    if (const float cloud = std::clamp(std::max(air.rain, air.snow), 0.f, 1.f); cloud > 0) {
        for (auto* c : {&level.zenith, &level.horizon}) {
            float grey = (level.zenith.r + level.zenith.g + level.zenith.b + level.horizon.r + level.horizon.g + level.horizon.b) / 6 * .85f;
            *c = mix(*c, Color{grey, grey, grey * 1.04f}, cloud * .85f);
        }
        level.sunlight *= 1 - .85f * cloud;
        level.look.fogSun *= 1 - cloud;
        level.look.fog = std::min(10.f, level.look.fog + .004f * air.rain + .01f * air.snow);
    }
    if (air.flash > 0) {
        level.sunColor = mix(level.sunColor, Color{.75f, .85f, 1}, air.flash / (air.flash + level.sunlight));
        level.sunlight += air.flash;
    }
}
namespace {
uint32_t nextChange = 0;
int wrap(int v, int size) { return (v % size + size) % size; }
uint8_t heightByte(float y) { // Repeats every 32 m, in steps of 12.5 cm.
    const float part = (y + 16) / 32;
    return uint8_t(std::min(255.f, (part - std::floor(part)) * 256));
}
bool sameHeight(uint8_t a, uint8_t b) { // To about 0.4 m.
    const int away = std::abs(int(a) - int(b));
    return std::min(away, 256 - away) <= 3;
}
} // namespace
Tracks::Tracks() : marks(size_t(cells) * cells * 2) {
    for (auto& c : changed)
        c = ++nextChange;
}
void Tracks::center(Vec3 at) {
    if (std::max(std::abs(at.x - middleX()), std::abs(at.z - middleZ())) < tile * .75f) // Not back and forth at an edge.
        return;
    const int x = int(std::lround(at.x / tile)), z = int(std::lround(at.z / tile));
    auto place = [](int slot, int middle) { return middle - tiles / 2 + wrap(slot - middle + tiles / 2, tiles); }; // The tile of the world in this slot.
    for (int j = 0; j < tiles; j++)
        for (int i = 0; i < tiles; i++)
            if (place(i, x) != place(i, tileX) || place(j, z) != place(j, tileZ)) {
                for (int row = j * tileCells; row < (j + 1) * tileCells; row++)
                    std::fill_n(marks.begin() + (size_t(row) * cells + size_t(i) * tileCells) * 2, tileCells * 2, uint8_t(0));
                changed[size_t(j * tiles + i)] = ++nextChange;
            }
    tileX = x, tileZ = z;
}
void Tracks::press(Vec3 from, Vec3 to, float radius) {
    const float edge = radius + 2 * cell, half = width / 2; // Around the mark the height counts too, for smooth sampling.
    const int x0 = int(std::floor(std::max(std::min(from.x, to.x) - edge, middleX() - half) / cell)), x1 = int(std::ceil(std::min(std::max(from.x, to.x) + edge, middleX() + half) / cell));
    const int z0 = int(std::floor(std::max(std::min(from.z, to.z) - edge, middleZ() - half) / cell)), z1 = int(std::ceil(std::min(std::max(from.z, to.z) + edge, middleZ() + half) / cell));
    const Vec3 way{to.x - from.x, 0, to.z - from.z};
    const float length2 = dot(way, way);
    for (int z = z0; z < z1; z++)
        for (int x = x0; x < x1; x++) {
            const Vec3 p{(float(x) + .5f) * cell - from.x, 0, (float(z) + .5f) * cell - from.z};
            const float t = length2 > 0 ? std::clamp(dot(p, way) / length2, 0.f, 1.f) : 0, away = length(p - way * t);
            if (away > edge)
                continue;
            const int cx = wrap(x, cells), cz = wrap(z, cells);
            auto* mark = &marks[(size_t(cz) * cells + size_t(cx)) * 2];
            const auto deep = uint8_t(std::clamp((radius - away) / cell + .5f, 0.f, 1.f) * 255), high = heightByte(from.y + (to.y - from.y) * t);
            const uint8_t now[]{sameHeight(mark[1], high) ? std::max(mark[0], deep) : deep, high};
            if (now[0] != mark[0] || now[1] != mark[1])
                mark[0] = now[0], mark[1] = now[1], changed[size_t(cz / tileCells * tiles + cx / tileCells)] = ++nextChange;
        }
}
void Tracks::fill(float part) {
    owed += part * 255;
    if (owed < 4) // Not each step: every change goes to the graphics card.
        return;
    const int less = int(owed);
    owed -= float(less);
    for (int j = 0; j < cells; j++)
        for (int i = 0; i < tiles; i++) {
            bool any = false;
            auto* mark = &marks[(size_t(j) * cells + size_t(i) * tileCells) * 2];
            for (int k = 0; k < tileCells * 2; k += 2)
                any |= mark[k] > 0, mark[k] = uint8_t(std::max(0, mark[k] - less));
            if (any)
                changed[size_t(j / tileCells * tiles + i)] = ++nextChange;
        }
}
float Tracks::depth(Vec3 at) const {
    if (std::max(std::abs(at.x - middleX()), std::abs(at.z - middleZ())) >= width / 2)
        return 0;
    auto* mark = &marks[(size_t(wrap(int(std::floor(at.z / cell)), cells)) * cells + size_t(wrap(int(std::floor(at.x / cell)), cells))) * 2];
    return sameHeight(mark[1], heightByte(at.y)) ? float(mark[0]) / 255 : 0;
}
} // namespace engine
