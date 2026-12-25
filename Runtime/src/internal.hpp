#pragma once
// Private to Engine::Runtime.
#include <engine/studio.hpp>
#include <bx/math.h>
#include <algorithm>
#include <cctype>
#include <cmath>
namespace engine {
struct VorbisSound {
    uint32_t channels = 0, rate = 0;
    std::vector<short> samples; // The channels in turn.
};
VorbisSound readVorbis(std::string_view file, size_t most); // An .ogg file. most: samples. Throws for others.
std::vector<LitVertex> readGltfPrimitive(const std::string& key); // "<file>#mesh<M>.<P>", or "#pose<N>.<P>" at rest
void computeTangents(std::vector<LitVertex>& triangles); // Where there are none.
std::vector<std::string> gltfBuffers(const std::string& path);    // The files with its geometry, relative to it.
std::vector<uint8_t> readGltfImage(const std::string& key);       // "<file>#image<I>"
std::vector<std::string> gltfImageNames(const std::string& path); // Empty for one without a name.
// Where the file part of an asset key ends: at glTF's "#mesh", "#pose" or "#image", else at the end of the key.
inline size_t fileEnd(const std::string& key) {
    auto hash = key.rfind('#');
    return hash != key.npos && (!key.compare(hash + 1, 4, "mesh") || !key.compare(hash + 1, 4, "pose") || !key.compare(hash + 1, 5, "image")) ? hash : key.size();
}
// The type of a file in lower case: ".png", also for "A.PNG".
inline std::string extensionOf(const std::filesystem::path& file) {
    auto ext = file.extension().string();
    std::transform(ext.begin(), ext.end(), ext.begin(), [](unsigned char c) { return char(std::tolower(c)); });
    return ext;
}
// The triangles of an object, also of a terrain.
inline std::vector<LitVertex> readMesh(const Object& o) { return o.terrain ? o.terrain->mesh() : readModel(o.model); }
Color meanColor(const std::string& texture); // Linear. White for no texture.
struct Bounds {
    float center[3], extent[3];
};
inline Bounds boundsOf(std::span<const LitVertex> v) {
    Vec3 lo = v.front().pos, hi = lo;
    for (auto& p : v) {
        lo = {std::min(lo.x, p.pos.x), std::min(lo.y, p.pos.y), std::min(lo.z, p.pos.z)};
        hi = {std::max(hi.x, p.pos.x), std::max(hi.y, p.pos.y), std::max(hi.z, p.pos.z)};
    }
    return {{(lo.x + hi.x) / 2, (lo.y + hi.y) / 2, (lo.z + hi.z) / 2}, {(hi.x - lo.x) / 2, (hi.y - lo.y) / 2, (hi.z - lo.z) / 2}};
}
// Test the transformed box against each clip plane without dividing by w.
inline bool outside(const Bounds& bounds, const Matrix& model, const Matrix& vp, bool homogeneous) {
    float m[16];
    bx::mtxMul(m, model.m, vp.m);
    for (int axis = 0; axis < 3; ++axis)
        for (int sign : {-1, 1}) {
            float w = axis == 2 && sign == 1 && !homogeneous ? 0.f : 1.f;
            float maximum = w * m[15] + sign * m[12 + axis];
            for (int i = 0; i < 3; i++) {
                float a = w * m[4 * i + 3] + sign * m[4 * i + axis];
                maximum += a * bounds.center[i] + std::abs(a) * bounds.extent[i];
            }
            if (maximum < 0)
                return true;
        }
    return false;
}
// Linear RGB floats from a Radiance .hdr or an LDR image (gamma 2.2 removed). Throws on failure.
std::vector<float> readRadiance(const std::string& file, int& width, int& height);
} // namespace engine
