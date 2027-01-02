#pragma once
#include <map>
#include <memory>
// Private to Engine::Runtime.
#include <engine/studio.hpp>
#include <cstring>
#include <functional>
#include <bx/math.h>
#include <algorithm>
#include <cctype>
#include <cmath>
namespace engine {
bool gltfSays(const std::string& key, const std::string& what); // The mesh says in its extras that it is a plant, {"aqua_vegetation": what}: "blades" or "leaves". key: a file with "#mesh0.0".
struct VorbisSound {
    uint32_t channels = 0, rate = 0;
    std::vector<short> samples; // The channels in turn.
};
VorbisSound readVorbis(std::string_view file, size_t most); // An .ogg file. most: samples. Throws for others.
float noise(float x, float z, uint32_t seed); // 0 to 1, smooth. See terrain.cpp.
std::vector<LitVertex> readGltfPrimitive(const std::string& key); // "<file>#mesh<M>.<P>", or "#pose<N>.<P>" at rest
void computeTangents(std::vector<LitVertex>& triangles); // Where there are none.
std::vector<std::string> gltfBuffers(const std::string& path);    // The files with its geometry, and the pictures it converts. Relative to it.
std::string glbFromFbx(const std::string& file); // The file as a GLB. Throws when it cannot be read.
std::string glbFromBvh(const std::string& file); // The same.
std::string glbOf(std::string json, const std::string& bin);
std::vector<uint8_t> readGltfImage(const std::string& key);       // "<file>#image<I>". "#imagecolor<M>" and "#imagesurface<M>": made for material M.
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
// Numbers as short text without a change: rows of a field, in pieces that all processor cores read and write at once.
std::string packRows(std::span<const uint32_t> values, size_t row);
std::vector<uint32_t> unpackRows(std::string_view text, size_t count, size_t row); // Throws when it is damaged.
// The triangles of an object, also of a terrain. shortcut: of very large land a coarse one, since each cell takes 300 bytes here.
inline std::vector<LitVertex> readMesh(const Object& o) { return o.terrain ? o.terrain->coarse(512).mesh() : readModel(o.model); }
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
    // Parametrize the box by [-1,1]^3. A plane cutting one side can
    // eliminate the only corners that satisfied another plane.
    float low[3]{-1,-1,-1}, high[3]{1,1,1};
    int cuts = 0;
    for (int pass = 0; pass < 2; ++pass) {
      for (int axis = 0; axis < 3; ++axis)
        for (int sign : {-1, 1}) {
            float w = axis == 2 && sign == 1 && !homogeneous ? 0.f : 1.f;
            float maximum = w * m[15] + sign * m[12 + axis];
            float slope[3], span = 0;
            for (int i = 0; i < 3; i++) {
                float a = w * m[4 * i + 3] + sign * m[4 * i + axis];
                slope[i] = a * bounds.extent[i];
                maximum += a * bounds.center[i] + slope[i] * (a < 0 ? low[i] : high[i]);
                span += std::abs(slope[i]) * (high[i] - low[i]);
            }
            if (maximum < 0) return true;
            if (maximum >= span) continue;
            ++cuts;
            // Keep a small guard band when propagating bounds to other planes.
            float slack = maximum + 1e-5f * (1 + span);
            for (int i = 0; i < 3; ++i) {
                if (slope[i] > 0) low[i] = std::max(low[i], high[i] - slack / slope[i]);
                if (slope[i] < 0) high[i] = std::min(high[i], low[i] - slack / slope[i]);
            }
        }
        if (cuts < 2) break;
    }
    return false;
}
// What make gives. It stays in the folder of pictureFolder, so the next start only reads it. asset: a file, or the key of a part of
// it. kind: what is made of it. make can add other files to from: when one of them changes, or the program, it is made again.
std::string kept(const char* kind, const std::string& asset, const std::function<std::string(std::vector<std::filesystem::path>& from)>& make);
// Values as bytes, for kept.
struct ToBytes {
    std::string bytes;
    template <class T> void operator()(const T& v) {
        if constexpr (std::is_trivially_copyable_v<T>)
            bytes.append(reinterpret_cast<const char*>(&v), sizeof(v));
        else {
            (*this)(uint64_t(v.size()));
            if constexpr (std::is_trivially_copyable_v<typename T::value_type>)
                bytes.append(reinterpret_cast<const char*>(v.data()), v.size() * sizeof(v[0]));
            else
                for (auto& each : v)
                    (*this)(each);
        }
    }
    template <class T> void list(const std::vector<T>& v, auto&& fn) {
        (*this)(uint64_t(v.size()));
        for (auto& each : v)
            fn(each);
    }
};
struct FromBytes {
    std::string_view bytes;
    void take(void* to, size_t n) {
        if (n > bytes.size())
            throw std::runtime_error("A kept file is too short");
        if (n)
            std::memcpy(to, bytes.data(), n), bytes.remove_prefix(n);
    }
    template <class T> void operator()(T& v) {
        if constexpr (std::is_trivially_copyable_v<T>)
            take(&v, sizeof(v));
        else {
            uint64_t n = 0;
            take(&n, sizeof(n));
            if (n > bytes.size())
                throw std::runtime_error("A kept file is too short");
            v.resize(size_t(n));
            if constexpr (std::is_trivially_copyable_v<typename T::value_type>)
                take(v.data(), v.size() * sizeof(v[0]));
            else
                for (auto& each : v)
                    (*this)(each);
        }
    }
    template <class T> void list(std::vector<T>& v, auto&& fn) {
        uint64_t n = 0;
        take(&n, sizeof(n));
        if (n > bytes.size())
            throw std::runtime_error("A kept file is too short");
        v.resize(size_t(n));
        for (auto& each : v)
            fn(each);
    }
};
void buffersOf(const std::string& key, std::vector<std::filesystem::path>& from); // The files with the geometry of a .gltf file, for kept.
// Linear RGB floats from a Radiance .hdr or an LDR image (gamma 2.2 removed). Throws on failure.
std::vector<float> readRadiance(const std::string& file, int& width, int& height);
// The open pack, for addon.cpp.
struct PackPlace {
    uint64_t at, stored, size;
    std::shared_ptr<const std::filesystem::path> from; // The pack that has it.
};
using PackFiles = std::map<std::string, PackPlace>; // Names in small letters.
PackFiles listPack(const std::filesystem::path& file); // Throws when it is damaged.
std::string readPlace(const PackPlace& place, const std::string& name);
void sealFile(const std::filesystem::path& file); // Adds the sum that patches and mods have.
// For patches, mods and packages. All throw when something is wrong.
std::string checkSeal(const std::filesystem::path& file); // Gives the sum.
void checkNames(const PackFiles& files);                  // None leads outside, and it is not too large.
std::string sumOfBytes(const std::string& bytes);         // Not for safety: it finds changes.
std::string oneLine(std::string text, size_t most);
std::string shortName(const std::string& name, const char* what); // In small letters and digits.
bool isProgram(const std::string& name);
struct PartsFolder { // For the files of a new one. It goes away at the end.
    std::filesystem::path at;
    explicit PartsFolder(const std::filesystem::path& file);
    ~PartsFolder();
};
void finishPack(const std::filesystem::path& parts, const std::filesystem::path& file);
PackFiles& openedFiles();
const std::filesystem::path& openedFolder();
std::vector<std::pair<std::string, Level>> levelsFrom(Level first, const std::filesystem::path& file, const std::string& name, const std::string& others, const std::filesystem::path& folder);
} // namespace engine
