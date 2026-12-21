// Image-based lighting data, built on the CPU (normally on a job thread).
// Specular: an equirectangular radiance map with one prefiltered level per mip, as in the split-sum
// approximation (Karis, "Real Shading in Unreal Engine 4", 2013). Each level is convolved with a
// Phong lobe of the equivalent GGX width, assuming view = normal = reflection.
// Diffuse: irradiance as 9 spherical harmonics (Ramamoorthi and Hanrahan, 2001).
#include "internal.hpp"
#include <engine/log.hpp>
#include <algorithm>
#include <array>
#include <filesystem>
#include <cmath>
#include <fstream>
#include <memory>
#include <stdexcept>

namespace engine {
namespace {
constexpr float pi = 3.14159265f;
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
Environment buildEnvironment(const std::string& file, Color zenith, Color horizon, Color ground) {
    ENGINE_PROFILE("Build environment");
    auto source = file.empty() ? sky(zenith, horizon, ground) : load(file);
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
                for (int x = 0; x < w; x++) {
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
} // namespace engine
