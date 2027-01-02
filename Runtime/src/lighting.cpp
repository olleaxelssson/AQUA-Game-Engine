#include "bend.hpp"
#include "breakers.hpp"
#include <engine/cover.hpp>
#include "internal.hpp"
#include "pictures.hpp"
#include "occlusion.hpp"
#include "horizon.hpp"
#include <atomic>
#include <execution>
#include <engine/animation.hpp>
#include <engine/bounce.hpp>
#include <engine/flat.hpp>
#include <engine/log.hpp>
#include <engine/shading.hpp>
#include <engine/surface.hpp>
#include <engine/voxels.hpp>
#include <engine/graph.hpp>
#include <engine/handshape.hpp>
#include <bgfx/bgfx.h>
#include <bx/math.h>
#include <meshoptimizer.h>
#include <format>
#include <fstream>
#include <future>
#include <cstring>
#include <map>
#include <mutex>
#include <random>
#include <set>
#include <tuple>
namespace engine {
namespace {
constexpr uint16_t resolution = 1024;
bgfx::ShaderHandle shader(const std::filesystem::path& path) {
    auto bytes = readFile(path);
    if (bytes.empty() || bytes.size() > 16777216)
        throw std::runtime_error("Shader unavailable: " + path.string());
    auto h = bgfx::createShader(bgfx::copy(bytes.data(), uint32_t(bytes.size())));
    if (!bgfx::isValid(h))
        throw std::runtime_error("Invalid shader");
    return h;
}
// Without a name: only a vertex shader, which draws depth.
bgfx::ProgramHandle program(const std::filesystem::path& path, std::string name, std::string vertex = {}) {
    auto vs = shader(path / ("vs_" + (vertex.empty() ? name : vertex) + ".bin"));
    bgfx::ShaderHandle fs = BGFX_INVALID_HANDLE;
    try {
        if (!name.empty())
            fs = shader(path / ("fs_" + name + ".bin"));
    } catch (...) {
        bgfx::destroy(vs);
        throw;
    }
    auto h = bgfx::createProgram(vs, fs, true);
    if (!bgfx::isValid(h))
        throw std::runtime_error("Shader link failed");
    return h;
}
bx::Vec3 vec(Vec3 v) { return {v.x, v.y, v.z}; }
// Impostor pictures: a grid of views, each with an empty border so that two mipmaps do not mix neighbors.
constexpr int pictures = 13, picture = 80, border = 4;
constexpr float used = 1 - 2.f * border / picture;
constexpr float fadeBand = .15f; // From this much larger than the switch down to it, an object changes from mesh to impostor.
constexpr float stretch = 2; // Screen pixels for each pixel of a picture. At 3, trees look blurred.
bx::Vec3 octDir(float x, float y, bool upper) { // As in impostor.sh.
    x = x * 2 - 1, y = y * 2 - 1;
    if (upper)
        std::tie(x, y) = std::pair{(x + y) / 2, (y - x) / 2};
    bx::Vec3 d{x, 1 - std::abs(x) - std::abs(y), y};
    if (!upper && d.y < 0) {
        d.x = (1 - std::abs(y)) * (x >= 0 ? 1 : -1);
        d.z = (1 - std::abs(x)) * (y >= 0 ? 1 : -1);
    }
    return bx::normalize(d);
}
// Whether the eye is so far under a thing that pictures from above cannot show it. m: its matrix, center: its middle in the world.
constexpr float under = .1736f; // The sine of 10 degrees: about the way from one picture to the next.
bool fromUnder(const float* m, bx::Vec3 center, bx::Vec3 eye) { // As in cs_plants.sc.
    const bx::Vec3 x{m[0], m[1], m[2]}, y{m[4], m[5], m[6]}, z{m[8], m[9], m[10]}, d = bx::sub(eye, center), a = bx::cross(y, z);
    const auto from = bx::mul(bx::Vec3{bx::dot(a, d), bx::dot(bx::cross(z, x), d), bx::dot(bx::cross(x, y), d)}, bx::dot(x, a) < 0 ? -1.f : 1.f);
    return from.y < -under * bx::length(from);
}
std::string impostorKey(const Object& o) {
    auto& m = o.material;
    return std::format("{}|{}|{}|{}|{}|{}|{}|{}|{}|{}", m.thin > 0, o.impostorAbove, o.model, m.texture, m.surface, m.normal, m.occlusion, m.emission, m.normalScale, m.cutout);
}
// The six sides of a view, pointing in. For a quick test of many spheres.
struct Sides {
    float side[6][4];
    Sides(const Matrix& vp, bool homogeneous) {
        for (int i = 0; i < 6; i++) {
            int axis = i / 2;
            float sign = i % 2 ? 1.f : -1.f, w = i == 5 && !homogeneous ? 0.f : 1.f;
            for (int k = 0; k < 4; k++)
                side[i][k] = w * vp.m[4 * k + 3] + sign * vp.m[4 * k + axis];
            float l = bx::length({side[i][0], side[i][1], side[i][2]});
            for (float& v : side[i])
                v /= std::max(l, 1e-12f);
        }
    }
    bool sees(bx::Vec3 p, float radius) const {
        for (auto& s : side)
            if (s[0] * p.x + s[1] * p.y + s[2] * p.z + s[3] < -radius)
                return false;
        return true;
    }
};
// A sun atlas tile encloses much more than its camera slice. A caster can only
// matter if a ray from its bounding sphere away from the sun can enter that slice.
struct Receivers {
    Sides slice;
    float slope[6], padding;
    Receivers(const Sides& camera, const Camera& cam, bx::Vec3 sun, float from, float to, const Matrix& vp)
        : slice(camera) {
        auto eye = vec(cam.eye);
        auto forward = bx::normalize(bx::sub(vec(cam.target), eye));
        for (int i : {4, 5}) {
            auto n = bx::mul(forward, i == 4 ? -1.f : 1.f);
            auto& plane = slice.side[i];
            plane[0] = n.x, plane[1] = n.y, plane[2] = n.z;
            plane[3] = (i == 4 ? to : -from) - bx::dot(n, eye);
        }
        for (int i = 0; i < 6; ++i) {
            auto& p = slice.side[i];
            slope[i] = -bx::dot(sun, {p[0], p[1], p[2]});
        }
        // Three texels cover the shadow filter footprint and rounding.
        padding = 6.f / (resolution * bx::length({vp.m[0], vp.m[4], vp.m[8]}));
    }
    bool reaches(bx::Vec3 center, float radius, float leave = INFINITY) const { // leave: how far the shadow goes at most.
        float enter = 0;
        for (int i = 0; i < 6; ++i) {
            auto& p = slice.side[i];
            float gap = bx::dot(center, {p[0], p[1], p[2]}) + p[3] + radius + padding;
            if (slope[i] > 0)
                enter = std::max(enter, -gap / slope[i]);
            else if (slope[i] < 0)
                leave = std::min(leave, -gap / slope[i]);
            else if (gap < 0)
                return false;
            if (enter > leave)
                return false;
        }
        return true;
    }
};
// Blades of grass have this name, or their mesh says it, see gltfSays. Then their shape must be right too.
// Validate the two-triangle blade and older strips with one or two quads after
// glTF winding conversion before using the tangent channel for blade data.
size_t bladeStride(const std::string& key, std::span<const LitVertex> v) {
    if (v.empty() || (std::filesystem::path(key).filename() != "grass.glb#mesh0.0" && (key.find(".glb#mesh") == std::string::npos || !gltfSays(key, "blades"))))
        return 0;
    if (v.size() % 6 == 0) {
        bool valid = true;
        for (size_t i = 0; valid && i < v.size(); i += 6) {
            auto b = v.data() + i;
            valid = b[1].pos == b[3].pos && b[2].pos == b[5].pos && b[1].v == b[2].v &&
                    b[0].v > b[1].v && b[1].v > b[4].v;
        }
        if (valid)
            return 6;
    }
    for (size_t stride : {9u, 15u}) {
        if (v.size() % stride)
            continue;
        bool valid = true;
        for (size_t i = 0; valid && i < v.size(); i += stride) {
            for (size_t j = 0; valid && j + 3 < stride; j += 6) {
                auto b = v.data() + i + j;
                valid = b[0].pos == b[3].pos && b[1].pos == b[5].pos && b[4].pos == b[6].pos &&
                        b[1].pos == b[8].pos && b[0].v == b[2].v && b[0].v > b[1].v;
            }
        }
        if (valid)
            return stride;
    }
    return 0;
}
static DetailedMesh makeDetailed(const std::string& key) {
    auto v = readModel(key);
    auto stride = bladeStride(key, v);
    if (!stride)
        return key.find("#mesh") != std::string::npos && !v.empty() && gltfSays(key, "leaves") ? withFewerLeaves(std::move(v)) : withDetail(std::move(v));
    for (size_t i = 0; i < v.size(); i += stride) {
        auto b = v.data() + i;
        // Pair each corner with the opposite edge. The tip has zero width.
        constexpr int compact[] = {0, 2, 1, 5, 4, 3};
        constexpr int strip[] = {2, 4, 0, 2, 1, 4, 1, 10, 4, 1, 7, 10, 7, 13, 10};
        auto opposite = stride == 6 ? compact : strip;
        for (size_t j = 0; j < stride; ++j) {
            auto& other = b[j == stride - 2 ? j : opposite[j]].pos;
            b[j].tangent[0] = (b[j].pos.x - other.x) * .5f;
            b[j].tangent[1] = (b[j].pos.z - other.z) * .5f;
            b[j].tangent[2] = float(i) / float(v.size());
        }
    }
    return withDetail(std::move(v));
}
DetailedMesh keptMesh(const char* kind, const std::string& key, const std::function<DetailedMesh()>& make) {
    DetailedMesh out;
    const auto bytes = kept(kind, key, [&](auto& from) {
        ToBytes to;
        out = make(), to(out.vertices), to(out.levels), to(out.from), to(out.solid), buffersOf(key, from);
        return std::move(to.bytes);
    });
    if (out.vertices.empty()) {
        FromBytes f{bytes};
        f(out.vertices), f(out.levels), f(out.from), f(out.solid);
    }
    return out;
}
DetailedMesh loadDetailed(const std::string& key) {
    return key.empty() || key[0] == '@' ? makeDetailed(key) : keptMesh("detail", key, [&] { return makeDetailed(key); });
}
struct Instance { // i_data0 to 4 of the shaders. Numbers 3, 7 and 11 of the matrix hold other things, see alone.
    float matrix[16], tint[4]; // matrix[3]: fade of fade.sh.
    Instance() {} // Not cleared: a batch grows first, and then several threads fill it.
};
// The matrix for a draw of one copy, without the fade and the wind that are beside it.
Matrix alone(const Instance& copy) {
    Matrix out;
    std::copy(copy.matrix, copy.matrix + 16, out.m);
    out.m[3] = out.m[7] = out.m[11] = 0;
    return out;
}
Instance instance(const float* matrix, const Material& m, float shade = 1) {
    Instance out;
    std::copy(matrix, matrix + 16, out.matrix);
    out.tint[0] = m.color.r * shade, out.tint[1] = m.color.g * shade, out.tint[2] = m.color.b * shade, out.tint[3] = m.roughness;
    return out;
}
float largestScale(const Matrix& m) {
    float most = 0;
    for (int i : {0, 4, 8})
        most = std::max(most, bx::length({m.m[i], m.m[i + 1], m.m[i + 2]}));
    return most;
}
// The radius around a placed box. Never too small, also when a turned part of a stretched parent is skewed.
float radiusOf(const Bounds& b, const Matrix& m) {
    const bx::Vec3 x = bx::mul(bx::Vec3{m.m[0], m.m[1], m.m[2]}, b.extent[0]), y = bx::mul(bx::Vec3{m.m[4], m.m[5], m.m[6]}, b.extent[1]), z = bx::mul(bx::Vec3{m.m[8], m.m[9], m.m[10]}, b.extent[2]);
    return std::sqrt(bx::dot(x, x) + bx::dot(y, y) + bx::dot(z, z) + 2 * (std::abs(bx::dot(x, y)) + std::abs(bx::dot(y, z)) + std::abs(bx::dot(z, x))));
}
// The lowest point of a placed box.
float bottomOf(const Bounds& b, const Matrix& m) {
    float y = m.m[13];
    for (int k = 0; k < 3; k++)
        y += m.m[4 * k + 1] * b.center[k] - std::abs(m.m[4 * k + 1]) * b.extent[k];
    return y;
}
} // namespace
namespace {
// Splits the camera frustum up to the shadow distance into three slices ("practical" split: 75% logarithmic).
// Each slice gets an orthographic sun view around its bounding sphere, snapped to whole shadow-map texels so
// the shadows do not shimmer while the camera moves.
// What linear light becomes with this white balance: three columns.
// From Filament, adaptationTransform and ColorSpaceUtils.h, Apache-2.0, (C) 2020 The Android Open Source Project. See Docs/Borrowed-code.md.
// Changed: from sRGB light and back, in place of Rec. 2020.
void whiteBalance(float k, float t, float out[12]) {
    using Columns = Vec3[3];
    static constexpr Columns sRGB_to_XYZ{{.4124560f, .2126730f, .0193339f}, {.3575760f, .7151520f, .1191920f}, {.1804380f, .0721750f, .9503040f}},
        XYZ_to_sRGB{{3.2404542f, -.9692660f, .0556434f}, {-1.5371385f, 1.8760108f, -.2040259f}, {-.4985314f, .0415560f, 1.0572252f}},
        XYZ_to_CIECAT16{{.401288f, -.250268f, -.002079f}, {.650173f, 1.204414f, .048952f}, {-.051461f, .045854f, .953127f}},
        CIECAT16_to_XYZ{{1.862068f, .387527f, -.015841f}, {-1.011255f, .621447f, -.034123f}, {.149187f, -.008974f, 1.049964f}};
    auto mul = [](const Columns& m, Vec3 v) { return m[0] * v.x + m[1] * v.y + m[2] * v.z; };
    const float x = .31271f - k * (k < 0 ? .0214f : .066f), y = 2.87f * x - 3 * x * x - .275f + t * .066f; // The light that is to look white.
    const Vec3 lms = mul(XYZ_to_CIECAT16, {x / y, 1, (1 - x - y) / y}), day{.975533f, 1.016483f, 1.084837f};
    for (int i = 0; i < 3; i++) {
        const Vec3 seen = mul(XYZ_to_CIECAT16, sRGB_to_XYZ[i]);
        const Vec3 c = mul(XYZ_to_sRGB, mul(CIECAT16_to_XYZ, {seen.x * day.x / lms.x, seen.y * day.y / lms.y, seen.z * day.z / lms.z}));
        const bool same = !k && !t; // Without the errors of rounding.
        out[i * 4] = same ? i == 0 : c.x, out[i * 4 + 1] = same ? i == 1 : c.y, out[i * 4 + 2] = same ? i == 2 : c.z, out[i * 4 + 3] = 0;
    }
}
// top: how far things that cast a shadow reach toward the sun, from the eye.
// Retain the light-space texel grid while the new receiver slice fits.
// The projection and the depth contents have independent validity checks.
struct SunWindow {
    Matrix vp;
    bx::Vec3 sun{0, 0, 0}, center{0, 0, 0};
    float radius = 0, nearest = 0;
    bool covers(const Camera& cam, bx::Vec3 light, bx::Vec3 middle, float size,
                float highest, float from, float to, float tx, float ty, bool homogeneous) const {
        if (radius != size || light.x != sun.x || light.y != sun.y || light.z != sun.z ||
            highest > nearest || bx::length(bx::sub(middle, center)) > radius / 8)
            return false;
        const auto forward = bx::normalize(bx::sub(vec(cam.target), vec(cam.eye)));
        const auto right = bx::normalize(bx::cross(vec(cam.up), forward));
        const auto up = bx::cross(forward, right);
        // All eight corners must fit, including the cascade cross-fade and
        // the three-texel footprint used by Receivers. Never stretch a texel.
        for (int i = 0; i < 8; ++i) {
            const auto ray = bx::add(forward, bx::add(bx::mul(right, i & 1 ? tx : -tx), bx::mul(up, i & 2 ? ty : -ty)));
            const auto point = bx::add(vec(cam.eye), bx::mul(ray, i & 4 ? to : from));
            const auto clip = bx::mul(point, vp.m);
            if (!(std::max(std::abs(clip.x), std::abs(clip.y)) <= 1 - 6.f / resolution &&
                  clip.z >= (homogeneous ? -1.f : 0.f) && clip.z <= 1.f))
                return false;
        }
        return true;
    }
};
void cascades(const Level& level, const Camera& cam, float aspect, bool homogeneous, float top, Matrix vp[3], float splits[3], SunWindow* windows, float guardX, float guardY) {
    auto sun = bx::normalize(vec(level.sun));
    auto eye = vec(cam.eye);
    auto forward = bx::normalize(bx::sub(vec(cam.target), eye));
    float ty = std::tan(bx::toRad(cam.fov) * .5f), tx = ty * aspect;
    float n = cam.nearPlane, f = std::max(n + 1, std::min(cam.farPlane, level.shadowDistance));
    float from = n;
    for (int i = 0; i < 3; i++) {
        float t = float(i + 1) / 3;
        float to = cam.ortho > 0 ? n + (f - n) * t : .75f * n * std::pow(f / n, t) + .25f * (n + (f - n) * t);
        splits[i] = to;
        // The smallest ball around the slice, so that the map wastes the fewest texels.
        // From Diligent Engine, GetFrustumMinimumBoundingSphere, Apache-2.0, (c) Diligent Graphics LLC. See Docs/Borrowed-code.md.
        // Changed: it takes the slopes of the sides, not the numbers of the projection.
        float ahead, radius;
        if (cam.ortho > 0) // As wide at each distance.
            ahead = (from + to) / 2, radius = std::hypot(cam.ortho / 2, cam.ortho / 2 * aspect, (to - from) / 2);
        else if (const float k2 = tx * tx + ty * ty; k2 > (to - from) / (to + from))
            ahead = to, radius = to * std::sqrt(k2);
        else {
            ahead = .5f * (to + from) * (1 + k2);
            radius = .5f * std::sqrt((to - from) * (to - from) + 2 * (to * to + from * from) * k2 + (to + from) * (to + from) * k2 * k2);
        }
        const auto center = bx::add(eye, bx::mul(forward, ahead));
        radius = std::ceil(radius * 16) / 16; // A stable size keeps the texel grid fixed while turning.
        if (windows && windows[i].covers(cam, sun, center, radius, bx::dot(eye, sun) + top, from, to,
                                         tx * guardX, ty * guardY, homogeneous)) {
            vp[i] = windows[i].vp;
            from = to * .9f;
            continue;
        }
        Matrix lv, lp;
        auto lightUp = std::abs(sun.y) > .99f ? bx::Vec3{1, 0, 0} : bx::Vec3{0, 1, 0};
        // Room for casters between the sun and the slice.
        // From Donut, CascadedShadowMap::SetupForPlanarViewStable (lightSpaceZUp), MIT, (c) NVIDIA Corporation. See Docs/Borrowed-code.md.
        // The near plane sits 10 cm in front of the light. Leave that space
        // and a small rounding margin above the highest caster in a tall scene.
        const float pull = std::max(radius + 60, top - bx::dot(bx::sub(center, eye), sun) + (windows ? .125f : 0.f));
        bx::mtxLookAt(lv.m, bx::add(center, bx::mul(sun, pull)), center, lightUp);
        bx::mtxOrtho(lp.m, -radius, radius, -radius, radius, .1f, pull + radius, 0, homogeneous);
        bx::mtxMul(vp[i].m, lv.m, lp.m);
        float texels = resolution / 2.f; // Snap the projected world origin to a texel.
        float ox = std::round(vp[i].m[12] * texels) / texels - vp[i].m[12];
        float oy = std::round(vp[i].m[13] * texels) / texels - vp[i].m[13];
        lp.m[12] += ox;
        lp.m[13] += oy;
        bx::mtxMul(vp[i].m, lv.m, lp.m);
        if (windows)
            windows[i] = {vp[i], sun, center, radius, bx::dot(center, sun) + pull - .1f};
        from = to * .9f; // The shader goes over into the next slice there.
    }
}
} // namespace
namespace {
struct Kept { // What a picture needs of the one before it. Each eye and each monitor has its own.
    bgfx::TextureHandle past = BGFX_INVALID_HANDLE; // The picture before, for PostSettings::steady.
    uint16_t pastSize[2]{};
    bool pastKept = false;
    std::optional<Matrix> pastVP;
    std::vector<Matrix> pastPoses; // For what moves by itself.
    std::map<std::string, std::vector<float>> pastBones;
    uint32_t turns = 0;
    bgfx::FrameBufferHandle eyeUsed[2]{BGFX_INVALID_HANDLE, BGFX_INVALID_HANDLE}; // What the eye is used to, in this picture and in the one before. See fs_adapt.sc.
    std::optional<std::chrono::steady_clock::time_point> adapted;
    struct FogAir { // The light in the fog, in blocks of the view. See airgrid.sh.
        bgfx::TextureHandle light[2]{BGFX_INVALID_HANDLE, BGFX_INVALID_HANDLE}, sum = BGFX_INVALID_HANDLE; // light: of this picture and of the one before.
        int level = 0;
        float range = 0, intensity = 0, shade = 0;
        bool shadows = false;
        float past[4][4]{}; // How the picture before was seen: u_air[4] to [7].
        bool kept = false;
        uint32_t turns = 0;
        std::vector<Light> lights; // Of the picture before, and its sun.
        Color sunlight{0, 0, 0};
        Vec3 sun{};
    } fogAir;
    void releaseAir() {
        for (auto t : {fogAir.light[0], fogAir.light[1], fogAir.sum})
            if (bgfx::isValid(t))
                bgfx::destroy(t);
        fogAir = {};
    }
    std::vector<std::pair<TextureDesc, bgfx::TextureHandle>> targets; // By graph slot, kept while the slot's size matches.
    std::map<std::vector<uint16_t>, bgfx::FrameBufferHandle> framebuffers;
    void releaseTargets() {
        for (auto& [key, fb] : framebuffers)
            bgfx::destroy(fb);
        framebuffers.clear();
        for (auto& [desc, t] : targets)
            bgfx::destroy(t);
        targets.clear();
    }
    void drop() {
        releaseTargets(), releaseAir();
        for (auto h : eyeUsed)
            if (bgfx::isValid(h))
                bgfx::destroy(h);
        if (bgfx::isValid(past))
            bgfx::destroy(past);
    }
};
} // namespace
static std::string seaImage(size_t picture) { return Lighting::monitorImage + std::string(" sea ") + std::to_string(picture); }
struct Lighting::Data : Kept {
    using Clock = std::chrono::steady_clock;
    static double elapsed(Clock::time_point start) { return std::chrono::duration<double, std::milli>(Clock::now() - start).count(); }
    GeometrySample* sample = nullptr;
    uint64_t skinBytes = 0;
    bgfx::ProgramHandle lit = BGFX_INVALID_HANDLE, depth = BGFX_INVALID_HANDLE;
    bgfx::ProgramHandle prepass = BGFX_INVALID_HANDLE, sky = BGFX_INVALID_HANDLE, ground = BGFX_INVALID_HANDLE, wetGround = BGFX_INVALID_HANDLE, groundMaps = BGFX_INVALID_HANDLE, wetGroundMaps = BGFX_INVALID_HANDLE, falling = BGFX_INVALID_HANDLE;
    // Image-based lighting. envKey names the uploaded environment; envJobKey the one being built.
    bgfx::TextureHandle env = BGFX_INVALID_HANDLE, flatEnv = BGFX_INVALID_HANDLE, stops = BGFX_INVALID_HANDLE; // stops: see Light::stops, a row for each light.
    float sh[9][4]{};
    std::string envKey, envJobKey, wantedEnv;
    std::future<Environment> envJob;
    std::shared_ptr<const Environment> envMade; // For the rooms.
    struct LitRoom { // The light in a RoomLight, by its object.
        Room of{};
        RoomLight light;
        uint64_t state = 0, made = 0; // made: another number for each new light
        std::map<size_t, GroundState> grounds;
        std::chrono::steady_clock::time_point when{};
    };
    std::map<size_t, LitRoom> litRooms;
    std::future<LitRoom> roomJob;
    std::shared_ptr<RoomFiles> roomFiles = std::make_shared<RoomFiles>(); // Only the job uses it.
    bgfx::TextureHandle rooms = BGFX_INVALID_HANDLE; // For each room in the picture its points, with red, green, blue and the walls side by side, and then its mirror.
    std::vector<std::pair<size_t, uint64_t>> roomsIn; // What is in the texture.
    float roomLow[mostRooms + 1][4]{}, roomHigh[mostRooms + 1][4]{}, roomGrid[mostRooms + 1][4]{}, roomSlices = 1;
    std::optional<Vec3> walker; // The eye of the player. Boxes outdoors go along with it, and not with monitors and water. shortcut: also not with the other players of a split screen.
    bool mappedRooms = false;
    uint64_t roomsRead = 0;     // Another number when a file changed.
    uint64_t roomsMade = 0;
    unsigned roomTurn = 0;
    void updateRooms(const Level& level, std::span<const Matrix> poses, const Camera& cam, int renderHeight) {
        const auto now = std::chrono::steady_clock::now();
        if (roomJob.valid() && roomJob.wait_for(std::chrono::seconds(0)) == std::future_status::ready) {
            try {
                auto lit = roomJob.get();
                lit.made = ++roomsMade, lit.when = now;
                litRooms[lit.of.object] = std::move(lit);
            } catch (const std::exception& e) {
                error("assets", "No light in a room: {}", e.what());
            }
        }
        if (!current && !plain)
            walker = cam.eye;
        auto nearRooms = roomsOf(level, poses, cam.eye, walker);
        for(auto& room:nearRooms) {
            room.eye=cam.eye;
            if(cam.ortho>0) room.pixelWidth=cam.ortho/std::max(1,renderHeight);
            else room.pixelSlope=2*std::tan(bx::toRad(cam.fov)*.5f)/std::max(1,renderHeight);
            // Reuse the last camera anchor across small movements. Keep the
            // previous result visible while the normal worker refreshes it.
            if(auto it=litRooms.find(room.object);it!=litRooms.end()) {
                const auto& old=it->second.of;
                if(cam.ortho>0 || length(old.eye-cam.eye)<std::max(1.f,.5f*room.spacing))
                    room.eye=old.eye;
            }
        }
        // Keep only nearby atlases and a short grace period for boundary crossings.
        if (litRooms.size() > 2 * mostRooms)
            std::erase_if(litRooms, [&](const auto& entry) {
                return !entry.second.light.atlas.empty() &&
                       std::ranges::none_of(nearRooms, [&](const Room& r){ return r.object == entry.first; });
            });
        auto same = [](const Room& a, const Room& b) { return length(a.low - b.low) + length(a.high - b.high) < .01f; };
        for (auto& r : nearRooms)
            if (auto it = litRooms.find(r.object); it != litRooms.end() && !same(it->second.of, r) && !(r.outdoors && it->second.of.outdoors)) // That one stays until the next is ready.
                litRooms.erase(it);
        if (jobs && !nearRooms.empty() && !roomJob.valid() && !(envJob.valid() && !envMade)) {
            const Room* next = nullptr;
            for (auto& r : nearRooms)
                if (auto it = litRooms.find(r.object); !next && (it == litRooms.end() || it->second.light.points.empty() || !same(it->second.of, r)))
                    next = &r;
            uint64_t state = 0;
            std::map<size_t, GroundState> grounds;
            auto bakedPath = [&](const Room& r) -> std::string {
                if (r.object == naturalRoom || r.outdoors) return {};
                const auto* c = findComponent(level.objects[r.object], "RoomLight");
                return c && c->file.ends_with(".aqualight") ? c->file : std::string{};
            };
            auto stateOf = [&](const Room& r) -> uint64_t {
                if (auto path = bakedPath(r); !path.empty())
                    return std::hash<std::string>{}(path);
                auto it = litRooms.find(r.object);
                const bool here = it != litRooms.end() && same(it->second.of, r);
                const auto state = roomState(r, level, poses, lights, plantLimit, here ? &it->second.grounds : &grounds);
                if (here)
                    grounds = it->second.grounds;
                return state ^ std::hash<std::string>{}(envKey) ^ roomsRead;
            };
            // Refresh projection changes without waiting for the periodic scene scan.
            if(!next) for(const auto& r:nearRooms) {
                const auto& old=litRooms.at(r.object).of;
                if((old.pixelSlope!=r.pixelSlope || old.pixelWidth!=r.pixelWidth) && bakedPath(r).empty()) {
                    next=&r;
                    break;
                }
            }
            if (next)
                state = stateOf(*next);
            else if (++roomTurn % 8 == 0) { // It looks at all objects, so not in each picture.
                auto& r = nearRooms[roomTurn / 8 % nearRooms.size()];
                auto& known = litRooms.at(r.object);
                if (now - known.when > std::chrono::milliseconds(500) && (state = stateOf(r)) != known.state)
                    next = &r;
            }
            if (next) {
                auto path = bakedPath(*next);
                auto previous = litRooms.find(next->object);
                if (!path.empty() && previous != litRooms.end() && previous->second.state == state && previous->second.light.points.empty())
                    path.clear(); // A failed read gets a live replacement.
                if (!path.empty()) {
                    // A disk read needs no copy of the scene or terrain.
                    roomJob = jobs->run([room = *next, path, state] {
                        try {
                            return LitRoom{room, readSceneLight(path), state};
                        } catch (const std::exception& e) {
                            warn("assets", "Using live lighting for {}: {}", path, e.what());
                            return LitRoom{room, {}, state};
                        }
                    });
                } else {
                    roomJob = jobs->run([room = *next, state, level = level, places = std::vector<Matrix>(poses.begin(), poses.end()), lamps = lights, sky = envMade, files = roomFiles, limit = plantLimit, grounds] {
                        static const Environment plain{{{1, 1, {.237f, .237f, .237f, 1}}}, {{.746f, .746f, .746f}}};
                        return LitRoom{room, lightRoom(room, level, places, lamps, sky ? *sky : plain, *files, limit), state, 0, grounds};
                    });
                }
            }
        }
        std::vector<std::pair<size_t, uint64_t>> wanted;
        for (auto& r : nearRooms)
            if (auto it = litRooms.find(r.object); it != litRooms.end() && !it->second.light.points.empty())
                wanted.push_back({r.object, it->second.made});
        if (wanted == roomsIn)
            return;
        roomsIn = std::move(wanted);
        mappedRooms = false;
        constexpr int w = RoomLight::wide + 2, h = RoomLight::tall;
        std::vector<uint16_t> texels;
        size_t slice = 0;
        auto put = [&](size_t x, size_t y, size_t z, const float* v, size_t count) {
            for (size_t k = 0; k < count; k++)
                texels[((z * h + y) * w + x) * 4 + k] = bx::halfFromFloat(v[k]);
        };
        for (size_t k = 0; k < roomsIn.size(); k++) {
            auto& [room, light, a, b, c, e] = litRooms.at(roomsIn[k].first);
            const size_t nx = size_t(light.size[0]), ny = size_t(light.size[1]), nz = size_t(light.size[2]);
            const float low[]{room.low.x, room.low.y, room.low.z, float(slice)}, high[]{room.high.x, room.high.y, room.high.z, room.object == naturalRoom ? 3.f : room.outdoors ? 2.f : light.mirror.empty() ? 0.f : 1.f}, grid[]{float(nx), float(ny), float(nz), 0};
            std::copy(low, low + 4, roomLow[k]), std::copy(high, high + 4, roomHigh[k]), std::copy(grid, grid + 4, roomGrid[k]);
            const size_t blurs = light.mirror.empty() ? 0 : RoomLight::blurs;
            const size_t pages = light.atlas.size() / (w*h*4);
            texels.resize((slice + nz + blurs + pages) * w * h * 4);
            for (size_t i = 0; i < nx * ny * nz; i++)
                for (size_t color = 0; color < 3; color++)
                    put(i % nx + color * nx, i / nx % ny, slice + i / nx / ny, &light.points[(i * 3 + color) * 4], 4);
            for (size_t i = 0; i < nx * ny * nz; i++)
                for (size_t side = 0; side < 2; side++) {
                    const float* far = &light.walls[(i * 2 + side) * 3];
                    const float v[]{far[0], far[1], far[2], light.sees[i]};
                    put(i % nx + (3 + side) * nx, i / nx % ny, slice + i / nx / ny, v, 4);
                }
            slice += nz;
            if (pages) {
                mappedRooms = true;
                roomGrid[k][3] = pages == 9 ? -float(slice) : float(slice); // Negative selects packed UV charts.
                for (size_t t = 0; t < light.atlas.size(); ++t)
                    texels[slice*w*h*4 + t] = bx::halfFromFloat(light.atlas[t]);
                slice += pages;
            }
            for (size_t blur = 0; blur < blurs; blur++, slice++)
                for (size_t y = 0; y < h; y++)
                    for (size_t x = 0; x < w; x++) // The first and the last column are of the other side.
                        put(x, y, slice, &light.mirror[((blur * h + y) * RoomLight::wide + (x + RoomLight::wide - 1) % RoomLight::wide) * 3], 3);
        }
        if (roomsIn.empty())
            return;
        auto t = bgfx::createTexture3D(w, h, uint16_t(slice), false, bgfx::TextureFormat::RGBA16F, BGFX_SAMPLER_UVW_CLAMP, bgfx::copy(texels.data(), uint32_t(texels.size() * 2)));
        if (!bgfx::isValid(t)) {
            roomsIn.clear();
            return;
        }
        bgfx::destroy(rooms);
        rooms = t, roomSlices = float(slice);
    }
    bool mirrored = false;        // Smooth things show that picture, see PostSettings::mirrors.
    float mirrors = 0;
    uint32_t grains = 0; // Drawn screens, for the grain.
    bgfx::TextureHandle nothingMoves = BGFX_INVALID_HANDLE;
    std::vector<uint64_t> lampDrawn; // What is in each lamp's shadow map, see drawCasters.
    uint64_t uploads = 0, never = 0; // Meshes that came, and a number that is always new.
    Matrix before; // pastVP, while a picture is drawn.
    void flatLighting() {
        // Until an environment arrives: uniform radiance that matches the old constant ambient at ambient 0.4.
        for (auto& c : sh)
            std::fill(c, c + 4, 0.f);
        std::fill(sh[0], sh[0] + 3, .746f);
    }
    bgfx::FrameBufferHandle shadow = BGFX_INVALID_HANDLE; // Atlas of three cascades side by side.
    bgfx::FrameBufferHandle fixedSun = BGFX_INVALID_HANDLE;
    bool layered = false, drawingMoving = false;
    Matrix cascadeVP[3];
    std::array<SunWindow, 3> windows{};
    bool travelling = false;
    Matrix lastView{};
    float splits[3]{};
    // The far shadow map of the sun stays for a second picture, see Lighting::reuseFarSun.
    struct FarSun {
        Matrix vp;
        Receivers slice; // What its casters were found for.
        float margin;    // Meters around that.
        bx::Vec3 sun;
        uint64_t uploads;
        float lowest = -INFINITY; // Below this there is nothing that a shadow can fall on.
    };
    std::optional<FarSun> farDrawn, farNext;
    std::vector<Matrix> farPoses; // Of its things.
    bool reuseFar = false, keepFar = false; // In this picture.
    // Whether the last far map still has all that this view shows of it. A turn soon needs casters that were left out.
    bool farCovers(const Level& level, std::span<const Matrix> poses, const Camera& cam, float aspect) const {
        if (!reuseFar || !farDrawn || farDrawn->uploads != uploads || farPoses.size() != poses.size() || !level.shadows || current || reuseSun || cam.ortho > 0)
            return false;
        if (bx::length(bx::sub(bx::normalize(vec(level.sun)), farDrawn->sun)) > .002f)
            return false;
        const auto ahead = bx::normalize(bx::sub(vec(cam.target), vec(cam.eye))), right = bx::normalize(bx::cross(vec(cam.up), ahead)), up = bx::cross(ahead, right);
        const float tall = std::tan(bx::toRad(cam.fov) / 2);
        for (int i = 0; i < 8; i++) {
            const float away = i & 4 ? splits[2] * .98f : splits[1] * .9f; // From 0.9 on, the shadow goes over into light.
            const auto at = bx::add(vec(cam.eye), bx::mul(bx::add(ahead, bx::add(bx::mul(right, i & 1 ? tall * aspect : -tall * aspect), bx::mul(up, i & 2 ? tall : -tall))), away));
            for (auto& s : farDrawn->slice.slice.side)
                if (s[0] * at.x + s[1] * at.y + s[2] * at.z + s[3] < -farDrawn->margin)
                    return false;
            const auto p = bx::mul(at, farDrawn->vp.m);
            if (std::max(std::abs(p.x), std::abs(p.y)) > 1 - 6.f / resolution)
                return false;
        }
        // A shadow that moves would jump in every second picture. Less than half a texel does not show.
        const auto& vp = farDrawn->vp.m;
        const float half = 1 / (resolution * bx::length({vp[0], vp[4], vp[8]}));
        std::atomic<bool> still = true;
        inParts(poses.size(), [&](size_t from, size_t to) {
            for (size_t i = from; i < to && still; i++) {
                auto& o = level.objects[i];
                const bool shapes = o.cast && (moves(o.model) || worn.contains(i));
                if (!o.visible || !o.cast || (!shapes && !std::memcmp(&poses[i], &farPoses[i], sizeof(Matrix))))
                    continue;
                const auto b = bounds.find(o.model);
                if (b == bounds.end())
                    continue;
                const float *now = poses[i].m, *old = farPoses[i].m, *c = b->second.center, *e = b->second.extent;
                const bx::Vec3 middle{c[0], c[1], c[2]}, at = bx::mul(middle, now);
                float moved = bx::length(bx::sub(at, bx::mul(middle, old)));
                for (int k = 0; k < 3; k++)
                    moved += e[k] * bx::length({now[4 * k] - old[4 * k], now[4 * k + 1] - old[4 * k + 1], now[4 * k + 2] - old[4 * k + 2]});
                const float round = radiusOf(b->second, poses[i]) + moved;
                if ((shapes || moved > half) && farDrawn->slice.reaches(at, round, std::max(0.f, at.y + round - farDrawn->lowest) / std::max(farDrawn->sun.y, .001f)))
                    still = false;
            }
        });
        return still;
    }
    View show = View::Shaded; // Set by show().
    View view = View::Shaded; // Of the frame being rendered. draw() is always shaded.
    bgfx::IndexBufferHandle edges = BGFX_INVALID_HANDLE; // Triangle list to line list, shared by all meshes.
    uint32_t edgeVertices = 0;
    float fog[4]{0, 0, 1, 0}, fogStart = 0, fogLight = 0, fogShade = 0; // Of the frame being rendered. draw() has none.
    bgfx::VertexLayout layout;
    std::map<std::string, bgfx::UniformHandle> uniform;
    // Resolve the lit draw bindings once per renderer. The map still owns the handles.
    struct LitBindings {
        bgfx::UniformHandle s_ao, s_base, s_bend, s_depth, s_emission;
        bgfx::UniformHandle s_env, s_lampList, s_lamps, s_last, s_normal;
        bgfx::UniformHandle s_occlusion, s_panes, s_rooms, s_surface, s_tracks;
        bgfx::UniformHandle s_visible, u_before, u_bend, u_blocks, u_camForward;
        bgfx::UniformHandle u_cascade, u_cascadeVP, u_clouds, u_coast, u_cut;
        bgfx::UniformHandle u_depthProj, u_emissive, u_env, u_eyeRough, u_fog;
        bgfx::UniformHandle u_fogStart, u_graphics, u_lampVP, u_lightColor;
        bgfx::UniformHandle u_lightCone, u_lightCount, u_lightDir, u_lightPos, u_lightSide;
        bgfx::UniformHandle u_maps, u_mirror, u_more;
        bgfx::UniformHandle u_push, u_roomGrid, u_roomHigh, u_roomLow;
        bgfx::UniformHandle u_rooms, u_sea, u_sh, u_shadowInfo, u_sunColor;
        bgfx::UniformHandle u_sunPower, u_sway, u_tintMetal, u_tracks;
    } litBindings{};
    std::map<std::string, bgfx::VertexBufferHandle> models;
    struct Dynamic {
        bgfx::DynamicVertexBufferHandle buffer;
        uint32_t capacity, count;
    };
    struct SkinMesh { // From setSkin.
        bgfx::VertexBufferHandle vertices, weights;
        std::vector<DetailedMesh::Level> levels;
        std::vector<Bounds> reach; // Of the vertices that follow each bone.
        bgfx::TextureHandle shapes = BGFX_INVALID_HANDLE; // See skin.sh. None: it has no shapes.
        std::vector<std::vector<std::pair<uint32_t, Vec3>>> stretch; // For each bone: how far each shape moves its vertices at most.
        std::future<DetailedMesh> simpler; // With fewer triangles, while a job makes it.
        std::shared_ptr<const RigSkin> source; // For that job.
    };
    struct Posed {
        const SkinMesh* skin;
        std::vector<float> bones; // Three rows for each. Then how much of each shape, in fours.
        int level = 0;            // Of the skin, for this picture.
        const DetailedMesh::Level& drawn() const { return skin->levels[level]; }
    };
    std::map<std::string, SkinMesh> skins;
    std::map<std::string, Posed> posed; // Meshes from poseMesh. They come before one with the same key in dynamics.
    bgfx::VertexLayout weightLayout;
    void upload(SkinMesh& to, const RigSkin& skin, const DetailedMesh& mesh) {
        clearTiles();
        std::vector<uint32_t> first(skin.vertices.size() + 1); // Of the moves of each vertex.
        for (auto& shape : skin.shapes)
            for (auto& m : shape)
                first.at(m.vertex + 1)++;
        for (size_t i = 0; i < skin.vertices.size(); i++)
            first[i + 1] += first[i];
        if (!bgfx::isValid(to.shapes) && first.back()) {
            const auto rows = uint16_t((first.back() + 1023) / 1024);
            std::vector<std::array<float, 4>> texels(size_t(rows) * 2048);
            auto next = first;
            for (size_t s = 0; s < skin.shapes.size(); s++)
                for (auto& m : skin.shapes[s]) {
                    const size_t at = size_t(next[m.vertex]++) * 2;
                    texels[at] = {m.pos.x, m.pos.y, m.pos.z, float(s)}, texels[at + 1] = {m.normal.x, m.normal.y, m.normal.z, 0};
                }
            to.shapes = bgfx::createTexture2D(2048, rows, false, 1, bgfx::TextureFormat::RGBA32F, BGFX_SAMPLER_POINT | BGFX_SAMPLER_UVW_CLAMP, bgfx::copy(texels.data(), uint32_t(texels.size() * sizeof(texels[0]))));
        }
        std::vector<float> follow;
        follow.reserve(mesh.vertices.size() * 10);
        for (size_t i = 0; i < mesh.vertices.size(); i++) {
            const size_t from = i < skin.vertices.size() ? i : mesh.from[i - skin.vertices.size()];
            follow.insert(follow.end(), skin.joints[from].begin(), skin.joints[from].end());
            follow.insert(follow.end(), skin.weights[from].begin(), skin.weights[from].end());
            follow.insert(follow.end(), {float(first[from]), float(first[from + 1] - first[from])});
        }
        to.vertices = bgfx::createVertexBuffer(bgfx::copy(mesh.vertices.data(), uint32_t(mesh.vertices.size() * sizeof(LitVertex))), layout);
        skinBytes += mesh.vertices.size() * sizeof(LitVertex) + follow.size() * sizeof(float);
        to.weights = bgfx::createVertexBuffer(bgfx::copy(follow.data(), uint32_t(follow.size() * sizeof(float))), weightLayout);
        to.levels = mesh.levels;
    }
    static void release(const SkinMesh& s, bool all = true) {
        bgfx::destroy(s.vertices), bgfx::destroy(s.weights);
        if (all && bgfx::isValid(s.shapes))
            bgfx::destroy(s.shapes);
    }
    void setBones(const char* bonesName, const char* shapesName, const Posed& p, const std::vector<float>& values) const {
        const size_t bones = p.skin->reach.size() * 12;
        bgfx::setUniform(uniform.at(bonesName), values.data(), uint16_t(bones / 4));
        if (values.size() > bones)
            bgfx::setUniform(uniform.at(shapesName), values.data() + bones, uint16_t((values.size() - bones) / 4));
    }
    bool moves(const std::string& key) const { return posed.contains(key) || dynamics.contains(key); }
    std::map<std::string, Dynamic> dynamics; // Meshes from updateMesh. The others are in models.
    struct Indices {
        bgfx::IndexBufferHandle solid = BGFX_INVALID_HANDLE, lines = BGFX_INVALID_HANDLE;
        bgfx::IndexBufferHandle positions = BGFX_INVALID_HANDLE;
        std::vector<unsigned> order;
        static bgfx::IndexBufferHandle make(const std::vector<unsigned>& indices, size_t points) {
            if (points > UINT16_MAX)
                return bgfx::createIndexBuffer(bgfx::copy(indices.data(), uint32_t(indices.size() * sizeof(unsigned))), BGFX_BUFFER_INDEX32);
            auto* memory = bgfx::alloc(uint32_t(indices.size() * sizeof(uint16_t)));
            auto* out = reinterpret_cast<uint16_t*>(memory->data);
            for (auto i : indices)
                *out++ = uint16_t(i);
            return bgfx::createIndexBuffer(memory);
        }
        ~Indices() {
            if (bgfx::isValid(positions))
                bgfx::destroy(positions);
            if (bgfx::isValid(solid))
                bgfx::destroy(solid);
            if (bgfx::isValid(lines))
                bgfx::destroy(lines);
        }
    };
    struct Shape { // Of a mesh in models.
        std::unique_ptr<Indices> indices;
        std::vector<DetailedMesh::Level> levels;
        float radius; // Around the center of its bounds.
        float uv;     // How much of the texture is on one unit, along a side. Half of the mean, as parts can have less.
        std::vector<DetailedMesh::Box> solid;
        std::vector<std::array<uint32_t, 101>> grassCounts; // Prefix lengths by LOD and density.
    };
    std::map<std::string, Shape> shapes;
    struct Impostor {
        std::string model;
        std::vector<std::string> images;
        bgfx::TextureHandle maps[4]; // Base color and coverage, normal and depth, surface, emission. The last two can be missing: all white.
        bgfx::FrameBufferHandle target;
        bool upper; // See Object::impostorAbove.
    };
    std::map<std::string, Impostor> impostors;
    bgfx::TextureHandle bakeDepth = BGFX_INVALID_HANDLE; // Shared by the targets of all impostors.
    bgfx::VertexBufferHandle quad = BGFX_INVALID_HANDLE;
    bool useHorizon = true, occludeImpostors = true, occlude = true;
    Occlusion occlusion;
    float detail = 1; // Set by detail().
    std::vector<Detail> details; // Of the last frame, for objects with a detail group.
    std::optional<std::pair<size_t, int>> forced;
    float textureDistance = 0;
    GrassSettings grass;
    float grassUniform[4] = {1, 1, 0, 0};
    size_t plantLimit = Terrain::mostPlants;
    // Meshes that differ only in place, tint and roughness are one draw.
    struct ByLook { // Materials that look the same are equal. The numbers come first: they are faster to compare than names.
        bool operator()(const Material* a, const Material* b) const {
            auto all = [](const Material& m) {
                return std::tie(m.metallic, m.emissive.r, m.emissive.g, m.emissive.b, m.normalScale, m.occlusionStrength, m.uneven, m.scatter, m.thin, m.specular, m.coat, m.sheen, m.grain,
                                m.film, m.depth, m.detail, m.sides, m.capture, m.roots, m.moss, m.shades, m.cutout, m.fur, m.soak, m.dial1, m.dial2, m.dial3, m.dial4, m.texture, m.surface, m.normal, m.occlusion, m.emission, m.graph);
            };
            return a != b && all(*a) < all(*b);
        }
    };
    struct Look {
        const std::string* model;
        int level;
        const Impostor* impostor = nullptr;
        const Material* material = nullptr; // Not set for shadows, apart from those with holes.
        bool fading = false; // A mesh that comes or goes.
        bool moving = false; // Keep rigid bodies apart from fixed copies of the same mesh.
        bool operator<(const Look& o) const {
            auto first = [](const Look& l) { return std::tie(*l.model, l.level, l.impostor, l.fading, l.moving); };
            if (material == o.material || first(*this) != first(o))
                return first(*this) < first(o);
            if (!material || !o.material)
                return !material;
            return ByLook{}(material, o.material);
        }
    };
    static bool hasHoles(const Material& m) { return m.cutout > 0 && !m.texture.empty(); }
    // SIMPLE_PLANT in lit.sh still reads base color and normals and uses the full lighting model.
    static bool simplePlant(const Material& m) {
        return m.graph.empty() && !hasHoles(m) && m.fur == 0 && m.surface.empty() && m.occlusion.empty() && m.emission.empty() &&
               m.depth == 0 && m.detail == 0 && m.sides == 0 &&
               m.specular == 1 && m.coat == 0 && m.sheen == 0 && m.grain == 0 && m.film == 0 && m.capture == 0;
    }
    // The shaders of a surface that somebody made, see shading.hpp.
    struct Own {
        std::map<std::string, bgfx::ProgramHandle> programs; // lit, many and skin, and the same with " depth".
        bool changes = false; // It has holes, or its corners move: then depth and shadows need its shaders too.
        std::filesystem::file_time_type times[2]; // Of the graph and of the shaders.
    };
    std::map<std::string, Own> owns;
    std::set<std::string> oldOwns; // See oldSurfaces().
    std::filesystem::path shaderFolder;
    bx::Vec3 watcher{0, 0, 0}; // The eye of this picture.
    static std::array<std::filesystem::file_time_type, 2> ownTimes(const std::string& file) {
        std::error_code ec;
        const auto a = std::filesystem::last_write_time(file, ec), b = std::filesystem::last_write_time(madeSurface(file), ec);
        return {a, b};
    }
    void loadOwn(const std::string& file) {
        auto [it, fresh] = owns.try_emplace(file);
        if (!fresh)
            return;
        auto& own = it->second;
        const auto times = ownTimes(file);
        own.times[0] = times[0], own.times[1] = times[1];
        const std::string api = "dxil";
        try {
            const auto made = MadeSurface::load(file, shaderFolder, api);
            if (!made.now)
                oldOwns.insert(file);
            if (made.shaders.empty())
                return;
            own.changes = made.holes || made.moves;
            auto from = [](const std::string& bytes) {
                auto h = bgfx::createShader(bgfx::copy(bytes.data(), uint32_t(bytes.size())));
                if (!bgfx::isValid(h))
                    throw std::runtime_error("Invalid shader");
                return h;
            };
            for (std::string vertex : {"lit", "many", "skin"})
                for (std::string depth : {"", " depth"}) {
                    auto h = bgfx::createProgram(from(made.moves ? made.shaders.at("vs_" + vertex) : readFile(shaderFolder / api / ("vs_" + vertex + ".bin"))), from(made.shaders.at(depth.empty() ? "fs" : "fs_depth")), true);
                    if (!bgfx::isValid(h))
                        throw std::runtime_error("Shader link failed");
                    own.programs[vertex + depth] = h;
                }
        } catch (const std::exception& e) {
            warn("assets", "The surface {} does not show: {}", file, e.what());
            freeOwn(own);
            oldOwns.insert(file);
        }
    }
    static void freeOwn(Own& own) {
        for (auto& [name, h] : own.programs)
            bgfx::destroy(h);
        own.programs.clear(), own.changes = false;
    }
    const Own* ownOf(const Material& m) const {
        if (m.graph.empty())
            return nullptr;
        auto it = owns.find(m.graph);
        return it == owns.end() || it->second.programs.empty() ? nullptr : &it->second;
    }
    void setOwn(const Material& m, bool depth) const { // depth: also the pictures, which the scene pass sets itself.
        const float v[8]{m.dial1, m.dial2, m.dial3, m.dial4, float(std::fmod(air.seconds, 4096.)), watcher.x, watcher.y, watcher.z};
        bgfx::setUniform(uniform.at("u_own"), v, 2);
        if (!depth)
            return;
        auto picture = [&](uint8_t slot, const char* name, const std::string& key, const char* fallback) {
            auto it = images.find(key);
            bgfx::setTexture(slot, uniform.at(name), it != images.end() ? it->second : images.at(fallback));
        };
        picture(0, "s_base", named(m), ""), picture(2, "s_normal", m.normal.empty() ? "@normal" : m.normal, "@normal"), picture(3, "s_surface", m.surface, "");
        picture(4, "s_occlusion", m.occlusion, ""), picture(5, "s_emission", named(m.emission), "");
    }
    // The material, when a shadow or the depth of the thing is not only that of its triangles.
    const Material* holesOf(const Material& m) const {
        auto* own = ownOf(m);
        return hasHoles(m) || (own && own->changes) ? &m : nullptr;
    }
    void setCut(const Material& m) const { // For the shaders with cut.sh.
        const bool holes = hasHoles(m);
        const float v[4]{holes ? m.cutout : 0, exact && lively ? 1.f : 0.f};
        bgfx::setUniform(litBindings.u_cut, v);
        if (holes)
            bgfx::setTexture(0, litBindings.s_base, cutImage(m));
    }
    // The key of a color picture, see PostSettings::exact. The text is there until the next call on this thread.
    bool exact = false, lively = false; // See PostSettings.
    const std::string& named(const std::string& key, Role role = Role::Color) const {
        thread_local std::string name;
        return exact && !key.empty() && key[0] != '@' ? name = withRole(key, role) : key;
    }
    const std::string& named(const Material& m) const {
        auto& right = named(m.texture, m.cutout > 0 ? (lively ? Role::Leaf : Role::Cut) : Role::Color);
        return !exact || wantedImages.contains(right) ? right : named(m.texture, m.cutout > 0 ? Role::Color : lively ? Role::Leaf : Role::Cut); // Its number changed since the last request.
    }
    bgfx::TextureHandle cutImage(const Material& m) const {
        auto it = images.find(named(m));
        return it != images.end() ? it->second : images.at("");
    }
    struct Choice { // How to draw one object in this frame.
        const std::string* model = nullptr;
        const Shape* shape = nullptr;
        int level = 0;
        const Impostor* flat = nullptr;
        bool none = false;
        float fade = 0; // See fade.sh.
    };
    struct Picked { // While an object changes, it is drawn in two ways. The first one has more pixels, and gives the shadow.
        Choice main, other{.none = true};
        static Picked change(Choice from, Choice to, float left) {
            from.fade = -left, to.fade = left;
            return left > .5f ? Picked{from, to} : Picked{to, from};
        }
    };
    using Batches = std::map<Look, std::vector<Instance>>;
    // --- Plants of large fields: the graphics card tests each one, and picks how to draw it. See pickOnCard and cs_plants.sc.
    static constexpr size_t mostLists = 384, mostPieces = 16, mostPicked = 1'000'000;
    struct List { // The copies of one draw.
        int target; // 0: the view. 1 to 3: the shadow maps of the sun.
        Look look;
        uint32_t room = 0, first = 0; // Copies.
    };
    struct CardJob { // One part of one kind of plant.
        bgfx::VertexBufferHandle roots;
        uint32_t count;
        std::array<float, 272 * 4> numbers{};
    };
    std::vector<List> cardLists;
    std::vector<CardJob> cardJobs;
    size_t cardFrom = 0; // Plants of a field. Below this the processor is as fast. SIZE_MAX: never.
    size_t cardPicks = 0; // Copies that the card looks at.
    bgfx::DynamicIndexBufferHandle cardCounts = BGFX_INVALID_HANDLE;
    bgfx::DynamicVertexBufferHandle cardPicked = BGFX_INVALID_HANDLE;
    bgfx::IndirectBufferHandle cardOrders = BGFX_INVALID_HANDLE;
    uint32_t cardRoom = 0;
    // Compare the data consumed by the GPU. Never keep pointers into a gathered scene,
    // or assume that a reused handle identifies the same allocation.
    struct Inputs {
        std::string bytes;
        void add(const auto& v) {
            static_assert(std::is_trivially_copyable_v<std::remove_cvref_t<decltype(v)>>);
            bytes.append(reinterpret_cast<const char*>(&v), sizeof(v));
        }
        void sequence(const auto& v) {
            add(v.size());
            if (!v.empty())
                bytes.append(reinterpret_cast<const char*>(v.data()), v.size() * sizeof(v[0]));
        }
        bool replace(Inputs& next) {
            const bool hit = !bytes.empty() && bytes == next.bytes;
            bytes.swap(next.bytes);
            next.bytes.clear();
            return hit;
        }
    };
    Inputs previousPlants, previousSun, scratch;
    struct SunTile {
        Matrix projection{};
        Inputs inputs;
        bool tracked = false;
    } tiles[3];
    void clearTiles() {
        for (auto& tile : tiles) tile.tracked = false, tile.inputs.bytes.clear();
    }
    bool reusePlants = false, reuseSun = false, samePlants = false, completeSun = false;
    uint16_t lastWidth = 0, lastHeight = 0;
    void invalidate() {
        clearTiles();
        layered = false;
        windows = {};
        previousPlants.bytes.clear();
        previousSun.bytes.clear();
        scratch.bytes.clear();
        completeSun = samePlants = false;
    }
    void pickPlants(uint16_t view) {
        samePlants = false;
        if (cardJobs.empty())
            return;
        uint32_t all = 0;
        for (auto& l : cardLists)
            l.first = all, all += l.room;
        if (all > cardRoom) {
            invalidate();
            if (bgfx::isValid(cardPicked))
                bgfx::destroy(cardPicked);
            bgfx::VertexLayout five;
            five.begin();
            for (int i = 0; i < 5; i++)
                five.add(bgfx::Attrib::Enum(bgfx::Attrib::TexCoord0 + i), 4, bgfx::AttribType::Float);
            five.end();
            cardRoom = std::bit_ceil(all);
            cardPicked = bgfx::createDynamicVertexBuffer(cardRoom, five, BGFX_BUFFER_COMPUTE_READ_WRITE);
        }
        if (!bgfx::isValid(cardCounts)) {
            cardCounts = bgfx::createDynamicIndexBuffer(mostLists, BGFX_BUFFER_INDEX32 | BGFX_BUFFER_COMPUTE_READ_WRITE);
            cardOrders = bgfx::createIndirectBuffer(mostLists);
        }
        std::vector<float> orders((mostLists + 1) * 4), slots(mostLists * 2);
        orders[1] = float(cardLists.size());
        for (size_t i = 0; i < cardLists.size(); i++) {
            auto& l = cardLists[i];
            const bool flat = l.look.impostor;
            auto& s = shapes.at(*l.look.model);
            orders[4 * i + 4] = flat ? 6.f : float(vertices(*l.look.model, uint8_t(l.look.level)));
            orders[4 * i + 5] = flat || !s.indices ? -1.f : float(s.levels[size_t(l.look.level)].first);
            orders[4 * i + 6] = float(l.room);
            slots[2 * i] = float(l.first), slots[2 * i + 1] = float(l.room);
        }
        if (!current && !plain) {
            const auto start = sample ? Clock::now() : Clock::time_point{};
            auto& key = scratch;
            key.bytes.clear();
            key.add(uploads);
            key.sequence(orders);
            key.sequence(slots);
            key.add(cardJobs.size());
            for (auto& j : cardJobs) {
                key.add(j.roots.idx);
                key.add(j.count);
                key.add(j.numbers);
            }
            for (auto& l : cardLists) {
                key.add(l.target);
                key.sequence(*l.look.model);
                key.add(l.look.level);
                key.add(l.look.fading);
                key.add(l.look.impostor != nullptr);
            }
            samePlants = previousPlants.replace(key);
            if (sample)
                sample->validationMs += elapsed(start);
            if ((reusePlants || (!reuseSun && !reuseFar)) && samePlants) {
                if (sample)
                    sample->reusedPlants = true;
                return;
            }
        } else
            invalidate();
        auto each = [&](bool empty) {
            orders[0] = empty;
            bgfx::setBuffer(0, cardCounts, bgfx::Access::ReadWrite), bgfx::setBuffer(1, cardOrders, bgfx::Access::Write);
            bgfx::setUniform(uniform.at("u_orders"), orders.data(), mostLists + 1);
            bgfx::dispatch(view, extra.at("orders"), uint32_t(cardLists.size() + 63) / 64);
        };
        each(true);
        for (auto& j : cardJobs) {
            bgfx::setBuffer(0, j.roots, bgfx::Access::Read), bgfx::setBuffer(1, cardCounts, bgfx::Access::ReadWrite), bgfx::setBuffer(2, cardPicked, bgfx::Access::Write);
            bgfx::setUniform(uniform.at("u_plants"), j.numbers.data(), uint16_t(j.numbers.size() / 4));
            bgfx::setUniform(uniform.at("u_slots"), slots.data(), mostLists / 2);
            bgfx::dispatch(view, extra.at("plants"), (j.count + 63) / 64);
        }
        each(false);
    }
    // What is drawn into a target: the copies that the processor has, and the lists of the card.
    struct Batch {
        const Look* look;
        const std::vector<Instance>* copies; // Or none, and the list.
        uint32_t list = 0;
    };
    std::vector<Batch> batches(const Batches& all, int target) const {
        std::vector<Batch> out;
        for (auto& [look, copies] : all)
            out.push_back({&look, &copies});
        for (uint32_t i = 0; i < cardLists.size(); i++)
            if (cardLists[i].target == target && cardLists[i].room)
                out.push_back({&cardLists[i].look, nullptr, i});
        // The order decides between parts with the same depth, such as a trunk in its leaves.
        std::stable_sort(out.begin(), out.end(), [](auto& a, auto& b) { return *a.look < *b.look; });
        return out;
    }
    void record(const Batch& b, GeometrySample::Pass& pass, int target, uint32_t count, uint32_t vertices) const {
        if (!b.copies)
            sample->indirect.push_back({b.list, cardLists[b.list].room, vertices / 3, b.look->impostor ? -1 : b.look->level, target});
        else if (!b.look->impostor && size_t(b.look->level) < pass.levels.size())
            pass.levels[b.look->level] += count;
    }
    uint32_t setCopies(const Batch& b) {
        if (b.copies)
            return setInstances(*b.copies);
        bgfx::setInstanceDataBuffer(cardPicked, cardLists[b.list].first, cardLists[b.list].room);
        return cardLists[b.list].room;
    }
    void submit(uint16_t view, bgfx::ProgramHandle with, const Batch& b, uint8_t discard = BGFX_DISCARD_ALL) const {
        b.copies ? bgfx::submit(view, with, 0, discard) : bgfx::submit(view, with, cardOrders, b.list, 1, 0, discard);
    }
    // The frame being rendered: what the camera sees and what casts into each cascade. Without terrain and dynamic meshes.
    Batches seen, casters[3];
    std::multimap<size_t, std::vector<Instance>> spare; // The memory of the last picture's batches, by its size.
    void clear(Batches& all) {
        for (auto& [look, copies] : all) {
            copies.clear();
            const size_t room = copies.capacity(); // Before the move.
            spare.emplace(room, std::move(copies));
        }
        all.clear();
    }
    void room(std::vector<Instance>& copies, size_t size) { // For a new batch, from the last picture when it fits.
        if (auto it = spare.lower_bound(size); it != spare.end())
            copies = std::move(it->second), spare.erase(it);
        copies.reserve(size);
    }
    struct Copy { // Of an object, in a batch.
        uint32_t object;
        float fade;
    };
    using Copies = std::map<Look, std::vector<Copy>>;
    struct Seen {
        size_t object;
        Picked picked;
        const Bounds* box;
    };
    struct Shade {
        size_t object;
        const std::string* model;
        uint8_t level[3];
        uint32_t by;
    };
    struct Wall { // A large solid object in view, for what it hides.
        float size, distance;
        size_t object;
        const std::vector<LitVertex>* mesh; // Or none, and the boxes in it.
        const std::vector<DetailedMesh::Box>* solid = nullptr;
        float smaller = 0; // How much of each box may be missing.
    };
    using Marks = std::vector<std::pair<size_t, const Component*>>;
    // What gather() finds in a part of the objects. Each part has its own, so that threads do not wait for each other.
    struct Part {
        Copies seen, casters[3];
        std::vector<Copies> lampCasters;
        std::vector<Seen> inView;  // Until all walls are known.
        std::vector<Shade> shades; // Casters whose shadow may be behind a wall as well.
        std::vector<Wall> walls;
        std::vector<size_t> others, ownCasters;
        Marks water, decals, mists, glass, panes;
        Stats counted;
        size_t twice = 0, testable = 0;
        float lowest = INFINITY; // Below this there is nothing that a shadow can fall on.
    };
    static constexpr size_t partOf = 512; // Objects, some 0.25 ms. Under some 0.1 ms of work, other threads do not help.
    std::vector<size_t> ownCasters; // Terrain, roads and meshes that move: each on its own.
    // Shadow maps of lights beside the sun, and the view from above that keeps rain out of buildings: squares in one atlas.
    static constexpr int lampSide = 4, lampMaps = lampSide * lampSide;
    int lampSize = 512; // Of one, 1024 with the highest level of GraphicsSettings::lamps.
    static constexpr float lampNear = .1f;
    bgfx::FrameBufferHandle lampShadow = BGFX_INVALID_HANDLE; // Made at the first use.
    std::vector<Matrix> lampVP;
    std::vector<std::pair<bx::Vec3, float>> lampAt; // The place and reach of each map's light.
    std::vector<Batches> lampCasters;
    static constexpr size_t mostLights = 1024, mostShine = 16; // In a picture, and as uniforms: see blockLights.
    int lampFirst[mostLights]{};    // The first map of each light, plus 1. 0: no shadows.
    float lampReach[mostLights]{};  // Meters.
    int roof = -1;          // The map for rain.
    std::vector<size_t> marked; // See Lighting::mark.
    std::vector<bool> shown; // Objects that are visible, with their parents.
    std::vector<std::pair<size_t, const Component*>> water, decals, mists, glass; // Of those, in view. They are drawn over the scene.
    std::span<const std::pair<size_t, const Component*>> glassNow; // The part of `glass` that Mode::Glass draws.
    std::vector<std::pair<size_t, const Component*>> panes; // All glass that the sun shines through, and the map of what it leaves of the light.
    bgfx::FrameBufferHandle paneMap = BGFX_INVALID_HANDLE;   // Made at the first use.
    bool lampPanes = false; // Glass is between a lamp and something.
    bool tinted = false;                                     // It is of this picture.
    bool after = false; // Something is, so particles are too.
    std::vector<size_t> others; // Of those: terrain, changing meshes, and meshes that still load. They are not in seen.
    // Meshes that a component makes: a Road, and the stand-in of a Region.
    struct Laid {
        std::vector<float> of; // What it was made from. For a stand-in: nothing.
        std::vector<std::shared_ptr<const Terrain>> on;
        std::string file;
        std::vector<LitVertex> mesh;
        Bounds bounds{};
        bgfx::VertexBufferHandle buffer = BGFX_INVALID_HANDLE;
        bgfx::TextureHandle colors = BGFX_INVALID_HANDLE; // Of a stand-in.
        std::future<StandIn> job;
        Matrix place; // For this picture.
        struct Chunk { // Of the ground of a Voxels.
            Voxels::Mesh mesh;
            Bounds bounds{};
            bgfx::VertexBufferHandle buffer = BGFX_INVALID_HANDLE;
        };
        std::vector<Chunk> chunks;
        bool shows() const { return bgfx::isValid(buffer) || !chunks.empty(); }
    };
    std::map<size_t, Laid> laid; // By object.
    std::map<size_t, std::shared_ptr<const Voxels>> dug; // From Lighting::voxels.
    static void release(Laid& l) {
        for (auto& c : l.chunks)
            if (bgfx::isValid(c.buffer))
                bgfx::destroy(c.buffer);
        if (bgfx::isValid(l.buffer))
            bgfx::destroy(l.buffer);
        if (bgfx::isValid(l.colors))
            bgfx::destroy(l.colors);
        l = {};
    }
    void upload(Laid& l, std::vector<LitVertex> mesh) {
        if (bgfx::isValid(l.buffer))
            bgfx::destroy(l.buffer);
        l.buffer = BGFX_INVALID_HANDLE, l.mesh = std::move(mesh);
        if (l.mesh.empty())
            return;
        l.bounds = boundsOf(l.mesh);
        uploads++;
        l.buffer = bgfx::createVertexBuffer(bgfx::copy(l.mesh.data(), uint32_t(l.mesh.size() * sizeof(LitVertex))), layout);
        if (!bgfx::isValid(l.buffer))
            throw std::runtime_error("Mesh upload failed");
    }
    void updateVoxels(Laid& l, const Level& level, std::span<const Matrix> poses, size_t i) {
        const auto whole = wholeOf(level, level.objects[i]) ? size_t(level.objects[i].parent) : i;
        const auto part = size_t(std::clamp(Voxels::part(level.objects[i]), 0, Voxels::kinds - 1));
        l.place = Voxels::place(poses[whole]);
        std::shared_ptr<const Voxels> now;
        if (auto it = dug.find(whole); it != dug.end())
            now = it->second;
        else
            try {
                now = Voxels::of(level.objects[whole]);
            } catch (const std::exception&) { // Too many cells: Components and the Inspector say so.
            }
        const size_t count = now ? now->pieces.size() : 0;
        for (size_t k = count; k < l.chunks.size(); k++)
            if (bgfx::isValid(l.chunks[k].buffer))
                bgfx::destroy(l.chunks[k].buffer), uploads++;
        l.chunks.resize(count);
        for (size_t k = 0; k < count; k++) {
            auto& c = l.chunks[k];
            auto& mesh = now->pieces[k][part];
            if (c.mesh == mesh)
                continue;
            if (bgfx::isValid(c.buffer))
                bgfx::destroy(c.buffer);
            c = {.mesh = mesh}, uploads++;
            if (!mesh)
                continue;
            c.bounds = boundsOf(*mesh);
            c.buffer = bgfx::createVertexBuffer(bgfx::copy(mesh->data(), uint32_t(mesh->size() * sizeof(LitVertex))), layout);
            if (!bgfx::isValid(c.buffer))
                throw std::runtime_error("Mesh upload failed");
        }
    }
    void updateHandShape(Laid& l, const Level& level, std::span<const Matrix> poses, size_t i) {
        const auto whole = wholeOf(level, level.objects[i]) ? size_t(level.objects[i].parent) : i;
        auto& o = level.objects[whole];
        auto& c = *findComponent(o, "HandShape");
        Matrix size;
        l.place = poses[whole];
        for (int k = 0; k < 3; k++) { // The place has no size, so that one that moves needs no new mesh.
            size.m[5 * k] = std::max(length(Vec3{l.place.m[4 * k], l.place.m[4 * k + 1], l.place.m[4 * k + 2]}), 1e-6f);
            for (int r = 0; r < 3; r++)
                l.place.m[4 * k + r] /= size.m[5 * k];
        }
        const int part = HandShape::part(level.objects[i]);
        const float tile = valueOf(c, "tile", 1);
        const auto hash = std::hash<std::string>{}(c.text.empty() ? o.model : c.text);
        std::vector<float> of{size.m[0], size.m[5], size.m[10], tile, float(part), float(hash & 0xffffff), float(hash >> 24 & 0xffffff)};
        if (of == l.of)
            return;
        std::vector<LitVertex> mesh;
        try {
            mesh = HandShape::of(o)->mesh(part, size, tile);
        } catch (const std::exception& e) {
            error("scene", "{}: {}", o.name, e.what());
        }
        upload(l, std::move(mesh));
        l.of = std::move(of);
    }
    void updateLaid(const Level& level, std::span<const Matrix> poses, const Camera& cam) {
        std::erase_if(laid, [&](auto& l) {
            if (l.first < level.objects.size() && (l.second.file.empty() ? followsPath(level.objects[l.first]) : farOf(level.objects[l.first])))
                return false;
            release(l.second);
            return true;
        });
        if (level.plane != Plane::None)
            return;
        std::vector<std::vector<Vec3>> points; // Of each road.
        std::vector<size_t> roads;
        for (size_t i = 0; i < level.objects.size(); i++) {
            auto& o = level.objects[i];
            if (o.components.empty())
                continue;
            if (findComponent(o, "Voxels"))
                updateVoxels(laid[i], level, poses, i);
            else if (findComponent(o, "HandShape"))
                updateHandShape(laid[i], level, poses, i);
            else if (followsPath(o))
                roads.push_back(i), points.emplace_back();
            else if (auto* c = farOf(o))
                updateStandIn(laid[i], c->file, poses[i]);
        }
        if (roads.empty())
            return;
        std::vector<std::pair<std::shared_ptr<const Terrain>, Matrix>> fields;
        for (size_t i = 0; i < level.objects.size(); i++) {
            if (auto& t = level.objects[i].terrain)
                fields.emplace_back(t, poses[i]);
            if (auto it = std::ranges::lower_bound(roads, size_t(std::max(0, level.objects[i].parent))); level.objects[i].parent >= 0 && it != roads.end() && *it == size_t(level.objects[i].parent))
                points[size_t(it - roads.begin())].push_back({poses[i].m[12], poses[i].m[13], poses[i].m[14]});
        }
        for (size_t k = 0; k < roads.size(); k++) {
            auto& o = level.objects[roads[k]];
            const auto scale = o.transform.scale;
            std::vector<float> of{scale.x, scale.y, scale.z, float(std::hash<std::string>{}(o.model) & 0xffffff)};
            for (auto& c : o.components)
                if (c.type == "Road" || c.type == "Row" || c.type == "River" || c.type == "Blend" || c.type == "Stairs" || c.type == "Lathe" || c.type == "Building" || c.type == "Rooms") {
                    of.push_back(float(std::hash<std::string>{}(c.text) & 0xffffff));
                    for (auto& [name, value] : c.values)
                        of.push_back(value);
                }
            const bool cut = findComponent(o, "Cut") || findComponent(o, "Blend") || partsOf(o) || findComponent(o, "Stairs") || findComponent(o, "Lathe"), river = findComponent(o, "River");
            if (cut) {
                of.insert(of.end(), poses[roads[k]].m, poses[roads[k]].m + 16);
                if (auto* whole = wholeOf(level, o)) {
                    of.insert(of.end(), poses[size_t(o.parent)].m, poses[size_t(o.parent)].m + 16);
                    for (auto& [name, value] : whole->values)
                        of.push_back(value);
                }
                for (size_t i = roads[k] + 1; i < level.objects.size(); i++)
                    if (level.objects[i].parent == int(roads[k]) && level.objects[i].visible && isHole(level, i))
                        of.insert(of.end(), poses[i].m, poses[i].m + 16), of.push_back(level.objects[i].name.starts_with("Hole")), of.push_back(float(std::hash<std::string>{}(level.objects[i].model) & 0xffffff));
            } else
                for (auto& p : points[k])
                    of.insert(of.end(), {p.x, p.y, p.z});
            std::vector<std::shared_ptr<const Terrain>> on;
            if (!cut && !river)
                for (auto& [t, pose] : fields)
                    on.push_back(t), of.insert(of.end(), pose.m, pose.m + 16);
            auto& l = laid[roads[k]];
            // A little nearer to the eye than it is: the picture is the same, and coarse ground far away does not come through.
            const float near_ = findComponent(o, "Road") ? .006f : 0;
            l.place = pose({cam.eye.x * near_, cam.eye.y * near_, cam.eye.z * near_}, {}, {1 - near_, 1 - near_, 1 - near_});
            if (of == l.of && on == l.on)
                continue;
            upload(l, pathMesh(level, poses, roads[k]));
            l.of = std::move(of), l.on = std::move(on);
        }
    }
    static const Component* farOf(const Object& o) { // Its Region, when a stand-in shows it.
        auto* c = o.components.empty() ? nullptr : findComponent(o, "Region");
        return c && !c->file.empty() && valueOf(*c, "far", 0) > 0 ? c : nullptr;
    }
    std::weak_ptr<StandInParts> standInParts;
    void updateStandIn(Laid& l, const std::string& file, const Matrix& at) {
        l.place = pose({at.m[12], at.m[13], at.m[14]});
        if (l.file != file) {
            if (!jobs) // Nothing asked for files yet.
                return;
            const auto place = l.place;
            release(l);
            l.file = file, l.place = place;
            auto parts = standInParts.lock(); // Goes with the last job that uses it.
            if (!parts)
                standInParts = parts = std::make_shared<StandInParts>();
            l.job = jobs->run([file = std::filesystem::absolute(file).string(), parts] { return standIn(Level::load(file), *parts); });
        }
        if (!l.job.valid() || l.job.wait_for(std::chrono::seconds(0)) != std::future_status::ready)
            return;
        try {
            auto made = l.job.get();
            upload(l, std::move(made.mesh));
            if (!l.mesh.empty())
                l.colors = bgfx::createTexture2D(uint16_t(made.colors.width), uint16_t(made.colors.height), false, 1, bgfx::TextureFormat::RGBA8, BGFX_SAMPLER_POINT | BGFX_SAMPLER_U_CLAMP | BGFX_SAMPLER_V_CLAMP,
                                                 bgfx::copy(made.colors.pixels.data(), uint32_t(made.colors.pixels.size())));
        } catch (const std::exception& e) {
            error("assets", "No stand-in for {}: {}", file, e.what());
        }
    }
    bgfx::VertexBufferHandle waves = BGFX_INVALID_HANDLE; // The points of all water, see vs_water.sc.
    bgfx::IndexBufferHandle waveOrder = BGFX_INVALID_HANDLE;
    static constexpr int waveCells = 128;
    struct Worn { // From meshes().
        bgfx::DynamicVertexBufferHandle buffer = BGFX_INVALID_HANDLE;
        uint32_t capacity = 0, count = 0;
        Bounds bounds{};
    };
    std::map<size_t, Worn> worn; // By object.
    Air air;
    std::vector<Particles> particles;
    struct Moved { // The particles of one Particles::Cloud: where they are and how fast, twice. One is read while the other is written.
        bgfx::TextureHandle state[2][2];
        bgfx::FrameBufferHandle to[2];
        uint16_t rows;
        int now = 0;
        bool fresh = true;
        uint64_t born = 0;
        double clock = 0;
    };
    std::map<uint64_t, Moved> clouds;
    bgfx::VertexBufferHandle cloudCorners = BGFX_INVALID_HANDLE;
    bgfx::IndexBufferHandle cloudOrder = BGFX_INVALID_HANDLE;
    static void release(Moved& m) {
        for (int k : {0, 1}) {
            bgfx::destroy(m.to[k]);
            for (auto t : m.state[k])
                bgfx::destroy(t);
        }
    }
    // One step for each cloud that had time since the last one. depth: of the scene, for solid ones, or an invalid one.
    void moveClouds(uint16_t view, const Camera& cam, const Matrix& look, const Matrix& proj, uint16_t w, uint16_t h, bgfx::TextureHandle depth) {
        for (auto& p : particles) {
            if (!p.cloud)
                continue;
            auto& c = *p.cloud;
            auto it = clouds.find(c.id);
            if (it == clouds.end()) {
                Moved m;
                m.rows = uint16_t((std::min(c.most, Particles::mostInCloud) + 511) / 512);
                for (int k : {0, 1}) {
                    for (auto& t : m.state[k])
                        t = bgfx::createTexture2D(512, m.rows, false, 1, bgfx::TextureFormat::RGBA32F, BGFX_TEXTURE_RT | BGFX_SAMPLER_POINT | BGFX_SAMPLER_UVW_CLAMP);
                    m.to[k] = bgfx::createFrameBuffer(2, m.state[k]);
                    if (!bgfx::isValid(m.to[k]))
                        throw std::runtime_error("No memory for particles on the graphics card");
                }
                it = clouds.emplace(c.id, m).first;
            }
            auto& m = it->second;
            const double gone = c.clock - m.clock;
            if (gone <= 0 && !m.fresh)
                continue;
            const auto most = std::min(c.most, Particles::mostInCloud);
            const auto fresh = std::min<uint64_t>(c.born - m.born, most);
            const float cosine = std::cos(c.cone);
            const auto& at = c.pose.m;
            const Vec3 x = unit(Vec3{at[0], at[1], at[2]}), y = unit(Vec3{at[4], at[5], at[6]}), z = unit(Vec3{at[8], at[9], at[10]});
            const float values[8][4]{
                {float(std::min(gone, .1)), float((c.born - fresh) % most), float(fresh), float(most)},
                {float(std::min<double>(gone, c.life)), c.gravity, c.drag, c.swirl},
                {c.wind.x, c.wind.y, c.wind.z, float(c.born % 4093)},
                {c.life, c.vary, c.speed, cosine},
                {x.x, x.y, x.z, c.radius},
                {y.x, y.y, y.z, c.bounce},
                {z.x, z.y, z.z, c.solid && bgfx::isValid(depth) ? 1.f : 0.f},
                {at[12], at[13], at[14], m.fresh ? 1.f : 0.f}};
            const int next = 1 - m.now;
            bgfx::setViewName(view, "Particles on the card");
            bgfx::setViewFrameBuffer(view, m.to[next]);
            bgfx::setViewRect(view, 0, 0, 512, m.rows);
            bgfx::setViewClear(view, BGFX_CLEAR_NONE);
            bgfx::setViewTransform(view, look.m, proj.m);
            bgfx::setUniform(uniform.at("u_cloud"), values, 8);
            const auto* caps = bgfx::getCaps();
            const float info[]{caps->originBottomLeft ? 1.f : -1.f, caps->homogeneousDepth ? 1.f : 0.f, 1.f / float(w), 1.f / float(h)}, eye[]{cam.eye.x, cam.eye.y, cam.eye.z, 0};
            bgfx::setUniform(uniform.at("u_shadowInfo"), info), bgfx::setUniform(uniform.at("u_eyeRough"), eye);
            bgfx::setTexture(0, uniform.at("s_tex0"), m.state[m.now][0]);
            bgfx::setTexture(1, uniform.at("s_tex1"), m.state[m.now][1]);
            bgfx::setTexture(2, uniform.at("s_visible"), bgfx::isValid(depth) ? depth : images.at(""), BGFX_SAMPLER_POINT | BGFX_SAMPLER_UVW_CLAMP);
            bgfx::setVertexBuffer(0, screen);
            bgfx::setState(BGFX_STATE_WRITE_RGB | BGFX_STATE_WRITE_A);
            bgfx::submit(view++, post.at("cloud"));
            m.now = next, m.fresh = false, m.born = c.born, m.clock = c.clock;
        }
    }
    std::vector<Sprites> sprites;
    std::vector<Light> lamps, lights; // Of the objects for the next picture, and all lights of this one.
    bgfx::VertexBufferHandle drops = BGFX_INVALID_HANDLE;
    static constexpr int mostDrops = 12000;
    bgfx::TextureHandle tracks = BGFX_INVALID_HANDLE; // Air::tracks.
    std::array<uint32_t, Tracks::tiles * Tracks::tiles> tracksSeen{};
    struct Rings {
        bgfx::TextureHandle map;
        uint32_t seen;
        float x, z; // The middle.
    };
    std::map<size_t, Rings> rings; // By the object with the Water, see Air::ripples.
    static constexpr float rainWidth = 24, roofWidth = 40; // Meters around the camera.
    Jobs* jobs = nullptr; // Of the last request.
    std::filesystem::file_time_type envTime{}; // Of the file of the last environment.
    static std::filesystem::file_time_type timeOf(const std::string& file) {
        std::error_code gone;
        return std::filesystem::last_write_time(file, gone);
    }
    // How much the sun shows in the sky, 0 to 1. Clouds of rain hide it, and the moon is too weak.
    float shines(const Level& level) const {
        const bool on = graphics.sky > 1 || (graphics.sky && level.look.natural > 0);
        if (!on || !level.environment.empty() || level.sunlight <= 0 || (air.hour >= 0 && sunHeight(air.hour) <= 0))
            return 0;
        return (1 - std::max(air.rain, air.snow)) * std::clamp((air.hour < 0 ? unit(level.sun).y : sunHeight(air.hour)) * 8, 0.f, 1.f);
    }
    // In steps, because each one is another sky to build, and then other light in the rooms.
    SkySide sideOf(const Level& level) const {
        SkySide s;
        if (level.look.natural <= 0 || !level.environment.empty())
            return s;
        auto step = [](float v, float steps) { return std::round(v * steps) / steps; };
        const Vec3 sun = unit(level.sun);
        s.sun = {step(sun.x, 40), step(sun.y, 40), step(sun.z, 40)};
        s.shines = step(shines(level), 20), s.hazy = graphics.sky > 2, s.clouds = step(cloudy(), 20);
        if (s.clouds > 0)
            s.light = {step(level.sunColor.r * level.sunlight, 10), step(level.sunColor.g * level.sunlight, 10), step(level.sunColor.b * level.sunlight, 10)};
        if (s.shines <= 0)
            s.sun = {0, 1, 0};
        return s;
    }
    static std::string skyKey(const Level& level, const SkySide& s) {
        if (!level.environment.empty())
            return level.turn ? std::format("{} turned {:.2f}", level.environment, level.turn) : level.environment;
        auto c = [](Color k) { return std::format("{:.3f} {:.3f} {:.3f} ", k.r, k.g, k.b); };
        auto key = "@sky " + c(level.zenith) + c(level.horizon) + c(level.ground);
        if (s.shines > 0 || s.clouds > 0)
            key += std::format("{:.3f} {:.3f} {:.3f} {:.2f} {} {:.2f} ", s.sun.x, s.sun.y, s.sun.z, s.shines, s.hazy, s.clouds) + c(s.light);
        return key;
    }
    void startSky(const Level& level) {
        if (!level.environment.empty())
            envTime = timeOf(level.environment);
        failed.erase(wantedEnv);
        envJobKey = wantedEnv;
        envJob = jobs->run([file = level.environment, z = level.zenith, h = level.horizon, g = level.ground, turn = level.turn, side = wantedSide] { return buildEnvironment(file, z, h, g, turn, side); });
        nextSky.reset();
    }
    float held = 60, drawn = 1; // Frames per second to hold, and the part of the width and height that is drawn.
    DrawnSize pace;
    int64_t paced = 0;
    SkySide wantedSide; // Goes with wantedEnv.
    std::optional<Level> nextSky; // Waits for the sky that is being built. Only its environment and colors are set.
    bool builds() const { return envJob.valid() && !(envJobKey.starts_with("@sky") && bgfx::isValid(env)); } // Something to wait for.
    void gatherLights(const Level& level, const Camera& cam) {
        lights.assign(level.lights.begin(), level.lights.begin() + std::min(level.lights.size(), mostLights));
        std::erase_if(lamps, [](auto& l) { return l.intensity <= 0; });
        auto away = [&](const Light& l) { return l.type == Light::Type::Directional ? 0 : length(l.position - cam.eye); };
        std::stable_sort(lamps.begin(), lamps.end(), [&](auto& a, auto& b) { return away(a) < away(b); });
        lights.insert(lights.end(), lamps.begin(), lamps.begin() + std::min(lamps.size(), mostLights - lights.size()));
        lamps.clear();
        if (lights.size() > mostShine)
            std::ranges::stable_partition(lights, [](auto& l) { return l.type == Light::Type::Directional; });
        if (graphics.lamps > 1 || level.plane != Plane::None) // A dark 2D level needs its lamps.
            return;
        std::ranges::stable_sort(lights, {}, away);
        const auto end = std::ranges::find_if(lights, [](auto& l) { return l.type != Light::Type::Directional; }) - lights.begin();
        lights.resize(std::min(lights.size(), size_t(end) + (graphics.lamps ? 32 : 0)));
        for (auto& l : lights)
            l.shadows = false;
    }
    // More lights than fit in the uniforms: the view is cut into 32 x 18 blocks and 24 steps of depth, and each gets the numbers of the
    // lights that reach it. lamps.sh reads them. The texture, 1024 wide: 6 texels for each light, from 6144 on where the list of
    // each block starts and how long it is, two in a texel, then the lists, four numbers in a texel.
    static constexpr int blocksWide = 32, blocksHigh = 18, blocksDeep = 24, listRows = 128, mostInBlock = 64;
    float blocks[4][4]{};
    std::vector<bgfx::TextureHandle> lists; // One for each view of a frame: all changes of a texture come before the first draw.
    size_t listNow = 0;
    int64_t listFrame = 0;
    void blockLights(const Camera& cam, const Matrix& view, float aspect) {
        blocks[3][3] = 0;
        if (lights.size() <= mostShine)
            return;
        ENGINE_PROFILE("Light blocks");
        const bool flat = cam.ortho > 0;
        const float high = flat ? cam.ortho / 2 : std::tan(bx::toRad(cam.fov) / 2), wide = high * aspect;
        struct Ball {
            float x, y, z, reach, power;
            uint16_t light;
        };
        std::vector<Ball> balls;
        const size_t everywhere = size_t(std::ranges::count_if(lights, [](auto& l) { return l.type == Light::Type::Directional; }));
        const float nearest = std::max(cam.nearPlane, .5f);
        float farthest = nearest * 2;
        std::vector<float> reaches(lights.size());
        for (size_t i = everywhere; i < lights.size(); i++) {
            auto& l = lights[i];
            const float power = l.intensity * std::max({l.color.r, l.color.g, l.color.b});
            // Without a range: to where the light is weaker than 0.0025. It ends softly, as with a range.
            reaches[i] = l.range > 0 ? l.range : std::clamp(20 * std::sqrt(power), 1.f, 500.f);
            const auto at = bx::mul(vec(l.position), view.m);
            if (power <= 0 || at.z + reaches[i] < 0)
                continue;
            balls.push_back({at.x, at.y, at.z, reaches[i], power, uint16_t(i)});
            farthest = std::max(farthest, at.z + reaches[i]);
        }
        farthest = std::max(nearest * 2, std::min(farthest, cam.farPlane));
        const float step = std::log2(farthest / nearest) / blocksDeep;
        for (int k = 0; k < 3; k++) {
            blocks[0][k] = view.m[k * 4] / wide, blocks[1][k] = view.m[k * 4 + 1] / high, blocks[2][k] = view.m[k * 4 + 2];
            blocks[3][k] = (&cam.eye.x)[k];
        }
        blocks[0][3] = 1 / step, blocks[1][3] = -std::log2(nearest) / step, blocks[2][3] = flat, blocks[3][3] = float(1 + everywhere);
        constexpr int inSlice = blocksWide * blocksHigh;
        struct Slice {
            std::array<uint16_t, inSlice> count;
            std::vector<uint16_t> list;
        };
        std::vector<Slice> slices(blocksDeep);
        std::for_each(std::execution::par, slices.begin(), slices.end(), [&](Slice& s) {
            const int k = int(&s - slices.data());
            const float from = k ? nearest * std::exp2(step * float(k)) : flat ? -1e6f : 0, to = k + 1 < blocksDeep ? nearest * std::exp2(step * float(k + 1)) : std::max(cam.farPlane, farthest);
            // The box around each column and row, as seen by the eye. A little wider, for things that reach over the edge.
            auto sides = [&](auto& out, int count, float half) {
                for (int i = 0; i < count; i++) {
                    const float low = (2 * float(i) / float(count) - 1) * half * (i ? 1 : 1.05f), top = (2 * float(i + 1) / float(count) - 1) * half * (i + 1 < count ? 1 : 1.05f);
                    out[size_t(i)] = flat ? std::pair{low, top} : std::pair{std::min(low * from, low * to), std::max(top * from, top * to)};
                }
            };
            std::array<std::pair<float, float>, blocksWide> columns;
            std::array<std::pair<float, float>, blocksHigh> rows;
            sides(columns, blocksWide, wide), sides(rows, blocksHigh, high);
            struct Found {
                float weight;
                uint16_t light;
            };
            std::vector<std::vector<Found>> found(inSlice);
            auto away = [](float v, float low, float top) { const float d = std::max({low - v, v - top, 0.f}); return d * d; };
            for (auto& b : balls) {
                const float z = away(b.z, from, to), all = b.reach * b.reach;
                if (z > all)
                    continue;
                for (int y = 0; y < blocksHigh; y++) {
                    const float zy = z + away(b.y, rows[size_t(y)].first, rows[size_t(y)].second);
                    if (zy > all)
                        continue;
                    for (int x = 0; x < blocksWide; x++)
                        if (const float d = zy + away(b.x, columns[size_t(x)].first, columns[size_t(x)].second); d <= all)
                            found[size_t(y * blocksWide + x)].push_back({b.power / std::max(d, .25f), b.light});
                }
            }
            for (size_t i = 0; i < inSlice; i++) {
                auto& in = found[i];
                if (in.size() > mostInBlock) // shortcut: in a place with more than 64 the weakest do not shine there. Raise the loops in the shaders too.
                    std::ranges::nth_element(in, in.begin() + mostInBlock, std::greater{}, &Found::weight), in.resize(mostInBlock);
                s.count[i] = uint16_t(in.size());
                for (auto& f : in)
                    s.list.push_back(f.light);
            }
        });
        constexpr size_t first = 6 * mostLights, start = first + size_t(inSlice) * blocksDeep / 2, room = (1024 * size_t(listRows) - start) * 4;
        size_t all = 0;
        for (auto& s : slices)
            all += s.list.size();
        const size_t texels = start + (std::min(all, room) + 3) / 4;
        const auto tall = uint16_t((texels + 1023) / 1024);
        auto* memory = bgfx::alloc(uint32_t(tall) * 1024 * 16);
        auto* out = reinterpret_cast<float*>(memory->data);
        std::fill(out, out + size_t(tall) * 4096, 0.f);
        for (size_t i = 0; i < lights.size(); i++)
            writeLight(i, reaches[i], out + i * 24, out + i * 24 + 4, out + i * 24 + 8, out + i * 24 + 12, out + i * 24 + 16);
        size_t at = 0, block = first * 2;
        for (auto& s : slices) {
            size_t in = 0;
            for (auto n : s.count) {
                const size_t fits = std::min<size_t>(n, room - at);
                out[block * 2] = float(start * 4 + at), out[block * 2 + 1] = float(fits), block++;
                std::copy_n(s.list.begin() + ptrdiff_t(in), fits, out + start * 4 + at);
                at += fits, in += n;
            }
        }
        if (const auto frame = bgfx::getStats()->cpuTimeBegin; frame != listFrame)
            listFrame = frame, listNow = 0;
        else
            listNow = (listNow + 1) % 64;
        if (listNow >= lists.size())
            lists.push_back(bgfx::createTexture2D(1024, listRows, false, 1, bgfx::TextureFormat::RGBA32F, BGFX_SAMPLER_POINT | BGFX_SAMPLER_UVW_CLAMP));
        bgfx::updateTexture2D(lists[listNow], 0, 0, 0, 0, 1024, tall, memory);
    }
    // As the shaders read it. reach: for a light without a range.
    void writeLight(size_t i, float reach, float* pos, float* dir, float* rgb, float* cone, float* side) const {
        auto& l = lights[i];
        const bool beam = l.beam.size() == Light::beamSteps + 1 && (l.type == Light::Type::Point || l.type == Light::Type::Spot);
        const auto n = l.type == Light::Type::Point && !beam ? bx::Vec3{0, -1, 0} : bx::normalize(vec(l.direction));
        const float values[]{l.position.x, l.position.y, l.position.z, float(int(l.type)), n.x, n.y, n.z, l.range > 0 ? l.range : reach,
                             l.color.r * l.intensity, l.color.g * l.intensity, l.color.b * l.intensity, beam ? l.beam[0] : 0, std::cos(l.inner), std::cos(l.outer), float(lampFirst[i]), lampReach[i]};
        std::copy_n(values, 4, pos), std::copy_n(values + 4, 4, dir), std::copy_n(values + 8, 4, rgb), std::copy_n(values + 12, 4, cone);
        float sides[]{l.wide.x, l.wide.y, l.wide.z, 0, l.high.x, l.high.y, l.high.z, 0};
        if (beam)
            for (int k = 0; k < 8; k++) { // Two steps in each number.
                auto part = [&](int step) { return std::round(std::clamp(l.beam[size_t(step + 1)], 0.f, 1.f) * 4095); };
                sides[k] = part(2 * k) * 4096 + part(2 * k + 1);
            }
        std::copy_n(sides, 8, side);
    }
    void placeLamps(bool on, const Camera& cam, const Matrix& cameraVP, bool homogeneous) {
        lampVP.clear(), lampAt.clear(), lampCasters.clear(), roof = -1;
        std::ranges::fill(lampFirst, 0);
        if (!on)
            return;
        auto add = [&](const Matrix& view, const Matrix& proj) { bx::mtxMul(lampVP.emplace_back().m, view.m, proj.m); };
        if (air.rain > 0 || air.snow > 0 || air.wet > 0 || air.white > 0) {
            Matrix view, proj;
            auto eye = vec(cam.eye);
            roof = 0;
            bx::mtxLookAt(view.m, bx::add(eye, {0, 60, 0}), eye, {0, 0, 1});
            bx::mtxOrtho(proj.m, -roofWidth / 2, roofWidth / 2, -roofWidth / 2, roofWidth / 2, 0, 100, 0, homogeneous);
            add(view, proj), lampAt.push_back({eye, INFINITY});
        }
        std::vector<std::pair<float, size_t>> order;
        for (size_t i = 0; i < lights.size(); i++) {
            auto& l = lights[i];
            if (!l.shadows || l.intensity <= 0 || l.type == Light::Type::Directional)
                continue;
            // Without a range: to where the light is weaker than 0.01.
            lampReach[i] = std::clamp(l.range > 0 ? l.range : 10 * std::sqrt(l.intensity * std::max({l.color.r, l.color.g, l.color.b})), 1.f, 200.f);
            Bounds box{};
            std::fill(box.extent, box.extent + 3, lampReach[i]);
            Matrix place = Transform{l.position}.matrix();
            if (!outside(box, place, cameraVP, homogeneous))
                order.push_back({bx::length(bx::sub(vec(l.position), vec(cam.eye))), i});
        }
        std::sort(order.begin(), order.end());
        for (auto [away, i] : order) {
            auto& l = lights[i];
            const bool point = l.type == Light::Type::Point;
            if (lampVP.size() + (point ? 6 : 1) > lampMaps)
                continue;
            lampFirst[i] = int(lampVP.size()) + 1;
            Matrix view, proj;
            // A little wider than the light, so that the soft edge never reads the neighbor's map.
            float half = point ? std::atan(1 + 6.f / lampSize) : std::min(l.outer + .02f, 1.5f);
            bx::mtxProj(proj.m, bx::toDeg(half * 2), 1, lampNear, lampReach[i], homogeneous);
            const bx::Vec3 ways[] = {{1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1}};
            for (int k = 0; k < (point ? 6 : 1); k++) {
                auto way = point ? ways[k] : bx::normalize(vec(l.direction));
                bx::mtxLookAt(view.m, vec(l.position), bx::add(vec(l.position), way), std::abs(way.y) > .99f ? bx::Vec3{0, 0, 1} : bx::Vec3{0, 1, 0});
                add(view, proj), lampAt.push_back({vec(l.position), lampReach[i]});
            }
        }
        lampCasters.resize(lampVP.size());
    }
    Stats counted; // Of seen.
    size_t twice;  // Objects in two draws, because they change.
    void release(Impostor& i) {
        bgfx::destroy(i.target);
        for (auto t : i.maps)
            if (bgfx::isValid(t))
                bgfx::destroy(t);
    }
    // Drops the impostors that show this mesh or image. The next frame that needs one makes it again.
    void forget(const std::string& key) {
        std::erase_if(impostors, [&](auto& p) {
            if (p.second.model != key && std::find(p.second.images.begin(), p.second.images.end(), key) == p.second.images.end())
                return false;
            release(p.second);
            return true;
        });
        if (!litRooms.empty()) // It can show there. The job that runs keeps the old ones.
            roomFiles = std::make_shared<RoomFiles>(), roomsRead += 0x9e3779b97f4a7c15u;
    }
    void upload(const std::string& key, DetailedMesh mesh) {
        auto& v = mesh.vertices;
        Shape shape{};
        shape.solid = std::move(mesh.solid);
        double space = 0, picture = 0;
        for (uint32_t i = 0; i + 2 < mesh.levels[0].count; i += 3) {
            auto &a = v[i], &b = v[i + 1], &c = v[i + 2];
            space += length(cross(b.pos - a.pos, c.pos - a.pos)), picture += std::abs((b.u - a.u) * (c.v - a.v) - (c.u - a.u) * (b.v - a.v));
        }
        shape.uv = space > 0 ? float(std::sqrt(picture / space) / 2) : 0;
        if (bladeStride(key, std::span(v).first(mesh.levels[0].count))) {
            // Each LOD drops different blades. Order triangles once so the slider changes only the draw range.
            for (auto& l : mesh.levels) {
                auto& counts = shape.grassCounts.emplace_back();
                auto first = v.begin() + l.first;
                auto bucket = [](const LitVertex& p) { return std::clamp(int(p.tangent[2] * 100), 0, 99); };
                for (uint32_t j = 0; j < l.count; j += 3)
                    counts[bucket(first[j]) + 1] += 3;
                for (size_t j = 1; j < counts.size(); ++j)
                    counts[j] += counts[j - 1];
                auto next = counts;
                std::vector<LitVertex> ordered(l.count);
                for (uint32_t j = 0; j < l.count; j += 3) {
                    auto& at = next[bucket(first[j])];
                    std::copy_n(first + j, 3, ordered.begin() + at);
                    at += 3;
                }
                std::copy(ordered.begin(), ordered.end(), first);
            }
        }
        // Preserve triangle order, all vertex attributes and every LOD/density range.
        // Only share bit-identical vertices so seams and blade animation stay intact.
        std::vector<LitVertex> compact;
        if (v.size() >= 384) {
            std::vector<unsigned> order(v.size());
            size_t unique = meshopt_generateVertexRemap(order.data(), nullptr, v.size(), v.data(), v.size(), sizeof(LitVertex));
            if (unique < v.size() * 9 / 10) {
                auto indexed = std::make_unique<Indices>();
                indexed->solid = Indices::make(order, unique);
                if (bgfx::isValid(indexed->solid)) {
                    compact.resize(unique);
                    meshopt_remapVertexBuffer(compact.data(), v.data(), v.size(), sizeof(LitVertex), order.data());
                    // Only position affects rigid depth. Grass also needs its UV and bend data.
                    if (shape.grassCounts.empty()) {
                        std::vector<unsigned> depth(order.size());
                        meshopt_generateShadowIndexBuffer(depth.data(), order.data(), order.size(), compact.data(),
                                                          compact.size(), sizeof(Vec3), sizeof(LitVertex));
                        if (depth != order)
                            indexed->positions = Indices::make(depth, unique);
                    }
                    indexed->order = std::move(order);
                    shape.indices = std::move(indexed);
                }
            }
        }
        auto& upload = compact.empty() ? v : compact;
        uploads++;
        meshBytes[key] = upload.size() * sizeof(LitVertex) + (shape.indices ? shape.indices->order.size() * (upload.size() > UINT16_MAX ? 4 : 2) * (bgfx::isValid(shape.indices->positions) ? 2 : 1) : 0);
        auto h = bgfx::createVertexBuffer(bgfx::copy(upload.data(), uint32_t(upload.size() * sizeof(LitVertex))), layout);
        if (!bgfx::isValid(h))
            throw std::runtime_error("Mesh upload failed: " + key);
        if (auto old = models.find(key); old != models.end())
            bgfx::destroy(old->second);
        models[key] = h;
        v.resize(mesh.levels[0].count); // Picking uses the full mesh.
        auto& box = bounds[key] = boundsOf(v);
        float radius = 0;
        for (auto& p : v)
            radius = std::max(radius, bx::length(bx::sub(vec(p.pos), {box.center[0], box.center[1], box.center[2]})));
        shape.levels = std::move(mesh.levels);
        shape.radius = radius;
        if (!shape.grassCounts.empty()) {
            box.extent[0] += .5f;
            box.extent[1] += .8f;
            box.extent[2] += .5f;
        }
        shapes[key] = std::move(shape);
        triangles[key] = std::move(v);
        forget(key);
    }
    // Fills seen and casters. Returns an object that needs an impostor that does not exist yet.
    std::optional<size_t> gather(const Level& level, std::span<const Matrix> poses, const Camera& cam, uint16_t width, uint16_t height, bool far) {
        ENGINE_PROFILE("Collect draws");
        if (poses.size() != level.objects.size())
            throw std::invalid_argument("Invalid transform count");
        spare.clear();
        clear(seen);
        for (auto& c : casters)
            clear(c);
        for (auto& c : lampCasters)
            clear(c);
        others.clear(), ownCasters.clear(), water.clear(), decals.clear(), mists.clear(), glass.clear(), panes.clear(), tinted = false;
        counted = {}, twice = 0, watcher = vec(cam.eye);
        cardLists.clear(), cardJobs.clear(), cardPicks = 0;
        for (auto& o : level.objects)
            if (!o.material.graph.empty())
                loadOwn(o.material.graph);
        std::atomic<size_t> wanted = SIZE_MAX; // The first one, whichever thread is faster.
        const bool homogeneous = bgfx::getCaps()->homogeneousDepth;
        float top = 0;
        if (level.shadows) {
            // The sun frustum must include off-camera casters too. Only the maximum
            // projected reach is shared between ranges of objects.
            const auto sun = bx::normalize(vec(level.sun));
            std::mutex merge;
            inParts(poses.size(), [&](size_t from, size_t to) {
                float highest = 0;
                for (size_t i = from; i < to; i++) {
                    auto& o = level.objects[i];
                    const auto box = o.visible && o.cast ? bounds.find(o.model) : bounds.end();
                    if (box == bounds.end())
                        continue;
                    float inside = 0, reach = 0; // How far the eye is from its middle, as a part of the box. And from its middle toward the sun.
                    const float *m = poses[i].m, *c = box->second.center, *e = box->second.extent;
                    const auto away = bx::sub(bx::mul(bx::Vec3{c[0], c[1], c[2]}, m), vec(cam.eye));
                    for (int k = 0; k < 3; k++) {
                        const bx::Vec3 axis{m[4 * k], m[4 * k + 1], m[4 * k + 2]};
                        inside = std::max(inside, std::abs(bx::dot(axis, away)) / std::max(bx::dot(axis, axis) * e[k], 1e-6f));
                        reach += std::abs(bx::dot(axis, sun)) * e[k];
                    }
                    if (inside > 1 || o.terrain) // Not the ball of a sky that stands around everything.
                        highest = std::max(highest, bx::dot(away, sun) + reach);
                }
                std::lock_guard lock(merge);
                top = std::max(top, highest);
            });
        }
        const bool anchor = far && level.shadows && !current && !plain && !reuseSun && cam.ortho <= 0 &&
                            std::abs(cam.shift[0]) <= 1.f / width && std::abs(cam.shift[1]) <= 1.f / height;
        if (!anchor) windows = {};
        cascades(level, cam, float(width) / height, homogeneous, std::min(top, 5000.f), cascadeVP, splits,
                 anchor ? windows.data() : nullptr, 1 + 1.f / width, 1 + 1.f / height);
        if (keepFar = far && !layered && farCovers(level, poses, cam, float(width) / height); keepFar)
            cascadeVP[2] = farDrawn->vp, farDrawn.reset(); // The next picture draws it again.
        Matrix view, proj, cameraVP;
        bx::mtxLookAt(view.m, vec(cam.eye), vec(cam.target), vec(cam.up));
        travelling = anchor && tiles[0].tracked && std::memcmp(view.m, lastView.m, sizeof(view.m)) != 0;
        lastView = view;
        lens(proj.m, cam, float(width) / height, homogeneous);
        bx::mtxMul(cameraVP.m, view.m, proj.m);
        gatherLights(level, cam);
        placeLamps(far, cam, cameraVP, homogeneous);
        blockLights(cam, view, float(width) / height);
        if (far)
            updateRooms(level, poses, cam, height);
        // Pixels one meter fills at 1 m. A flat view shows all as large as at its target.
        const float perMeter = cam.ortho > 0 ? height * length(cam.target - cam.eye) / cam.ortho : height / (2 * std::tan(bx::toRad(cam.fov) / 2));
        const Sides camera(cameraVP, homogeneous);
        auto sun = bx::normalize(vec(level.sun));
        // Include all subpixel TAA samples in one conservative receiver frustum.
        // Keep the jittered projection for visibility and color.
        Matrix stable = cameraVP;
        if ((cam.shift[0] || cam.shift[1]) && cam.ortho <= 0 && std::abs(cam.shift[0]) <= 1.f / width && std::abs(cam.shift[1]) <= 1.f / height) {
            Camera centered = cam;
            centered.shift[0] = centered.shift[1] = 0;
            lens(proj.m, centered, float(width) / height, homogeneous);
            proj.m[0] /= 1.f + 1.f / width;
            proj.m[5] /= 1.f + 1.f / height;
            bx::mtxMul(stable.m, view.m, proj.m);
        }
        const Sides receiver(stable, homogeneous);
        Receivers receivers[3] = {{receiver, cam, sun, cam.nearPlane, splits[0], cascadeVP[0]},
                                  {receiver, cam, sun, splits[0] * .9f, splits[1], cascadeVP[1]},
                                  {receiver, cam, sun, splits[1] * .9f, splits[2], cascadeVP[2]}};
        if (!keepFar) {
            const float margin = reuseFar ? splits[2] * .04f : 0;
            farNext.reset();
            if (reuseFar && far && level.shadows)
                farNext = {cascadeVP[2], receivers[2], margin, sun, uploads}, farPoses.assign(poses.begin(), poses.end());
            receivers[2].padding += margin;
        }
        auto coarser = [&](const auto& s, int n, float allowed) { // Error in the mesh's own units.
            while (detail > 0 && n + 1u < s.levels.size() && s.levels[n + 1].error <= allowed)
                n++;
            return n;
        };
        auto pickLevel = [&](const Shape& s, float scale, float distance) {
            return coarser(s, 0, detail * std::max(distance - s.radius * scale, cam.nearPlane) / (perMeter * scale));
        };
        // Pixels that one meter of a thing can fill.
        auto sharpest = [&](float radius, float distance) { return textureDistance > 0 ? 1e9f : perMeter / std::max(distance - radius, cam.nearPlane); };
        measured = true;
        // A shadow cannot show an error under one texel of its cascade, however near the camera is.
        float texel[3];
        for (int c = 0; c < 3; c++)
            texel[c] = 2.f / (resolution * bx::length({cascadeVP[c].m[0], cascadeVP[c].m[4], cascadeVP[c].m[8]}));
        auto pickShadow = [&](const Shape& s, int n, float scale, int c) { return coarser(s, n, texel[c] / scale); };
        std::vector<uint8_t> known(poses.size()); // Not bool: threads would write in the same byte.
        std::vector<const Impostor*> made(poses.size());
        auto pickImpostor = [&](size_t i, const Shape& s, float scale, float distance, bool below, bool wants = false) -> const Impostor* {
            auto& o = level.objects[i];
            if (below || !s.grassCounts.empty() || !far || s.radius <= 0 || !o.material.graph.empty()) // Its pictures would not have the surface.
                return nullptr;
            if (!wants && (!o.impostor || detail <= 0 || 2 * s.radius * scale * perMeter > (1 + fadeBand) * detail * stretch * used * picture * distance))
                return nullptr;
            if (!known[i]) { // Thousands of plants ask for the same object.
                known[i] = 1;
                auto it = impostors.find(impostorKey(o));
                made[i] = it != impostors.end() ? &it->second : nullptr;
            }
            if (made[i])
                return made[i];
            auto& m = o.material;
            auto ready = [&](const std::string& image) { return images.contains(image) || failed.contains(image); };
            auto first = wanted.load();
            if (i < first && ready(named(m)) && ready(m.surface) && ready(m.normal) && ready(m.occlusion) && ready(named(m.emission)))
                while (i < first && !wanted.compare_exchange_weak(first, i)) {}
            return nullptr;
        };
        details.resize(poses.size());
        // What to draw for an object, or for a plant that copies it.
        auto choose = [&](size_t i, const std::string* model, const Shape* shape, float scale, float distance, bool below, Detail* told = nullptr) -> Picked { // below: see fromUnder.
            auto& o = level.objects[i];
            auto high = [&] { return 2 * shape->radius * scale * perMeter / (height * std::max(distance, cam.nearPlane)); };
            if (told)
                told->size = high();
            const bool fixed = forced && forced->first == i;
            if (o.details.empty() || (detail <= 0 && !fixed)) {
                Choice mesh{model, shape, pickLevel(*shape, scale, distance)}, flat = mesh;
                flat.flat = o.details.empty() ? pickImpostor(i, *shape, scale, distance, below) : nullptr;
                const float left = flat.flat ? (high() * height / (detail * stretch * used * picture) - 1) / fadeBand : 0;
                return left > 0 ? Picked::change(mesh, flat, std::min(left, 1.f)) : Picked{flat};
            }
            auto at = [&](int step) {
                Choice c{model, shape};
                auto* s = step ? &o.details[step - 1] : nullptr;
                c.none = s && s->show == DetailStep::Show::Nothing;
                if (s && s->show == DetailStep::Show::Impostor)
                    c.flat = pickImpostor(i, *shape, scale, distance, below, true);
                else if (s && !s->model.empty())
                    if (auto other = shapes.find(s->model); other != shapes.end()) // Until it has loaded: the object's own mesh.
                        c.model = &other->first, c.shape = &other->second;
                c.level = std::max(pickLevel(*c.shape, scale, distance), s ? std::min(s->level, int(c.shape->levels.size()) - 1) : 0);
                return c;
            };
            auto [step, next] = fixed ? DetailPick{std::clamp(forced->second, 0, int(o.details.size()))} : pickDetail(o.details, high() / detail, o.detailBand);
            if (told)
                told->step = step + (next >= .5f);
            auto now = at(step);
            if (next <= 0)
                return {now};
            auto then = at(step + 1);
            const bool same = now.model == then.model && now.level == then.level && now.flat == then.flat && now.none == then.none;
            if (same || next >= 1 || !now.shape->grassCounts.empty() || !then.shape->grassCounts.empty()) // Grass has no soft change.
                return {next < .5f ? now : then};
            return Picked::change(now, then, 1 - next);
        };
        occlusion.begin(width, height, cameraVP, cam.nearPlane);
        for (auto& [i, ground] : grounds) {
            const float scale = largestScale(poses[i]);
            if (!ground.nodes.empty()) { // shortcut: "full detail" is a quarter of a pixel here, as all cells do not fit in the memory of the card.
                pickTiles(ground, poses[i], vec(cam.eye), [&](float away) { return std::max(detail, .25f) * std::max(away, cam.nearPlane) / (perMeter * scale); });
                continue;
            }
            for (auto& p : ground.parts) {
                const auto middle = bx::mul(bx::Vec3{p.bounds.center[0], p.bounds.center[1], p.bounds.center[2]}, poses[i].m);
                p.level = coarser(p, 0, detail * std::max(bx::length(bx::sub(middle, vec(cam.eye))) - radiusOf(p.bounds, poses[i]), cam.nearPlane) / (perMeter * scale));
            }
        }
        const bool hiding = occlude && cam.ortho <= 0 && this->view != View::Wireframe;
        // A test costs as much as some 200 triangles, and all walls as some 200,000. Simple objects are drawn faster than tested.
        constexpr uint32_t worthAll = 3 * 300'000;
        const Sides suns[3] = {{cascadeVP[0], homogeneous}, {cascadeVP[1], homogeneous}, {cascadeVP[2], homogeneous}};
        // Who sees it: bit 0 the camera, 1 to 3 the cascades of the sun, and the lamps from bit 4.
        auto seers = [&](const Object& o, const Bounds& box, const Matrix& pose, bx::Vec3 center, float round) {
            uint32_t out = camera.sees(center, round) && !outside(box, pose, cameraVP, homogeneous); // The sphere is a quick first check.
            for (int c = 0; c < 3 - keepFar && level.shadows && o.cast; c++)
                out |= uint32_t(suns[c].sees(center, round) && receivers[c].reaches(center, round) && !outside(box, pose, cascadeVP[c], homogeneous)) << (1 + c);
            static_assert(lampMaps <= 28);
            for (size_t k = 0; k < lampVP.size() && o.cast; k++)
                out |= uint32_t(bx::length(bx::sub(center, lampAt[k].first)) - round <= lampAt[k].second && !outside(box, pose, lampVP[k], homogeneous)) << (4 + k);
            return out;
        };
        std::vector<bool> visible;
        for (size_t i = 0; i < poses.size(); i++) {
            auto& o = level.objects[i];
            visible.push_back(o.visible && (o.parent < 0 || visible.at(o.parent)));
            // Here, as objects can share a mesh that moves.
            if (auto p = visible.back() && !posed.empty() ? posed.find(o.model) : posed.end(); p != posed.end()) {
                auto& b = bounds.at(o.model);
                const float scale = largestScale(poses[i]), away = bx::length(bx::sub(bx::mul(bx::Vec3{b.center[0], b.center[1], b.center[2]}, poses[i].m), vec(cam.eye)));
                p->second.level = coarser(*p->second.skin, 0, detail * std::max(away - radiusOf(b, poses[i]), cam.nearPlane) / (perMeter * scale));
            }
        }
        TerrainHorizon ridge;
        bool haveRidge = false;
        if (hiding && useHorizon)
            for (auto& [i, ground] : grounds) {
                auto& o = level.objects[i];
                if (!visible[i] || ground.under.empty() || ground.late || o.open != 0 || hasHoles(o.material) || !o.material.graph.empty()) continue;
                float error = 0;
                for (auto& p : ground.parts) error = std::max(error, p.levels[size_t(p.level)].error);
                if (ridge.build(*o.terrain, poses[i], cam, error)) {
                    haveRidge = true;
                    break;
                }
            }
        // Most objects of a large level are plain, and nobody sees them now.
        struct Plain {
            decltype(shapes)::const_iterator shape;
            bx::Vec3 center{0, 0, 0};
            float scale = 0, round = 0;
            uint32_t seers = 0;
            bool plain = false;
        };
        auto file = [](Copies& to, const Look& look, size_t i, float fade = 0) { to[look].push_back({uint32_t(i), fade}); };
        // Writes into nothing that another part uses, apart from `wanted` and the wanted sizes of images.
        auto find = [&](size_t i, Part& part) {
            auto& o = level.objects[i];
            const bool here = visible[i];
            Plain known;
            if (o.terrain || worn.contains(i) || laid.contains(i) || moves(o.model)) {
                if (here && o.cast) // It is not in a batch, see drawCasters.
                    part.ownCasters.push_back(i);
            } else if (auto s = o.components.empty() ? shapes.find(o.model) : shapes.end(); s != shapes.end()) {
                if (!here)
                    return;
                auto& box = bounds.at(o.model);
                known = {s, bx::mul(bx::Vec3{box.center[0], box.center[1], box.center[2]}, poses[i].m), largestScale(poses[i]), radiusOf(box, poses[i]), 0, true};
                known.seers = seers(o, box, poses[i], known.center, known.round);
                if (haveRidge && (known.seers & 1) && o.details.empty() && !o.impostor && o.material.graph.empty() &&
                    !o.material.fur && s->second.grassCounts.empty() && !posed.contains(o.model) &&
                    ridge.hides(known.center.x, known.center.y, known.center.z, known.round))
                    known.seers &= ~1u; // Keep all light and shadow passes.
            }
            if (known.plain && !known.seers && o.details.empty() && !o.impostor) {
                auto& shape = known.shape->second;
                const float distance = bx::length(bx::sub(known.center, vec(cam.eye)));
                want(o.material, sharpest(shape.radius * known.scale, distance) * known.scale, shape.uv); // The camera can turn fast.
                details[i].size = 2 * shape.radius * known.scale * perMeter / (height * std::max(distance, cam.nearPlane));
                part.counted.queued++, part.counted.culled++;
                part.lowest = std::min(part.lowest, bottomOf(bounds.at(o.model), poses[i]));
                return;
            }
            if (here && !o.terrain)
                if (auto b = bounds.find(o.model); known.plain || b != bounds.end())
                    part.lowest = std::min(part.lowest, known.plain ? bottomOf(b->second, poses[i]) : bx::mul(bx::Vec3{b->second.center[0], b->second.center[1], b->second.center[2]}, poses[i].m).y - radiusOf(b->second, poses[i]));
            auto s = known.plain ? known.shape : shapes.find(o.model);
            const bool lies = here && !o.components.empty() && far && cam.ortho <= 0; // Else its box shows.
            auto *pool = lies ? findComponent(o, "Water") : nullptr, *mark = lies ? findComponent(o, "Decal") : nullptr;
            if (pool || mark) {
                const float tall = pool ? valueOf(*pool, "height", .25f) / std::max(1e-3f, largestScale(poses[i])) : 0;
                if (!outside({{0, 0, 0}, {.5f, .5f + tall, .5f}}, poses[i], cameraVP, homogeneous))
                    (pool ? part.water : part.decals).emplace_back(i, pool ? pool : mark);
                want(o.material, 1, 0);
                return;
            }
            if (here && far && cam.ortho <= 0 && isHole(level, i))
                return;
            if (auto* river = lies ? findComponent(o, "River") : nullptr) {
                if (auto l = laid.find(i); l != laid.end() && bgfx::isValid(l->second.buffer) && !outside(l->second.bounds, l->second.place, cameraVP, homogeneous))
                    part.water.emplace_back(i, river);
                want(o.material, 1, 0);
                return;
            }
            if (lies && onlyPlace(o)) {
                if (auto* mist = findComponent(o, "Mist"); mist && !outside({{0, 0, 0}, {.5f, .5f, .5f}}, poses[i], cameraVP, homogeneous))
                    part.mists.emplace_back(i, mist);
                return;
            }
            if (!known.plain && worn.contains(i)) {
                if (here)
                    part.others.push_back(i), want(o.material, 1, 0);
                return;
            }
            if (auto l = known.plain ? laid.end() : laid.find(i); here && l != laid.end() && l->second.shows()) {
                auto* region = l->second.file.empty() ? nullptr : farOf(o);
                if (!region || (valueOf(*region, "loaded", 0) == 0 && length(flat(Vec3{poses[i].m[12], 0, poses[i].m[14]} - cam.eye)) < valueOf(*region, "far", 0))) {
                    part.others.push_back(i);
                    if (!region) {
                        want(o.material, 1, 0);
                        return;
                    }
                }
            }
            if (here && !o.model.empty() && (o.terrain || s == shapes.end()) && (part.others.empty() || part.others.back() != i))
                part.others.push_back(i);
            if (!here || o.terrain || s == shapes.end() || findPicture(o)) {
                if (here && !o.terrain)
                    want(o.material, 1, 0);
                if (here && o.terrain) { // How high the camera is above it, and half of that, as a slope can be nearer.
                    auto& t = *o.terrain;
                    Matrix inverse;
                    bx::mtxInverse(inverse.m, poses[i].m);
                    const float scale = largestScale(poses[i]), edge = t.size / 2;
                    auto eye = bx::mul(vec(cam.eye), inverse.m);
                    const float x = std::clamp(eye.x, -edge, edge), z = std::clamp(eye.z, -edge, edge);
                    const float away = bx::length({eye.x - x, eye.y - t.height(x, z), eye.z - z}) * scale;
                    for (auto& l : t.layers)
                        want(named(l.texture), sharpest(0, away / 2) * scale, 1 / l.tile);
                }
                return;
            }
            if (auto* pane = lies && (this->view == View::Shaded || this->view == View::Clay) ? findComponent(o, "Glass") : nullptr) { // Light goes through it, so it casts no shadow, only color.
                want(o.material, 1, 0);
                if (o.cast)
                    part.panes.emplace_back(i, pane);
                if (!outside(bounds.at(o.model), poses[i], cameraVP, homogeneous))
                    part.glass.emplace_back(i, pane);
                return;
            }
            auto& box = bounds.at(o.model);
            const float scale = known.plain ? known.scale : largestScale(poses[i]);
            const auto center = known.plain ? known.center : bx::mul(bx::Vec3{box.center[0], box.center[1], box.center[2]}, poses[i].m);
            float distance = bx::length(bx::sub(center, vec(cam.eye)));
            const auto picked = choose(i, &s->first, &s->second, scale, distance, o.impostorAbove && fromUnder(poses[i].m, center, vec(cam.eye)), &details[i]);
            auto& pick = picked.main;
            if ((pick.none && picked.other.none) || (!pick.shape->grassCounts.empty() && !grass.density))
                return;
            // Also behind the camera, which can turn fast.
            for (auto& c : {pick, picked.other})
                if (!c.none && !c.flat)
                    want(o.material, sharpest(c.shape->radius * scale, distance) * scale, c.shape->uv);
            part.counted.queued++;
            const float round = known.plain ? known.round : radiusOf(box, poses[i]);
            const uint32_t by = known.plain ? known.seers : seers(o, box, poses[i], center, round);
            const bool blades = !pick.shape->grassCounts.empty(); // They move out of their box.
            if (!(by & 1))
                part.counted.culled++;
            else {
                auto cost = [](const Choice& c) { return c.none ? 0 : c.flat ? 6 : c.shape->levels[c.level].count; };
                const auto count = cost(pick) + cost(picked.other);
                // Mid-sized rigid meshes can pay for a box query in dense scenes.
                // Keep the higher threshold for changing geometry and for shadows.
                const bool rigid = !pick.flat && picked.other.none && o.details.empty() &&
                                   o.material.graph.empty() && o.material.fur <= 0;
                const bool test = hiding && !blades && (count >= worth || (count >= 3 * 256 && rigid));
                part.testable += test ? count : 0;
                auto view = picked;
                if (o.open != 0)
                    view.other = {.none = true}, view.main.none |= o.open >= 1, view.main.fade = o.open > 0 ? o.open - 1 : view.main.flat ? 0 : 2;
                // Once the grid exists, even a small hidden rigid part can save a
                // separate material draw. Keep the existing grid construction budget.
                const bool smallRigid = hiding && rigid && !blades && o.open == 0 && !pick.none &&
                                        o.material.roots == 0 && o.material.shades == 0;
                part.inView.push_back({i, view, (test || smallRigid) ? &box : nullptr});
                // A wall is drawn with all its triangles, and with few. Or it has boxes in it.
                const float size = 2 * round * perMeter / (height * std::max(distance - round, cam.nearPlane));
                if (hiding && size > .3f && o.open == 0 && !blades && !pick.flat && picked.other.none && o.details.empty() && !hasHoles(o.material) && o.material.graph.empty()) {
                    if (auto mesh = triangles.find(o.model); !pick.level && mesh != triangles.end() && mesh->second.size() <= 3 * 256)
                        part.walls.push_back({size, distance, i, &mesh->second});
                    else if (!pick.shape->solid.empty()) // The simpler mesh can be that much smaller.
                        part.walls.push_back({size, distance, i, nullptr, &pick.shape->solid, 2 * pick.shape->levels[size_t(pick.level)].error});
                }
            }
            if (pick.none)
                return;
            uint8_t steps[3]{};
            uint32_t drawnBy = 0;
            for (int c = 0; c < 3; c++)
                if (by >> (1 + c) & 1)
                    steps[c] = uint8_t(pickShadow(*pick.shape, pick.level, scale, c)), drawnBy += pick.shape->levels[steps[c]].count;
            const bool wait = hiding && !blades && drawnBy >= worth;
            if (wait)
                part.shades.push_back({i, pick.model, {steps[0], steps[1], steps[2]}, by}), part.testable += drawnBy;
            for (int c = 0; c < 3 && !wait; c++)
                if (by >> (1 + c) & 1)
                    file(part.casters[c], {pick.model, steps[c], nullptr, holesOf(o.material), false, o.body == Body::Dynamic}, i);
            for (size_t k = 0; k < lampVP.size(); k++)
                if (by >> (4 + k) & 1)
                    file(part.lampCasters[k], {pick.model, pick.level, nullptr, holesOf(o.material)}, i);
        };
        std::vector<Part> parts((poses.size() + partOf - 1) / partOf);
        eachAtOnce(parts.size(), [&](size_t k) {
            parts[k].lampCasters.resize(lampVP.size());
            for (size_t i = k * partOf; i < std::min(poses.size(), (k + 1) * partOf); i++)
                find(i, parts[k]);
        });
        float lowest = INFINITY;
        size_t testable = 0;
        std::vector<Wall> walls;
        for (auto& p : parts) {
            auto join = [](auto& all, auto& some) { all.insert(all.end(), some.begin(), some.end()); };
            join(others, p.others), join(ownCasters, p.ownCasters), join(water, p.water), join(decals, p.decals), join(mists, p.mists), join(glass, p.glass), join(panes, p.panes), join(walls, p.walls);
            lowest = std::min(lowest, p.lowest), testable += p.testable;
        }
        for (auto& [i, ground] : grounds)
            if (visible[i])
                testable += ground.roots.size() * 3 * 100; // Plants are tested by the square.
        if (hiding)
            for (size_t i : others) {
                auto count = [&](const Bounds& b, uint32_t vertices) { testable += vertices >= worth && !outside(b, poses[i], cameraVP, homogeneous) ? vertices : 0; };
                if (level.objects[i].terrain)
                    for (auto& p : grounds.at(i).parts)
                        count(p.bounds, p.levels[size_t(p.level)].count);
                else if (!worn.contains(i) && loaded(level.objects[i].model))
                    count(bounds.at(level.objects[i].model), vertices(level.objects[i].model, 0));
            }
        if (hiding && testable >= worthAll) {
            std::vector<std::pair<size_t, const std::vector<LitVertex>*>> seenGrounds;
            for (auto& [i, ground] : grounds)
                if (visible[i])
                    seenGrounds.emplace_back(i, &ground.under);
            std::vector<std::vector<uint32_t>> found(seenGrounds.size());
            eachAtOnce(found.size(), [&](size_t k) {
                auto& [i, under] = seenGrounds[k];
                found[k] = hidingGround(*level.objects[i].terrain, *under, poses[i], cam, cameraVP);
            });
            for (size_t k = 0; k < found.size(); k++)
                for (auto at : found[k])
                    occlusion.add({&(*seenGrounds[k].second)[at], 3}, poses[seenGrounds[k].first]);
            placeWalls(level, poses, walls);
        }
        for (auto& [i, ground] : grounds)
            if (visible[i])
                for (auto& p : ground.parts)
                    lowest = std::min(lowest, bottomOf(p.bounds, poses[i]));
        for (size_t i : others)
            if (!level.objects[i].terrain) {
                auto reach = [&](const Bounds& b, const Matrix& m) { lowest = std::min(lowest, bx::mul(bx::Vec3{b.center[0], b.center[1], b.center[2]}, m.m).y - radiusOf(b, m)); };
                if (auto w = worn.find(i); w != worn.end())
                    reach(w->second.bounds, poses[i]);
                else if (auto l = laid.find(i); l != laid.end()) {
                    reach(l->second.bounds, l->second.place);
                    for (auto& c : l->second.chunks)
                        reach(c.bounds, l->second.place);
                } else if (!bounds.contains(level.objects[i].model))
                    lowest = -INFINITY; // It still loads.
            }
        if (farNext && std::isfinite(lowest))
            farNext->lowest = lowest;
        // The coverage grid is complete, and only read from here.
        eachAtOnce(parts.size(), [&](size_t k) {
            auto& p = parts[k];
            for (auto& s : p.inView)
                if (s.box && !occlusion.empty() && hides(*s.box, poses[s.object]))
                    p.counted.culled++, p.counted.hidden++;
                else {
                    for (auto& c : {s.picked.main, s.picked.other})
                        if (!c.none)
                            file(p.seen, lookOf(c, level.objects[s.object].material), s.object, c.fade);
                    p.twice += !s.picked.main.none && !s.picked.other.none;
                }
        });
        // The order of the objects stays, as it decides between surfaces with the same depth.
        struct Fill {
            std::vector<Instance>* to;
            size_t at;
            const std::vector<Copy>* from;
            bool view;
        };
        std::vector<Fill> fills;
        size_t copied = 0;
        auto join = [&](Batches& all, auto some, bool view) {
            std::map<Look, size_t> sizes;
            for (auto& p : parts)
                for (auto& [look, copies] : some(p))
                    sizes[look] += copies.size();
            for (auto& [look, size] : sizes)
                room(all[look], size);
            for (auto& p : parts)
                for (auto& [look, copies] : some(p)) {
                    auto& to = all.at(look);
                    fills.push_back({&to, to.size(), &copies, view});
                    to.resize(to.size() + copies.size()), copied += copies.size();
                }
        };
        join(seen, [](Part& p) -> auto& { return p.seen; }, true);
        for (size_t c = 0; c < 3; c++)
            join(casters[c], [c](Part& p) -> auto& { return p.casters[c]; }, false);
        for (size_t k = 0; k < lampCasters.size(); k++)
            join(lampCasters[k], [k](Part& p) -> auto& { return p.lampCasters[k]; }, false);
        auto fill = [&](size_t k) {
            auto& f = fills[k];
            auto* to = f.to->data() + f.at;
            for (auto& c : *f.from) {
                auto& o = level.objects[c.object];
                auto& p = poses[c.object].m;
                *to = instance(p, o.material);
                if (f.view)
                    to->matrix[3] = c.fade;
                if (f.view && o.material.roots > 0) { // Plants have their foot here already.
                    auto& b = bounds.at(o.model);
                    to->matrix[11] = p[1] * b.center[0] + p[5] * b.center[1] + p[9] * b.center[2] + p[13] - std::abs(p[1]) * b.extent[0] - std::abs(p[5]) * b.extent[1] - std::abs(p[9]) * b.extent[2];
                }
                to++;
            }
        };
        if (copied > partOf)
            eachAtOnce(fills.size(), fill);
        else
            for (size_t k = 0; k < fills.size(); k++)
                fill(k);
        for (auto& p : parts) {
            counted.queued += p.counted.queued, counted.culled += p.counted.culled, counted.hidden += p.counted.hidden, twice += p.twice;
            for (auto& s : p.shades) {
                auto& o = level.objects[s.object];
                auto& box = bounds.at(*s.model);
                const auto center = bx::mul(bx::Vec3{box.center[0], box.center[1], box.center[2]}, poses[s.object].m);
                const bool gone = shadowHidden(center, radiusOf(box, poses[s.object]), sun, lowest, receivers[s.by & 8 ? 2 : s.by & 4 ? 1 : 0].padding);
                counted.shadows += gone;
                for (int c = 0; c < 3 && !gone; c++)
                    if (s.by >> (1 + c) & 1)
                        casters[c][{s.model, s.level[c], nullptr, holesOf(o.material), false, o.body == Body::Dynamic}].push_back(instance(poses[s.object].m, o.material));
            }
        }
        shown = visible;
        PlantKinds plants;
        for (size_t i = 0; i < poses.size() && !grounds.empty(); i++)
            plants.parents.push_back(level.objects[i].visible ? level.objects[i].parent : -1);
        stepBend(cam.eye);
        for (auto& [i, ground] : grounds)
            for (auto* some : {&ground, visible[i] ? growCover(level, poses, i, cam.eye) : nullptr})
                if (some && visible[i] && !some->roots.empty())
                    gatherPlants(level, poses, plants, i, *some, lowest, vec(cam.eye), receiver, suns, receivers, choose, pickShadow, sharpest, {perMeter, float(height), cam.nearPlane, texel[0], texel[1], texel[2]}, far);
        return wanted < SIZE_MAX ? std::optional(wanted.load()) : std::nullopt;
    }
    static Look lookOf(const Choice& c, const Material& m) { return {c.model, c.level, c.flat, &m, !c.flat && c.fade != 0 && m.graph.empty()}; }
    void queue(const Choice& c, const Material& m, Instance one) {
        one.matrix[3] = c.fade;
        if (c.none)
            return;
        seen[lookOf(c, m)].push_back(one);
    }
    static constexpr uint32_t worth = 3 * 500; // Vertices for general mesh, terrain and shadow queries.
    bool hides(const Bounds& b, const Matrix& pose) const { return occlusion.hides({b.center[0], b.center[1], b.center[2]}, {b.extent[0], b.extent[1], b.extent[2]}, pose); }
    static bool holds(const Bounds& b, const Matrix& pose, bx::Vec3 at) {
        Matrix inverse;
        bx::mtxInverse(inverse.m, pose.m);
        const auto p = bx::mul(at, inverse.m);
        return std::abs(p.x - b.center[0]) <= b.extent[0] && std::abs(p.y - b.center[1]) <= b.extent[1] && std::abs(p.z - b.center[2]) <= b.extent[2];
    }
    // Whether nobody sees a thing's shadow from the sun: all of the way that it falls is behind walls.
    bool shadowHidden(bx::Vec3 center, float radius, bx::Vec3 sun, float lowest, float blur) const {
        if (occlusion.empty() || sun.y < .05f || !std::isfinite(lowest))
            return false;
        const float r = radius + blur, way = std::max(0.f, center.y + r - lowest) / sun.y;
        const int parts = int(way / (2 * r)) + 1;
        if (parts > 32)
            return false;
        for (int k = 0; k < parts; k++) { // Each part from corner to corner, so that a slope does not count as a large box.
            const auto a = bx::sub(center, bx::mul(sun, way * float(k) / float(parts))), b = bx::sub(center, bx::mul(sun, way * float(k + 1) / float(parts)));
            Vec3 points[16];
            for (int i = 0; i < 16; i++) {
                auto& at = i & 8 ? a : b;
                points[i] = {at.x + (i & 1 ? r : -r), at.y + (i & 2 ? r : -r), at.z + (i & 4 ? r : -r)};
            }
            if (!occlusion.hides(points))
                return false;
        }
        return true;
    }
    // Which triangles of a ground can hide something, by their first corner.
    static std::vector<uint32_t> hidingGround(const Terrain& t, const std::vector<LitVertex>& under, const Matrix& pose, const Camera& cam, const Matrix& cameraVP) {
        std::vector<uint32_t> found;
        Matrix inverse;
        bx::mtxInverse(inverse.m, pose.m);
        auto eye = bx::mul(vec(cam.eye), inverse.m);
        // From the side or from below, the eye can look between the field and the mesh under it. So can the near plane.
        const float clear = 4 * cam.nearPlane * largestScale(inverse);
        const float half = t.size / 2, out = std::max(std::abs(eye.x), std::abs(eye.z)) - half;
        if (std::abs(out) < clear || (out < 0 && eye.y <= t.height(eye.x, eye.z) + clear))
            return found;
        // From beside the field, only what one sees through a place over its edge is behind it.
        auto overEdge = [&](const LitVertex* v) {
            for (int axis : {0, 2}) {
                const float at = (&eye.x)[axis];
                if (std::abs(at) <= half)
                    continue;
                const float edge = std::copysign(half, at);
                float least = INFINITY, from = INFINITY, to = -INFINITY;
                for (int k = 0; k < 3; k++) {
                    const Vec3 p = v[k].pos;
                    const float s = (edge - at) / ((&p.x)[axis] - at), along = (&eye.x)[2 - axis] + ((&p.x)[2 - axis] - (&eye.x)[2 - axis]) * s;
                    least = std::min(least, eye.y + (p.y - eye.y) * s), from = std::min(from, along), to = std::max(to, along);
                }
                if (to < -half || from > half)
                    continue; // It comes in over the other edge.
                const float cell = t.size / float(t.cells);
                for (int i = std::max(0, int((from + half) / cell)); i <= std::min(t.cells, int((to + half) / cell) + 1); i++) {
                    const float along = float(i) * cell - half;
                    if (least <= (axis ? t.height(along, edge) : t.height(edge, along)) + 1e-3f)
                        return false;
                }
            }
            return true;
        };
        Matrix toPicture;
        bx::mtxMul(toPicture.m, pose.m, cameraVP.m);
        auto unseen = [&](const LitVertex* v) { // All of it is past one edge of the picture. Most of a large ground is.
            bool left = true, right = true, below = true, above = true;
            for (int k = 0; k < 3; k++) {
                auto& p = v[k].pos;
                auto* m = toPicture.m;
                const float x = p.x * m[0] + p.y * m[4] + p.z * m[8] + m[12], y = p.x * m[1] + p.y * m[5] + p.z * m[9] + m[13], w = (p.x * m[3] + p.y * m[7] + p.z * m[11] + m[15]) * 1.001f;
                left &= x < -w, right &= x > w, below &= y < -w, above &= y > w;
            }
            return left || right || below || above;
        };
        for (size_t i = 0; i < under.size(); i += 3) { // Without the slopes that face away: the others are in front of them.
            if (unseen(&under[i]))
                continue;
            auto &a = under[i].pos, &b = under[i + 1].pos, &c = under[i + 2].pos;
            if (dot(cross(b - a, c - a), Vec3{eye.x, eye.y, eye.z} - a) > 0 && (out < 0 || overEdge(&under[i])))
                found.push_back(uint32_t(i));
        }
        return found;
    }
    void placeWalls(const Level& level, std::span<const Matrix> poses, std::vector<Wall>& walls) {
        ENGINE_PROFILE("Occlusion");
        std::sort(walls.begin(), walls.end(), [](auto& a, auto& b) { return a.size > b.size; });
        walls.resize(std::min<size_t>(walls.size(), 32));
        std::sort(walls.begin(), walls.end(), [](auto& a, auto& b) { return a.distance < b.distance; });
        for (auto& w : walls)
            if (!hides(bounds.at(level.objects[w.object].model), poses[w.object])) {
                if (w.mesh)
                    occlusion.add(*w.mesh, poses[w.object]);
                else if (!holds(bounds.at(level.objects[w.object].model), poses[w.object], watcher)) // In a hollow thing, one sees what is in it.
                    for (auto& box : *w.solid)
                        addBox(occlusion, box, w.smaller, poses[w.object]);
            }
    }
    struct Lens {
        float perMeter, height, nearest, texel[3]; // texel: of the shadow maps of the sun, in meters.
    };
    struct PlantPart { // An object that is copied, seen from the root of the plant.
        size_t object;
        const std::string* model;
        const Shape* shape;
        Matrix matrix;
        const Material* material; // One for all parts that look the same, so that a Look only compares the address.
        bx::Vec3 center{0, 0, 0};
        float scale, radius;
        // The draws of the last plant. Most plants near each other use the same.
        Look look{};
        std::vector<Instance>* seen = nullptr;
        int casting[3]{-1, -1, -1};
        const std::string* castModel[3]{};
        std::vector<Instance>* casts[3]{};
    };
    struct PlantSquare { // One that somebody sees.
        size_t index;
        float away, radius; // From the eye to its middle, and around it.
        bool inView, inSun[3];
        std::vector<size_t> lamps;
    };
    // The distances at which choose() can change what it says for a part of scale 1. All else counts by distance / scale.
    std::vector<float> changes(const Object& o, const Shape& shape, const Lens& lens) const {
        std::vector<float> out;
        if (detail <= 0)
            return out;
        const float wide = 2 * shape.radius * lens.perMeter;
        auto levels = [&](const Shape& s) {
            for (auto& l : s.levels)
                out.push_back(l.error * lens.perMeter / detail + s.radius);
        };
        levels(shape);
        for (float much : {1.f, 1 + fadeBand / 2, 1 + fadeBand}) // Halfway, Picked::change swaps the two.
            out.push_back(wide / (much * detail * stretch * used * picture));
        float low = 0;
        for (auto& s : o.details) { // As pickDetail.
            const float high = std::min(low > 0 ? low : INFINITY, s.below * (1 + o.detailBand));
            low = s.below * (1 - o.detailBand);
            for (float size : {high, (high + low) / 2, low})
                if (size > 0)
                    out.push_back(wide / (lens.height * size * detail));
            if (auto other = shapes.find(s.model); other != shapes.end())
                levels(other->second);
        }
        return out;
    }
    // Gives all plants of a field to the card. False, with nothing changed: it is too much for the tables, and the processor does it.
    bool pickOnCard(const Level& level, const Matrix& pose, auto& ground, const std::vector<std::vector<PlantPart>>& parts, const std::vector<float>& reach,
                    const std::vector<PlantSquare>& squares, bx::Vec3 eye, const Sides& camera, const Sides (&suns)[3], const Receivers (&receivers)[3], auto& choose, const Lens& lens) {
        auto& kinds = ground.shown->kinds;
        const float least_ = ground.byRules ? leastReach : 1;
        auto newLists = cardLists;
        const size_t jobs = cardJobs.size(); // These grow in place, as a copy of them for each field takes longer than the rest.
        auto tooMuch = [&] { cardJobs.erase(cardJobs.begin() + ptrdiff_t(jobs), cardJobs.end()); return false; };
        size_t picks = 0;
        auto listOf = [&](int target, const Look& look) {
            const auto at = size_t(std::ranges::find_if(newLists, [&](auto& l) { return l.target == target && !(l.look < look) && !(look < l.look); }) - newLists.begin());
            if (at == newLists.size())
                newLists.push_back({target, look});
            return at;
        };
        CardJob base{ground.card, uint32_t(ground.roots.size())};
        auto set = [](CardJob& j, size_t row, float x, float y = 0, float z = 0, float w = 0) { j.numbers[4 * row] = x, j.numbers[4 * row + 1] = y, j.numbers[4 * row + 2] = z, j.numbers[4 * row + 3] = w; };
        auto sides = [&](size_t row, const Sides& s) {
            for (size_t i = 0; i < 6; i++)
                set(base, row + i, s.side[i][0], s.side[i][1], s.side[i][2], s.side[i][3]);
        };
        set(base, 1, eye.x, eye.y, eye.z, lens.nearest);
        for (size_t i = 0; i < 4; i++)
            set(base, 2 + i, pose.m[4 * i], pose.m[4 * i + 1], pose.m[4 * i + 2]);
        const auto sun = bx::normalize(vec(level.sun));
        set(base, 14, sun.x, sun.y, sun.z, under);
        sides(18, camera);
        for (size_t c = 0; c < 3; c++)
            set(base, 15 + c, lens.texel[c], receivers[c].padding), sides(24 + 6 * c, suns[c]), sides(42 + 6 * c, receivers[c].slice);
        for (auto& s : squares) // Four bits for each, and four of them in a number.
            base.numbers[240 + s.index / 4] += float((int(s.inView) | s.inSun[0] << 1 | s.inSun[1] << 2 | s.inSun[2] << 3) << (s.index % 4 * 4));
        for (size_t k = 0; k < kinds.size(); k++) {
            auto& kind = kinds[k];
            for (auto& p : parts[k]) {
                auto& o = level.objects[p.object];
                // Pictures from above need a second job for the plants that are seen from below. It only gets the squares that can have such.
                const auto* m = p.matrix.m;
                const bool upright = m[5] > 0 && !m[1] && !m[4] && !m[6] && !m[9];
                const float slim = upright ? std::max(std::hypot(m[0], m[2]), std::hypot(m[8], m[10])) / m[5] : 0;
                auto lower = [&](const PlantSquare& s) {
                    const auto to = bx::sub(bx::mul(ground.squares[s.index].center, pose.m), eye);
                    return !upright || (to.y + s.radius) * slim > under * std::max(std::hypot(to.x, to.z) - s.radius, 0.f);
                };
                const bool halves = o.impostorAbove && (o.impostor || !o.details.empty());
                for (int part : halves ? std::vector{1, -1} : std::vector{0}) {
                    // How far the plants of each square are, counted for scale 1.
                    struct Span {
                        float from, to, smallest, largest;
                        const PlantSquare* square = nullptr;
                        uint32_t count = 0;
                    };
                    std::vector<Span> spans;
                    spans.reserve(squares.size());
                    Span whole{INFINITY, 0, 0, 0};
                    for (auto& s : squares) {
                        const float least = s.away - s.radius, most = s.away + s.radius;
                        const auto count = ground.squares[s.index].kinds[k];
                        if (!count || least > kind.distance || (part < 0 && !lower(s)))
                            continue;
                        const float largest = p.scale * ground.sizes[k].second, smallest = p.scale * ground.sizes[k].first * std::clamp((kind.distance * least_ - most) / (kind.distance * least_ * .15f), 0.f, 1.f), r = p.shape->radius;
                        spans.push_back({(std::max(least - r * largest, lens.nearest) / largest + r) * .999f, smallest > 0 ? (std::max(most, lens.nearest) / smallest + r) * 1.001f : 1e30f, smallest * .999f, largest * 1.001f, &s, count});
                        whole.from = std::min(whole.from, spans.back().from), whole.to = std::max(whole.to, spans.back().to);
                    }
                    if (whole.from >= whole.to)
                        continue;
                    auto edges = changes(o, *p.shape, lens);
                    std::erase_if(edges, [&](float e) { return !(e > whole.from && e < whole.to); });
                    edges.push_back(whole.from), edges.push_back(whole.to), std::ranges::sort(edges);
                    CardJob job = base;
                    size_t pieces = 0;
                    std::optional<std::array<Choice, 2>> before;
                    for (size_t e = 0; e + 1 < edges.size(); e++) {
                        const float from = edges[e], to = edges[e + 1];
                        if (!(to > from * 1.000001f))
                            continue;
                        // A soft change goes with the size on the screen, so with 1 / distance. Two places in the piece give its line.
                        const float one = 1 / (.75f / from + .25f / to), two = 1 / (.25f / from + .75f / to);
                        const Picked a = choose(p.object, p.model, p.shape, 1.f, one, part < 0), b = choose(p.object, p.model, p.shape, 1.f, two, part < 0);
                        auto line = [&](const Choice& x, const Choice& y) {
                            const float slope = (x.fade - y.fade) / (1 / one - 1 / two);
                            return std::pair{x.fade - slope / one, slope};
                        };
                        auto same = [](const Choice& x, const Choice& y) { return x.none == y.none && (x.none || (x.model == y.model && x.level == y.level && x.flat == y.flat && x.fade == 0 && y.fade == 0)); };
                        if (before && same((*before)[0], a.main) && same((*before)[1], a.other)) {
                            job.numbers[4 * (96 + 11 * (pieces - 1)) + 1] = to;
                        } else {
                            if (pieces == mostPieces)
                                return tooMuch();
                            const size_t row = 96 + 11 * pieces++;
                            const auto [mainAt, mainBy] = line(a.main, b.main);
                            const auto [otherAt, otherBy] = line(a.other, b.other);
                            set(job, row, from, to, a.main.none ? 0.f : float(a.main.shape->levels.size()), float(a.main.level));
                            set(job, row + 1, mainAt, mainBy, -1, -1), set(job, row + 2, otherAt, otherBy);
                            for (size_t i = 0; i < 8; i++)
                                job.numbers[4 * (row + 3) + i] = !a.main.none && i < a.main.shape->levels.size() ? a.main.shape->levels[i].error : 1e30f;
                            std::fill_n(&job.numbers[4 * (row + 5)], 24, -1.f);
                        }
                        before = {a.main, a.other};
                        const size_t row = 96 + 11 * (pieces - 1);
                        for (auto& span : spans) {
                            if (span.from >= to || span.to <= from)
                                continue;
                            auto add = [&](int target, const Look& look, float& list) {
                                if (list < 0)
                                    list = float(listOf(target, look));
                                newLists[size_t(list)].room += span.count;
                            };
                            if (span.square->inView) {
                                if (!a.main.none)
                                    add(0, lookOf(a.main, *p.material), job.numbers[4 * (row + 1) + 2]);
                                if (!a.other.none)
                                    add(0, lookOf(a.other, *p.material), job.numbers[4 * (row + 1) + 3]);
                            }
                            for (int c = 0; c < 3 && o.cast && !a.main.none; c++) {
                                if (!span.square->inSun[c])
                                    continue;
                                auto& all = a.main.shape->levels;
                                for (int m = a.main.level; m < int(all.size()); m++) // Those that pickShadow can give for one of the sizes.
                                    if ((m == a.main.level || all[size_t(m)].error * span.smallest <= lens.texel[c]) && (m + 1 == int(all.size()) || all[size_t(m) + 1].error * span.largest > lens.texel[c]))
                                        add(1 + c, {a.main.model, m, nullptr, holesOf(*p.material)}, job.numbers[4 * (row + 5 + 2 * size_t(c)) + size_t(m)]);
                            }
                        }
                    }
                    if (!pieces)
                        continue;
                    job.numbers[4 * 96] = 0, job.numbers[4 * (96 + 11 * (pieces - 1)) + 1] = 1e30f; // Rounding must not lose one at the ends.
                    set(job, 0, float(ground.roots.size()), float(k), float(plantLimit), float(pieces));
                    set(job, 6, kind.distance, kind.sway, reach[k], bending()), set(job, 7, p.center.x, p.center.y, p.center.z, p.scale), set(job, 8, p.radius, o.material.roughness, p.shape->radius, float(part));
                    for (size_t i = 0; i < 4; i++)
                        set(job, 9 + i, p.matrix.m[4 * i], p.matrix.m[4 * i + 1], p.matrix.m[4 * i + 2]);
                    set(job, 13, o.material.color.r, o.material.color.g, o.material.color.b);
                    cardJobs.push_back(std::move(job));
                    for (auto& s : squares)
                        picks += part < 0 ? 0 : ground.squares[s.index].kinds[k];
                }
            }
        }
        size_t room = 0;
        for (auto& l : newLists)
            room += l.room;
        if (newLists.size() > mostLists || room > mostPicked)
            return tooMuch();
        cardLists = std::move(newLists), cardPicks += picks;
        return true;
    }
    // The parts of the plants of this picture. The grounds of a large level share them.
    struct PlantKinds {
        struct Kind {
            std::vector<PlantPart> parts;
            float reach = 0;
        };
        std::vector<int> parents; // Of what shows.
        std::vector<uint8_t> inside;
        std::set<const Material*, ByLook> materials;
        std::map<size_t, Kind> kinds; // By the first object.
    };
    void gatherPlants(const Level& level, std::span<const Matrix> poses, PlantKinds& plants, size_t terrain, auto& ground, float lowest, bx::Vec3 eye, const Sides& camera,
                      const Sides (&suns)[3], const Receivers (&receivers)[3], auto& choose, auto& pickShadow, auto& sharpest, const Lens& lens, bool far) {
        using Part = PlantPart;
        auto& kinds = level.objects[terrain].terrain->kinds;
        std::vector<std::vector<Part>> parts(kinds.size());
        std::vector<float> reach(kinds.size());
        float farthest = 0, widest = 0;
        for (size_t k = 0; k < kinds.size(); k++) {
            if ((kinds[k].density > 0) != ground.byRules)
                continue;
            auto root = size_t(kinds[k].object);
            auto [known, fresh] = plants.kinds.try_emplace(root);
            for (size_t i = root; fresh && i < poses.size(); i++) {
                auto& inside = plants.inside;
                inside.resize(poses.size());
                inside[i] = i == root || (plants.parents[i] >= int(root) && inside[size_t(plants.parents[i])]); // A hidden root still has plants.
                if (!inside[i])
                    continue;
                auto& o = level.objects[i];
                auto s = !o.terrain ? shapes.find(o.model) : shapes.end();
                if (s == shapes.end())
                    continue;
                Part p{i, &s->first, &s->second, poses[i], *plants.materials.insert(&o.material).first};
                for (int c = 0; c < 3; c++)
                    p.matrix.m[12 + c] -= poses[root].m[12 + c];
                auto& c = bounds.at(o.model).center;
                p.center = bx::mul(bx::Vec3{c[0], c[1], c[2]}, p.matrix.m);
                p.scale = largestScale(p.matrix), p.radius = p.scale * s->second.radius;
                known->second.reach = std::max(known->second.reach, (bx::length(p.center) + p.radius));
                known->second.parts.push_back(std::move(p));
            }
            parts[k] = known->second.parts, reach[k] = known->second.reach;
            farthest = std::max(farthest, kinds[k].distance);
            widest = std::max(widest, reach[k] * kinds[k].largest);
        }
        const size_t firstLamp = roof >= 0; // Rain falls through plants.
        std::vector<Sides> lampSides;
        for (size_t l = firstLamp; l < lampVP.size(); l++)
            lampSides.emplace_back(lampVP[l], bgfx::getCaps()->homogeneousDepth);
        auto lit = [&](size_t l, bx::Vec3 center, float radius) {
            return bx::length(bx::sub(center, lampAt[l].first)) - radius <= lampAt[l].second && lampSides[l - firstLamp].sees(center, radius);
        };
        auto& pose = poses[terrain];
        const float spread = largestScale(pose);
        float nearest = INFINITY;
        for (auto& square : ground.squares)
            nearest = std::min(nearest, bx::length(bx::sub(bx::mul(square.center, pose.m), eye)) - square.radius * spread);
        for (size_t k = 0; k < kinds.size(); k++)
            for (auto& p : parts[k])
                if (nearest - reach[k] * kinds[k].largest < kinds[k].distance)
                    want(level.objects[p.object].material, sharpest(reach[k] * kinds[k].largest, nearest) * p.scale * kinds[k].largest, p.shape->uv);
        std::vector<PlantSquare> sights;
        for (auto& square : ground.squares) {
            auto middle = bx::mul(square.center, pose.m);
            float radius = square.radius * spread + widest;
            if (bx::length(bx::sub(middle, eye)) - radius > farthest)
                continue;
            const Matrix still = Transform{}.matrix();
            const bool inView = camera.sees(middle, radius) && !occlusion.hides({middle.x, middle.y, middle.z}, {radius, radius, radius}, still);
            bool inSun[3]{}, casts = false;
            for (int c = 0; c < 3 - keepFar; c++)
                casts |= inSun[c] = level.shadows && suns[c].sees(middle, radius);
            if (casts && !inView && shadowHidden(middle, radius, bx::normalize(vec(level.sun)), lowest, receivers[2].padding))
                casts = inSun[0] = inSun[1] = inSun[2] = false;
            std::vector<size_t> lampsNear;
            for (size_t l = firstLamp; l < lampVP.size(); l++)
                if (lit(l, middle, radius))
                    lampsNear.push_back(l);
            if (inView || casts || !lampsNear.empty())
                sights.push_back({size_t(&square - ground.squares.data()), bx::length(bx::sub(middle, eye)), radius, inView, {inSun[0], inSun[1], inSun[2]}, std::move(lampsNear)});
        }
        const auto startPick = sample ? Clock::now() : Clock::time_point{};
        const bool onCard = far && ground.roots.size() >= cardFrom && bgfx::isValid(ground.toCard(uploads)) && pickOnCard(level, pose, ground, parts, reach, sights, eye, camera, suns, receivers, choose, lens);
        if (sample)
            sample->pickMs += elapsed(startPick);
        for (auto& [index, away_, radius_, seen_, inSun, lampsNear] : sights) {
            if (onCard && lampsNear.empty())
                continue;
            auto& square = ground.squares[index];
            const bool inView = seen_ && !onCard, casts = !onCard && (inSun[0] || inSun[1] || inSun[2]);
            for (uint32_t i = square.first; i < square.first + square.count; i++) {
                auto& r = ground.roots[i];
                if (r.index >= plantLimit)
                    continue;
                auto& kind = kinds[r.kind];
                auto at = bx::mul(vec(r.at), pose.m);
                float away = bx::length(bx::sub(at, eye)), size = r.size * std::min(1.f, (kind.distance * r.reach - away) / (kind.distance * r.reach * .15f));
                if (size <= 0)
                    continue;
                const float c = std::cos(r.turn) * size, s = std::sin(r.turn) * size;
                auto place = [&](float x, float y, float z) { return bx::Vec3{x * c - z * s, y * size, z * c + x * s}; };
                const float shade = ground.shadeOf(r);
                for (auto& p : parts[r.kind]) {
                    auto center = bx::add(place(p.center.x, p.center.y, p.center.z), at);
                    const float wide = p.radius * size + kind.sway * reach[r.kind] * size * bending();
                    const bool shown = inView && camera.sees(center, wide);
                    auto& o = level.objects[p.object];
                    bool sun[3]{}, any = false;
                    for (int n = 0; n < 3 && casts && o.cast; n++)
                        any |= sun[n] = inSun[n] && suns[n].sees(center, wide) && receivers[n].reaches(center, wide);
                    for (size_t l : lampsNear)
                        any |= o.cast && lit(l, center, wide);
                    counted.queued += inView, counted.culled += inView && !shown;
                    if (!shown && !any)
                        continue;
                    float distance = bx::length(bx::sub(center, eye));
                    float matrix[16];
                    for (int k = 0; k < 4; k++) {
                        auto v = place(p.matrix.m[4 * k], p.matrix.m[4 * k + 1], p.matrix.m[4 * k + 2]);
                        matrix[4 * k] = v.x, matrix[4 * k + 1] = v.y, matrix[4 * k + 2] = v.z, matrix[4 * k + 3] = k == 3;
                    }
                    const auto picked = choose(p.object, p.model, p.shape, p.scale * size, distance, o.impostorAbove && fromUnder(matrix, center, eye));
                    auto& pick = picked.main;
                    if (pick.none && picked.other.none)
                        continue;
                    matrix[12] += at.x, matrix[13] += at.y, matrix[14] += at.z;
                    matrix[7] = kind.sway > 0 ? kind.sway / (reach[r.kind] * size) : 0, matrix[11] = at.y; // See sway.sh.
                    auto drawn = instance(matrix, o.material, shade);
                    if (shown) {
                        queue(picked.other, *p.material, drawn);
                        twice += !pick.none && !picked.other.none;
                    }
                    if (pick.none)
                        continue;
                    if (shown) {
                        const Look look = lookOf(pick, *p.material);
                        if (!p.seen || look.fading != p.look.fading || look.level != p.look.level || look.impostor != p.look.impostor || look.model != p.look.model)
                            p.look = look, p.seen = &seen[look];
                        p.seen->push_back(drawn), p.seen->back().matrix[3] = pick.fade;
                    }
                    for (size_t l : lampsNear)
                        if (o.cast && lit(l, center, wide))
                            lampCasters[l][{pick.model, pick.level, nullptr, holesOf(*p.material)}].push_back(drawn);
                    for (int k = 0; k < 3; k++) {
                        if (!sun[k])
                            continue;
                        if (int m = pickShadow(*pick.shape, pick.level, p.scale * size, k); p.casting[k] != m || p.castModel[k] != pick.model)
                            p.casting[k] = m, p.castModel[k] = pick.model, p.casts[k] = &casters[k][{pick.model, m, nullptr, holesOf(*p.material)}];
                        p.casts[k]->push_back(drawn);
                    }
                }
            }
        }
    }
    float pushes[8][4]{}; // See Lighting::push.
    float swing() const { return air.breeze > 0 ? .3f + .12f * air.breeze : 1; } // Times as far as with no weather.
    float bending() const { return swing() + .0063f * air.breeze * air.breeze; }  // With the lean, for what the camera can see.
    std::vector<std::array<float, 4>> feet; // All of them, for the plants that get up slowly.
    BendField trodden;
    double troddenAt = 0;
    bgfx::TextureHandle bendMap = BGFX_INVALID_HANDLE;
    void stepBend(Vec3 eye) { // Once for each picture.
        if (!lively || (air.seconds == troddenAt && !std::exchange(newFeet, false)))
            return;
        const auto dt = air.seconds - std::exchange(troddenAt, air.seconds);
        const bool was = trodden.any;
        trodden.step(feet, eye, dt > 0 && dt < 1 ? float(dt) : 0);
        if (!trodden.any && !was)
            return;
        const auto bytes = trodden.bytes();
        if (!bgfx::isValid(bendMap))
            bendMap = bgfx::createTexture2D(BendField::cells, BendField::cells, false, 1, bgfx::TextureFormat::RGBA8);
        bgfx::updateTexture2D(bendMap, 0, 0, 0, 0, BendField::cells, BendField::cells, bgfx::copy(bytes.data(), uint32_t(bytes.size())));
    }
    bool newFeet = false;
    // The strength of the wind is that of the weather. With no weather there is a light wind. The meters that it went repeat after 256 gusts.
    void setSway() const {
        const float v[4]{float(std::fmod(air.seconds + air.swayed, 2 * 3.14159265358979 * 100)), swing(), air.breeze > 0 ? .0045f * air.breeze * air.breeze : 0,
                         lively ? 1 + float(std::fmod(air.carried + air.seconds * 1.6, 14. * 256)) : 0.f};
        const float bend[4]{(float(trodden.middleX) + .5f) * BendField::cell, (float(trodden.middleZ) + .5f) * BendField::cell, trodden.any && bgfx::isValid(bendMap) ? 1.f : 0.f};
        bgfx::setUniform(litBindings.u_sway, v);
        bgfx::setUniform(litBindings.u_push, pushes, 8);
        bgfx::setUniform(litBindings.u_bend, bend);
        bgfx::setTexture(11, litBindings.s_bend, bgfx::isValid(bendMap) ? bendMap : images.at(""));
    }
    // Sets the instances of a draw. Returns how many fit in this frame's memory.
    static uint32_t setInstances(const std::vector<Instance>& all) {
        auto count = bgfx::getAvailInstanceDataBuffer(uint32_t(all.size()), sizeof(Instance));
        if (count) {
            bgfx::InstanceDataBuffer memory;
            bgfx::allocInstanceDataBuffer(&memory, count, sizeof(Instance));
            std::memcpy(memory.data, all.data(), count * sizeof(Instance));
            bgfx::setInstanceDataBuffer(&memory);
        }
        return count;
    }
    void bake(const Object& o, uint16_t view) {
        ENGINE_PROFILE("Make impostor");
        auto& m = o.material;
        constexpr auto side = uint16_t(pictures * picture);
        constexpr uint32_t clamp = BGFX_SAMPLER_U_CLAMP | BGFX_SAMPLER_V_CLAMP;
        if (!bgfx::isValid(bakeDepth))
            bakeDepth = bgfx::createTexture2D(side, side, false, 1, bgfx::TextureFormat::D32F, BGFX_TEXTURE_RT | clamp);
        Impostor made{o.model, {named(m), m.surface, m.normal, m.occlusion, named(m.emission)}, {}, BGFX_INVALID_HANDLE, o.impostorAbove};
        bgfx::TextureHandle all[5];
        const uint8_t count = !m.emission.empty() ? 4 : !m.surface.empty() || !m.occlusion.empty() ? 3 : 2;
        for (int i = 0; i < 4; i++)
            all[i] = made.maps[i] = i < count ? bgfx::createTexture2D(side, side, true, 1, bgfx::TextureFormat::RGBA8, BGFX_TEXTURE_RT | clamp) : bgfx::TextureHandle(BGFX_INVALID_HANDLE);
        all[count] = bakeDepth;
        made.target = bgfx::createFrameBuffer(count + 1, all);
        if (!bgfx::isValid(made.target))
            throw std::runtime_error("Impostor target unavailable");
        bgfx::setViewName(view, "Make impostor");
        bgfx::setViewRect(view, 0, 0, side, side);
        bgfx::setViewFrameBuffer(view, made.target);
        bgfx::setViewClear(view, BGFX_CLEAR_COLOR | BGFX_CLEAR_DEPTH, 0x00000000u, 1.f);
        auto& shape = shapes.at(o.model);
        auto& box = bounds.at(o.model).center;
        const bx::Vec3 center{box[0], box[1], box[2]};
        const float down = bgfx::getCaps()->originBottomLeft ? 1.f : -1.f, size = used / (pictures * shape.radius);
        size_t level = 0;
        while (level + 1 < shape.levels.size() && shape.levels[level + 1].error * picture < shape.radius)
            level++;
        auto image = [&](const std::string& key, const char* fallback) {
            auto it = images.find(key);
            return it != images.end() ? it->second : images.at(fallback);
        };
        for (int y = 0; y < pictures; y++)
            for (int x = 0; x < pictures; x++) {
                auto f = octDir(float(x) / (pictures - 1), float(y) / (pictures - 1), made.upper);
                auto r = bx::normalize(bx::cross(std::abs(f.y) > .999f ? bx::Vec3{1, 0, 0} : bx::Vec3{0, 1, 0}, f));
                auto u = bx::cross(f, r);
                const float depth = -.495f / shape.radius;
                float place[16] = {r.x * size, u.x * size, f.x * depth, 0, r.y * size, u.y * size, f.y * depth, 0,
                                   r.z * size, u.z * size, f.z * depth, 0,
                                   (2 * x + 1.f) / pictures - 1 - bx::dot(center, r) * size,
                                   down * ((2 * y + 1.f) / pictures - 1) - bx::dot(center, u) * size, .5f - bx::dot(center, f) * depth, 1};
                bgfx::setTransform(place);
                bind(o.model, uint8_t(level));
                float frame[4] = {f.x / shape.radius, f.y / shape.radius, f.z / shape.radius, -bx::dot(center, f) / shape.radius};
                float maps[4] = {m.normalScale, m.thin, 0, 0};
                bgfx::setUniform(uniform.at("u_frame"), frame);
                bgfx::setUniform(uniform.at("u_maps"), maps);
                bgfx::setTexture(0, uniform.at("s_base"), image(named(m), ""));
                setCut(m);
                bgfx::setTexture(2, uniform.at("s_normal"), image(m.normal.empty() ? "@normal" : m.normal, "@normal"));
                bgfx::setTexture(3, uniform.at("s_surface"), image(m.surface, ""));
                bgfx::setTexture(4, uniform.at("s_occlusion"), image(m.occlusion, ""));
                bgfx::setTexture(5, uniform.at("s_emission"), image(named(m.emission), ""));
                bgfx::setState(BGFX_STATE_WRITE_RGB | BGFX_STATE_WRITE_A | BGFX_STATE_WRITE_Z | BGFX_STATE_DEPTH_TEST_LESS);
                bgfx::submit(view, extra.at("bake"));
            }
        impostors.emplace(impostorKey(o), std::move(made));
        info("assets", "Made an impostor of {}", o.model);
    }
    bgfx::VertexBufferHandle box = BGFX_INVALID_HANDLE;
    void bindBox() {
        if (!bgfx::isValid(box)) {
            auto v = readModel("@box");
            // Opposite faces of the built-in box share UV winding. A decal
            // volume needs exactly one back face at every covered pixel.
            for (size_t i = 0; i < v.size(); i += 3)
                if (dot(cross(v[i+1].pos-v[i].pos, v[i+2].pos-v[i].pos), v[i].normal) < 0)
                    std::swap(v[i+1], v[i+2]);
            box = bgfx::createVertexBuffer(bgfx::copy(v.data(), uint32_t(v.size() * sizeof(LitVertex))), layout);
        }
        bgfx::setVertexBuffer(0, box);
    }
    std::map<std::string, bgfx::ProgramHandle> extra; // Programs for impostors and for many copies in one draw.
    bool loaded(const std::string& key) const { return models.contains(key) || moves(key); }
    void bind(const std::string& key, uint8_t level, bool depthOnly = false) const {
        if (auto m = models.find(key); m != models.end()) {
            auto& l = shapes.at(key).levels.at(level);
            if (auto& index = shapes.at(key).indices) {
                bgfx::setVertexBuffer(0, m->second);
                auto buffer = depthOnly && bgfx::isValid(index->positions) ? index->positions : index->solid;
                return bgfx::setIndexBuffer(buffer, l.first, vertices(key, level));
            }
            return bgfx::setVertexBuffer(0, m->second, l.first, vertices(key, level));
        }
        if (auto p = posed.find(key); p != posed.end()) {
            auto& l = p->second.drawn();
            bgfx::setVertexBuffer(0, p->second.skin->vertices, l.first, l.count);
            bgfx::setVertexBuffer(1, p->second.skin->weights, l.first, l.count);
            setBones("u_bones", "u_shapes", p->second, p->second.bones);
            bgfx::setTexture(11, uniform.at("s_shapes"), bgfx::isValid(p->second.skin->shapes) ? p->second.skin->shapes : images.at(""));
            return;
        }
        auto& m = dynamics.at(key);
        bgfx::setVertexBuffer(0, m.buffer, 0, m.count);
    }
    uint32_t vertices(const std::string& key, uint8_t level) const {
        if (auto p = posed.find(key); p != posed.end())
            return p->second.drawn().count;
        auto dynamic = dynamics.find(key);
        if (dynamic != dynamics.end())
            return dynamic->second.count;
        auto& s = shapes.at(key);
        return s.grassCounts.empty() ? s.levels.at(level).count : s.grassCounts.at(level)[grass.density];
    }
    // The uploaded terrain of each object index, in square parts. Compared with the level before each frame, and
    // only the parts that differ are uploaded again.
    static constexpr int part = 32;
    struct Ground {
        std::shared_ptr<const Terrain> shown;
        struct Part {
            // Not a dynamic one: Direct3D 11 leaves those in the memory of the CPU, and each draw reads them from there.
            bgfx::VertexBufferHandle buffer;
            Bounds bounds;
            std::vector<DetailedMesh::Level> levels;
            int level = 0; // For this picture, also in shadows: else a hill throws one on itself.
        };
        std::vector<Part> parts; // Of large land only the ones for this camera: they are in tiles too.
        bgfx::TextureHandle weights = BGFX_INVALID_HANDLE;
        // Large land: squares of 32 * 32 cells, then of 64 * 64 with every second point, and so on up to one for all of it.
        // Each picture takes the largest ones that are true enough at their distance.
        struct Node {
            float low, high, error; // Meters. How far its mesh can be from the field.
            bool open;              // It has a hole, so only the full mesh is right.
        };
        std::vector<std::vector<Node>> nodes; // Empty for a small one.
        struct Tile {
            Part part;
            uint64_t used;
        };
        std::map<std::array<int, 3>, Tile> tiles; // Level, x and z.
        uint64_t picks = 0;
        bool late = false; // `under` is of an older field, and empty until the brush rests.
        struct Rect { // Points of the field, with the last ones.
            int x0 = INT_MAX, z0 = INT_MAX, x1 = -1, z1 = -1;
            bool empty() const { return x1 < x0; }
            void add(int x, int z) { x0 = std::min(x0, x), z0 = std::min(z0, z), x1 = std::max(x1, x), z1 = std::max(z1, z); }
            void add(const Rect& o) {
                if (!o.empty())
                    add(o.x0, o.z0), add(o.x1, o.z1);
            }
            bool meets(int ax, int az, int bx, int bz) const { return x0 <= bx && ax <= x1 && z0 <= bz && az <= z1; }
        };
        template <class T> static Rect difference(const Field<T>& a, const Field<T>& b, int row) {
            Rect out;
            const bool alone = a.size() != b.size(); // Holes: the other one has none.
            auto& of = a.empty() ? b : a;
            for (size_t k = 0; k < of.parts(); k++) {
                if (!alone && a.shares(b, k))
                    continue;
                const auto here = of.part(k);
                for (size_t i = 0; i < here.size(); i++)
                    if (alone ? here[i] != T{} : here[i] != b.part(k)[i]) {
                        const size_t at = k * Field<T>::page + i;
                        out.add(int(at % size_t(row)), int(at / size_t(row)));
                    }
            }
            return out;
        }
        void measure(const Terrain& t, const Rect& changed) {
            const size_t row = size_t(t.cells) + 1;
            const int side = t.cells / part;
            const bool fresh = nodes.empty();
            for (int level = 0, n = side; n; level++, n /= 2) {
                if (fresh)
                    nodes.emplace_back(size_t(n) * size_t(n));
                const int step = 1 << level, wide = part * step;
                for (int z = 0; z < n; z++)
                    for (int x = 0; x < n; x++) {
                        if (!changed.meets(x * wide, z * wide, (x + 1) * wide, (z + 1) * wide))
                            continue;
                        Node one{INFINITY, -INFINITY, 0, false};
                        if (!level) {
                            for (int k = 0; k <= part; k++)
                                for (int i = 0; i <= part; i++) {
                                    const float h = t.heights[size_t(z * part + k) * row + size_t(x * part + i)];
                                    one.low = std::min(one.low, h), one.high = std::max(one.high, h);
                                    one.open |= i < part && k < part && t.hole(x * part + i, z * part + k);
                                }
                        } else {
                            for (int k = 0; k < 4; k++) {
                                auto& c = nodes[size_t(level) - 1][size_t(z * 2 + k / 2) * size_t(n) * 2 + size_t(x * 2 + k % 2)];
                                one = {std::min(one.low, c.low), std::max(one.high, c.high), std::max(one.error, c.error), one.open || c.open};
                            }
                            // Both split their squares the same way, so the two are farthest from each other at the points that this one leaves out.
                            float more = 0;
                            auto at = [&](int i, int k) { return t.heights[size_t(z * wide + k * step / 2) * row + size_t(x * wide + i * step / 2)]; };
                            for (int k = 0; k < part * 2; k += 2)
                                for (int i = 0; i < part * 2; i += 2) {
                                    const float a = at(i, k), b = at(i + 2, k), c = at(i, k + 2), d = at(i + 2, k + 2);
                                    for (float off : {at(i + 1, k) - (a + b) / 2, at(i, k + 1) - (a + c) / 2, at(i + 1, k + 1) - (a + d) / 2, at(i + 2, k + 1) - (b + d) / 2, at(i + 1, k + 2) - (c + d) / 2})
                                        more = std::max(more, std::abs(off));
                                }
                            one.error += more;
                        }
                        nodes[size_t(level)][size_t(z) * size_t(n) + size_t(x)] = one;
                    }
            }
            std::erase_if(tiles, [&](auto& tile) {
                const auto [level, x, z] = tile.first;
                const int step = 1 << level, wide = part * step;
                if (!changed.meets(x * wide - step, z * wide - step, (x + 1) * wide + step, (z + 1) * wide + step))
                    return false;
                bgfx::destroy(tile.second.part.buffer);
                return true;
            });
        }
        // The plants in squares of the field, so that whole squares outside the view are skipped.
        struct Root {
            Vec3 at;
            float turn, size;
            int kind;
            uint32_t index; // Original placement order, before spatial sorting.
            float reach = 1; // How far it shows, as a part of the distance of its kind.
        };
        struct Square {
            uint32_t first, count;
            bx::Vec3 center{0, 0, 0};
            float radius;
            std::array<uint32_t, Terrain::mostKinds> kinds{}; // How many plants of each.
        };
        std::array<std::pair<float, float>, Terrain::mostKinds> sizes; // The smallest and the largest plant of each kind.
        bgfx::VertexBufferHandle card = BGFX_INVALID_HANDLE; // The roots, for cs_plants.sc.
        bgfx::VertexBufferHandle toCard(uint64_t& generation) {
            if (!bgfx::isValid(card)) {
                generation++;
                auto* memory = bgfx::alloc(uint32_t(roots.size() * 12 * sizeof(float)));
                auto* out = reinterpret_cast<float*>(memory->data);
                for (size_t s = 0; s < squares.size(); s++)
                    for (size_t i = squares[s].first; i < squares[s].first + squares[s].count; i++, out += 12) {
                        auto& r = roots[i];
                        const float row[12]{r.at.x, r.at.y, r.at.z, r.size, std::cos(r.turn), std::sin(r.turn), shadeOf(r), float(r.index), float(r.kind), float(s), r.reach};
                        std::copy(row, row + 12, out);
                    }
                bgfx::VertexLayout four;
                four.begin().add(bgfx::Attrib::TexCoord0, 4, bgfx::AttribType::Float).end();
                card = bgfx::createVertexBuffer(memory, four, BGFX_BUFFER_COMPUTE_READ);
            }
            return card;
        }
        // Neighbors get other shades. The place decides, so a plant keeps its shade.
        static float shadeOf(const Root& r) { return .82f + .18f * std::abs(std::sin(r.at.x * 12.9898f + r.at.z * 78.233f)); }
        std::vector<LitVertex> under; // What it hides, see underTerrain.
        std::vector<Root> roots;
        std::vector<Square> squares;
        bool byRules = false;    // Its plants are those of growCover.
        std::vector<float> dark; // Of each kind of plant, see darkness.
        struct Foot { // Grass that stands here as an object. Local meters.
            float x, z, half;
            bool operator==(const Foot&) const = default;
        };
        std::vector<Foot> feet;
        // The layers, with the shade under the plants in place of the last one: that is what the others leave.
        std::vector<std::array<uint8_t, 4>> shaded(const Terrain& t, const Rect& r) const {
            const float step = t.size / t.cells;
            const int row = r.x1 - r.x0 + 1, rows = r.z1 - r.z0 + 1;
            std::vector<float> shade(size_t(row) * size_t(rows));
            auto stand = [&](float left, float top, float half) { // One larger than a cell counts at more points.
                if (half <= 0)
                    return;
                const float cx = (left + t.size / 2) / step, cz = (top + t.size / 2) / step, reach = half / step + 1;
                if (cx + reach < float(r.x0) || cz + reach < float(r.z0) || cx - reach > float(r.x1) || cz - reach > float(r.z1))
                    return;
                const int n = std::min(int(std::ceil(2 * half / step)), t.cells);
                const float most = 3.14159f * half * half / (step * step * n * n);
                for (int i = 0; i < n * n; i++) {
                    const float x = (left + half * ((2 * (i % n) + 1.f) / n - 1) + t.size / 2) / step, z = (top + half * ((2 * (i / n) + 1.f) / n - 1) + t.size / 2) / step;
                    if (!(x >= 0 && z >= 0 && x < t.cells && z < t.cells))
                        continue;
                    const float u = x - std::floor(x), v = z - std::floor(z);
                    auto add = [&](int px, int pz, float much) {
                        if (px >= r.x0 && px <= r.x1 && pz >= r.z0 && pz <= r.z1)
                            shade[size_t(pz - r.z0) * size_t(row) + size_t(px - r.x0)] += much;
                    };
                    add(int(x), int(z), most * (1 - u) * (1 - v)), add(int(x) + 1, int(z), most * u * (1 - v)), add(int(x), int(z) + 1, most * (1 - u) * v), add(int(x) + 1, int(z) + 1, most * u * v);
                }
            };
            for (auto& p : t.plants)
                stand(p.x, p.z, dark[size_t(p.kind)] * p.size);
            for (auto& f : feet)
                stand(f.x, f.z, f.half);
            std::vector<std::array<uint8_t, 4>> out(shade.size());
            for (size_t i = 0; i < out.size(); i++)
                out[i] = t.weights[(size_t(r.z0) + i / size_t(row)) * size_t(t.cells + 1) + size_t(r.x0) + i % size_t(row)], out[i][3] = uint8_t(255 * std::min(shade[i], 1.f));
            return out;
        }
        void setPlants(const Terrain& t) {
            constexpr int side = 24;
            roots.clear(), squares.clear(), sizes.fill({INFINITY, 0});
            if (bgfx::isValid(card))
                bgfx::destroy(card), card = BGFX_INVALID_HANDLE;
            std::vector<std::pair<int, uint32_t>> order(t.plants.size());
            auto cell = [&](float v) { return std::clamp(int((v / t.size + .5f) * side), 0, side - 1); };
            for (uint32_t i = 0; i < order.size(); i++)
                order[i] = {cell(t.plants[i].z) * side + cell(t.plants[i].x), i};
            std::sort(order.begin(), order.end());
            for (size_t i = 0; i < order.size();) {
                size_t from = i;
                std::array<uint32_t, Terrain::mostKinds> many{};
                bx::Vec3 lo{INFINITY, INFINITY, INFINITY}, hi{-INFINITY, -INFINITY, -INFINITY};
                for (; i < order.size() && order[i].first == order[from].first; i++) {
                    auto& p = t.plants[order[i].second];
                    many[size_t(p.kind)]++, sizes[size_t(p.kind)] = {std::min(sizes[size_t(p.kind)].first, p.size), std::max(sizes[size_t(p.kind)].second, p.size)};
                    roots.push_back({{p.x, t.height(p.x, p.z), p.z}, p.turn, p.size, p.kind, order[i].second});
                    lo = bx::min(lo, vec(roots.back().at)), hi = bx::max(hi, vec(roots.back().at));
                }
                squares.push_back({uint32_t(from), uint32_t(i - from), bx::mul(bx::add(lo, hi), .5f), bx::length(bx::sub(hi, lo)) / 2, many});
            }
        }
    };
    std::map<size_t, Ground> grounds;
#include "grown.inl"
    static void release(Ground& g) {
        for (auto& p : g.parts)
            if (g.nodes.empty())
                bgfx::destroy(p.buffer);
        for (auto& [key, tile] : g.tiles)
            bgfx::destroy(tile.part.buffer);
        if (bgfx::isValid(g.weights))
            bgfx::destroy(g.weights);
        if (bgfx::isValid(g.card))
            bgfx::destroy(g.card);
        g = {};
    }
    // Meters around an object that it darkens the ground. Grass does so in all of its square.
    float darkness(const Object& o, const Matrix& pose) const {
        if (o.material.roots <= 0)
            return 0;
        auto s = shapes.find(o.model);
        if (s == shapes.end() || s->second.grassCounts.empty())
            return o.material.roots;
        auto& extent = bounds.at(o.model).extent;
        return largestScale(pose) * std::max(extent[0], extent[2]);
    }
    bgfx::VertexBufferHandle upload(const std::vector<LitVertex>& v) {
        uploads++;
        auto h = bgfx::createVertexBuffer(bgfx::copy(v.data(), uint32_t(v.size() * sizeof(LitVertex))), layout);
        if (!bgfx::isValid(h))
            throw std::runtime_error("Terrain upload failed");
        return h;
    }
    static std::vector<LitVertex> underOf(const Terrain& t) {
        const auto [low, high] = t.extent();
        return high - low > 3 ? underTerrain(t) : std::vector<LitVertex>{}; // Too flat to hide enough for its cost.
    }
    // allowed: the error in meters at a distance. The distance is to the nearest place of a box.
    void pickTiles(Ground& g, const Matrix& pose, bx::Vec3 eye, auto allowed) {
        const auto& t = *g.shown;
        const float cell = t.size / float(t.cells);
        g.parts.clear(), g.picks++;
        auto pick = [&](auto& self, int level, int x, int z) -> void {
            const int n = t.cells / part >> level, step = 1 << level;
            const auto& node = g.nodes[size_t(level)][size_t(z) * size_t(n) + size_t(x)];
            const float wide = float(part * step) * cell;
            const Bounds box{{(float(x) + .5f) * wide - t.size / 2, (node.low + node.high) / 2, (float(z) + .5f) * wide - t.size / 2}, {wide / 2, (node.high - node.low) / 2, wide / 2}};
            const auto middle = bx::mul(bx::Vec3{box.center[0], box.center[1], box.center[2]}, pose.m);
            if (level && (node.open || node.error > allowed(bx::length(bx::sub(middle, eye)) - radiusOf(box, pose)))) {
                for (int k = 0; k < 4; k++)
                    self(self, level - 1, x * 2 + k % 2, z * 2 + k / 2);
                return;
            }
            auto [it, fresh] = g.tiles.try_emplace({level, x, z});
            if (fresh) {
                // The one beside it is not as far from the field as the square around this one, or that one was here in place of the four.
                const float skirt = size_t(level) + 1 < g.nodes.size() ? 4 * g.nodes[size_t(level) + 1][size_t(z / 2) * size_t(n / 2) + size_t(x / 2)].error : 0;
                const auto v = t.tile(x * part * step, z * part * step, part, step, skirt);
                it->second.part = {upload(v), boundsOf(v), {{0, uint32_t(v.size()), node.error}}};
            }
            it->second.used = g.picks;
            g.parts.push_back(it->second.part);
        };
        pick(pick, int(g.nodes.size()) - 1, 0, 0);
        if (g.tiles.size() > 768)
            std::erase_if(g.tiles, [&](auto& tile) {
                if (tile.second.used + 60 > g.picks)
                    return false;
                bgfx::destroy(tile.second.part.buffer);
                return true;
            });
    }
    void updateGrounds(const Level& level, std::span<const Matrix> poses) {
        std::erase_if(grounds, [&](auto& g) {
            if (g.first < level.objects.size() && level.objects[g.first].terrain)
                return false;
            release(g.second), dropCover(g.first);
            return true;
        });
        std::vector<float> dark; // Of each object with its children.
        if (!grounds.empty() || std::ranges::any_of(level.objects, [](auto& o) { return bool(o.terrain); })) {
            for (size_t i = 0; i < level.objects.size(); i++)
                dark.push_back(darkness(level.objects[i], poses[i]));
            for (size_t i = dark.size(); i-- > 0;)
                if (const int up = level.objects[i].parent; up >= 0)
                    dark[size_t(up)] = std::max(dark[size_t(up)], dark[i]);
        }
        for (size_t i = 0; i < level.objects.size(); i++) {
            auto& t = level.objects[i].terrain;
            if (!t)
                continue;
            auto& g = grounds[i];
            std::vector<float> kinds;
            for (auto& k : t->kinds)
                kinds.push_back(dark.at(size_t(k.object)));
            std::vector<Ground::Foot> feet;
            float in[16];
            bx::mtxInverse(in, poses[i].m);
            blockCover(level, poses, i, in);
            for (size_t k = 0; k < level.objects.size(); k++) {
                auto& o = level.objects[k];
                bool seen = o.material.roots > 0;
                for (int up = int(k); seen && up >= 0; up = level.objects[size_t(up)].parent)
                    seen = level.objects[size_t(up)].visible;
                if (!seen)
                    continue;
                auto s = shapes.find(o.model);
                if (s == shapes.end() || s->second.grassCounts.empty())
                    continue;
                const auto at = bx::mul(bx::Vec3{poses[k].m[12], poses[k].m[13], poses[k].m[14]}, in);
                if (std::max(std::abs(at.x), std::abs(at.z)) < t->size / 2 && std::abs(at.y - t->height(at.x, at.z)) < 1)
                    feet.push_back({at.x, at.z, darkness(o, poses[k]) / largestScale(poses[i])});
            }
            const bool changed = g.dark != kinds || g.feet != feet;
            if (g.shown == t && std::exchange(g.late, false))
                g.under = underOf(*t);
            if (g.shown == t && !changed)
                continue;
            ENGINE_PROFILE("Upload terrain");
            t->validate(g.shown.get());
            const int side = t->cells / part, row = t->cells + 1;
            if (g.shown && (g.shown->cells != t->cells || g.shown->size != t->size))
                release(g);
            g.dark = std::move(kinds), g.feet = std::move(feet);
            const bool fresh = !g.shown;
            const Ground::Rect all{0, 0, t->cells, t->cells};
            auto shape = fresh ? all : Ground::difference(t->heights, g.shown->heights, row);
            if (!fresh)
                shape.add(Ground::difference(t->holes, g.shown->holes, row));
            if (fresh || !shape.empty() || g.shown->plants != t->plants)
                g.setPlants(*t);
            if (fresh)
                g.under = underOf(*t);
            else if (!shape.empty())
                g.under.clear(), g.late = true;
            if (t->cells > 256) { // Its meshes are made when a camera needs them, see pickTiles.
                if (!shape.empty())
                    g.measure(*t, shape);
            } else
                for (int z = 0; z < side; z++)
                    for (int x = 0; x < side; x++) {
                        if (!shape.meets(x * part - 1, z * part - 1, (x + 1) * part + 1, (z + 1) * part + 1)) // Normals also use the points one step outside.
                            continue;
                        auto [v, levels, from, solid] = t->detailed(x * part, z * part, part);
                        Ground::Part made{upload(v), boundsOf(v), std::move(levels)};
                        if (fresh)
                            g.parts.push_back(std::move(made));
                        else {
                            auto& p = g.parts[size_t(z) * side + x];
                            bgfx::destroy(p.buffer);
                            p = std::move(made);
                        }
                    }
            if (fresh)
                g.weights = bgfx::createTexture2D(uint16_t(row), uint16_t(row), false, 1, bgfx::TextureFormat::RGBA8, BGFX_SAMPLER_U_CLAMP | BGFX_SAMPLER_V_CLAMP);
            if (!bgfx::isValid(g.weights))
                throw std::runtime_error("Terrain upload failed");
            auto paint = fresh || changed ? all : Ground::difference(t->weights, g.shown->weights, row);
            if (!fresh && !changed && g.shown->plants != t->plants) { // Planting adds at the end, and removing keeps the order.
                auto& old = g.shown->plants;
                auto shades = [&](const Terrain::Plant& p) {
                    const float cell = t->size / float(t->cells), reach = (size_t(p.kind) < g.dark.size() ? g.dark[size_t(p.kind)] : 0) * p.size + 2 * cell;
                    auto point = [&](float v) { return std::clamp(int((v + t->size / 2) / cell), 0, t->cells); };
                    paint.add(point(p.x - reach), point(p.z - reach)), paint.add(point(p.x + reach), point(p.z + reach));
                };
                size_t next = 0;
                for (auto& p : old)
                    if (next < t->plants.size() && t->plants[next] == p)
                        next++;
                    else
                        shades(p);
                for (; next < t->plants.size(); next++)
                    shades(t->plants[next]);
                if (g.shown->kinds != t->kinds)
                    paint = all;
            }
            if (!paint.empty()) {
                const auto shaded = g.shaded(*t, paint);
                bgfx::updateTexture2D(g.weights, 0, 0, uint16_t(paint.x0), uint16_t(paint.z0), uint16_t(paint.x1 - paint.x0 + 1), uint16_t(paint.z1 - paint.z0 + 1), bgfx::copy(shaded.data(), uint32_t(shaded.size() * 4)));
            }
            g.shown = t;
        }
    }
    // Binds the edges of the mesh's triangles for drawing as lines.
    void bindEdges(uint32_t count, const Shape* shape = nullptr, int level = 0) {
        if (shape && shape->indices) {
            auto& index = *shape->indices;
            if (!bgfx::isValid(index.lines)) {
                auto* memory = bgfx::alloc(uint32_t(index.order.size() * 2 * sizeof(unsigned)));
                auto* out = reinterpret_cast<unsigned*>(memory->data);
                for (size_t i = 0; i < index.order.size(); ++i) {
                    *out++ = index.order[i];
                    *out++ = index.order[i % 3 == 2 ? i - 2 : i + 1];
                }
                index.lines = bgfx::createIndexBuffer(memory, BGFX_BUFFER_INDEX32);
            }
            return bgfx::setIndexBuffer(index.lines, shape->levels.at(level).first * 2, count * 2);
        }
        if (count > edgeVertices) {
            if (bgfx::isValid(edges))
                bgfx::destroy(edges);
            edgeVertices = count;
            auto* memory = bgfx::alloc(count * 2 * sizeof(uint32_t));
            auto* out = reinterpret_cast<uint32_t*>(memory->data);
            for (uint32_t i = 0; i < count; i++) {
                *out++ = i;
                *out++ = i % 3 == 2 ? i - 2 : i + 1;
            }
            edges = bgfx::createIndexBuffer(memory, BGFX_BUFFER_INDEX32);
        }
        bgfx::setIndexBuffer(edges, 0, count * 2);
    }
    std::map<std::string, std::vector<LitVertex>> triangles;
    std::map<std::string, Bounds> bounds;
    std::map<std::string, bgfx::TextureHandle> images;
    std::map<std::string, size_t> imageBytes, meshBytes; // In the graphics card.
    size_t envBytes = 0;
    bool sliceUploads = false;
    std::map<std::string, std::future<DetailedMesh>> meshJobs;
    std::map<std::string, std::future<Picture>> imageJobs;
    struct Sized {
        std::map<int, Picture::Size> files;
        int now;
        float wanted = 0; // Pixels across that the nearest object since the last poll shows.
    };
    std::map<std::string, Sized> sized; // Of images.
    std::set<std::string> alwaysLarge;  // Images on particles and screens.
    int largestTexture = textureQualities[normalTextures].size;
    size_t textureLimit = 0; // Bytes. 0: half of the memory of the graphics card.
    bool measured = false;   // Wanted sizes are known.
    static int sizeUnder(const std::map<int, Picture::Size>& files, int most) {
        auto next = files.upper_bound(most);
        return next == files.begin() ? next->first : std::prev(next)->first;
    }
    // The maps of the layers of terrains that have them, by the names of the files. See LayerMaps.
    struct Maps {
        std::array<Terrain::Layer, 4> layers;
        std::map<std::string, std::filesystem::file_time_type> stamps;
        std::future<LayerMaps> job;
        bgfx::TextureHandle texture = BGFX_INVALID_HANDLE;
        size_t bytes = 0;
    };
    std::map<std::string, Maps> layerPictures;
    static std::string mapsKey(const Terrain& t) {
        std::string key;
        for (auto& l : t.layers)
            key += l.normal + '\n' + l.surface + '\n';
        return key;
    }
    void startMaps(const std::string& key, const std::array<Terrain::Layer, 4>& layers);
    static size_t roughly(int size) { return size_t(size) * size_t(size) * (size >= smallestCompressed && canCompress() ? 1 : 4) * 4 / 3; } // Bytes of a picture with its smaller sizes.
    static bool canCompress() { return bgfx::getCaps()->formats[bgfx::TextureFormat::BC7] & BGFX_CAPS_FORMAT_TEXTURE_2D; }
    static Picture loadPicture(const std::string& name, int most, bool blocks) {
        const auto [key, role] = roleOf(name);
        const auto own = imageSizes(key);
        if (own.empty())
            return readPicture(name, most, blocks);
        std::map<int, Picture::Size> sizes;
        for (auto& [size, file] : own)
            sizes[size] = {withRole(file, role), roughly(size)};
        if (const int whole = readImage(key).width; !sizes.contains(whole))
            sizes[whole] = {name, roughly(whole)};
        auto p = readPicture(sizes.at(sizeUnder(sizes, most)).key, 1 << 20, blocks);
        p.sizes = std::move(sizes);
        return p;
    }
    size_t mostTextures() const {
        const auto card = bgfx::getStats()->gpuMemoryMax; // Direct3D 11 and OpenGL do not always tell it.
        return textureLimit ? textureLimit : card > 0 ? size_t(card) / 2 : size_t(2) << 30;
    }
    size_t textureBytes() const {
        size_t all = 0;
        for (auto& [_, bytes] : imageBytes)
            all += bytes;
        for (auto& [_, m] : layerPictures)
            all += m.bytes;
        return all;
    }
    // pixels: how many one unit of the mesh fills. uv: how much of the texture is on one unit.
    void want(const std::string& key, float pixels, float uv) {
        if (key.empty())
            return;
        if (auto s = sized.find(key); s != sized.end()) {
            const float now = uv > 0 ? pixels / uv : 1e9f;
            std::atomic_ref most(s->second.wanted); // Of several threads, see gather().
            for (float old = most.load(std::memory_order_relaxed); old < now && !most.compare_exchange_weak(old, now, std::memory_order_relaxed);) {}
        }
    }
    void want(const Material& m, float pixels, float uv) {
        for (auto* key : {&m.surface, &m.normal, &m.occlusion})
            want(*key, pixels, uv);
        want(named(m), pixels, uv), want(named(m.emission), pixels, uv);
    }
    // Loads the size of each image that the camera needs now.
    void pickSizes() {
        if (!std::exchange(measured, false))
            return;
        struct Choice {
            const std::string* key;
            Sized* picture;
            float wanted;
            int best; // Without the limit.
            int size;
        };
        std::vector<Choice> all;
        size_t bytes = textureBytes(); // Once all have the chosen size.
        for (auto& [key, s] : sized) {
            const float wanted = std::exchange(s.wanted, 0.f);
            if (!images.contains(key))
                continue;
            const bool large = alwaysLarge.contains(key);
            const int most = large ? s.files.rbegin()->first : sizeUnder(s.files, largestTexture);
            auto enough = s.files.lower_bound(int(std::min(wanted * 1.25f, 1e6f))); // A little early, as loading takes time.
            const int best = large || enough == s.files.end() ? most : std::min(enough->first, most);
            // Smaller only when it saves much, so that a small step back and forth does not load again and again.
            const int size = best > s.now || s.now > most || best * 4 <= s.now ? best : s.now;
            all.push_back({&key, &s, large ? 1e9f : std::max(wanted, 1.f), size, size});
            bytes = bytes - std::min(bytes, imageBytes[key]) + s.files.at(size).bytes;
        }
        // Too much for the graphics card: first the ones that are the largest for what the camera sees of them.
        const size_t limit = mostTextures();
        while (bytes > limit) {
            Choice* most = nullptr;
            for (auto& c : all)
                if (c.size > c.picture->files.begin()->first && (!most || float(c.size) / c.wanted > float(most->size) / most->wanted))
                    most = &c;
            if (!most)
                break;
            const auto it = most->picture->files.find(most->size);
            bytes -= it->second.bytes - std::prev(it)->second.bytes, most->size = std::prev(it)->first;
        }
        size_t now = textureBytes(); // Larger ones wait until the smaller ones made room.
        for (auto& [key, bytes] : coming)
            now += bytes;
        auto start = [&](const Choice& c) {
            coming[*c.key] = c.picture->files.at(c.size).bytes;
            imageJobs.emplace(*c.key, jobs->run([size = c.size, files = c.picture->files, blocks = canCompress()] {
                auto p = readPicture(files.at(size).key, size, blocks);
                p.sizes = files;
                return p;
            }));
        };
        for (const bool larger : {false, true})
            for (auto& c : all)
                if (c.size != c.picture->now && (c.size > c.picture->now) == larger && !imageJobs.contains(*c.key))
                    if (const size_t bytes = c.picture->files.at(c.size).bytes; !larger || now + bytes <= limit + imageBytes[*c.key])
                        start(c), now += larger ? bytes : 0;
    }
    std::map<std::string, size_t> coming; // Bytes of the new sizes that load.
    std::set<std::string> wantedMeshes, wantedImages{"", "@normal"};
    std::map<std::string, std::string> failed;
    std::map<std::string, std::filesystem::file_time_type> stamps; // File time when each load started.
    // Frame graph resources. Targets are indexed by graph slot and kept while the slot's size matches.
    std::map<std::string, bgfx::ProgramHandle> post;
    bgfx::VertexBufferHandle screen = BGFX_INVALID_HANDLE;
    bgfx::VertexLayout screenLayout;
    std::map<size_t, Kept> kepts; // Of the pictures that are not drawn now, see choose().
    size_t current = 0;
    bool movingBatch(const Look& look, const std::vector<Instance>& copies) const {
        return look.moving || (look.material && (ownOf(*look.material) || look.material->texture.starts_with(monitorImage))) ||
               !shapes.at(*look.model).grassCounts.empty() ||
               std::ranges::any_of(copies, [](const auto& copy) { return copy.matrix[7] != 0; });
    }
    bool movingOwn(const Level& level, size_t i) const {
        const auto& o = level.objects[i];
        return o.body == Body::Dynamic || worn.contains(i) || moves(o.model) || laid.contains(i);
    }
    bool wantsLayers(const Level& level) const {
        if (!level.shadows || current || plain || reuseSun || keepFar ||
            !tiles[0].tracked)
            return false;
        bool overlap = false;
        for (int c = 0; c < 3; ++c)
            overlap |= tiles[c].tracked && !std::memcmp(tiles[c].projection.m, cascadeVP[c].m, sizeof(cascadeVP[c].m));
        if (!overlap)
            return false;
        if (std::ranges::any_of(ownCasters, [&](auto i) { return movingOwn(level, i); })) return true;
        if ((air.seconds || travelling || layered) && !cardJobs.empty()) return true;
        for (auto& groups : casters)
            for (auto& [look, copies] : groups)
                if (!copies.empty() && (look.moving || (air.seconds && movingBatch(look, copies)))) return true;
        return false;
    }
    // Keep an atlas tile only if the projection and every depth-producing
    // input are identical. Avoid constructing a key for a moving camera.
    bool sameTile(int c, const Level& level, std::span<const Matrix> poses) {
        auto& tile = tiles[c];
        auto miss = [&] { tile.inputs.bytes.clear(); return false; };
        if (!tile.tracked || std::memcmp(tile.projection.m, cascadeVP[c].m, sizeof(tile.projection.m))) {
            tile.projection = cascadeVP[c];
            tile.tracked = true;
            return miss();
        }
        auto& key = scratch;
        key.bytes.clear();
        key.add(uploads);
        key.add(exact);
        key.add(lively);
        key.add(shadow.idx);
        auto cut = [&](const Material& m) {
            if (ownOf(m) || m.texture.starts_with(monitorImage)) return false;
            key.add(m.cutout);
            key.add(cutImage(m).idx);
            return true;
        };
        key.add(layered ? fixedSun.idx : shadow.idx);
        size_t fixedCount = 0;
        for (auto i : ownCasters)
            if (!layered || !movingOwn(level, i)) ++fixedCount;
        key.add(fixedCount);
        for (auto i : ownCasters) {
            if (layered && movingOwn(level, i)) continue;
            auto& o = level.objects[i];
            key.add(i);
            key.add(poses[i].m);
            key.sequence(o.model);
            if (worn.contains(i)) return miss();
            auto l = o.components.empty() ? laid.end() : laid.find(i);
            if (l != laid.end() && l->second.file.empty() && l->second.shows()) {
                key.add(uint8_t(1));
                key.add(l->second.place.m);
                key.add(l->second.buffer.idx);
                key.add(l->second.chunks.size());
                for (auto& chunk : l->second.chunks) key.add(chunk.buffer.idx);
                if (!cut(o.material)) return miss();
            } else if (o.terrain) {
                key.add(uint8_t(2));
                auto& parts = grounds.at(i).parts;
                key.add(parts.size());
                for (auto& part : parts) {
                    auto& range = part.levels.at(part.level);
                    key.add(part.buffer.idx);
                    key.add(range.first);
                    key.add(range.count);
                    key.add(part.bounds);
                }
            } else if (auto p = posed.find(o.model); p != posed.end()) {
                key.add(uint8_t(3));
                key.add(p->second.skin->vertices.idx);
                key.add(p->second.level);
                key.sequence(p->second.bones);
                if (!cut(o.material)) return miss();
            } else if (moves(o.model)) return miss();
            else key.add(uint8_t(0));
        }
        bool wind = false;
        const auto countAt = key.bytes.size();
        size_t groups = 0;
        key.add(groups);
        for (auto& [look, copies] : casters[c]) {
            if (layered && (copies.empty() || movingBatch(look, copies))) continue;
            ++groups;
            if (copies.empty()) { key.add(false); continue; }
            key.add(true);
            key.sequence(*look.model);
            key.add(look.level);
            key.sequence(copies);
            key.add(look.material != nullptr);
            if (look.material && !cut(*look.material)) return miss();
            wind |= !shapes.at(*look.model).grassCounts.empty() ||
                    std::ranges::any_of(copies, [](auto& copy) { return copy.matrix[7] != 0; });
        }
        std::memcpy(key.bytes.data() + countAt, &groups, sizeof(groups));
        if (layered) return tile.inputs.replace(key);
        key.add(cardLists.size());
        for (auto& list : cardLists) if (list.target == c + 1) {
            if (!samePlants) return miss();
            key.add(list.first);
            key.add(list.room);
            key.add(list.look.material != nullptr);
            if (list.look.material && !cut(*list.look.material)) return miss();
            wind = true;
        }
        if (wind) {
            if (trodden.any) return miss();
            key.add(air.seconds);
            key.add(air.breeze);
            key.add(air.carried);
            key.add(air.swayed);
            key.add(pushes);
            key.add(grassUniform);
            key.add(grass.density);
        }
        return tile.inputs.replace(key);
    }
    bool sameSun(const Level& level, std::span<const Matrix> poses) {
        const bool valid = completeSun;
        completeSun = false;
        if (!level.shadows || current || plain || !panes.empty() || !posed.empty() ||
            !worn.empty() || !glass.empty() || !monitors.empty())
            return false;
        auto& key = scratch;
        key.bytes.clear();
        key.add(uploads);
        key.add(shadow.idx);
        key.add(cascadeVP);
        key.add(air.seconds);
        key.add(pushes);
        key.add(grassUniform);
        key.add(grass.density);
        key.add(ownCasters.size());
        for (auto i : ownCasters) {
            if (!level.objects[i].terrain || laid.contains(i))
                return false;
            key.add(i);
            key.add(poses[i].m);
            const auto& parts = grounds.at(i).parts;
            key.add(parts.size());
            for (auto& part : parts) {
                auto& range = part.levels.at(part.level);
                key.add(part.buffer.idx);
                key.add(part.bounds);
                key.add(part.level);
                key.add(range.first);
                key.add(range.count);
            }
        }
        for (auto& cascade : casters) {
            key.add(cascade.size());
            for (auto& [look, copies] : cascade) {
                if (look.material)
                    return false;
                key.sequence(*look.model);
                key.add(look.level);
                key.sequence(copies);
            }
        }
        key.add(cardLists.size());
        for (auto& list : cardLists)
            if (list.target && list.look.material)
                return false;
        completeSun = true;
        return previousSun.replace(key) && valid && (cardJobs.empty() || samePlants);
    }
    void choose(size_t which) {
        if (which == current)
            return;
        invalidate();
        farDrawn.reset();
        std::swap(kepts[current], static_cast<Kept&>(*this)); // Nothing is there yet, or an empty one.
        if (auto it = kepts.find(which); it != kepts.end())
            std::swap(it->second, static_cast<Kept&>(*this)), kepts.erase(it);
        current = which;
    }
    struct Monitor {
        size_t picture;
        bgfx::FrameBufferHandle target;
        uint16_t size[2];
    };
    std::map<std::string, Monitor> monitors; // By the name of their image.
    GraphicsSettings graphics;
    struct Sea { // The largest water that lies flat. shortcut: the other ones have no caustics, and mirror only what the picture shows.
        size_t object;
        Matrix place, mirrored; // mirrored: from the world to the picture in it.
        float clear;
        bool shown = false; // That picture is there.
    };
    std::optional<Sea> sea;
    coast::Field beach;
    bgfx::TextureHandle surfMap = BGFX_INVALID_HANDLE;
    float surfStrength = 0;
    coast::Breakers lips;
    bgfx::TextureHandle oceanMap = BGFX_INVALID_HANDLE;
    double fftTime = -1;
    size_t shoreObject = SIZE_MAX;
    void updateBeach(const Level& level,std::span<const Matrix> poses) {
        const auto* water = sea ? findComponent(level.objects[sea->object],"Water") : nullptr;
        surfStrength = water ? valueOf(*water,"surf",0) : 0;
        if (surfStrength <= 0) { beach.last = -1; return; }
        const Waves train(*water);
        const bool detect = valueOf(*water,"detect",0)>0;
        if(!detect) beach.depths.clear();
        else if(beach.depths.empty() || shoreObject!=sea->object || beach.x!=train.beachX || beach.z!=train.beachZ || beach.last<0){
            beach.depths=coast::depths(level,poses,train.beachX,train.beachZ,sea->place.m[13]);
            shoreObject=sea->object;
        }
        if (!beach.advance(air.seconds,train.beachX,train.beachZ,train.height,train.length,train.speed)) return;
        lips.generate(beach,sea->place.m[13],valueOf(*water,"curl",0),valueOf(*water,"spray",0));
        constexpr auto w = coast::Field::width, h = coast::Field::rows;
        if (!bgfx::isValid(surfMap))
            surfMap = bgfx::createTexture2D(w,h,false,1,bgfx::TextureFormat::RGBA32F,BGFX_SAMPLER_UVW_CLAMP);
        bgfx::updateTexture2D(surfMap,0,0,0,0,w,h,bgfx::copy(beach.pixels.data(),w*h*sizeof(coast::Pixel)));
    }
    void findSea(const Level& level, std::span<const Matrix> poses, const Matrix& clip, bool homogeneous) {
        sea.reset();
        float most = 0;
        for (size_t i = 0; i < level.objects.size() && i < poses.size(); i++) {
            auto& o = level.objects[i];
            auto* pool = o.components.empty() ? nullptr : findComponent(o, "Water");
            bool seen = pool;
            for (int up = int(i); seen && up >= 0; up = level.objects[size_t(up)].parent)
                seen = level.objects[size_t(up)].visible;
            const auto& m = poses[i].m;
            const float area = std::hypot(m[0], m[2]) * std::hypot(m[8], m[10]);
            if (seen && area > most && !outside({{0,0,0},{.5f,.5f,.5f}}, poses[i], clip, homogeneous) && std::abs(m[1]) + std::abs(m[9]) < .001f * std::sqrt(area))
                most = area, sea = Sea{i, waterPlace(poses[i]), {}, valueOf(*pool, "clear", 5)};
        }
    }
    size_t nextPicture = 100;
    static bool canFillAir() {
        auto* caps = bgfx::getCaps();
        return caps->supported & BGFX_CAPS_COMPUTE && caps->formats[bgfx::TextureFormat::RGBA16F] & BGFX_CAPS_FORMAT_TEXTURE_IMAGE_WRITE;
    }
    // Two dispatches: what each block of air sends to the eye, then their sums from the eye outwards. The caller has set the light.
    // Where the light changed since the picture before, the fog must not keep the old light: it would glow on for half a second. changed: a
    // place and meters around it for each lamp, and then in x how much of the new picture it gets. What stays as it was keeps all that makes it smooth.
    void airChanges(float changed[16][4], float& all, const Level& level) {
        auto& a = fogAir;
        auto bright = [](Color c) { return std::max({c.r, c.g, c.b}); };
        const Color light = level.sunColor * level.sunlight;
        const Vec3 sun = unit(level.sun);
        const float more = std::max({std::abs(light.r - a.sunlight.r), std::abs(light.g - a.sunlight.g), std::abs(light.b - a.sunlight.b)}) / std::max({bright(light), bright(a.sunlight), .01f});
        all = std::max(more, bright(light) > 0 ? length(sun - a.sun) * 5 : 0.f), a.sunlight = light, a.sun = sun;
        size_t count = 0;
        auto add = [&](const Light& l, float part) {
            if (part < .1f || l.type == Light::Type::Directional)
                return;
            if (count == 8) // shortcut: with so many at once, all fog follows. Use more places when that flickers.
                return void(all = std::max(all, part));
            const float to[]{l.position.x, l.position.y, l.position.z, l.range > 0 ? l.range : std::sqrt(std::max(l.intensity * bright(l.color), 0.f)) * 7};
            std::copy(to, to + 4, changed[count]), changed[8 + count++][0] = std::min(part, 1.f);
        };
        auto same = [](const Light& x, const Light& y) { return x.type == y.type && length(x.position - y.position) < 1; };
        std::vector<bool> met(a.lights.size());
        for (auto& l : lights) {
            size_t k = 0;
            while (k < met.size() && (met[k] || !same(l, a.lights[k])))
                k++;
            if (k == met.size()) {
                add(l, 1);
                continue;
            }
            met[k] = true;
            auto& old = a.lights[k];
            const float now = l.intensity * bright(l.color), was = old.intensity * bright(old.color);
            add(l, std::abs(now - was) / std::max({now, was, .001f}) + 4 * length(l.position - old.position) + 5 * length(l.direction - old.direction));
        }
        for (size_t k = 0; k < met.size(); k++)
            if (!met[k])
                add(a.lights[k], 1);
        a.lights = lights;
    }
    void fillAir(uint16_t view, const Camera& cam, float aspect, const Level& scene) {
        const int level = plain ? 1 : std::clamp(graphics.air, 1, 3); // Monitors and water are small or in motion.
        const uint16_t size[]{uint16_t(80 * level), uint16_t(45 * level), uint16_t(32 * level)};
        if (fogAir.level != level) {
            releaseAir(), fogAir.level = level;
            for (auto* t : {&fogAir.light[0], &fogAir.light[1], &fogAir.sum})
                *t = bgfx::createTexture3D(size[0], size[1], size[2], false, bgfx::TextureFormat::RGBA16F, BGFX_TEXTURE_COMPUTE_WRITE | BGFX_SAMPLER_UVW_CLAMP);
        }
        auto& a = fogAir;
        const float high = std::tan(bx::toRad(cam.fov) / 2), wide = high * aspect;
        const auto ahead = bx::normalize(bx::sub(vec(cam.target), vec(cam.eye))), right = bx::normalize(bx::cross(vec(cam.up), ahead)), up = bx::cross(ahead, right);
        auto part = [&](uint32_t base) { // Halton's numbers.
            float f = 1, sum = 0;
            for (uint32_t n = a.turns % 16 + 1; n; n /= base)
                f /= float(base), sum += f * float(n % base);
            return sum - .5f;
        };
        const float now[4][4]{{right.x / wide, right.y / wide, right.z / wide, 0}, {up.x / high, up.y / high, up.z / high, 0}, {ahead.x, ahead.y, ahead.z, 0}, {cam.eye.x, cam.eye.y, cam.eye.z, 0}};
        float air[9][4]{{right.x * wide, right.y * wide, right.z * wide, 2}, {up.x * high, up.y * high, up.z * high, std::min(cam.farPlane, 1000.f)}, {ahead.x, ahead.y, ahead.z, fogLight},
                        {float(size[0]), float(size[1]), float(size[2]), a.kept ? .1f : 1.f}, {}, {}, {}, {}, {part(2), part(3), part(5), fogShade}};
        // The reprojection uses this frame's logarithmic depth mapping. Never decode
        // a different mapping or a reflection from another side of the water with it.
        const float clip = cam.above.value_or(-1e9f);
        const float turn = ahead.x*a.past[2][0] + ahead.y*a.past[2][1] + ahead.z*a.past[2][2];
        const float travel = length(cam.eye - Vec3{a.past[3][0], a.past[3][1], a.past[3][2]});
        if (a.range != air[1][3] || a.past[2][3] != clip || a.shadows != scene.shadows || travel > 8 || turn < .8f)
            air[3][3] = 1;
        else {
            const float lighting = std::abs(a.intensity-fogLight)/std::max({.01f,a.intensity,fogLight}) + std::abs(a.shade-fogShade);
            air[3][3] = std::max(air[3][3], std::clamp(lighting + (1-turn)*8 + travel*.1f, 0.f, 1.f));
        }
        a.range = air[1][3], a.shadows = scene.shadows, a.intensity = fogLight, a.shade = fogShade;
        std::memcpy(air[4], a.past, sizeof(a.past)), std::memcpy(a.past, now, sizeof(now));
        float changed[16][4]{}, all = 0;
        airChanges(changed, all, scene);
        if (all > .1f)
            air[3][3] = std::max(air[3][3], std::min(all, 1.f));
        air[6][3] = a.past[2][3] = clip;
        std::swap(a.light[0], a.light[1]), a.turns++, a.kept = true;
        const float hard[8]{}; // One look at each shadow map: the blocks and the pictures before make it soft.
        bgfx::setUniform(uniform.at("u_graphics"), hard, 2);
        bgfx::setUniform(uniform.at("u_air"), air, 9);
        bgfx::setUniform(uniform.at("u_airChanged"), changed, 16);
        bgfx::setTexture(9, uniform.at("s_airPast"), a.light[1]);
        bgfx::setImage(0, a.light[0], 0, bgfx::Access::Write, bgfx::TextureFormat::RGBA16F);
        bgfx::dispatch(view, extra.at("air"), (size[0] + 3u) / 4, (size[1] + 3u) / 4, (size[2] + 3u) / 4);
        bgfx::setUniform(uniform.at("u_air"), air, 9);
        bgfx::setTexture(1, uniform.at("s_air"), a.light[0]);
        bgfx::setImage(0, a.sum, 0, bgfx::Access::Write, bgfx::TextureFormat::RGBA16F);
        bgfx::dispatch(view, extra.at("airsum"), (size[0] + 7u) / 8, (size[1] + 7u) / 8);
        std::memcpy(shownAir, air, sizeof(air));
    }
    float shownAir[9][4]{}; // For fs_airover.
    // Clouds with depth. See fs_deepclouds.sc.
    bgfx::ProgramHandle deepClouds = BGFX_INVALID_HANDLE;
    bgfx::TextureHandle cloudNumbers = BGFX_INVALID_HANDLE, puffs = BGFX_INVALID_HANDLE;
    bgfx::TextureHandle deepSky = BGFX_INVALID_HANDLE; // Their picture, for the sky of this picture.
    uint16_t deepSkySize[2]{};
    float cloudy() const { return graphics.sky && graphics.clouds ? std::clamp(air.clouds, 0.f, 1.f) : 0.f; }
    void fillClouds() {
        if (bgfx::isValid(puffs))
            return;
        auto part = [](float x) { return x - std::floor(x); };
        std::vector<uint8_t> numbers(256 * 256);
        for (int y = 0; y < 256; y++)
            for (int x = 0; x < 256; x++) { // As hash() in clouds.sh, so the shadows on the ground fit.
                float a = part(float(x) * .1031f), b = part(float(y) * .1031f), c = a;
                const float more = a * (b + 33.33f) + b * (c + 33.33f) + c * (a + 33.33f);
                a += more, b += more, c += more;
                numbers[size_t(y) * 256 + x] = uint8_t(part((a + b) * c) * 255 + .5f);
            }
        cloudNumbers = bgfx::createTexture2D(256, 256, false, 1, bgfx::TextureFormat::R8, 0, bgfx::copy(numbers.data(), uint32_t(numbers.size())));
        // Round puffs: 1 at a point in each of 4 x 4 x 4 cells, less with the distance. It repeats without an edge.
        constexpr int size = 32, cells = 4;
        std::mt19937 random(7);
        Vec3 points[cells * cells * cells];
        for (auto& p : points)
            p = {random() % 1000 / 1000.f, random() % 1000 / 1000.f, random() % 1000 / 1000.f};
        std::vector<uint8_t> round(size * size * size);
        for (int i = 0; i < int(round.size()); i++) {
            const Vec3 at = Vec3{i % size + .5f, i / size % size + .5f, i / size / size + .5f} * (float(cells) / size);
            float nearest = 9;
            for (int k = 0; k < 27; k++) {
                const int x = int(at.x) + k % 3 - 1, y = int(at.y) + k / 3 % 3 - 1, z = int(at.z) + k / 9 - 1;
                auto wrap = [](int n) { return (n + cells) % cells; };
                nearest = std::min(nearest, length(points[(wrap(z) * cells + wrap(y)) * cells + wrap(x)] + Vec3{float(x), float(y), float(z)} - at));
            }
            round[size_t(i)] = uint8_t(std::clamp(1 - nearest, 0.f, 1.f) * 255);
        }
        puffs = bgfx::createTexture3D(size, size, size, false, bgfx::TextureFormat::R8, 0, bgfx::copy(round.data(), uint32_t(round.size())));
    }
    bool plain = false;                                    // A monitor's picture: the one that shows it does the tone mapping.
    bgfx::VertexBufferHandle upside = BGFX_INVALID_HANDLE; // As screen, for a picture that a material shows. Only OpenGL needs another one.
    void releaseMonitor(Monitor& m) {
        choose(0);
        if (auto it = kepts.find(m.picture); it != kepts.end())
            it->second.drop(), kepts.erase(it);
        bgfx::destroy(m.target);
    }
    ~Data() {
        for (auto& [key, m] : monitors)
            releaseMonitor(m);
        for (auto& [which, kept] : kepts)
            kept.drop();
        drop();
        if (bgfx::isValid(upside))
            bgfx::destroy(upside);
        for (auto& [key, p] : post)
            bgfx::destroy(p);
        for (auto& [key, g] : grounds)
            release(g);
        for (auto& [key, g] : grown)
            release(g.field);
        if (bgfx::isValid(bendMap))
            bgfx::destroy(bendMap);
        for (auto& [key, m] : layerPictures)
            if (bgfx::isValid(m.texture))
                bgfx::destroy(m.texture);
        for (auto& [key, l] : laid)
            release(l);
        for (auto& [key, w] : worn)
            bgfx::destroy(w.buffer);
        if (bgfx::isValid(box))
            bgfx::destroy(box);
        if (bgfx::isValid(waves))
            bgfx::destroy(waves), bgfx::destroy(waveOrder);
        for (auto& [key, p] : extra)
            bgfx::destroy(p);
        for (auto& [key, i] : impostors)
            release(i);
        for (auto h : {prepass, sky, ground, wetGround, groundMaps, wetGroundMaps, falling})
            if (bgfx::isValid(h))
                bgfx::destroy(h);
        if (bgfx::isValid(quad))
            bgfx::destroy(quad);
        if (bgfx::isValid(cardPicked))
            bgfx::destroy(cardPicked);
        if (bgfx::isValid(cardCounts))
            bgfx::destroy(cardCounts), bgfx::destroy(cardOrders);
        for (auto t : {env, flatEnv, bakeDepth, stops, rooms})
            if (bgfx::isValid(t))
                bgfx::destroy(t);
        if (bgfx::isValid(edges))
            bgfx::destroy(edges);
        if (bgfx::isValid(screen))
            bgfx::destroy(screen);
        // Jobs reference no Lighting state, so pending futures can be dropped without waiting.
        for (auto& [key, v] : models)
            bgfx::destroy(v);
        for (auto& [key, v] : dynamics)
            bgfx::destroy(v.buffer);
        for (auto& [key, v] : skins)
            release(v);
        for (auto& [file, own] : owns)
            freeOwn(own);
        for (auto& [key, v] : images)
            bgfx::destroy(v);
        for (auto& [key, v] : uniform)
            if (bgfx::isValid(v))
                bgfx::destroy(v);
        if (bgfx::isValid(fixedSun))
            bgfx::destroy(fixedSun);
        if (bgfx::isValid(shadow))
            bgfx::destroy(shadow);
        if (bgfx::isValid(lampShadow))
            bgfx::destroy(lampShadow);
        if (bgfx::isValid(paneMap))
            bgfx::destroy(paneMap);
        if (bgfx::isValid(oceanMap)) bgfx::destroy(oceanMap);
        if (bgfx::isValid(surfMap)) bgfx::destroy(surfMap);
        if (bgfx::isValid(tracks))
            bgfx::destroy(tracks);
        for (auto& [object, r] : rings)
            bgfx::destroy(r.map);
        for (auto& [id, m] : clouds)
            release(m);
        if (bgfx::isValid(cloudCorners))
            bgfx::destroy(cloudCorners), bgfx::destroy(cloudOrder);
        for (auto t : lists)
            bgfx::destroy(t);
        if (bgfx::isValid(deepClouds))
            bgfx::destroy(deepClouds);
        if (bgfx::isValid(puffs))
            bgfx::destroy(puffs), bgfx::destroy(cloudNumbers);
        if (bgfx::isValid(drops))
            bgfx::destroy(drops);
        if (bgfx::isValid(lit))
            bgfx::destroy(lit);
        if (bgfx::isValid(depth))
            bgfx::destroy(depth);
    }
};
Lighting::~Lighting() = default;
Lighting::Lighting(const std::filesystem::path& shaders) : data(std::make_unique<Data>()) {
    auto& d = *data;
    auto root = shaders / "dxil";
    d.shaderFolder = shaders;
    d.lit = program(root, "lit");
    d.depth = program(root, "", "depth");
    // Older shader packs use the full material vertex stage. The shadow
    // vertex shader uses a premultiplied MVP and can round depth differently.
    const bool leanDepth = std::filesystem::exists(root / "vs_predepth.bin");
    d.prepass = leanDepth ? program(root, "", "predepth") : program(root, "prepass", "lit");
    d.sky = program(root, "sky");
    d.deepClouds = program(root, "deepclouds", "sky");
    d.falling = program(root, "falling");
    d.ground = program(root, "ground", "lit"), d.wetGround = program(root, "groundwet", "lit"), d.groundMaps = program(root, "groundmaps", "lit"), d.wetGroundMaps = program(root, "groundmapswet", "lit");
    uint16_t flat[4] = {bx::halfFromFloat(.237f), bx::halfFromFloat(.237f), bx::halfFromFloat(.237f),
                        bx::halfFromFloat(1)};
    d.flatEnv = bgfx::createTexture2D(1, 1, false, 1, bgfx::TextureFormat::RGBA16F, 0, bgfx::copy(flat, sizeof(flat)));
    d.rooms = bgfx::createTexture3D(1, 1, 1, false, bgfx::TextureFormat::RGBA16F, 0, bgfx::copy(flat, sizeof(flat)));
    d.stops = bgfx::createTexture2D(256, 16, false, 1, bgfx::TextureFormat::R32F, BGFX_SAMPLER_POINT | BGFX_SAMPLER_V_CLAMP);
    d.flatLighting();
    for (auto name : {"bright", "down", "up", "tonemap", "fxaa", "ssao", "blur", "copy", "same", "shafts", "dof", "adapt", "steady", "motion", "mistover", "ink", "under", "cloud", "sharp", "outline", "airover"})
        d.post[name] = program(root, name, "screen");
    d.extra["particles"] = program(root, "particles");
    d.extra["cloud"] = program(root, "particles", "cloud");
    d.extra["sprite"] = program(root, "sprite");
    d.extra["breaker"] = program(root,"breaker");
    d.extra["water"] = program(root, "water");
    d.extra["river"] = program(root, "river");
    d.extra["decal"] = program(root, "decal");
    d.extra["edgebatch"] = program(root, "edgebatch");
    d.extra["pane"] = program(root, "pane", "lit");
    d.extra["glass"] = program(root, "glass", "lit");
    d.extra["mist"] = program(root, "mist", "screen");
    for (std::string vertex : {"lit", "many", "grass", "skin"})
        d.extra[vertex + " cut"] = program(root, "litcut", vertex), d.extra[vertex + " cut depth"] = program(root, "prepasscut", vertex);
    d.extra["moving"] = program(root, "moving");
    d.extra["marked"] = program(root, "marked", "moving"), d.extra["marked skin"] = program(root, "marked", "movingskin");
    d.extra["moving skin"] = program(root, "moving", "movingskin");
    const uint16_t still[2]{bx::halfFromFloat(1000), bx::halfFromFloat(1000)};
    d.nothingMoves = bgfx::createTexture2D(1, 1, false, 1, bgfx::TextureFormat::RG16F, BGFX_SAMPLER_POINT, bgfx::copy(still, sizeof(still)));
    d.extra["bake"] = program(root, "bake");
    plantsOnCard();
    if (d.cardFrom != SIZE_MAX)
        for (auto name : {"plants", "orders"}) {
            d.extra[name] = bgfx::createProgram(shader(root / std::format("cs_{}.bin", name)), true);
            if (!bgfx::isValid(d.extra[name]))
                throw std::runtime_error("Shader link failed");
        }
    if (Data::canFillAir())
        for (auto name : {"air", "airsum"}) {
            d.extra[name] = bgfx::createProgram(shader(root / std::format("cs_{}.bin", name)), true);
            if (!bgfx::isValid(d.extra[name]))
                throw std::runtime_error("Shader link failed");
        }
    d.extra["color"] = program(root, "impostor");
    d.extra["color after depth"] = program(root, "farlit", "impostor");
    d.extra["depth"] = program(root, "farpass", "impostor");
    d.extra["many"] = program(root, "lit", "many");
    d.extra["many depth"] = leanDepth ? program(root, "", "manydepth") : program(root, "prepass", "many");
    d.extra["fade"] = program(root, "litfade", "manyfade");
    d.extra["fade depth"] = program(root, "prepassfade", "manyfade");
    d.extra["grass"] = program(root, "lit", "grass");
    d.extra["grass depth"] = program(root, "prepass", "grass");
    d.extra["grass shadow"] = program(root, "", "grassdepth");
    d.extra["many shadow"] = program(root, "", "manydepth");
    d.extra["skin"] = program(root, "lit", "skin");
    d.extra["many fur"] = program(root, "fur", "manyfur"), d.extra["skin fur"] = program(root, "fur", "skinfur");
    d.extra["skin depth"] = program(root, "prepass", "skin");
    d.extra["skin shadow"] = program(root, "", "skindepth");
    // One triangle covering the screen. UVs follow the backend's texture origin.
    d.screenLayout.begin()
        .add(bgfx::Attrib::Position, 3, bgfx::AttribType::Float)
        .add(bgfx::Attrib::TexCoord0, 2, bgfx::AttribType::Float)
        .end();
    bool bottom = bgfx::getCaps()->originBottomLeft;
    static float triangle[3][5];
    float corners[3][2] = {{-1, -1}, {3, -1}, {-1, 3}};
    for (int i = 0; i < 3; i++) {
        float x = corners[i][0], y = corners[i][1];
        float t[5] = {x, y, 0, x * .5f + .5f, bottom ? y * .5f + .5f : .5f - y * .5f};
        std::copy(t, t + 5, triangle[i]);
    }
    d.screen = bgfx::createVertexBuffer(bgfx::copy(triangle, sizeof(triangle)), d.screenLayout);
    if (bottom)
        for (auto& corner : triangle)
            corner[4] = 1 - corner[4];
    d.upside = bgfx::createVertexBuffer(bgfx::copy(triangle, sizeof(triangle)), d.screenLayout);
    const float quad[6][5] = {{-1, -1}, {1, -1}, {1, 1}, {-1, -1}, {1, 1}, {-1, 1}};
    d.quad = bgfx::createVertexBuffer(bgfx::copy(quad, sizeof(quad)), d.screenLayout);
    d.layout.begin()
        .add(bgfx::Attrib::Position, 3, bgfx::AttribType::Float)
        .add(bgfx::Attrib::Normal, 3, bgfx::AttribType::Float)
        .add(bgfx::Attrib::TexCoord0, 2, bgfx::AttribType::Float)
        .add(bgfx::Attrib::Tangent, 4, bgfx::AttribType::Float)
        .add(bgfx::Attrib::Color0, 4, bgfx::AttribType::Uint8, true)
        .end();
    static_assert(sizeof(LitVertex) == 13 * sizeof(float));
    d.weightLayout.begin().add(bgfx::Attrib::Indices, 4, bgfx::AttribType::Float).add(bgfx::Attrib::Weight, 4, bgfx::AttribType::Float).add(bgfx::Attrib::TexCoord1, 2, bgfx::AttribType::Float).end();
    d.uniform["u_bones"] = bgfx::createUniform("u_bones", bgfx::UniformType::Vec4, uint16_t(3 * mostBones));
    for (auto name : {"u_shapes", "u_shapesWas"})
        d.uniform[name] = bgfx::createUniform(name, bgfx::UniformType::Vec4, uint16_t(mostShapes / 4));
    d.uniform["u_bonesWas"] = bgfx::createUniform("u_bonesWas", bgfx::UniformType::Vec4, uint16_t(3 * mostBones));
    for (auto key : {"s_shapes", "s_bend", "s_base", "s_depth", "s_panes", "s_normal", "s_surface", "s_occlusion", "s_emission", "s_tex0", "s_tex1", "s_visible", "s_ao", "s_env", "s_weights", "s_layerMaps", "s_layer0", "s_layer1", "s_layer2", "s_layer3", "s_lamps", "s_tracks", "s_rooms", "s_last", "s_moves", "s_flow", "s_lampList", "s_rings", "s_puffs", "s_air", "s_airPast"})
        d.uniform[key] = bgfx::createUniform(key, bgfx::UniformType::Sampler);
    d.uniform["u_normalMtx"] = bgfx::createUniform("u_normalMtx", bgfx::UniformType::Mat4);
    d.uniform["u_cascadeVP"] = bgfx::createUniform("u_cascadeVP", bgfx::UniformType::Mat4, 3);
    d.uniform["u_lampVP"] = bgfx::createUniform("u_lampVP", bgfx::UniformType::Mat4, Data::lampMaps);
    for (auto key : {"u_before", "u_now", "u_was"})
        d.uniform[key] = bgfx::createUniform(key, bgfx::UniformType::Mat4);
    for (auto key : {"u_roomLow", "u_roomHigh", "u_roomGrid"})
        d.uniform[key] = bgfx::createUniform(key, bgfx::UniformType::Vec4, mostRooms + 1);
    d.uniform["u_skyColors"] = bgfx::createUniform("u_skyColors", bgfx::UniformType::Vec4, 3);
    d.uniform["u_own"] = bgfx::createUniform("u_own", bgfx::UniformType::Vec4, 2);
    d.uniform["u_plants"] = bgfx::createUniform("u_plants", bgfx::UniformType::Vec4, 272);
    d.uniform["u_slots"] = bgfx::createUniform("u_slots", bgfx::UniformType::Vec4, Data::mostLists / 2);
    d.uniform["u_orders"] = bgfx::createUniform("u_orders", bgfx::UniformType::Vec4, Data::mostLists + 1);
    d.uniform["u_more"] = bgfx::createUniform("u_more", bgfx::UniformType::Vec4, 3);
    d.uniform["u_graphics"] = bgfx::createUniform("u_graphics", bgfx::UniformType::Vec4, 2);
    d.uniform["u_sea"] = bgfx::createUniform("u_sea", bgfx::UniformType::Vec4, 3);
    d.uniform["u_layer"] = bgfx::createUniform("u_layer", bgfx::UniformType::Vec4, 6);
    d.uniform["u_split"] = bgfx::createUniform("u_split", bgfx::UniformType::Vec4, 2);
    d.uniform["u_white"] = bgfx::createUniform("u_white", bgfx::UniformType::Vec4, 3);
    d.uniform["u_lightSide"] = bgfx::createUniform("u_lightSide", bgfx::UniformType::Vec4, 32);
    d.uniform["u_cloud"] = bgfx::createUniform("u_cloud", bgfx::UniformType::Vec4, 8);
    d.uniform["u_cloudLook"] = bgfx::createUniform("u_cloudLook", bgfx::UniformType::Vec4, 4);
    d.uniform["u_blocks"] = bgfx::createUniform("u_blocks", bgfx::UniformType::Vec4, 4);
    d.uniform["u_push"] = bgfx::createUniform("u_push", bgfx::UniformType::Vec4, 8);
    d.uniform["u_sh"] = bgfx::createUniform("u_sh", bgfx::UniformType::Vec4, 9);
    d.uniform["u_airChanged"] = bgfx::createUniform("u_airChanged", bgfx::UniformType::Vec4, 16);
    d.uniform["u_air"] = bgfx::createUniform("u_air", bgfx::UniformType::Vec4, 9);
    for (auto key : {"u_lightPos", "u_lightDir", "u_lightColor", "u_lightCone"})
        d.uniform[key] = bgfx::createUniform(key, bgfx::UniformType::Vec4, 16);
    for (auto key : {"u_tintMetal", "u_eyeRough", "u_sunPower", "u_clouds", "u_flat", "u_lightCount", "u_cascade", "u_camForward", "u_shadowInfo", "u_emissive",
                     "u_spectrum", "u_coast", "u_rings", "u_bend", "u_maps", "u_open", "u_openWay", "u_post", "u_texel", "u_depthProj", "u_ssao", "u_contact", "u_env", "u_fog", "u_fogStart", "u_ground", "u_grass", "u_impostor", "u_atlas", "u_upper", "u_frame", "u_sunColor", "u_drop", "u_fall", "u_tracks", "u_grade", "u_gradeTint", "u_sway", "u_water", "u_waterMore", "u_waves", "u_flow", "u_decal", "u_decalWay", "u_edgeStrip", "u_relief", "u_receiver", "u_shafts", "u_dof", "u_adapt", "u_rooms", "u_steady", "u_mirror", "u_mist", "u_glass", "u_film", "u_screen", "u_ink", "u_steps", "u_sky", "u_cut", "u_fur"})
        d.uniform[key] = bgfx::createUniform(key, bgfx::UniformType::Vec4);
    d.litBindings = {
        .s_ao = d.uniform.at("s_ao"), .s_base = d.uniform.at("s_base"), .s_bend = d.uniform.at("s_bend"),
        .s_depth = d.uniform.at("s_depth"), .s_emission = d.uniform.at("s_emission"), .s_env = d.uniform.at("s_env"),
        .s_lampList = d.uniform.at("s_lampList"), .s_lamps = d.uniform.at("s_lamps"), .s_last = d.uniform.at("s_last"),
        .s_normal = d.uniform.at("s_normal"), .s_occlusion = d.uniform.at("s_occlusion"), .s_panes = d.uniform.at("s_panes"),
        .s_rooms = d.uniform.at("s_rooms"), .s_surface = d.uniform.at("s_surface"), .s_tracks = d.uniform.at("s_tracks"),
        .s_visible = d.uniform.at("s_visible"), .u_before = d.uniform.at("u_before"), .u_bend = d.uniform.at("u_bend"),
        .u_blocks = d.uniform.at("u_blocks"), .u_camForward = d.uniform.at("u_camForward"), .u_cascade = d.uniform.at("u_cascade"),
        .u_cascadeVP = d.uniform.at("u_cascadeVP"), .u_clouds = d.uniform.at("u_clouds"), .u_coast = d.uniform.at("u_coast"),
        .u_cut = d.uniform.at("u_cut"), .u_depthProj = d.uniform.at("u_depthProj"), .u_emissive = d.uniform.at("u_emissive"),
        .u_env = d.uniform.at("u_env"), .u_eyeRough = d.uniform.at("u_eyeRough"), .u_fog = d.uniform.at("u_fog"),
        .u_fogStart = d.uniform.at("u_fogStart"), .u_graphics = d.uniform.at("u_graphics"),
        .u_lampVP = d.uniform.at("u_lampVP"), .u_lightColor = d.uniform.at("u_lightColor"), .u_lightCone = d.uniform.at("u_lightCone"),
        .u_lightCount = d.uniform.at("u_lightCount"), .u_lightDir = d.uniform.at("u_lightDir"), .u_lightPos = d.uniform.at("u_lightPos"),
        .u_lightSide = d.uniform.at("u_lightSide"), .u_maps = d.uniform.at("u_maps"), .u_mirror = d.uniform.at("u_mirror"),
        .u_more = d.uniform.at("u_more"),
        .u_push = d.uniform.at("u_push"), .u_roomGrid = d.uniform.at("u_roomGrid"),
        .u_roomHigh = d.uniform.at("u_roomHigh"), .u_roomLow = d.uniform.at("u_roomLow"), .u_rooms = d.uniform.at("u_rooms"),
        .u_sea = d.uniform.at("u_sea"), .u_sh = d.uniform.at("u_sh"), .u_shadowInfo = d.uniform.at("u_shadowInfo"),
        .u_sunColor = d.uniform.at("u_sunColor"), .u_sunPower = d.uniform.at("u_sunPower"), .u_sway = d.uniform.at("u_sway"),
        .u_tintMetal = d.uniform.at("u_tintMetal"), .u_tracks = d.uniform.at("u_tracks"),
    };
    auto flags = BGFX_TEXTURE_RT | BGFX_SAMPLER_MIN_POINT | BGFX_SAMPLER_MAG_POINT | BGFX_SAMPLER_U_CLAMP |
                 BGFX_SAMPLER_V_CLAMP;
    flags |= BGFX_TEXTURE_BLIT_DST;
    auto atlas = bgfx::createTexture2D(3 * resolution, resolution, false, 1, bgfx::TextureFormat::D32F, flags);
    d.shadow = bgfx::createFrameBuffer(1, &atlas, true);
    if (!bgfx::isValid(d.shadow))
        throw std::runtime_error("Shadow framebuffer unavailable");
    for (auto key : {"", "@normal"}) { // Always resident: stand-ins for textures that are still loading.
        auto img = readImage(key);
        d.images.emplace(key, bgfx::createTexture2D(1, 1, false, 1, bgfx::TextureFormat::RGBA8, 0,
                                                    bgfx::copy(img.pixels.data(), 4)));
    }
}
namespace {
std::string normalKey(const Material& m) { return m.normal.empty() ? "@normal" : m.normal; }
// The file behind an asset key, or empty for built-ins.
std::filesystem::path sourceFile(const std::string& name) {
    const auto key = roleOf(name).first;
    if (key.empty() || key[0] == '@')
        return {};
    return key.substr(0, fileEnd(key));
}
std::filesystem::file_time_type stamp(const std::string& key) {
    std::error_code ec;
    auto file = sourceFile(key);
    auto t = file.empty() ? std::filesystem::file_time_type{} : std::filesystem::last_write_time(file, ec);
    return ec ? std::filesystem::file_time_type{} : t;
}
} // namespace
void Lighting::Data::startMaps(const std::string& key, const std::array<Terrain::Layer, 4>& layers) {
    auto& m = layerPictures[key];
    m.layers = layers, m.stamps.clear();
    failed.erase(key);
    auto whole = layers;
    for (auto& l : whole)
        for (auto* file : {&l.normal, &l.surface})
            if (!file->empty())
                m.stamps[*file] = stamp(*file), *file = std::filesystem::absolute(*file).string();
    m.job = jobs->run([whole, most = largestTexture, blocks = bool(bgfx::getCaps()->formats[bgfx::TextureFormat::BC5] & BGFX_CAPS_FORMAT_TEXTURE_2D)] { return layerMaps(whole, most, blocks); });
}
void Lighting::request(const Level& level, Jobs& jobs) {
    ENGINE_PROFILE("Request assets");
    // Independent read-only passes. Join before mutating renderer state or
    // launching asset jobs, including when validation rejects the level.
    std::set<std::string> pictures, large;
    std::set<std::string> meshes, images{"", "@normal", "@puffs"};
    auto collect = [&] {
        for (size_t i = 0; i < level.objects.size(); i++)
            if (!level.objects[i].components.empty() && findComponent(level.objects[i], "Monitor"))
                images.insert(monitorImage + std::to_string(i));
        for (auto& o : level.objects) {
            if (!o.terrain && !o.model.empty())
                meshes.insert(o.model);
            for (auto& s : o.details)
                if (!s.model.empty())
                    meshes.insert(s.model);
            for (auto& c : o.components)
                if (c.file.ends_with(".png"))
                    large.insert(c.file); // Of particles and screens.
                else if (c.type == "Effect" || c.file.ends_with(".book"))
                    large.merge(picturesOf(Level{.objects = {{.components = {c}}}}));
            for (auto* key : {&o.material.texture, &o.material.surface, &o.material.normal, &o.material.occlusion, &o.material.emission})
                if (key->starts_with('@'))
                    images.insert(*key);
        }
    };
    if (level.objects.size() >= 2048 && data->jobs) {
        std::exception_ptr errors[3]{};
        eachAtOnce(3, [&](size_t pass) {
            try {
                if (pass == 0) level.validate();
                else if (pass == 1) pictures = picturesOf(level);
                else collect();
            } catch (...) {
                errors[pass] = std::current_exception();
            }
        });
        for (auto& failure : errors)
            if (failure) std::rethrow_exception(failure);
    } else {
        level.validate();
        collect();
        pictures = picturesOf(level);
    }
    images.merge(pictures);
    auto& d = *data;
    d.clearTiles();
    d.sliceUploads = d.jobs != nullptr;
    d.jobs = &jobs, d.exact = level.look.exact, d.lively = level.look.lively;
    std::set<std::string> grounds;
    for (auto& o : level.objects)
        if (o.terrain && hasMaps(*o.terrain)) {
            const auto key = Data::mapsKey(*o.terrain);
            if (grounds.insert(key).second && !d.layerPictures.contains(key))
                d.startMaps(key, o.terrain->layers);
        }
    std::erase_if(d.layerPictures, [&](auto& m) { // A job that runs still ends before its files go.
        if (grounds.contains(m.first) || m.second.job.valid())
            return false;
        if (bgfx::isValid(m.second.texture))
            bgfx::destroy(m.second.texture);
        d.failed.erase(m.first);
        return true;
    });
    d.alwaysLarge = std::move(large);
    // AQUA changes its working folder when a project opens, maybe before a job starts.
    auto whole = [](const std::string& key) { return key.empty() || key[0] == '@' ? key : withRole(std::filesystem::absolute(roleOf(key).first).string(), roleOf(key).second); };
    for (auto& key : meshes)
        if (!d.loaded(key) && !d.meshJobs.contains(key)) {
            d.failed.erase(key); // A new request retries an earlier failure.
            d.stamps[key] = stamp(key);
            d.meshJobs.emplace(key, jobs.run([key = whole(key)] { return loadDetailed(key); }));
        }
    const auto fresh = size_t(std::ranges::count_if(images, [&](auto& key) { return !d.images.contains(key); }));
    int most = d.largestTexture; // Many at once begin small when they do not fit all. pickSizes makes the near ones larger.
    for (const size_t limit = d.mostTextures(), used = std::min(limit, d.textureBytes()); fresh && most > 64 && Data::roughly(most) * fresh > limit - used;)
        most /= 2;
    for (auto& key : images)
        if (!d.images.contains(key) && !d.imageJobs.contains(key) && !key.starts_with(monitorImage)) { // monitor() makes those.
            d.failed.erase(key);
            d.stamps[key] = stamp(key);
            d.imageJobs.emplace(key, jobs.run([key = whole(key), most = d.alwaysLarge.contains(key) ? 1 << 20 : most, blocks = Data::canCompress()] { return Data::loadPicture(key, most, blocks); }));
        }
    auto prune = [](auto& cache, auto& keep) {
        for (auto it = cache.begin(); it != cache.end();) {
            if (keep.contains(it->first)) {
                ++it;
                continue;
            }
            bgfx::destroy(it->second);
            it = cache.erase(it);
        }
    };
    std::erase_if(d.impostors, [&](auto& p) {
        auto& i = p.second;
        if (meshes.contains(i.model) && std::all_of(i.images.begin(), i.images.end(), [&](auto& key) { return images.contains(key); }))
            return false;
        d.release(i);
        return true;
    });
    std::erase_if(d.shapes, [&](auto& p) { return !meshes.contains(p.first); });
    std::erase_if(d.triangles, [&](auto& p) { return !meshes.contains(p.first); });
    std::erase_if(d.bounds, [&](auto& p) { return !meshes.contains(p.first); });
    prune(d.models, meshes);
    std::erase_if(d.dynamics, [&](auto& p) {
        if (meshes.contains(p.first))
            return false;
        bgfx::destroy(p.second.buffer);
        return true;
    });
    std::erase_if(d.posed, [&](auto& p) { return !meshes.contains(p.first); });
    std::erase_if(d.skins, [&](auto& p) {
        if (meshes.contains(p.first))
            return false;
        d.release(p.second);
        return true;
    });
    std::erase_if(d.monitors, [&](auto& m) {
        if (images.contains(m.first))
            return false;
        d.releaseMonitor(m.second);
        return true;
    });
    prune(d.images, images);
    std::erase_if(d.stamps, [&](auto& p) { return !meshes.contains(p.first) && !images.contains(p.first); });
    std::erase_if(d.failed, [&](auto& p) { return !meshes.contains(p.first) && !images.contains(p.first) && !grounds.contains(p.first); });
    d.wantedMeshes = std::move(meshes);
    std::erase_if(d.sized, [&](auto& p) { return !images.contains(p.first); });
    d.wantedImages = std::move(images);
    sky(level, jobs);
}
void Lighting::sky(const Level& level, Jobs& jobs) {
    auto& d = *data;
    d.jobs = &jobs;
    const auto side = d.sideOf(level);
    const auto key = d.skyKey(level, side);
    if (key == d.wantedEnv && (key == d.envKey || d.envJob.valid()))
        return;
    d.wantedEnv = key, d.wantedSide = side;
    d.nextSky.reset();
    if (key == d.envKey || key == d.envJobKey)
        return;
    if (d.envJob.valid() && key.starts_with("@sky") && d.envJobKey.starts_with("@sky")) { // Show that one first: a sky that always changes would never be ready.
        d.nextSky.emplace();
        d.nextSky->zenith = level.zenith, d.nextSky->horizon = level.horizon, d.nextSky->ground = level.ground;
    } else
        d.startSky(level);
}
void Lighting::air(const Air& air) {
    auto& d = *data;
    d.air = air;
    std::erase_if(d.rings, [&](auto& r) {
        const bool gone = std::ranges::none_of(air.ripples, [&](auto& a) { return a->object == r.first; });
        if (gone)
            bgfx::destroy(r.second.map);
        return gone;
    });
    for (auto& a : air.ripples) {
        auto it = d.rings.find(a->object);
        if (it == d.rings.end())
            it = d.rings.emplace(a->object, Data::Rings{bgfx::createTexture2D(Ripples::cells, Ripples::cells, false, 1, bgfx::TextureFormat::R16F), a->version - 1, 0, 0}).first;
        it->second.x = a->middleX(), it->second.z = a->middleZ();
        if (std::exchange(it->second.seen, a->version) == a->version)
            continue;
        auto* memory = bgfx::alloc(Ripples::cells * Ripples::cells * 2);
        std::ranges::transform(a->height, reinterpret_cast<uint16_t*>(memory->data), [](float h) { return bx::halfFromFloat(h); });
        bgfx::updateTexture2D(it->second.map, 0, 0, 0, 0, Ripples::cells, Ripples::cells, memory);
    }
    if (!air.tracks)
        return;
    auto& t = *air.tracks;
    if (!bgfx::isValid(d.tracks))
        d.tracks = bgfx::createTexture2D(Tracks::cells, Tracks::cells, false, 1, bgfx::TextureFormat::RG8);
    constexpr int side = Tracks::tileCells;
    for (int k = 0; k < Tracks::tiles * Tracks::tiles; k++)
        if (d.tracksSeen[k] != t.changed[k]) {
            d.tracksSeen[k] = t.changed[k];
            const int x = k % Tracks::tiles * side, y = k / Tracks::tiles * side;
            auto* memory = bgfx::alloc(side * side * 2);
            for (int row = 0; row < side; row++)
                std::copy_n(&t.marks[(size_t(y + row) * Tracks::cells + size_t(x)) * 2], side * 2, memory->data + row * side * 2);
            bgfx::updateTexture2D(d.tracks, 0, 0, uint16_t(x), uint16_t(y), side, side, memory);
        }
}
uint16_t Lighting::pictureOf(const std::string& file) const {
    auto it = data->images.find(file);
    return it == data->images.end() ? UINT16_MAX : it->second.idx;
}
void Lighting::particles(std::vector<Particles> emitters) {
    data->particles = std::move(emitters);
    std::erase_if(data->clouds, [&](auto& c) {
        const bool gone = std::ranges::none_of(data->particles, [&](auto& p) { return p.cloud && p.cloud->id == c.first; });
        if (gone)
            Data::release(c.second);
        return gone;
    });
}
void Lighting::meshes(std::map<size_t, std::vector<LitVertex>> objects) {
    auto& d = *data;
    std::erase_if(d.worn, [&](auto& w) {
        if (objects.contains(w.first))
            return false;
        bgfx::destroy(w.second.buffer);
        return true;
    });
    for (auto& [i, v] : objects) {
        auto& w = d.worn[i];
        if (v.size() > w.capacity) {
            if (bgfx::isValid(w.buffer))
                bgfx::destroy(w.buffer);
            w.buffer = bgfx::createDynamicVertexBuffer(uint32_t(v.size()), d.layout), w.capacity = uint32_t(v.size());
        }
        w.count = uint32_t(v.size()), w.bounds = boundsOf(v);
        bgfx::update(w.buffer, 0, bgfx::copy(v.data(), uint32_t(v.size() * sizeof(LitVertex))));
    }
}
void Lighting::sprites(std::vector<Sprites> pictures) { data->sprites = std::move(pictures); }
void Lighting::lamps(std::vector<Light> lights) { data->lamps = std::move(lights); }
void Lighting::setMesh(const std::string& key, std::vector<LitVertex> v, bool detail) {
    if (key.size() < 2 || key[0] != '@' || findShape(key) || v.empty() || v.size() % 3)
        throw std::invalid_argument("A mesh made in code needs whole triangles and its own @ name: " + key);
    auto count = uint32_t(v.size());
    data->upload(key, detail ? withDetail(std::move(v)) : DetailedMesh{std::move(v), {{0, count, 0}}, {}});
}
void Lighting::updateMesh(const std::string& key, std::span<const LitVertex> v) {
    auto& d = *data;
    if (key.size() < 2 || key[0] != '@' || d.models.contains(key) || v.empty() || v.size() % 3)
        throw std::invalid_argument("A changing mesh needs whole triangles and its own @ name: " + key);
    auto it = d.dynamics.find(key);
    if (it == d.dynamics.end()) {
        auto h = bgfx::createDynamicVertexBuffer(uint32_t(v.size()), d.layout);
        if (!bgfx::isValid(h))
            throw std::runtime_error("Mesh upload failed: " + key);
        it = d.dynamics.emplace(key, Data::Dynamic{h, uint32_t(v.size()), 0}).first;
    }
    if (v.size() > it->second.capacity)
        throw std::invalid_argument("The mesh grew past its first size: " + key);
    it->second.count = uint32_t(v.size());
    d.posed.erase(key);
    bgfx::update(it->second.buffer, 0, bgfx::copy(v.data(), uint32_t(v.size_bytes())));
    d.bounds[key] = boundsOf({v.begin(), v.end()});
}
void Lighting::setImage(const std::string& key, const Image& image) {
    if (key.size() < 2 || key[0] != '@' || key == "@normal" || image.width < 1 || image.height < 1 ||
        image.pixels.size() != size_t(image.width) * image.height * 4)
        throw std::invalid_argument("An image made in code needs RGBA pixels and its own @ name: " + key);
    auto bytes = mipmaps(image).pixels;
    auto h = bgfx::createTexture2D(uint16_t(image.width), uint16_t(image.height), true, 1, bgfx::TextureFormat::RGBA8,
                                   BGFX_SAMPLER_MIN_ANISOTROPIC | BGFX_SAMPLER_MAG_ANISOTROPIC,
                                   bgfx::copy(bytes.data(), uint32_t(bytes.size())));
    if (!bgfx::isValid(h))
        throw std::runtime_error("Texture upload failed: " + key);
    if (auto old = data->images.find(key); old != data->images.end())
        bgfx::destroy(old->second);
    data->clearTiles();
    data->images[key] = h, data->imageBytes[key] = bytes.size();
    data->forget(key);
}
size_t Lighting::poll() {
    ENGINE_PROFILE("Upload assets");
    auto& d = *data;
    auto ready = [](auto& job) { return job.wait_for(std::chrono::seconds(0)) == std::future_status::ready; };
    size_t meshes = 0, images = 0;
    bool finished = false;
    // Finish at least one ready resource. Individual GPU uploads cannot be preempted.
    const auto start = Data::Clock::now();
    const auto full = [&] {
        return d.sliceUploads && finished && (meshes + images >= 12 || Data::elapsed(start) >= 1.5);
    };
    for (auto it = d.meshJobs.begin(); it != d.meshJobs.end() && !full();) {
        if (!ready(it->second)) {
            ++it;
            continue;
        }
        auto key = it->first;
        auto job = std::move(it->second);
        it = d.meshJobs.erase(it);
        finished = true;
        try {
            auto v = job.get();
            if (!d.wantedMeshes.contains(key))
                continue; // The level stopped using it while it loaded.
            d.upload(key, std::move(v));
            meshes++;
        } catch (const std::exception& e) {
            d.failed[key] = e.what();
            error("assets", "{}", e.what());
        }
    }
    auto limit = bgfx::getCaps()->limits.maxTextureSize;
    bool resized = false;
    for (auto it = d.imageJobs.begin(); it != d.imageJobs.end() && !full();) {
        if (!ready(it->second) || (resized && d.images.contains(it->first))) { // One new size in a frame, as large ones take long.
            ++it;
            continue;
        }
        auto key = it->first;
        auto job = std::move(it->second);
        it = d.imageJobs.erase(it);
        finished = true;
        try {
            d.coming.erase(key);
            auto [img, sizes, blocks, pixelArt] = job.get();
            if (!d.wantedImages.contains(key))
                continue;
            if (img.width < 1 || img.height < 1 || uint32_t(img.width) > limit || uint32_t(img.height) > limit)
                throw std::runtime_error("Texture size unsupported by this GPU: " + key);
            using Pixels = decltype(img.pixels);
            const size_t size = img.pixels.size();
            auto* pixels = new Pixels(std::move(img.pixels)); // Not copied: 89 MB for 4096 x 4096.
            auto h = bgfx::createTexture2D(uint16_t(img.width), uint16_t(img.height), true, 1,
                                           blocks ? bgfx::TextureFormat::BC7 : bgfx::TextureFormat::RGBA8,
                                           pixelArt && sizes.size() < 2 ? BGFX_SAMPLER_MAG_POINT : 0, // Pixel art stays sharp.
                                           bgfx::makeRef(pixels->data(), uint32_t(pixels->size()), [](void*, void* p) { delete static_cast<Pixels*>(p); }, pixels));
            if (!bgfx::isValid(h))
                throw std::runtime_error("Texture upload failed: " + key);
            d.imageBytes[key] = size;
            if (sizes.size() > 1)
                d.sized[key].files = std::move(sizes);
            if (auto s = d.sized.find(key); s != d.sized.end())
                s->second.now = std::max(img.width, img.height);
            if (auto old = d.images.find(key); old != d.images.end()) { // Another size of the same picture.
                bgfx::destroy(old->second);
                old->second = h, resized = true;
                continue;
            }
            d.images.emplace(key, h);
            d.forget(key);
            images++;
        } catch (const std::exception& e) {
            d.failed[key] = e.what();
            d.sized.erase(key); // Not again in each frame.
            error("assets", "{}", e.what());
        }
    }
    for (auto& [key, m] : d.layerPictures) {
        if (full()) break;
        if (!m.job.valid() || !ready(m.job))
            continue;
        finished = true;
        try {
            const auto maps = m.job.get();
            const auto format = maps.blocks ? bgfx::TextureFormat::BC5 : bgfx::TextureFormat::RG8;
            auto h = bgfx::createTexture2D(uint16_t(maps.size), uint16_t(maps.size), true, 8, format, BGFX_SAMPLER_MIN_ANISOTROPIC | BGFX_SAMPLER_MAG_ANISOTROPIC);
            if (!bgfx::isValid(h))
                throw std::runtime_error("The maps of terrain layers do not fit this graphics card");
            for (uint16_t slice = 0; slice < 8; slice++) {
                size_t at = 0;
                for (int side = maps.size, mip = 0; side; side /= 2, mip++) {
                    const size_t bytes = maps.blocks ? size_t((side + 3) / 4) * size_t((side + 3) / 4) * 16 : size_t(side) * size_t(side) * 2;
                    bgfx::updateTexture2D(h, slice, uint8_t(mip), 0, 0, uint16_t(side), uint16_t(side), bgfx::copy(&maps.slices[slice][at], uint32_t(bytes)));
                    at += bytes;
                }
            }
            if (bgfx::isValid(m.texture))
                bgfx::destroy(m.texture);
            m.texture = h, m.bytes = maps.bytes(), images++;
            d.forget(key);
        } catch (const std::exception& e) { // The layers show without them.
            d.failed[key] = e.what();
            error("assets", "{}", e.what());
        }
    }
    d.pickSizes();
    if (d.envJob.valid() && ready(d.envJob)) {
        auto key = std::exchange(d.envJobKey, {});
        finished = true;
        try {
            auto e = d.envJob.get();
            if (key == d.wantedEnv || d.nextSky) {
                std::vector<uint16_t> halves;
                for (auto& mip : e.mips)
                    for (float f : mip.rgba)
                        halves.push_back(bx::halfFromFloat(f));
                auto& top = e.mips.front();
                auto t = bgfx::createTexture2D(uint16_t(top.width), uint16_t(top.height), true, 1,
                                               bgfx::TextureFormat::RGBA16F, BGFX_SAMPLER_V_CLAMP,
                                               bgfx::copy(halves.data(), uint32_t(halves.size() * 2)));
                if (!bgfx::isValid(t))
                    throw std::runtime_error("Environment upload failed");
                if (bgfx::isValid(d.env))
                    bgfx::destroy(d.env);
                d.env = t, d.envBytes = halves.size() * 2;
                for (int k = 0; k < 9; k++)
                    for (int c = 0; c < 3; c++)
                        d.sh[k][c] = e.sh[k][c];
                d.envKey = key;
                d.envMade = std::make_shared<const Environment>(std::move(e));
                if (!key.starts_with("@sky"))
                    info("assets", "Built environment {}", key);
            }
        } catch (const std::exception& e) {
            d.failed[key] = e.what();
            d.envKey = key; // Keep the flat stand-in. A new request with another key retries.
            if (bgfx::isValid(d.env))
                bgfx::destroy(d.env);
            d.env = BGFX_INVALID_HANDLE, d.envMade.reset();
            d.flatLighting();
            error("assets", "{}", e.what());
        }
        if (d.nextSky)
            d.startSky(Level(*d.nextSky));
    }
    if (finished) d.clearTiles();
    if (meshes || images)
        info("assets", "Uploaded {} meshes and {} images", meshes, images);
    if (finished && d.meshJobs.empty() && d.imageJobs.empty())
        releaseImports(); // The batch is done. Free the parsed glTF files.
    return pending();
}
size_t Lighting::reload(const Level& level, Jobs& jobs) {
    data->invalidate();
    ENGINE_PROFILE("Check asset files");
    auto& d = *data;
    size_t changed = 0;
    for (auto& [key, time] : d.stamps) {
        if (d.meshJobs.contains(key) || d.imageJobs.contains(key) || stamp(key) == time)
            continue;
        if (auto it = d.models.find(key); it != d.models.end()) {
            bgfx::destroy(it->second);
            d.models.erase(it);
            d.triangles.erase(key);
            d.bounds.erase(key);
            d.shapes.erase(key);
        }
        if (auto it = d.images.find(key); it != d.images.end() && !sourceFile(key).empty()) {
            bgfx::destroy(it->second);
            d.images.erase(it);
        }
        d.forget(key);
        info("assets", "Reloading {}", key);
        changed++;
    }
    d.jobs = &jobs;
    for (auto& [key, m] : d.layerPictures)
        if (!m.job.valid() && std::ranges::any_of(m.stamps, [](auto& s) { return stamp(s.first) != s.second; }))
            d.startMaps(key, std::array(m.layers)), changed++;
    if (changed) {
        request(level, jobs);
        d.roomFiles = std::make_shared<RoomFiles>();
        for (auto& [i, room] : d.litRooms)
            room.state = 0;
    }
    for (auto it = d.owns.begin(); it != d.owns.end();) {
        const auto times = Data::ownTimes(it->first);
        const auto file = times[0] != it->second.times[0] || times[1] != it->second.times[1] ? it->first : "";
        ++it;
        if (!file.empty())
            forgetSurface(file);
    }
    if (!level.environment.empty() && d.wantedEnv == d.skyKey(level, d.sideOf(level)) && !d.envJob.valid() && d.timeOf(level.environment) != d.envTime) {
        info("assets", "Reloading {}", level.environment);
        d.jobs = &jobs, d.startSky(level), changed++;
    }
    return changed;
}
std::set<std::string> Lighting::oldSurfaces() const { return data->oldOwns; }
void Lighting::forgetSurface(const std::string& file) {
    data->oldOwns.erase(file);
    if (auto it = data->owns.find(file); it != data->owns.end())
        Data::freeOwn(it->second), data->owns.erase(it);
}
size_t Lighting::pending() const {
    return data->meshJobs.size() + data->imageJobs.size() + data->builds() + size_t(std::ranges::count_if(data->layerPictures, [](auto& m) { return m.second.job.valid(); }));
}
bool Lighting::skyWaits() const { return data->envJob.valid(); }
void Lighting::show(View view) {
    if (view >= View::Count)
        throw std::invalid_argument("Unknown view");
    data->show = view;
}
void Lighting::voxels(std::map<size_t, std::shared_ptr<const Voxels>> objects) { data->dug = std::move(objects); }
void Lighting::push(std::vector<std::array<float, 4>> places) {
    for (size_t i = 0; i < 8; i++)
        std::ranges::copy(i < places.size() ? places[i] : std::array<float, 4>{}, data->pushes[i]);
    data->newFeet |= data->feet != places;
    data->feet = std::move(places);
}
void Lighting::horizon(bool enabled) { data->useHorizon = enabled; }
void Lighting::occlusion(bool enabled) { data->occlude = enabled; }
void Lighting::impostorOcclusion(bool enabled) {
    data->occludeImpostors = enabled;
}
void Lighting::detail(float pixels) {
    if (!(pixels >= 0 && pixels <= 100))
        throw std::invalid_argument("Detail is an error from 0 to 100 pixels");
    data->detail = pixels;
}
Lighting::Detail Lighting::detailOf(size_t object) const { return object < data->details.size() ? data->details[object] : Detail{}; }
void Lighting::mark(std::vector<size_t> objects) { data->marked = std::move(objects); }
void Lighting::forceDetail(std::optional<std::pair<size_t, int>> step) { data->forced = step; }
void Lighting::grass(GrassSettings settings, float seconds, bool wind) {
    if (settings.density < 0 || settings.density > 100 || !(settings.height >= .25f && settings.height <= 3) ||
        !(settings.width >= .25f && settings.width <= 3) || !std::isfinite(seconds))
        throw std::invalid_argument("Invalid grass settings");
    data->grass = settings;
    data->grassUniform[0] = settings.height;
    data->grassUniform[1] = settings.width;
    data->grassUniform[2] = seconds;
    data->grassUniform[3] = wind ? 1.f : 0.f;
}
Lighting::CoverStats Lighting::coverStats() const {
    CoverStats out;
    for (auto& [i, g] : data->grown)
        out.plants += g.field.roots.size(), out.tiles += g.tiles.size(), out.made += g.made, out.growMs = std::max(out.growMs, g.growMs), out.joinMs = std::max(out.joinMs, g.joinMs),
            out.bytes += g.field.roots.size() * (sizeof(Data::Ground::Root) + 48 + sizeof(CoverPlant));
    return out;
}
bool Lighting::hasGrass() const {
    return std::any_of(data->shapes.begin(), data->shapes.end(), [](auto& p) { return !p.second.grassCounts.empty(); });
}
void Lighting::textureQuality(int size) { data->largestTexture = size; }
void Lighting::textureMemory(size_t bytes) { data->textureLimit = bytes; }
float DrawnSize::next(double ms, double goal) {
    constexpr int fewest = 10, most = 20;
    if (ms <= 0 || goal <= 0)
        return float(steps) / most;
    if (wait) { // The time belongs to a picture of some frames ago.
        wait--, usual = ms;
        return float(steps) / most;
    }
    usual += (ms - usual) * .2;
    // The time grows at most with the number of pixels. So a step up that fits by that rule never has to be taken back.
    const double larger = usual * (steps + 1) * (steps + 1) / (steps * steps);
    calm = steps < most && larger < .85 * goal ? calm + 1 : 0;
    if (usual > .95 * goal && steps > fewest)
        steps = std::clamp(int(steps * std::sqrt(.85 * goal / usual)), fewest, steps - 1), wait = 8, calm = 0;
    else if (calm > 45)
        steps++, wait = 8, calm = 0;
    return float(steps) / most;
}
void Lighting::hold(float framesPerSecond) {
    if (!(framesPerSecond >= 10 && framesPerSecond <= 1000))
        throw std::invalid_argument("Invalid frame rate");
    data->held = framesPerSecond;
}
float Lighting::drawnSize() const { return data->drawn; }
void Lighting::graphics(const GraphicsSettings& levels) {
    for (auto& o : graphicsOptions)
        if (levels.*o.value < 0 || levels.*o.value > o.highest())
            throw std::invalid_argument(std::string("Invalid graphics level: ") + o.key);
    data->graphics = levels;
    if (const int size = levels.lamps > 2 ? 1024 : 512; size != data->lampSize) { // drawLamps makes the maps again.
        if (bgfx::isValid(data->lampShadow))
            bgfx::destroy(data->lampShadow);
        data->lampShadow = BGFX_INVALID_HANDLE, data->lampSize = size, data->lampDrawn.clear();
    }
}
int Lighting::textureSize(const std::string& key) const {
    auto s = data->sized.find(key);
    return s == data->sized.end() ? 0 : s->second.now;
}
void Lighting::fullTextureDistance(float meters) {
    if (!(meters >= 0 && std::isfinite(meters)))
        throw std::invalid_argument("Texture distance must be finite and nonnegative");
    data->textureDistance = meters;
}
void Lighting::reusePlants(bool enabled) {
    if (enabled != data->reusePlants)
        data->invalidate();
    data->reusePlants = enabled;
}
void Lighting::reuseFarSun(bool enabled) { data->reuseFar = enabled; }
void Lighting::reuseSun(bool enabled) {
    if (enabled != data->reuseSun)
        data->invalidate();
    data->reuseSun = enabled;
}
void Lighting::plantsOnCard(size_t from) { data->cardFrom = bgfx::getCaps()->supported & BGFX_CAPS_COMPUTE && bgfx::getCaps()->supported & BGFX_CAPS_DRAW_INDIRECT ? from : SIZE_MAX; }
void Lighting::plantLimit(size_t count) {
    data->plantLimit = count;
}
std::optional<Lighting::MeshInfo> Lighting::mesh(const std::string& key) const {
    auto box = data->bounds.find(key);
    if (box == data->bounds.end())
        return {};
    auto &c = box->second.center, &e = box->second.extent;
    auto moving = data->dynamics.find(key);
    auto posed = data->posed.find(key);
    auto vertices = posed != data->posed.end() ? posed->second.skin->levels[0].count : moving != data->dynamics.end() ? moving->second.count : data->triangles.at(key).size();
    MeshInfo out{{c[0], c[1], c[2]}, {e[0], e[1], e[2]}, vertices / 3, {}};
    if (auto s = data->shapes.find(key); s != data->shapes.end())
        for (auto& l : s->second.levels)
            out.levels.push_back({l.count / 3, l.error});
    return out;
}
std::vector<MemoryUse> Lighting::memory() const {
    auto& d = *data;
    std::vector<MemoryUse> out;
    for (auto& [key, image] : d.images)
        if (auto it = d.imageBytes.find(key); it != d.imageBytes.end())
            out.push_back({"Picture", d.sized.contains(key) ? std::format("{}, {} pixels", key, d.sized.at(key).now) : key, it->second, true});
    for (auto& [key, model] : d.models)
        if (auto it = d.meshBytes.find(key); it != d.meshBytes.end())
            out.push_back({"Mesh", key, it->second, true});
    for (auto& [key, mesh] : d.triangles)
        out.push_back({"Mesh", key, mesh.capacity() * sizeof(LitVertex), false}); // For the mouse and for impostors.
    for (auto& [key, mesh] : d.dynamics)
        out.push_back({"Mesh", key, mesh.capacity * sizeof(LitVertex), true});
    if (d.envBytes)
        out.push_back({"Surroundings", d.envKey, d.envBytes, true});
    return out;
}
std::map<std::string, std::string> Lighting::failures() const { return data->failed; }
void Lighting::prepare(const Level& level, Jobs& jobs) {
    data->invalidate();
    data->beach.last=-1;
    ENGINE_PROFILE("Prepare assets");
    request(level, jobs);
    data->sliceUploads = false; // Synchronous loading must drain the whole batch.
    for (auto& [key, job] : data->meshJobs)
        job.wait();
    for (auto& [key, job] : data->imageJobs)
        job.wait();
    for (auto& [key, m] : data->layerPictures)
        if (m.job.valid())
            m.job.wait();
    do { // A sky that waits for another starts in poll.
        if (data->envJob.valid())
            data->envJob.wait();
        poll();
    } while (data->envJob.valid());
    for (auto& [key, message] : data->failed)
        if (data->wantedMeshes.contains(key) || data->wantedImages.contains(key) || key == data->wantedEnv)
            throw std::runtime_error(message);
}
static bool shown(const Level& level, size_t i) {
    for (int p = int(i); p >= 0; p = level.objects.at(size_t(p)).parent)
        if (!level.objects[size_t(p)].visible)
            return false;
    return true;
}
std::optional<Vec3> Lighting::corner(const Level& level, std::span<const Matrix> poses, Vec3 eye, Vec3 ray, float reach, bool flat, const std::function<bool(size_t)>& of) const {
    const Vec3 way = unit(ray, {0, 0, 1});
    std::vector<std::pair<float, Vec3>> found; // How far beside the ray, and where.
    for (size_t i = 0; i < poses.size(); i++) {
        auto mesh = data->triangles.find(level.objects[i].model);
        if (mesh == data->triangles.end() || level.objects[i].terrain || data->laid.contains(i) || !of(i) || !shown(level, i))
            continue;
        const auto to = [&](const bx::Vec3& p) { // Its way along the ray and beside it.
            const Vec3 off = Vec3{p.x, p.y, p.z} - eye;
            const float along = dot(off, way);
            return std::pair{along, length(off - way * along)};
        };
        if (auto box = data->bounds.find(mesh->first); box != data->bounds.end()) {
            auto &c = box->second.center, &e = box->second.extent;
            float radius = 0;
            for (int k = 0; k < 3; k++)
                radius += e[k] * length(Vec3{poses[i].m[k * 4], poses[i].m[k * 4 + 1], poses[i].m[k * 4 + 2]});
            const auto [along, beside] = to(bx::mul(bx::Vec3{c[0], c[1], c[2]}, poses[i].m));
            if (along + radius < 0 || beside - radius > reach * (flat ? 1 : along + radius))
                continue;
        }
        for (auto& v : mesh->second) {
            const auto p = bx::mul(vec(v.pos), poses[i].m);
            const auto [along, beside] = to(p);
            if (along > .01f && beside <= reach * (flat ? 1 : along))
                found.push_back({beside / (flat ? 1 : along), {p.x, p.y, p.z}});
        }
    }
    std::ranges::sort(found, {}, [](auto& f) { return f.first; });
    int tried = 0;
    for (size_t k = 0; k < found.size() && tried < 8; k++) {
        const Vec3 at = found[k].second, from = flat ? at - way * dot(at - eye, way) : eye;
        if (k && length(at - found[k - 1].second) < 1e-5f)
            continue; // The triangles of a mesh share it.
        tried++;
        float first = 1;
        if (!pick(level, poses, from, at - from, &first, nullptr, of) || first > .999f)
            return at;
    }
    return {};
}
std::optional<size_t> Lighting::pick(const Level& level, std::span<const Matrix> poses, Vec3 eye,
                                     Vec3 ray, float* distance, Vec3* normal, const std::function<bool(size_t)>& of) const {
    if (poses.size() != level.objects.size())
        throw std::invalid_argument("Invalid pose count");
    level.validate();
    float closest = INFINITY;
    std::optional<size_t> found;
    auto face = [&](const Matrix& m, bx::Vec3 a, bx::Vec3 b, bx::Vec3 c) { // Three points of the surface.
        if (!normal)
            return;
        a = bx::mul(a, m.m), b = bx::mul(b, m.m), c = bx::mul(c, m.m);
        const auto n = bx::cross(bx::sub(b, a), bx::sub(c, a));
        *normal = unit({n.x, n.y, n.z}, {0, 1, 0});
        if (dot(*normal, ray) > 0)
            *normal = *normal * -1.f;
    };
    for (size_t i = 0; i < poses.size(); i++) {
        if ((of && !of(i)) || !shown(level, i))
            continue;
        auto& terrain = level.objects[i].terrain;
        auto own = data->laid.find(i); // A stand-in is not there for the hand.
        const bool road = own != data->laid.end() && own->second.file.empty();
        if (!terrain && !road && !data->triangles.contains(level.objects[i].model))
            continue;
        Matrix inverse;
        bx::mtxInverse(inverse.m, road ? own->second.place.m : poses[i].m);
        auto origin = bx::mul(vec(eye), inverse.m);
        // Keep the inverse-transformed ray unnormalized so distances compare across scales.
        auto direction = bx::sub(bx::mul(bx::add(vec(eye), vec(ray)), inverse.m), origin);
        if (auto* picture = findPicture(level.objects[i])) { // As they cover each other, see drawColor.
            const float layer = valueOf(*picture, "layer", 0) * (level.plane == Plane::None ? 0 : 1);
            if (auto hit = hitPicture(level.objects[i], *picture, {origin.x, origin.y, origin.z}, {direction.x, direction.y, direction.z}); hit && *hit - layer <= closest)
                found = i, closest = *hit - layer;
            continue;
        }
        if (terrain) {
            if (auto hit = terrain->raycast({origin.x, origin.y, origin.z}, {direction.x, direction.y, direction.z}); hit && *hit < closest) {
                found = i, closest = *hit;
                const float x = origin.x + direction.x * *hit, z = origin.z + direction.z * *hit, step = terrain->size / terrain->cells;
                face(poses[i], {x, terrain->height(x, z), z}, {x + step, terrain->height(x + step, z), z}, {x, terrain->height(x, z + step), z + step});
            }
            continue;
        }
        if (auto box = data->bounds.find(level.objects[i].model); !road && box != data->bounds.end()) { // Most objects end here, before their triangles.
            float from = 0, to = closest;
            for (int k = 0; k < 3; k++) {
                const float at = (&origin.x)[k], way = (&direction.x)[k], c = box->second.center[k], e = box->second.extent[k] * 1.001f + 1e-4f;
                if (std::abs(way) < 1e-12f) {
                    if (std::abs(at - c) > e)
                        to = -1;
                    continue;
                }
                const float a = (c - e - at) / way, b = (c + e - at) / way;
                from = std::max(from, std::min(a, b)), to = std::min(to, std::max(a, b));
            }
            if (from > to)
                continue;
        }
        std::vector<LitVertex> pieces; // Of a Voxels.
        if (road)
            for (auto& c : own->second.chunks)
                if (c.mesh)
                    pieces.insert(pieces.end(), c.mesh->begin(), c.mesh->end());
        auto& mesh = !pieces.empty() ? pieces : road ? own->second.mesh : data->triangles.at(level.objects[i].model); // Loaded meshes only, checked above.
        for (size_t t = 0; t < mesh.size(); t += 3) {
            auto a = vec(mesh[t].pos);
            auto ab = bx::sub(vec(mesh[t + 1].pos), a), ac = bx::sub(vec(mesh[t + 2].pos), a);
            auto cross = bx::cross(direction, ac);
            float det = bx::dot(ab, cross);
            if (std::abs(det) < 1e-8f)
                continue;
            auto offset = bx::sub(origin, a);
            float u = bx::dot(offset, cross) / det;
            if (u < 0 || u > 1)
                continue;
            auto q = bx::cross(offset, ab);
            float v = bx::dot(direction, q) / det;
            if (v < 0 || u + v > 1)
                continue;
            float hit = bx::dot(ac, q) / det;
            if (hit > 0 && hit < closest) {
                found = i;
                closest = hit;
                face(road ? own->second.place : poses[i], a, vec(mesh[t + 1].pos), vec(mesh[t + 2].pos));
            }
        }
    }
    if (found && distance)
        *distance = closest;
    return found;
}
Stats Lighting::draw(const Level& level, std::span<const Matrix> poses, const Camera& cam, uint16_t w,
                     uint16_t h, uint16_t first, bool clear) {
    if (!w || !h || first + 3 >= bgfx::getCaps()->limits.maxViews)
        throw std::invalid_argument("Invalid lighting viewport");
    data->fog[0] = 0;
    data->invalidate();
    data->view = View::Shaded;
    data->updateGrounds(level, poses);
    data->after = false;
    data->gather(level, poses, cam, w, h, false);
    auto casters = drawShadows(level, poses, first);
    auto stats = drawColor(level, poses, cam, w, h, uint16_t(first + 3), clear, false, UINT16_MAX);
    stats.draws += casters;
    return stats;
}
uint32_t Lighting::drawShadows(const Level& level, std::span<const Matrix> poses, uint16_t first) {
    ENGINE_PROFILE("Shadow cascades");
    if (poses.size() != level.objects.size())
        throw std::invalid_argument("Invalid transform count");
    auto& d = *data;
    uint32_t draws = 0;
    d.pickPlants(first); // The scene needs the lists even on a shadow hit.
    if (d.reuseSun) {
        const auto start = d.sample ? Data::Clock::now() : Data::Clock::time_point{};
        const bool hit = d.sameSun(level, poses);
        if (d.sample) {
            d.sample->reusedSun = hit;
            d.sample->validationMs += Data::elapsed(start);
        }
        if (hit) {
            // Compute can still execute in this view. Do not clear the preserved atlas.
            bgfx::setViewClear(first, BGFX_CLEAR_NONE);
            return 0;
        }
    }
    const bool cache = level.shadows && !d.reuseSun && !d.current && !d.plain;
    if (!cache) d.clearTiles();
    if (d.keepFar) d.tiles[2].tracked = false;
    bool retained[3]{};
    const auto maps = uint16_t(d.keepFar ? 2 : 3);
    if (d.keepFar)
        bgfx::setViewClear(uint16_t(first + 2), BGFX_CLEAR_NONE);
    else
        d.farDrawn = d.farNext;
    for (uint16_t c = 0; c < maps; c++) {
        auto view = uint16_t(first + c);
        if (cache && d.sameTile(c, level, poses)) {
            retained[c] = true;
            bgfx::setViewClear(view, BGFX_CLEAR_NONE);
            continue;
        }
        bgfx::setViewName(view, c == 0 ? "Sun cascade 0" : c == 1 ? "Sun cascade 1" : "Sun cascade 2");
        bgfx::setViewRect(view, uint16_t(c * resolution), 0, resolution, resolution);
        bgfx::setViewFrameBuffer(view, d.layered ? d.fixedSun : d.shadow);
        bgfx::setViewClear(view, BGFX_CLEAR_DEPTH, 0u, 1.f);
        Matrix identity;
        bgfx::setViewTransform(view, identity.m, d.cascadeVP[c].m);
        bgfx::touch(view);
    }
    if (d.sample && !d.layered && retained[0] && retained[1] && (d.keepFar || retained[2]))
        d.sample->reusedSun = true;
    if (level.shadows)
        for (uint16_t c = 0; c < maps; c++)
            if (!retained[c]) draws += drawCasters(level, poses, uint16_t(first + c), c);
    if (d.layered) {
        // Restore pristine depth every frame so a moving caster leaves no trail.
        bgfx::blit(uint16_t(first + 3), {.handle = bgfx::getTexture(d.shadow)}, {.handle = bgfx::getTexture(d.fixedSun)});
        d.drawingMoving = true;
        for (uint16_t c = 0; c < 3; ++c) {
            auto view = uint16_t(first + 3 + c);
            bgfx::setViewName(view, "Moving sun casters");
            bgfx::setViewRect(view, uint16_t(c * resolution), 0, resolution, resolution);
            bgfx::setViewFrameBuffer(view, d.shadow);
            bgfx::setViewClear(view, BGFX_CLEAR_NONE);
            Matrix identity;
            bgfx::setViewTransform(view, identity.m, d.cascadeVP[c].m);
            bgfx::touch(view);
            draws += drawCasters(level, poses, view, c);
        }
        d.drawingMoving = false;
    }
    return draws;
}
void Lighting::drawPanes(const Level& level, std::span<const Matrix> poses, uint16_t view, size_t map) {
    auto& d = *data;
    if (!bgfx::isValid(d.paneMap)) {
        auto map = bgfx::createTexture2D(resolution * 3, resolution * 2, false, 1, bgfx::TextureFormat::RGBA16F, BGFX_TEXTURE_RT | BGFX_SAMPLER_POINT | BGFX_SAMPLER_U_CLAMP | BGFX_SAMPLER_V_CLAMP);
        d.paneMap = bgfx::createFrameBuffer(1, &map, true);
        if (!bgfx::isValid(d.paneMap))
            throw std::runtime_error("Framebuffer for the light through glass unavailable");
    }
    Matrix identity;
    {
        // The cascades are in the upper half. The maps of the lamps are in a square below them.
        const auto k = map - 3;
        const auto small = uint16_t(resolution / Data::lampSide);
        const auto& vp = map < 3 ? d.cascadeVP[map] : d.lampVP.at(k);
        bgfx::setViewName(view, "Light through glass");
        if (map < 3)
            bgfx::setViewRect(view, uint16_t(map * resolution), 0, resolution, resolution);
        else
            bgfx::setViewRect(view, uint16_t(k % Data::lampSide * small), uint16_t(resolution + k / Data::lampSide * small), small, small);
        bgfx::setViewFrameBuffer(view, d.paneMap);
        bgfx::setViewClear(view, BGFX_CLEAR_COLOR, 0xffffffff);
        bgfx::setViewTransform(view, identity.m, vp.m);
        bgfx::touch(view);
        for (auto [i, pane] : d.panes) {
            auto& o = level.objects[i];
            if (outside(d.bounds.at(o.model), poses[i], vp, bgfx::getCaps()->homogeneousDepth))
                continue;
            const float clear = valueOf(*pane, "clear", .95f), tint[]{o.material.color.r * clear, o.material.color.g * clear, o.material.color.b * clear, 0};
            bgfx::setTransform(poses[i].m);
            bgfx::setUniform(d.uniform.at("u_tintMetal"), tint);
            bgfx::setTexture(0, d.uniform.at("s_base"), d.cutImage(o.material));
            d.bind(o.model, 0);
            bgfx::setState(BGFX_STATE_WRITE_RGB | BGFX_STATE_WRITE_A | BGFX_STATE_BLEND_FUNC(BGFX_STATE_BLEND_ONE, BGFX_STATE_BLEND_ONE) | BGFX_STATE_BLEND_EQUATION(BGFX_STATE_BLEND_EQUATION_MIN));
            bgfx::submit(view, d.extra.at("pane"));
        }
    }
}
uint32_t Lighting::drawLamps(const Level& level, std::span<const Matrix> poses, uint16_t first) {
    ENGINE_PROFILE("Lamp shadows");
    auto& d = *data;
    if (!bgfx::isValid(d.lampShadow)) {
        constexpr auto flags = BGFX_TEXTURE_RT | BGFX_SAMPLER_POINT | BGFX_SAMPLER_U_CLAMP | BGFX_SAMPLER_V_CLAMP;
        const auto side = uint16_t(Data::lampSide * d.lampSize);
        auto atlas = bgfx::createTexture2D(side, side, false, 1, bgfx::TextureFormat::D32F, flags);
        d.lampShadow = bgfx::createFrameBuffer(1, &atlas, true);
        if (!bgfx::isValid(d.lampShadow))
            throw std::runtime_error("Lamp shadow framebuffer unavailable");
    }
    uint32_t draws = 0;
    Matrix identity;
    for (size_t k = 0; k < d.lampVP.size(); k++) {
        auto view = uint16_t(first + k);
        bgfx::setViewName(view, int(k) == d.roof ? "Rain cover" : "Lamp shadow");
        bgfx::setViewRect(view, uint16_t(k % Data::lampSide * d.lampSize), uint16_t(k / Data::lampSide * d.lampSize), uint16_t(d.lampSize), uint16_t(d.lampSize));
        bgfx::setViewFrameBuffer(view, d.lampShadow);
        uint64_t sign = 0;
        drawCasters(level, poses, view, 3 + k, &sign);
        if (d.lampDrawn.size() <= k)
            d.lampDrawn.resize(k + 1);
        bgfx::setViewClear(view, BGFX_CLEAR_NONE);
        if (d.lampDrawn[k] == sign)
            continue; // Nothing in it moved since it was drawn.
        d.lampDrawn[k] = sign;
        bgfx::setViewClear(view, BGFX_CLEAR_DEPTH, 0u, 1.f);
        bgfx::setViewTransform(view, identity.m, d.lampVP[k].m);
        bgfx::touch(view);
        draws += drawCasters(level, poses, view, 3 + k);
    }
    return draws;
}
// map: a sun cascade, or 3 and up for the lamps.
bool Lighting::hasSkin(const std::string& model) const { return data->skins.contains(model); }
void Lighting::setSkin(const std::string& model, const RigSkin& skin) {
    auto& d = *data;
    if (auto& v = skin.vertices; v.empty() || v.size() % 3 || skin.joints.size() != v.size() || skin.weights.size() != v.size() || skin.nodes.size() > mostBones || skin.shapes.size() > mostShapes)
        throw std::invalid_argument("A skin needs whole triangles with bones: " + model);
    if (auto old = d.skins.find(model); old != d.skins.end()) {
        std::erase_if(d.posed, [&](auto& p) { return p.second.skin == &old->second; });
        d.release(old->second), d.skins.erase(old);
    }
    auto& to = d.skins[model];
    d.upload(to, skin, {skin.vertices, {{0, uint32_t(skin.vertices.size()), 0}}, {}});
    std::vector<std::vector<LitVertex>> of(skin.nodes.size());
    for (size_t i = 0; i < skin.vertices.size(); i++)
        for (int k = 0; k < 4; k++)
            if (skin.weights[i][k] > 0)
                of.at(skin.joints[i][k]).push_back(skin.vertices[i]);
    for (auto& near : of)
        to.reach.push_back(near.empty() ? Bounds{{0, 0, 0}, {-1, 0, 0}} : boundsOf(near));
    to.stretch.resize(skin.nodes.size());
    for (size_t s = 0; s < skin.shapes.size(); s++) {
        std::map<size_t, Vec3> most;
        for (auto& m : skin.shapes[s])
            for (int k = 0; k < 4; k++)
                if (skin.weights[m.vertex][k] > 0) {
                    auto& far = most[skin.joints[m.vertex][k]];
                    far = {std::max(far.x, std::abs(m.pos.x)), std::max(far.y, std::abs(m.pos.y)), std::max(far.z, std::abs(m.pos.z))};
                }
        for (auto& [bone, far] : most)
            to.stretch[bone].push_back({uint32_t(s), far});
    }
    if (d.jobs) { // It takes some 40 ms for 20,000 triangles. poseMesh takes the result.
        to.source = std::make_shared<RigSkin>(skin);
        to.simpler = d.jobs->run([source = to.source, model = std::filesystem::absolute(model).string()] {
            auto mesh = keptMesh("skin detail", model, [&] { return withDetail(source->vertices, boneCenters(*source)); });
            for (auto& l : mesh.levels) // Measured at rest. Bent joints show up to 2.6 times as much, see the core test.
                l.error *= 3;
            return mesh;
        });
    }
}
void Lighting::poseMesh(const std::string& key, const std::string& model, std::span<const Matrix> bones, std::span<const float> shapes) {
    auto& d = *data;
    auto& skin = d.skins.at(model);
    if (key.size() < 2 || key[0] != '@' || d.models.contains(key) || bones.size() != skin.reach.size())
        throw std::invalid_argument("A posed mesh needs its own @ name and all bones: " + key);
    if (skin.simpler.valid() && skin.simpler.wait_for(std::chrono::seconds(0)) == std::future_status::ready) {
        const auto mesh = skin.simpler.get();
        if (mesh.levels.size() > 1)
            d.release(skin, false), d.upload(skin, *skin.source, mesh);
        skin.source.reset();
    }
    auto& to = d.posed[key];
    to.skin = &skin, to.level = 0;
    to.bones.clear();
    // A vertex is between the places where its bones put it, so the boxes of all bones hold it.
    float low[3]{INFINITY, INFINITY, INFINITY}, high[3]{-INFINITY, -INFINITY, -INFINITY};
    for (size_t b = 0; b < bones.size(); b++) {
        auto& m = bones[b].m;
        auto box = skin.reach[b];
        for (auto& [shape, far] : skin.stretch[b])
            if (shape < shapes.size())
                for (int k = 0; k < 3; k++)
                    box.extent[k] += std::abs(shapes[shape]) * (&far.x)[k];
        for (int r = 0; r < 3; r++) {
            to.bones.insert(to.bones.end(), {m[r], m[4 + r], m[8 + r], m[12 + r]});
            if (box.extent[0] < 0)
                continue;
            float middle = m[12 + r], wide = 0;
            for (int k = 0; k < 3; k++)
                middle += m[4 * k + r] * box.center[k], wide += std::abs(m[4 * k + r]) * box.extent[k];
            low[r] = std::min(low[r], middle - wide), high[r] = std::max(high[r], middle + wide);
        }
    }
    if (bgfx::isValid(skin.shapes)) {
        const size_t from = to.bones.size();
        to.bones.resize(from + mostShapes); // Always all of them, so that none stays from another face.
        std::copy_n(shapes.begin(), std::min(shapes.size(), mostShapes), to.bones.begin() + ptrdiff_t(from));
    }
    auto& all = d.bounds[key];
    for (int r = 0; r < 3; r++)
        all.center[r] = (low[r] + high[r]) / 2, all.extent[r] = (high[r] - low[r]) / 2;
}
uint32_t Lighting::drawCasters(const Level& level, std::span<const Matrix> poses, uint16_t view, size_t map, uint64_t* sign) {
    auto& d = *data;
    auto* pass = d.sample && !sign ? (map < 3 ? &d.sample->sun[map] : &d.sample->lamps) : nullptr;
    auto& vp = map < 3 ? d.cascadeVP[map] : d.lampVP.at(map - 3);
    uint32_t draws = 0;
    constexpr uint64_t state = BGFX_STATE_WRITE_Z | BGFX_STATE_DEPTH_TEST_LESS;
    auto add = [&](const void* bytes, size_t size) { *sign = (*sign ^ std::hash<std::string_view>{}({static_cast<const char*>(bytes), size})) * 1099511628211u; };
    if (sign)
        add(vp.m, sizeof(vp.m)), add(&d.uploads, sizeof(d.uploads));
    auto addHoles = [&](const Material& m) { // The picture can come later, and in another size.
        const auto picture = d.cutImage(m);
        add(&m.cutout, sizeof(m.cutout)), add(&picture, sizeof(picture));
        if (d.ownOf(m))
            add(&d.air.seconds, sizeof(d.air.seconds)), add(&m.dial1, 4 * sizeof(float)), add(&d.watcher, sizeof(d.watcher));
    };
    for (size_t i : d.ownCasters) { // The others are in casters.
        if (map < 3 && d.layered && d.movingOwn(level, i) != d.drawingMoving) continue;
        auto& o = level.objects[i];
        const auto own = d.worn.find(i);
        const bool wears = own != d.worn.end();
        auto path = o.components.empty() ? d.laid.end() : d.laid.find(i);
        if (path != d.laid.end() && (!path->second.file.empty() || !path->second.shows()))
            path = d.laid.end();
        const bool lies = path != d.laid.end();
        if (!o.terrain && !wears && !lies && !d.moves(o.model))
            continue;
        const Matrix pose = wears ? Transform{}.matrix() : lies ? path->second.place : poses[i];
        const auto* made = d.ownOf(o.material);
        const bool holes = d.holesOf(o.material) && (!o.terrain || wears || lies);
        auto submit = [&](const Bounds& box, uint32_t vertices, auto bind) {
            if (outside(box, pose, vp, bgfx::getCaps()->homogeneousDepth))
                return;
            if (sign) {
                add(pose.m, sizeof(pose.m)), add(&i, sizeof(i));
                if (holes)
                    addHoles(o.material);
                if (auto p = d.posed.find(o.model); !wears && !lies && p != d.posed.end())
                    add(p->second.bones.data(), p->second.bones.size() * sizeof(float)), add(&p->second.level, sizeof(int));
                else if (o.terrain && !wears && !lies)
                    add(&box, sizeof(box)); // Its parts change with uploads. The level is added below.
                else if (!lies)
                    d.never++, add(&d.never, sizeof(d.never)); // A mesh that changes in each picture.
                return;
            }
            if (pass)
                pass->triangles += vertices / 3;
            bgfx::setTransform(pose.m);
            bind();
            bgfx::setState(state);
            const bool skinned = !wears && !lies && d.posed.contains(o.model);
            if (holes)
                d.setCut(o.material);
            if (holes && made)
                d.setOwn(o.material, true);
            bgfx::submit(view, holes && made ? made->programs.at(skinned ? "skin depth" : "lit depth") : holes ? d.extra.at(skinned ? "skin cut depth" : "lit cut depth") : skinned ? d.extra.at("skin shadow") : d.depth);
            draws++;
        };
        if (wears)
            submit(own->second.bounds, own->second.count, [&] { bgfx::setVertexBuffer(0, own->second.buffer, 0, own->second.count); });
        else if (lies && !path->second.chunks.empty()) {
            for (auto& c : path->second.chunks)
                if (c.mesh)
                    submit(c.bounds, uint32_t(c.mesh->size()), [&] { bgfx::setVertexBuffer(0, c.buffer); });
        } else if (lies)
            submit(path->second.bounds, uint32_t(path->second.mesh.size()), [&] { bgfx::setVertexBuffer(0, path->second.buffer); });
        else if (o.terrain)
            for (auto& p : d.grounds.at(i).parts) {
                if (sign)
                    add(&p.level, sizeof(p.level));
                submit(p.bounds, p.levels[size_t(p.level)].count, [&] { bgfx::setVertexBuffer(0, p.buffer, p.levels[size_t(p.level)].first, p.levels[size_t(p.level)].count); });
            }
        else
            submit(d.bounds.at(o.model), d.vertices(o.model, 0), [&] { d.bind(o.model, 0); });
    }
    for (auto& batch : d.batches(map < 3 ? d.casters[map] : d.lampCasters.at(map - 3), map < 3 ? int(map) + 1 : -1)) {
        static const std::vector<Instance> none;
        auto& look = *batch.look;
        auto& copies = batch.copies ? *batch.copies : none;
        if (batch.copies && copies.empty()) // A plant looked this draw up but does not cast here.
            continue;
        if (map < 3 && d.layered && (!batch.copies || d.movingBatch(look, copies)) != d.drawingMoving) continue;
        const bool blades = !d.shapes.at(*look.model).grassCounts.empty();
        if (blades && !d.vertices(*look.model, uint8_t(look.level)))
            continue;
        if (sign) {
            add(look.model->data(), look.model->size()), add(&look.level, sizeof(look.level));
            add(copies.data(), copies.size() * sizeof(Instance));
            if (look.material)
                addHoles(*look.material);
            if (blades)
                add(d.grassUniform, sizeof(d.grassUniform));
            if (blades || std::ranges::any_of(copies, [](auto& c) { return c.matrix[7] != 0; }))
                add(d.pushes, sizeof(d.pushes));
            if (blades || std::ranges::any_of(copies, [](auto& c) { return c.matrix[7] != 0; }))
                add(&d.air.seconds, sizeof(d.air.seconds)); // It sways.
            continue;
        }
        const bool one = copies.size() == 1 && !blades && !copies[0].matrix[7] && !look.material;
        if (one)
            bgfx::setTransform(alone(copies[0]).m);
        const auto count = one ? 1u : d.setCopies(batch);
        if (map < 3 && batch.copies && count != copies.size()) {
            d.completeSun = false;
            d.tiles[map].inputs.bytes.clear();
        }
        if (!count)
            continue;
        if (pass) {
            const auto vertices = d.vertices(*look.model, uint8_t(look.level));
            if (batch.copies)
                pass->triangles += uint64_t(count) * (vertices / 3);
            d.record(batch, *pass, int(map) + 2, count, vertices);
        }
        d.bind(*look.model, uint8_t(look.level), !look.material); // Without holes, only the places of the corners count.
        const auto* made = look.material && !blades ? d.ownOf(*look.material) : nullptr;
        if (look.material)
            d.setCut(*look.material);
        else if (d.lively) {
            const float none_[4]{};
            bgfx::setUniform(d.uniform.at("u_cut"), none_); // Else it flutters as the leaves before it.
        }
        if (made)
            d.setOwn(*look.material, true);
        bgfx::setState(state);
        if (blades)
            bgfx::setUniform(d.uniform.at("u_grass"), d.grassUniform);
        d.setSway();
        d.submit(view, one ? d.depth : made ? made->programs.at("many depth") : d.extra.at(look.material ? (blades ? "grass cut depth" : "many cut depth") : blades ? "grass shadow" : "many shadow"), batch);
        draws++;
    }
    if (pass)
        pass->draws += draws;
    return draws;
}
void Lighting::drawFalling(const Level& level, const Camera& cam, uint16_t view, const std::function<void()>& lights) {
    auto& d = *data;
    if (!bgfx::isValid(d.drops)) {
        auto* memory = bgfx::alloc(Data::mostDrops * 6 * 5 * sizeof(float));
        auto* out = reinterpret_cast<float*>(memory->data);
        std::minstd_rand random(7);
        auto next = [&] { return float(random() % 65536) / 65536; };
        for (int i = 0; i < Data::mostDrops; i++) {
            float at[] = {next(), next(), next()};
            for (auto [u, v] : {std::pair{0.f, 0.f}, {1.f, 0.f}, {1.f, 1.f}, {0.f, 0.f}, {1.f, 1.f}, {0.f, 1.f}})
                out = std::copy(at, at + 3, out), *out++ = u, *out++ = v;
        }
        d.drops = bgfx::createVertexBuffer(memory, d.screenLayout);
    }
    auto set = [&](const char* key, float a, float b, float c, float e) {
        float v[] = {a, b, c, e};
        bgfx::setUniform(d.uniform.at(key), v);
    };
    auto caps = bgfx::getCaps();
    for (bool snow : {false, true}) {
        const float amount = snow ? d.air.snow : d.air.rain;
        const auto count = uint32_t(std::clamp(amount, 0.f, 1.f) * Data::mostDrops);
        if (!count)
            continue;
        const Vec3 calm = snow ? Vec3{.5f, -1.3f, .2f} : Vec3{1, -9, .4f}, speed = calm + windWay * d.air.breeze;
        auto part = [&](float v, float eye, float way = 0) { // In doubles, so that the drops stay smooth after hours of play.
            double x = (v * d.air.seconds + way * d.air.carried - eye) / Data::rainWidth;
            return float(x - std::floor(x));
        };
        set("u_drop", part(calm.x, cam.eye.x, windWay.x), part(calm.y, cam.eye.y), part(calm.z, cam.eye.z, windWay.z), snow ? 1.f : 0.f);
        set("u_fall", speed.x, speed.y, speed.z, float(std::fmod(d.air.seconds, 2 * 3.14159265358979 * 100)));
        set("u_eyeRough", cam.eye.x, cam.eye.y, cam.eye.z, Data::rainWidth);
        // Drops have the light of the sky around them, and a little of the sun.
        float c[3];
        const float sun[] = {level.sunColor.r, level.sunColor.g, level.sunColor.b};
        for (int i = 0; i < 3; i++)
            c[i] = d.sh[0][i] / 3.14159f * (snow ? 1.2f : 1.5f) + sun[i] * level.sunlight * .06f;
        set("u_tintMetal", c[0], c[1], c[2], snow ? .85f : .3f);
        set("u_shadowInfo", caps->originBottomLeft ? 1.f : -1.f, caps->homogeneousDepth ? 1.f : 0.f, 0, float(Data::lampSide));
        lights();
        bgfx::setUniform(d.uniform.at("u_lampVP"), d.lampVP.data(), 1); // The roof map is the first.
        bgfx::setTexture(13, d.uniform.at("s_lamps"), bgfx::getTexture(d.lampShadow));
        bgfx::setVertexBuffer(0, d.drops, 0, count * 6);
        bgfx::setState(BGFX_STATE_WRITE_RGB | BGFX_STATE_DEPTH_TEST_LEQUAL | BGFX_STATE_BLEND_ALPHA);
        bgfx::submit(view, d.falling);
    }
}
Stats Lighting::drawColor(const Level& level, std::span<const Matrix> poses, const Camera& cam, uint16_t w,
                          uint16_t h, uint16_t color, bool clear, bool linear, uint16_t framebuffer, Mode mode,
                          uint16_t ao, uint16_t nearest, uint16_t behind) {
    ENGINE_PROFILE("Lighting draw");
    if (poses.size() != level.objects.size() || !w || !h || color >= bgfx::getCaps()->limits.maxViews)
        throw std::invalid_argument("Invalid lighting viewport or transform count");
    auto& d = *data;
    auto& u = d.uniform;
    auto caps = bgfx::getCaps();
    auto sun = bx::normalize(vec(level.sun));
    Matrix view, proj;
    auto focus = vec(cam.target);
    bx::mtxLookAt(view.m, vec(cam.eye), focus, vec(cam.up));
    lens(proj.m, cam, float(w) / h, caps->homogeneousDepth);
    Matrix cameraVP;
    bx::mtxMul(cameraVP.m, view.m, proj.m);
    bgfx::setViewName(color, mode == Mode::Depth ? "Depth prepass" : mode == Mode::Decals ? "Decals" : mode == Mode::Over ? "Water and air" : mode == Mode::Mist ? "Mist" : mode == Mode::Glass ? "Glass" : mode == Mode::Air ? "Light in the fog" : "Metallic roughness");
    // After a prepass the depth buffer is complete, so only color is cleared.
    uint16_t clearFlags = !clear ? BGFX_CLEAR_NONE
                          : mode == Mode::Depth      ? BGFX_CLEAR_DEPTH
                          : mode == Mode::AfterDepth ? BGFX_CLEAR_COLOR
                                                     : BGFX_CLEAR_COLOR | BGFX_CLEAR_DEPTH;
    if (mode == Mode::Depth || mode == Mode::Decals)
        bgfx::setViewMode(color, bgfx::ViewMode::Sequential);
    bgfx::setViewRect(color, 0, 0, w, h);
    if (framebuffer != UINT16_MAX || mode == Mode::Air)
        bgfx::setViewFrameBuffer(color, {framebuffer});
    if (linear && clear) { // With a palette bgfx always clears.
        // Clear to the linear value that tone mapping turns back into the camera's sRGB clear color.
        float c[4] = {float(cam.clear >> 24) / 255, float((cam.clear >> 16) & 255) / 255,
                      float((cam.clear >> 8) & 255) / 255, 1};
        for (int i = 0; i < 3; i++) {
            float y = std::min(std::pow(c[i], 2.2f), .999f); // Inverse gamma, then inverse ACES fit.
            if (level.plane != Plane::None || !d.graphics.tones) { // It has no tone mapping.
                c[i] = y;
                continue;
            }
            float a = 2.43f * y - 2.51f, b = .59f * y - .03f, k = .14f * y;
            c[i] = a ? (-b - std::sqrt(std::max(b * b - 4 * a * k, 0.f))) / (2 * a) : 0;
        }
        bgfx::setPaletteColor(15, c);
        bgfx::setViewClear(color, clearFlags, 1.f, uint8_t(0), uint8_t(15));
    } else
        bgfx::setViewClear(color, clearFlags, cam.clear, 1);
    bgfx::setViewTransform(color, view.m, proj.m);
    bgfx::touch(color);
    auto vec4 = [&](const char* key, float a, float b, float c, float f) {
        float values[] = {a, b, c, f};
        bgfx::setUniform(u.at(key), values);
    };
    // The lights as uniforms. Of more, these are the ones nearest to the camera, for rain and for flat pictures.
    constexpr size_t most = Data::mostShine;
    float pos[most][4]{}, dir[most][4]{}, rgb[most][4]{}, cone[most][4]{}, side[most][8]{};
    const size_t shining = std::min(d.lights.size(), most);
    for (size_t i = 0; i < shining; i++)
        d.writeLight(i, 0, pos[i], dir[i], rgb[i], cone[i], side[i]);
    auto forward = bx::normalize(bx::sub(focus, vec(cam.eye)));
    auto environment = bgfx::isValid(d.env) ? d.env : d.flatEnv;
    Stats stats = d.counted;
    stats.plants = uint32_t(d.cardPicks);
    const auto& bindings = d.litBindings;
    auto set4 = [](bgfx::UniformHandle handle, float a, float b, float c, float f) {
        const float values[]{a,b,c,f};
        bgfx::setUniform(handle, values);
    };
    auto lamplight = [&] {
        // All readers stop at u_lightCount.x or use the clustered texture.
        // Do not copy 96 vec4s into the command stream for an unlit street.
        if (shining) {
            const auto count = uint16_t(shining);
            bgfx::setUniform(bindings.u_lightPos, pos, count);
            bgfx::setUniform(bindings.u_lightDir, dir, count);
            bgfx::setUniform(bindings.u_lightColor, rgb, count);
            bgfx::setUniform(bindings.u_lightCone, cone, count);
            bgfx::setUniform(bindings.u_lightSide, side, uint16_t(count * 2));
        }
        set4(bindings.u_lightCount, float(shining), float(int(d.view)), float(d.lampSize), d.drawn);
        bgfx::setUniform(bindings.u_blocks, d.blocks, 4);
        bgfx::setTexture(12, bindings.s_lampList, d.blocks[3][3] > 0 ? d.lists[d.listNow] : d.images.at(""));
    };
    auto clouds = [&] { set4(bindings.u_clouds, d.cloudy(), float(std::fmod(d.air.cloudWay() * .01, 4096.)), level.sunlight, d.graphics.clouds > 1 ? 1.f : 0.f); };
    // The sea transform and quality settings are constant for this view.
    const auto& quality = d.graphics;
    const float levels[]{float(quality.noise), float(quality.normals), float(quality.roughness), float(quality.shadows), float(quality.scattering), float(quality.reflections), float(quality.caustics), float(quality.rim)};
    float pool[12]{};
    if (d.sea && linear) {
        const auto& at = d.sea->place.m;
        const float wide = at[0] * at[0] + at[2] * at[2], deep = at[8] * at[8] + at[10] * at[10];
        const float v[]{at[13], float(std::fmod(d.air.seconds, 4096.)), d.sea->clear, 1, at[0] / wide, at[2] / wide, at[8] / deep, at[10] / deep, at[12], at[14], 0, 0};
        std::copy(v, v + 12, pool);
    }
    // What every lit draw needs, apart from the object's own values.
    auto lighting = [&](const Material& m) {
        bgfx::setUniform(bindings.u_cascadeVP, d.cascadeVP, 3);
        lamplight();
        clouds();
        set4(bindings.u_cascade, d.splits[0], d.splits[1], d.splits[2], level.shadows ? 1.f : 0.f);
        set4(bindings.u_camForward, forward.x, forward.y, forward.z, 0);
        set4(bindings.u_eyeRough, cam.eye.x, cam.eye.y, cam.eye.z, m.roughness);
        set4(bindings.u_tintMetal, m.color.r, m.color.g, m.color.b, m.metallic);
        set4(bindings.u_sunPower, sun.x, sun.y, sun.z, m.uneven);
        const float more[]{m.specular, m.coat, m.sheen, m.grain, m.film, m.depth, m.detail, m.sides, m.capture, m.moss, m.roots, m.shades};
        bgfx::setUniform(bindings.u_more, more, 3);
        bgfx::setUniform(bindings.u_graphics, levels, 2);
        bgfx::setUniform(bindings.u_sea, pool, 3);
        set4(bindings.u_sunColor, level.sunColor.r * level.sunlight, level.sunColor.g * level.sunlight, level.sunColor.b * level.sunlight, m.soak);
        // A missing surface and occlusion pair binds the white fallback.
        const bool whiteMaps = m.surface.empty() && m.occlusion.empty();
        set4(bindings.u_shadowInfo, caps->originBottomLeft ? 1.f : -1.f, caps->homogeneousDepth ? 1.f : 0.f, whiteMaps ? 1.f : 0.f,
             1.f / resolution);
        set4(bindings.u_emissive, m.emissive.r, m.emissive.g, m.emissive.b, m.thin > 0 ? -m.thin : m.scatter);
        set4(bindings.u_maps, m.normalScale, m.occlusionStrength, linear ? 1.f : 0.f, d.textureDistance);
        bgfx::setTexture(1, bindings.s_depth, bgfx::getTexture(d.shadow));
        bgfx::setTexture(6, bindings.s_ao, ao == UINT16_MAX || mode >= Mode::Over ? d.images.at("") : bgfx::TextureHandle{ao});
        bgfx::setTexture(7, bindings.s_env, environment);
        const bool lamps = !d.lampVP.empty();
        if (lamps)
            bgfx::setUniform(bindings.u_lampVP, d.lampVP.data(), uint16_t(d.lampVP.size()));
        bgfx::setTexture(13, bindings.s_lamps, lamps ? bgfx::getTexture(d.lampShadow) : d.images.at(""));
        bgfx::setUniform(bindings.u_sh, d.sh, 9);
        bgfx::setTexture(15, bindings.s_rooms, d.rooms);
        set4(bindings.u_rooms, linear ? float(d.roomsIn.size()) : 0.f, d.roomSlices, linear && d.mappedRooms ? 1.f : 0.f, 0);
        if (linear && !d.roomsIn.empty()) {
            const auto count = uint16_t(d.roomsIn.size());
            bgfx::setUniform(bindings.u_roomLow, d.roomLow, count);
            bgfx::setUniform(bindings.u_roomHigh, d.roomHigh, count);
            bgfx::setUniform(bindings.u_roomGrid, d.roomGrid, count);
        }
        bgfx::setTexture(14, bindings.s_tracks, d.air.tracks ? d.tracks : d.surfStrength > 0 ? d.surfMap : d.images.at(""));
        set4(bindings.u_coast,d.beach.x,d.beach.z,d.surfStrength,d.air.tracks ? 0.f : d.beach.depths.empty() ? d.surfStrength : -d.surfStrength);
        set4(bindings.u_tracks, d.air.tracks ? d.air.tracks->middleX() : 0, d.air.tracks ? d.air.tracks->middleZ() : 0, d.air.tracks ? 1.f : 0.f, !d.tinted ? 0.f : d.lampPanes ? 2.f : 1.f);
        bgfx::setTexture(10, bindings.s_panes, d.tinted ? bgfx::getTexture(d.paneMap) : d.images.at(""));
        set4(bindings.u_env, level.ambient, d.roof >= 0 ? std::clamp(d.air.wet, 0.f, 1.f) : 0.f, d.roof >= 0 ? std::clamp(d.air.white, 0.f, 1.f) : 0.f, d.exact ? 1.f : 0.f);
        set4(bindings.u_fog, d.fog[0], d.fog[1], d.fog[2], d.fog[3]);
        set4(bindings.u_fogStart, d.fogStart, std::clamp(d.air.gloom, 0.f, 1.f), 0, 0);
    };
    auto image = [&](const std::string& key, const char* fallback) {
        auto it = d.images.find(key);
        return it != d.images.end() ? it->second : d.images.at(fallback);
    };
    auto textures = [&](const Material& m) {
        bgfx::setTexture(0, bindings.s_base, image(d.named(m), ""));
        bgfx::setTexture(2, bindings.s_normal, image(normalKey(m), "@normal"));
        bgfx::setTexture(3, bindings.s_surface, image(m.surface, ""));
        bgfx::setTexture(4, bindings.s_occlusion, image(m.occlusion, ""));
        bgfx::setTexture(5, bindings.s_emission, image(d.named(m.emission), ""));
        const bool shows = d.mirrored && mode == Mode::AfterDepth && behind != UINT16_MAX;
        bgfx::setTexture(8, bindings.s_visible, shows ? bgfx::TextureHandle{behind} : d.images.at(""), BGFX_SAMPLER_POINT | BGFX_SAMPLER_UVW_CLAMP);
        bgfx::setTexture(9, bindings.s_last, shows ? d.past : d.images.at(""), BGFX_SAMPLER_UVW_CLAMP);
        set4(bindings.u_mirror, shows ? d.mirrors : 0.f, 0, 0, 0);
        if (shows) {
            bgfx::setUniform(bindings.u_before, d.before.m);
            set4(bindings.u_depthProj, 0, 0, proj.m[10], proj.m[14]);
        }
    };
    // What lies on the finished scene. nearest: a picture of it, for water. behind: its depth. ao: the light in the air.
    auto drawOver = [&] {
        auto scene = [&](const Component& c, Vec3 size) {
            vec4("u_depthProj", 0, 0, proj.m[10], proj.m[14]);
            bgfx::setTexture(8, u.at("s_visible"), {behind}, BGFX_SAMPLER_POINT | BGFX_SAMPLER_UVW_CLAMP);
            vec4("u_decal", std::max(size.x, 1e-3f), std::max(size.y, 1e-3f), 2 * std::tan(bx::toRad(cam.fov) / 2) / h, valueOf(c, "opacity", 1));
        };
        auto place = [&](const Matrix& m) {
            Matrix inverse;
            bx::mtxInverse(inverse.m, m.m);
            bgfx::setTransform(m.m), bgfx::setUniform(u.at("u_normalMtx"), inverse.m);
        };
        auto side = [](const Matrix& m, int row) { return Vec3{m.m[row * 4], m.m[row * 4 + 1], m.m[row * 4 + 2]}; };
        if (mode == Mode::Air) {
            lighting({});
            d.fillAir(color, cam, float(w) / h, level);
            return;
        }
        if (mode == Mode::Mist) {
            std::ranges::sort(d.mists, std::greater{}, [&](auto& w) { return length(Vec3{poses[w.first].m[12], poses[w.first].m[13], poses[w.first].m[14]} - cam.eye); });
            for (auto [i, c] : d.mists) {
                auto& at = poses[i];
                place(at);
                lighting(level.objects[i].material), scene(*c, {1, 1, 1});
                vec4("u_mist", valueOf(*c, "thick", .15f), valueOf(*c, "uneven", .5f), float(std::fmod(d.air.seconds * valueOf(*c, "drift", .3f) * .45, 4096.)), float(6 << d.graphics.air));
                bgfx::setVertexBuffer(0, d.screen);
                bgfx::setState(BGFX_STATE_WRITE_RGB | BGFX_STATE_WRITE_A | BGFX_STATE_BLEND_FUNC_SEPARATE(BGFX_STATE_BLEND_ONE, BGFX_STATE_BLEND_SRC_ALPHA, BGFX_STATE_BLEND_ZERO, BGFX_STATE_BLEND_SRC_ALPHA));
                bgfx::submit(color, d.extra.at("mist"));
                stats.draws++;
            }
            return;
        }
        if (mode == Mode::Glass) {
            for (auto [i, c] : d.glassNow) {
                auto& o = level.objects[i];
                auto& box = d.bounds.at(o.model);
                Matrix inverse, normal;
                bx::mtxInverse(inverse.m, poses[i].m), bx::mtxTranspose(normal.m, inverse.m);
                bgfx::setTransform(poses[i].m), bgfx::setUniform(u.at("u_normalMtx"), normal.m);
                lighting(o.material), textures(o.material), scene(*c, {1, 1, 1});
                bgfx::setTexture(9, u.at("s_last"), {nearest}, BGFX_SAMPLER_UVW_CLAMP);
                vec4("u_glass", valueOf(*c, "clear", .95f), valueOf(*c, "bend", .1f), 0, 0);
                d.bind(o.model, 0);
                bgfx::setState(BGFX_STATE_WRITE_RGB | BGFX_STATE_WRITE_A | BGFX_STATE_WRITE_Z | BGFX_STATE_DEPTH_TEST_LESS);
                bgfx::submit(color, d.extra.at("glass"));
                stats.draws++, stats.objects++, stats.triangles += d.vertices(o.model, 0) / 3;
            }
            return;
        }
        if (mode == Mode::Decals) {
            const auto batch = d.extra.find("edgebatch");
            auto positive = [&](size_t i) {
                return bx::dot(bx::cross(vec(side(poses[i], 0)), vec(side(poses[i], 1))), vec(side(poses[i], 2))) > 0;
            };
            auto receiver = [&](size_t i) -> const Material& {
                int parent = level.objects[i].parent;
                return level.objects[parent < 0 ? i : size_t(parent)].material;
            };
            // Negative values encode the stone profile without increasing instance stride.
            auto breakup = [](const Component& c) {
                float b = valueOf(c, "breakup", .55f);
                if (valueOf(c, "spall", 0) <= .5f) return b;
                return (valueOf(c, "fractured", 0) > .5f ? -3.f : -1.f)-b;
            };
            bool available = batch != d.extra.end();
            // Only join consecutive compatible projectors. Alpha blending depends on order.
            for (size_t first = 0; first < d.decals.size();) {
                auto [i, c] = d.decals[first];
                auto& m = level.objects[i].material;
                uint32_t count = 1;
                constexpr uint16_t stride = 20 * sizeof(float);
                if (available && valueOf(*c, "edge", 0) > .5f) {
                    const bool wrap = valueOf(*c, "repeat", 0) > 0;
                    while (first + count < d.decals.size() && count < 1024) {
                        auto [j, next] = d.decals[first + count];
                        if (level.objects[j].material != m ||
                            ((valueOf(*c, "rounding", 0) > 0 || valueOf(*next, "rounding", 0) > 0) &&
                             receiver(j) != receiver(i)) || positive(j) != positive(i) ||
                            valueOf(*next, "edge", 0) <= .5f || (valueOf(*next, "repeat", 0) > 0) != wrap)
                            break;
                        ++count;
                    }
                    if (count > 1) {
                        count = std::max(1u, bgfx::getAvailInstanceDataBuffer(count, stride));
                        available = count > 1;
                    }
                }
                if (count > 1) {
                    bgfx::InstanceDataBuffer instances;
                    bgfx::allocInstanceDataBuffer(&instances, count, stride);
                    for (uint32_t k = 0; k < count; ++k) {
                        auto [j, strip] = d.decals[first + k];
                        const auto& t = poses[j].m;
                        const float data[20] = {
                            t[0], t[1], t[2], t[12], t[4], t[5], t[6], t[13], t[8], t[9], t[10], t[14],
                            valueOf(*strip, "feather", .45f), breakup(*strip),
                            valueOf(*strip, "repeat", 0), valueOf(*strip, "seed", 0), valueOf(*strip, "opacity", 1),
                            valueOf(*strip, "damage", .5f), valueOf(*strip, "rounding", 0), valueOf(*strip, "parallax", 0)};
                        std::memcpy(instances.data + k * stride, data, stride);
                    }
                    bgfx::setInstanceDataBuffer(&instances);
                }
                first += count;
                place(poses[i]), lighting(m);
                scene(*c, {length(side(poses[i], 0)), length(side(poses[i], 1)), 0});
                const bool edge = valueOf(*c, "edge", 0) > .5f;
                const auto way = unit(side(poses[i], edge ? 0 : 2));
                vec4("u_decalWay", way.x, way.y, way.z, edge ? 1.f : 0.f);
                const float repeat = edge ? valueOf(*c, "repeat", 0) : 0;
                const auto& under = receiver(i);
                vec4("u_receiver", under.color.r, under.color.g, under.color.b, under.roughness);
                vec4("u_relief", under.metallic, valueOf(*c, "damage", .5f), valueOf(*c, "rounding", 0), valueOf(*c, "parallax", 0));
                vec4("u_edgeStrip", valueOf(*c, "feather", .45f), breakup(*c), repeat, valueOf(*c, "seed", 0));
                bgfx::setTexture(0, u.at("s_base"), image(d.named(m), ""), (repeat > 0 ? 0u : BGFX_SAMPLER_U_CLAMP) | BGFX_SAMPLER_V_CLAMP);
                bgfx::setTexture(6, u.at("s_ao"), d.images.at(""));
                d.bindBox();
                // The far sides of the box, so that it also works with the eye in it. The surface decides, not the depth.
                bgfx::setState(BGFX_STATE_WRITE_RGB | BGFX_STATE_BLEND_ALPHA | (bx::dot(bx::cross(vec(side(poses[i], 0)), vec(side(poses[i], 1))), vec(side(poses[i], 2))) > 0 ? BGFX_STATE_CULL_CW : BGFX_STATE_CULL_CCW));
                bgfx::submit(color, count > 1 ? batch->second : d.extra.at("decal"));
                stats.draws++, stats.objects += count, stats.triangles += 12 * count;
            }
            return;
        }
        std::ranges::sort(d.water, std::greater{}, [&](auto& w) { return length(Vec3{poses[w.first].m[12], poses[w.first].m[13], poses[w.first].m[14]} - cam.eye); });
        for (auto [i, c] : d.water) {
            auto& m = level.objects[i].material;
            const auto river = c->type == "River" ? d.laid.find(i) : d.laid.end();
            const bool flows = river != d.laid.end();
            Waves waves(*c);
            if (flows)
                waves.height = .06f, waves.length = 3;
            const auto top = flows ? river->second.place : waterPlace(poses[i]);
            place(top), lighting(m), scene(*c, {1, 1, 1});
            bgfx::setTexture(6, u.at("s_ao"), d.images.at(""));
            vec4("u_water", waves.height, waves.length, valueOf(*c, "foam", .6f), std::max(.05f, valueOf(*c, "clear", 5)));
            vec4("u_waterMore", float(std::fmod(d.air.seconds, 4096.)), std::max(length(side(top, 0)), length(side(top, 2))), valueOf(*c, "speed", 1.5f), 0);
            if (d.sea && d.sea->shown && d.sea->object == i) {
                const auto shown = d.images.find(seaImage(d.current));
                vec4("u_waterMore", float(std::fmod(d.air.seconds, 4096.)), std::max(length(side(top, 0)), length(side(top, 2))), 0, shown != d.images.end());
                if (shown != d.images.end())
                    bgfx::setTexture(9, u.at("s_last"), shown->second, BGFX_SAMPLER_UVW_CLAMP), bgfx::setUniform(u.at("u_before"), d.sea->mirrored.m);
            } else
                bgfx::setTexture(9, u.at("s_last"), d.images.at(""));
            const auto rings = d.rings.find(i);
            const bool answers = rings != d.rings.end() && !flows;
            vec4("u_rings", answers ? rings->second.x : 0, answers ? rings->second.z : 0, answers ? 1.f : 0.f, valueOf(*c, "detail", 0));
            bgfx::setTexture(2, u.at("s_rings"), answers ? rings->second.map : d.images.at(""));
            const auto phase = waves.phases(d.air.seconds);
            vec4("u_waves", phase[0], phase[1], phase[2], phase[3]);
            bgfx::setTexture(0, u.at("s_base"), {nearest}, BGFX_SAMPLER_UVW_CLAMP);
            if (flows) {
                bgfx::setVertexBuffer(0, river->second.buffer);
                bgfx::setState(BGFX_STATE_WRITE_RGB | BGFX_STATE_WRITE_A | BGFX_STATE_WRITE_Z | BGFX_STATE_DEPTH_TEST_LESS);
                bgfx::submit(color, d.extra.at("river"));
                stats.draws++, stats.objects++, stats.triangles += uint32_t(river->second.mesh.size() / 3);
                continue;
            }
            if (!bgfx::isValid(d.waves)) {
                constexpr int cells = Data::waveCells;
                auto* memory = bgfx::alloc((cells + 1) * (cells + 1) * 5 * sizeof(float));
                auto* out = reinterpret_cast<float*>(memory->data);
                for (int z = 0; z <= cells; z++)
                    for (int x = 0; x <= cells; x++)
                        for (float v : {2.f * x / cells - 1, 2.f * z / cells - 1, 0.f, 0.f, 0.f})
                            *out++ = v;
                d.waves = bgfx::createVertexBuffer(memory, d.screenLayout);
                std::vector<unsigned> order;
                for (unsigned z = 0; z < cells; z++)
                    for (unsigned x = 0; x < cells; x++)
                        for (unsigned k : {0u, cells + 1u, cells + 2u, 0u, cells + 2u, 1u})
                            order.push_back(z * (cells + 1) + x + k);
                d.waveOrder = Data::Indices::make(order, size_t(cells + 1) * (cells + 1));
            }
            if(waves.spectrum>0){
                constexpr int n=coast::Spectrum::n;
                if(!bgfx::isValid(d.oceanMap))
                    d.oceanMap=bgfx::createTexture2D(n,n,false,1,bgfx::TextureFormat::RGBA32F);
                const double time=d.air.seconds*waves.speed;
                if(d.fftTime!=time){
                    const auto& fft=coast::ocean(time);
                    bgfx::updateTexture2D(d.oceanMap,0,0,0,0,n,n,bgfx::copy(fft.map.data(),sizeof(fft.map)));
                    d.fftTime=time;
                }
            }
            vec4("u_spectrum",waves.spectrum*waves.height,0,0,0);
            bgfx::setTexture(4,u.at("s_occlusion"),waves.spectrum>0?d.oceanMap:d.images.at(""));
            const bool breaks = d.sea && d.sea->object == i && d.surfStrength > 0;
            vec4("u_coast",d.beach.x,d.beach.z,breaks ? d.surfStrength : 0.f,0.f);
            bgfx::setTexture(3,u.at("s_surface"),breaks ? d.surfMap : d.images.at(""),BGFX_SAMPLER_UVW_CLAMP);
            const auto map = d.images.find(c->file); // Without one it goes the same way everywhere: "" is white.
            const auto [red, green] = flowAxes(*c, poses[i]);
            vec4("u_flow", red.x, red.z, green.x, green.z);
            bgfx::setTexture(11, u.at("s_flow"), map != d.images.end() ? map->second : d.images.at(""), BGFX_SAMPLER_UVW_CLAMP);
            bgfx::setVertexBuffer(0, d.waves);
            bgfx::setIndexBuffer(d.waveOrder);
            bgfx::setState(BGFX_STATE_WRITE_RGB | BGFX_STATE_WRITE_A | BGFX_STATE_WRITE_Z | BGFX_STATE_DEPTH_TEST_LESS);
            bgfx::submit(color, d.extra.at("water"));
            stats.draws++, stats.objects++, stats.triangles += Data::waveCells * Data::waveCells * 2;
            if(breaks){
                auto submitLip=[&](const std::vector<LitVertex>& mesh,bool spray){
                    const auto count=uint32_t(mesh.size());
                    if(!count || bgfx::getAvailTransientVertexBuffer(count,d.layout)<count) return;
                    bgfx::TransientVertexBuffer buffer;
                    bgfx::allocTransientVertexBuffer(&buffer,count,d.layout);
                    std::memcpy(buffer.data,mesh.data(),mesh.size()*sizeof(LitVertex));
                    bgfx::setVertexBuffer(0,&buffer);
                    vec4("u_eyeRough",cam.eye.x,cam.eye.y,cam.eye.z,0);
                    vec4("u_spectrum",spray?1.f:0.f,float(std::fmod(d.air.seconds,4096.)),level.sunlight,level.ambient);
                    bgfx::setState(BGFX_STATE_WRITE_RGB|BGFX_STATE_DEPTH_TEST_LEQUAL|BGFX_STATE_BLEND_ALPHA);
                    bgfx::submit(color,d.extra.at("breaker"));
                    stats.draws++; stats.triangles+=count/3;
                };
                submitLip(d.lips.sheet,false);
                submitLip(d.lips.mist,true);
            }
        }
        if (ao != UINT16_MAX) {
            vec4("u_tintMetal", level.sunColor.r * level.sunlight, level.sunColor.g * level.sunlight, level.sunColor.b * level.sunlight, 0);
            bgfx::setTexture(0, u.at("s_tex0"), {ao}, BGFX_SAMPLER_UVW_CLAMP);
            bgfx::setVertexBuffer(0, d.screen);
            bgfx::setState(BGFX_STATE_WRITE_RGB | BGFX_STATE_BLEND_ADD);
            bgfx::submit(color, d.post.at("same"));
        }
    };
    // How many layers of fur a thing needs whose nearest place is so far away. None where it is thinner than a pixel.
    auto layers = [&](const Material& m, const Matrix& at, const Bounds& box) {
        if (m.fur <= 0 || mode == Mode::Depth || d.view == View::Wireframe)
            return 0;
        Vec3 to = cam.eye - Vec3{at.m[12], at.m[13], at.m[14]}, sides[3];
        float away = 0;
        for (int i = 0; i < 3; i++)
            sides[i] = {at.m[i * 4], at.m[i * 4 + 1], at.m[i * 4 + 2]}, to = to - sides[i] * box.center[i];
        for (int i = 0; i < 3; i++) // Of its box, along each side.
            if (const float wide = length(sides[i]); wide > 0)
                away += std::pow(std::max(std::abs(dot(to, sides[i])) / wide - box.extent[i] * wide, 0.f), 2.f);
        away = std::max(std::sqrt(away), cam.nearPlane);
        const float pixels = m.fur * h / (cam.ortho > 0 ? cam.ortho : 2 * std::tan(bx::toRad(cam.fov) / 2) * away);
        return pixels < 1 ? 0 : std::clamp(int(pixels / 2), 4, 16);
    };
    // Draws them with all that is bound, after the thing itself with BGFX_DISCARD_NONE.
    auto drawFur = [&](const Material& m, int count, uint32_t triangles, auto submit) {
        bgfx::setState(BGFX_STATE_WRITE_RGB | BGFX_STATE_WRITE_A | BGFX_STATE_WRITE_Z | BGFX_STATE_DEPTH_TEST_LESS);
        for (int i = count; i; i--) { // From the outside in: then the card leaves out what lies under hairs.
            vec4("u_fur", float(i) / float(count), m.fur, std::clamp(m.fur / 12, .001f, .01f), 0);
            submit(i == 1 ? BGFX_DISCARD_ALL : BGFX_DISCARD_NONE);
            stats.draws++, stats.triangles += triangles;
        }
    };
    const uint64_t lit = BGFX_STATE_WRITE_RGB | BGFX_STATE_WRITE_A |
                         (mode == Mode::AfterDepth ? BGFX_STATE_DEPTH_TEST_LEQUAL : BGFX_STATE_WRITE_Z | BGFX_STATE_DEPTH_TEST_LESS);
    if (mode >= Mode::Decals)
        drawOver();
    else for (size_t i : d.others) {
        auto& o = level.objects[i];
        if (o.open >= .5f && d.posed.contains(o.model)) // shortcut: goes at once and does not fade, add the fade to the skin shaders when that shows.
            continue;
        auto own = d.laid.find(i);
        if (own != d.laid.end() && !own->second.shows())
            own = d.laid.end();
        const auto worn = d.worn.find(i);
        const bool wears = worn != d.worn.end(), other = wears || own != d.laid.end(); // other: not its model.
        const Matrix pose = wears ? Transform{}.matrix() : other ? own->second.place : poses[i];
        if (!other && !o.terrain && !d.loaded(o.model)) {
            stats.loading++; // Still loading or failed. Draw it once its mesh arrives.
            continue;
        }
        const bool skinned = d.posed.contains(o.model);
        auto submit = [&](const Bounds& box, uint32_t vertices, auto bind) {
            stats.queued++;
            if (outside(box, pose, cameraVP, caps->homogeneousDepth)) {
                stats.culled++;
                return;
            }
            if (vertices >= Data::worth && d.hides(box, pose)) {
                stats.culled++, stats.hidden++;
                return;
            }
            bgfx::setTransform(pose.m);
            bind();
            static const Material dull{.roughness = .9f};
            const bool far = !wears && other && bgfx::isValid(own->second.colors);
            Material glass; // Of a monitor: only the light of its picture.
            const bool monitor = wears && !o.components.empty() && findComponent(o, "Monitor");
            if (monitor)
                glass.color = 0u, glass.roughness = 1, glass.metallic = 0, glass.emissive = 0xffffffu, glass.emission = monitorImage + std::to_string(i);
            auto& m = monitor ? glass : far ? dull : o.material;
            Matrix inverse, normal;
            bx::mtxInverse(inverse.m, pose.m);
            bx::mtxTranspose(normal.m, inverse.m);
            bgfx::setUniform(u.at("u_normalMtx"), normal.m);
            const auto* made = far || monitor || (o.terrain && !other) ? nullptr : d.ownOf(m);
            const bool holes = !far && (!o.terrain || other) && (made ? made->changes || Data::hasHoles(m) : Data::hasHoles(m));
            if (holes)
                d.setCut(m);
            if (made)
                d.setCut(m), d.setOwn(m, mode == Mode::Depth);
            const std::string cut = skinned && !other ? "skin cut" : "lit cut";
            const std::string kind = skinned && !other ? "skin" : "lit";
            if (mode == Mode::Depth) {
                bgfx::setState(BGFX_STATE_WRITE_Z | BGFX_STATE_DEPTH_TEST_LESS);
                bgfx::submit(color, holes && made ? made->programs.at(kind + " depth") : holes ? d.extra.at(cut + " depth") : skinned && !other ? d.extra.at("skin depth") : d.prepass);
                stats.draws++;
                stats.objects++;
                stats.triangles += vertices / 3;
                return;
            }
            const bool wire = d.view == View::Wireframe;
            if (wire)
                d.bindEdges(vertices);
            bgfx::setState(lit | (wire ? BGFX_STATE_PT_LINES : 0));
            lighting(m);
            textures(m);
            if (far)
                bgfx::setTexture(0, u.at("s_base"), own->second.colors);
            const bool wetGround = o.terrain && !other && d.mirrored && mode == Mode::AfterDepth && behind != UINT16_MAX && d.roof >= 0 && d.air.wet > 0 && d.air.white <= 0 &&
                                   !(d.air.tracks && std::ranges::any_of(o.terrain->layers, &Terrain::Layer::soft)); // shortcut: soft ground does not mirror what is around it, because it has no free place for both. When a shader can have more than 16 pictures.
            bool mapped = false;
            if (o.terrain && !other) {
                auto& t = *o.terrain;
                constexpr uint32_t sharp = BGFX_SAMPLER_MIN_ANISOTROPIC | BGFX_SAMPLER_MAG_ANISOTROPIC;
                float layers[6][4];
                for (int k = 0; k < 4; k++) {
                    auto& l = t.layers[k];
                    float v[4] = {l.color.r, l.color.g, l.color.b, t.size / l.tile};
                    std::copy(v, v + 4, layers[k]);
                    layers[4][k] = l.vary, layers[5][k] = l.soft;
                    bgfx::setTexture(uint8_t(9 + k), u.at("s_layer" + std::to_string(k)), image(d.named(l.texture), ""), sharp);
                }
                bgfx::setTexture(8, u.at("s_weights"), d.grounds.at(i).weights);
                if (wetGround) // As in textures(), at the places of the colored glass and the marks in the snow.
                    bgfx::setTexture(0, u.at("s_last"), d.past, BGFX_SAMPLER_UVW_CLAMP), bgfx::setTexture(14, u.at("s_visible"), {behind}, BGFX_SAMPLER_POINT | BGFX_SAMPLER_UVW_CLAMP);
                else
                    bgfx::setTexture(0, u.at("s_panes"), d.tinted ? bgfx::getTexture(d.paneMap) : d.images.at(""));
                // Without lists, this slot has the picture of the material that glows.
                bgfx::setTexture(5, u.at("s_lampList"), d.blocks[3][3] > 0 ? d.lists[d.listNow] : image(d.named(m.emission), ""));
                bgfx::setUniform(u.at("u_layer"), layers, 6);
                vec4("u_ground", float(t.cells), t.size, t.blend, 0);
                if (const auto maps = hasMaps(t) ? d.layerPictures.find(Data::mapsKey(t)) : d.layerPictures.end(); maps != d.layerPictures.end() && bgfx::isValid(maps->second.texture))
                    bgfx::setTexture(2, u.at("s_layerMaps"), maps->second.texture), mapped = true;
            }
            const int fur = skinned && !other && !made ? layers(m, pose, box) : 0;
            bgfx::submit(color, made ? made->programs.at(kind) : holes ? d.extra.at(cut) : other ? d.lit : wetGround ? (mapped ? d.wetGroundMaps : d.wetGround) : o.terrain ? (mapped ? d.groundMaps : d.ground) : skinned ? d.extra.at("skin") : d.lit, 0, fur ? BGFX_DISCARD_NONE : BGFX_DISCARD_ALL);
            if (fur)
                drawFur(m, fur, vertices / 3, [&](uint8_t discard) { bgfx::submit(color, d.extra.at("skin fur"), 0, discard); });
            stats.draws++;
            stats.objects++;
            stats.triangles += vertices / 3;
        };
        if (wears)
            submit(worn->second.bounds, worn->second.count, [&] { bgfx::setVertexBuffer(0, worn->second.buffer, 0, worn->second.count); });
        else if (other && !own->second.chunks.empty()) {
            for (auto& c : own->second.chunks)
                if (c.mesh)
                    submit(c.bounds, uint32_t(c.mesh->size()), [&] { bgfx::setVertexBuffer(0, c.buffer); });
        } else if (other)
            submit(own->second.bounds, uint32_t(own->second.mesh.size()), [&] { bgfx::setVertexBuffer(0, own->second.buffer); });
        else if (o.terrain)
            for (auto& p : d.grounds.at(i).parts)
                submit(p.bounds, p.levels[size_t(p.level)].count, [&] { bgfx::setVertexBuffer(0, p.buffer, p.levels[size_t(p.level)].first, p.levels[size_t(p.level)].count); });
        else
            submit(d.bounds.at(o.model), d.vertices(o.model, 0), [&] { d.bind(o.model, 0); });
    }
    const bool depth = mode == Mode::Depth, over = mode >= Mode::Decals;
    static const std::vector<Instance> none;
    auto batches = over ? std::vector<Data::Batch>{} : d.batches(d.seen, 0);
    if (depth) // Near things first, so that they hide the many impostors behind them. The view keeps this order.
        std::ranges::stable_sort(batches, {}, [](auto& b) { return std::pair(b.look->impostor != nullptr, b.look->level); });
    // bgfx sorts by program. Switch the whole group together to preserve the order at equal depth.
    const bool simple = mode == Mode::AfterDepth && d.cardPicks && d.extra.contains("plant") &&
                        std::all_of(batches.begin(), batches.end(), [](const auto& b) {
                            return b.look->impostor || Data::simplePlant(*b.look->material);
                        });
    for (auto& batch : batches) {
        auto& look = *batch.look;
        auto& copies = batch.copies ? *batch.copies : none;
        auto& m = *look.material;
        const bool blades = !d.shapes.at(*look.model).grassCounts.empty();
        if (blades && !d.vertices(*look.model, uint8_t(look.level)))
            continue;
        const auto* made = blades || look.impostor ? nullptr : d.ownOf(m);
        const bool holes = Data::hasHoles(m) || (made && made->changes); // Also corners that move.
        const bool flat = look.impostor, one = copies.size() == 1 && !flat && !blades && !look.fading && !copies[0].matrix[7] && m.roots <= 0 && m.shades <= 0 && m.fur <= 0 && !holes;
        uint32_t count = one ? 1 : d.setCopies(batch);
        if (!count)
            continue;
        if (batch.copies)
            stats.dropped += uint32_t(copies.size()) - count;
        else
            count = 0; // Only the card knows. See Stats::plants.
        uint32_t vertices = 6;
        if (flat) {
            auto& picked = *look.impostor;
            auto& box = d.bounds.at(picked.model).center;
            bgfx::setVertexBuffer(0, d.quad);
            vec4("u_impostor", box[0], box[1], box[2], d.shapes.at(picked.model).radius);
            vec4("u_atlas", pictures, used, caps->originBottomLeft ? 1.f : -1.f, used * picture / 2);
            auto& half = d.bounds.at(picked.model).extent;
            const float radius = d.shapes.at(picked.model).radius;
            vec4("u_upper", picked.upper, half[0] / radius, half[1] / radius, half[2] / radius);
            vec4("u_eyeRough", cam.eye.x, cam.eye.y, cam.eye.z, 0);
            vec4("u_shadowInfo", caps->originBottomLeft ? 1.f : -1.f, caps->homogeneousDepth ? 1.f : 0.f, 0, 1.f / resolution);
            bgfx::setTexture(0, u.at("s_base"), picked.maps[0]);
            bgfx::setTexture(2, u.at("s_normal"), picked.maps[1]);
            if (!depth) {
                for (int i : {2, 3})
                    bgfx::setTexture(i == 2 ? 3 : 5, u.at(i == 2 ? "s_surface" : "s_emission"), bgfx::isValid(picked.maps[i]) ? picked.maps[i] : d.images.at(""));
                if (nearest != UINT16_MAX)
                    bgfx::setTexture(8, u.at("s_visible"), {nearest}, BGFX_SAMPLER_POINT | BGFX_SAMPLER_UVW_CLAMP);
            }
        } else {
            d.bind(*look.model, uint8_t(look.level), depth && !holes);
            if (look.fading) {
                const auto back = bx::normalize(bx::sub(vec(cam.eye), vec(cam.target)));
                vec4("u_open", level.hole.feet.x, level.hole.feet.y, level.hole.feet.z, level.hole.radius), vec4("u_openWay", back.x, back.y, back.z, 0);
            }
            if (holes || look.fading || made || d.lively) // Without holes, the shaders of things that change must know it too.
                d.setCut(m);
            if (made)
                d.setOwn(m, depth && holes);
            vertices = d.vertices(*look.model, uint8_t(look.level));
            if (!depth)
                textures(m);
            if (one) {
                bgfx::setTransform(alone(copies[0]).m);
                Matrix inverse, normal;
                bx::mtxInverse(inverse.m, alone(copies[0]).m);
                bx::mtxTranspose(normal.m, inverse.m);
                bgfx::setUniform(u.at("u_normalMtx"), normal.m);
            }
        }
        const bool wire = !depth && !flat && d.view == View::Wireframe;
        if (wire)
            d.bindEdges(vertices, &d.shapes.at(*look.model), look.level);
        if (!depth) {
            lighting(m);
            if (one) // A single plant has its own shade.
                vec4("u_tintMetal", copies[0].tint[0], copies[0].tint[1], copies[0].tint[2], m.metallic);
        }
        bgfx::setState(depth ? BGFX_STATE_WRITE_Z | BGFX_STATE_DEPTH_TEST_LESS : lit | (wire ? BGFX_STATE_PT_LINES : 0));
        d.setSway();
        if (blades)
            bgfx::setUniform(u.at("u_grass"), d.grassUniform);
        if (simple && !flat && !one) {
            d.submit(color, d.extra.at(blades ? "plant grass" : look.fading ? "plant fade" : "plant"), batch);
        } else if (blades) {
            d.submit(color, d.extra.at(Data::hasHoles(m) ? (depth ? "grass cut depth" : "grass cut") : depth ? "grass depth" : "grass"), batch);
        } else {
            int fur = 0;
            if (!flat && !made && !look.fading)
                for (auto& c : copies) {
                    Matrix at;
                    std::copy(std::begin(c.matrix), std::end(c.matrix), at.m);
                    fur = std::max(fur, layers(m, at, d.bounds.at(*look.model)));
                }
            d.submit(color, made && (holes || !depth) ? made->programs.at(std::string(one ? "lit" : "many") + (depth ? " depth" : "")) : flat ? d.extra.at(depth ? "depth" : nearest != UINT16_MAX ? "color after depth" : "color") : one ? (depth ? d.prepass : d.lit) : d.extra.at(look.fading ? (depth ? "fade depth" : "fade") : Data::hasHoles(m) ? (depth ? "many cut depth" : "many cut") : depth ? "many depth" : "many"), batch, fur ? BGFX_DISCARD_NONE : BGFX_DISCARD_ALL);
            if (fur)
                drawFur(m, fur, vertices / 3 * count, [&](uint8_t discard) { d.submit(color, d.extra.at("many fur"), batch, discard); });
        }
        stats.draws++;
        stats.objects += count;
        if (d.sample)
            d.record(batch, depth ? d.sample->depth : d.sample->color, depth ? 1 : 0, count, vertices);
        stats.impostors += flat ? count : 0;
        stats.triangles += vertices / 3 * count;
    }
    stats.objects -= std::min<uint32_t>(stats.objects, uint32_t(d.twice));
    if (linear && mode != Mode::Depth && mode != Mode::Decals && mode != Mode::Mist && mode != Mode::Glass && mode != Mode::Air && (d.view == View::Shaded || d.view == View::Clay)) {
        if (cam.ortho <= 0 && !over) { // The environment behind everything: drawn on the far plane where nothing else wrote depth.
            bgfx::setVertexBuffer(0, d.screen);
            bgfx::setTexture(0, u.at("s_env"), environment);
            bgfx::setState(BGFX_STATE_WRITE_RGB | BGFX_STATE_WRITE_A | BGFX_STATE_DEPTH_TEST_LEQUAL);
            // The sun or the moon, then the stars. Clouds hide both.
            const float clear = 1 - std::max(d.air.rain, d.air.snow), height = d.air.hour < 0 ? 1.f : sunHeight(d.air.hour);
            // An environment image has its own sun. Without Day, the sun of the level shows from the level Medium.
            const float shines = d.shines(level);
            vec4("u_sunPower", sun.x, sun.y, sun.z, !d.graphics.sky ? 0.f : d.air.hour < 0 ? shines * 40 : clear * std::clamp(std::abs(height) * 12, 0.f, 1.f) * (height < 0 ? 2.f : 40.f));
            vec4("u_sunColor", level.sunColor.r, level.sunColor.g, level.sunColor.b, d.graphics.sky ? clear * std::clamp(-height * 4, 0.f, 1.f) : 0.f);
            const bool deep = bgfx::isValid(d.deepSky);
            vec4("u_sky", shines, d.graphics.sky > 2 ? 1.f : 0.f, deep ? .5f / d.deepSkySize[0] : 0, deep ? .5f / d.deepSkySize[1] : 0);
            // With light of the sky from its sides, s_env already has them, and only in steps. So the sky is drawn from its own colors.
            const bool own = level.look.natural > 0 && level.environment.empty();
            const float colors[3][4]{{level.zenith.r, level.zenith.g, level.zenith.b, own ? 1.f : 0.f}, {level.horizon.r, level.horizon.g, level.horizon.b, 0}, {level.ground.r, level.ground.g, level.ground.b, 0}};
            bgfx::setUniform(u.at("u_skyColors"), colors, 3);
            bgfx::setTexture(1, u.at("s_tex0"), deep ? d.deepSky : d.images.at(""), BGFX_SAMPLER_UVW_CLAMP);
            vec4("u_eyeRough", cam.eye.x, cam.eye.y, cam.eye.z, 0);
            clouds();
            bgfx::submit(color, d.sky);
            if (d.roof >= 0) {
                drawFalling(level, cam, color, lamplight);
                stats.draws += (d.air.rain > 0) + (d.air.snow > 0);
            }
        }
        auto way = [&](const Sprites& s) { return dot(s.all.front().at - cam.eye, Vec3{forward.x, forward.y, forward.z}); };
        std::stable_sort(d.sprites.begin(), d.sprites.end(), [&](auto& a, auto& b) { return a.layer != b.layer ? a.layer < b.layer : way(a) > way(b); });
        if (cam.light < 1 && !d.sprites.empty() && !over) {
            auto* memory = bgfx::alloc(16 * 256 * sizeof(float));
            auto* rows = reinterpret_cast<float*>(memory->data);
            std::fill(rows, rows + 16 * 256, 1e9f);
            for (size_t i = 0; i < d.lights.size() && i < 16; i++)
                if (d.lights[i].stops.size() == 256)
                    std::ranges::copy(d.lights[i].stops, rows + i * 256);
            bgfx::updateTexture2D(d.stops, 0, 0, 0, 0, 256, 16, memory);
        }
        std::vector<Instance> pictures;
        for (size_t k = 0; k < d.sprites.size() && !over;) {
            auto& of = d.sprites[k];
            pictures.clear();
            for (; k < d.sprites.size() && d.sprites[k].texture == of.texture && d.sprites[k].smooth == of.smooth; k++) {
                auto& s = d.sprites[k];
                // In a flat view, 3D shapes stand between the layers.
                const float nearer = cam.ortho > 0 ? float(s.layer) : 0;
                for (auto& one : s.all) {
                    float v[]{one.at.x - forward.x * nearer, one.at.y - forward.y * nearer, one.at.z - forward.z * nearer, 0, one.right.x, one.right.y, one.right.z, 0, one.up.x, one.up.y, one.up.z, 0};
                    auto& i = pictures.emplace_back();
                    std::copy(v, v + 12, i.matrix), std::copy(one.rect, one.rect + 4, i.matrix + 12);
                    i.tint[0] = s.color.r, i.tint[1] = s.color.g, i.tint[2] = s.color.b, i.tint[3] = s.opacity;
                }
            }
            const auto count = d.setInstances(pictures);
            stats.dropped += uint32_t(pictures.size()) - count;
            if (!count)
                continue;
            bgfx::setTexture(0, u.at("s_base"), image(of.texture, ""), of.smooth ? 0 : BGFX_SAMPLER_MAG_POINT);
            bgfx::setVertexBuffer(0, d.quad);
            bgfx::setState(BGFX_STATE_WRITE_RGB | BGFX_STATE_DEPTH_TEST_LEQUAL | BGFX_STATE_BLEND_ALPHA);
            vec4("u_flat", cam.light, 0, 0, 0);
            if (cam.light < 1)
                lamplight();
            bgfx::setTexture(13, u.at("s_lamps"), d.stops);
            bgfx::submit(color, d.extra.at("sprite"));
            stats.draws++, stats.objects += count, stats.triangles += count * 2;
        }
        // Particles, far ones first. shortcut: a hard line where they cut a surface without a prepass: SSAO off, or a flat view.
        struct Far {
            float distance;
            const Particles* of;
            const Particles::One* one;
            const Particles::Piece* piece = nullptr; // Or this.
        };
        std::vector<Far> order;
        auto ahead = [&](Vec3 at) { return bx::dot(bx::sub(vec(at), vec(cam.eye)), forward); };
        if (!d.after || over) // Else they come over the water, in their own pass.
            for (auto& p : d.particles) {
                for (auto& one : p.all)
                    if (float z = ahead(one.position); z > -one.size && one.opacity > 0)
                        order.push_back({z, &p, &one});
                for (auto& piece : p.trails)
                    if (float z = std::max(ahead(piece.from.at), ahead(piece.to.at)); z > 0)
                        order.push_back({z, &p, nullptr, &piece});
            }
        std::sort(order.begin(), order.end(), [](auto& a, auto& b) { return a.distance < b.distance; });
        if (order.size() > mostParticles)
            stats.dropped += uint32_t(order.size() - mostParticles), order.resize(mostParticles);
        auto litDots = [&](const Particles& of) {
            const float sky = level.ambient / 3.14159f, direct = level.sunlight * .25f; // The sun shines through it.
            vec4("u_tintMetal", d.sh[0][0] * sky, d.sh[0][1] * sky, d.sh[0][2] * sky, 0);
            vec4("u_sunColor", level.sunColor.r * direct, level.sunColor.g * direct, level.sunColor.b * direct, 0);
            bgfx::setUniform(u.at("u_cascadeVP"), d.cascadeVP, 3);
            vec4("u_cascade", d.splits[0], d.splits[1], d.splits[2], level.shadows && level.sunlight > 0 && linear ? 1.f : 0.f);
            vec4("u_camForward", forward.x, forward.y, forward.z, 0);
            vec4("u_shadowInfo", caps->originBottomLeft ? 1.f : -1.f, caps->homogeneousDepth ? 1.f : 0.f, 0, 1.f / resolution);
            bgfx::setTexture(1, u.at("s_depth"), bgfx::getTexture(d.shadow));
            vec4("u_eyeRough", cam.eye.x, cam.eye.y, cam.eye.z, 0);
            const bool soft = behind != UINT16_MAX && !of.cord;
            vec4("u_drop", 0, of.cord ? 2.f : of.texture.empty() ? 0.f : 1.f, soft, caps->homogeneousDepth);
            if (soft) {
                vec4("u_depthProj", 0, 0, proj.m[10], proj.m[14]);
                bgfx::setTexture(8, u.at("s_visible"), {behind}, BGFX_SAMPLER_POINT | BGFX_SAMPLER_UVW_CLAMP);
            }
            vec4("u_sunPower", sun.x, sun.y, sun.z, 0);
            vec4("u_fog", d.fog[0], d.fog[1], d.fog[2], d.fog[3]);
            vec4("u_fogStart", d.fogStart, std::clamp(d.air.gloom, 0.f, 1.f), 0, 0);
            bgfx::setTexture(7, u.at("s_env"), environment);
            lamplight();
        };
        std::vector<Instance> copies;
        for (size_t end = order.size(); end;) {
            auto& of = *order[end - 1].of;
            copies.clear();
            for (; end && (order[end - 1].of == &of || (order[end - 1].of->texture == of.texture && order[end - 1].of->cord == of.cord)); end--) {
                Instance& i = copies.emplace_back();
                i.tint[3] = order[end - 1].of->glow;
                if (auto* piece = order[end - 1].piece) {
                    auto &[from, to, c] = *piece;
                    float v[]{from.at.x, from.at.y, from.at.z, from.size, c.r, c.g, c.b, from.opacity, from.along.x, from.along.y, from.along.z, to.opacity, to.at.x, to.at.y, to.at.z, to.size};
                    std::copy(v, v + 16, i.matrix);
                    i.tint[0] = to.along.x, i.tint[1] = to.along.y, i.tint[2] = to.along.z;
                    continue;
                }
                auto& one = *order[end - 1].one;
                const float pull = order[end - 1].of->stretch;
                float v[]{one.position.x, one.position.y, one.position.z, one.size, one.color.r, one.color.g, one.color.b, one.opacity,
                          one.velocity.x * pull, one.velocity.y * pull, one.velocity.z * pull, one.angle, one.cell, float(order[end - 1].of->columns), float(order[end - 1].of->rows), 0};
                std::copy(v, v + 16, i.matrix);
            }
            const auto count = d.setInstances(copies);
            stats.dropped += uint32_t(copies.size()) - count;
            if (!count)
                continue;
            litDots(of);
            bgfx::setTexture(0, u.at("s_base"), image(of.texture, ""), BGFX_SAMPLER_U_CLAMP | BGFX_SAMPLER_V_CLAMP);
            bgfx::setVertexBuffer(0, d.quad);
            bgfx::setState(BGFX_STATE_WRITE_RGB | BGFX_STATE_DEPTH_TEST_LEQUAL | BGFX_STATE_BLEND_FUNC(BGFX_STATE_BLEND_ONE, BGFX_STATE_BLEND_INV_SRC_ALPHA));
            bgfx::submit(color, d.extra.at("particles"));
            stats.draws++, stats.objects += count, stats.triangles += count * 2;
        }
        if (!d.after || over) // shortcut: all of them come over the others, and each is as it was born. Sort them when large ones that cover are needed.
            for (auto& p : d.particles) {
                const auto it = p.cloud ? d.clouds.find(p.cloud->id) : d.clouds.end();
                if (it == d.clouds.end() || it->second.fresh)
                    continue;
                if (!bgfx::isValid(d.cloudCorners)) {
                    constexpr auto all = uint32_t(Particles::mostInCloud);
                    bgfx::VertexLayout layout;
                    layout.begin().add(bgfx::Attrib::Position, 3, bgfx::AttribType::Float).end();
                    auto *corners = bgfx::alloc(all * 48), *numbers = bgfx::alloc(all * 24);
                    auto* c = reinterpret_cast<float*>(corners->data);
                    auto* n = reinterpret_cast<uint32_t*>(numbers->data);
                    for (uint32_t k = 0; k < all; k++) {
                        for (auto [cx, cy] : {std::pair{-1.f, -1.f}, {1.f, -1.f}, {1.f, 1.f}, {-1.f, 1.f}})
                            *c++ = cx, *c++ = cy, *c++ = float(k);
                        for (uint32_t v : {0u, 1u, 2u, 0u, 2u, 3u})
                            *n++ = k * 4 + v;
                    }
                    d.cloudCorners = bgfx::createVertexBuffer(corners, layout), d.cloudOrder = bgfx::createIndexBuffer(numbers, BGFX_BUFFER_INDEX32);
                }
                auto& c = *p.cloud;
                litDots(p);
                const float values[4][4]{{c.from.r, c.from.g, c.from.b, c.opacity}, {c.to.r, c.to.g, c.to.b, c.endOpacity}, {c.size, c.grow, c.vary, c.life}, {p.stretch, c.turn, p.glow, 0}};
                bgfx::setUniform(u.at("u_cloudLook"), values, 4);
                bgfx::setTexture(0, u.at("s_base"), image(p.texture, ""), BGFX_SAMPLER_U_CLAMP | BGFX_SAMPLER_V_CLAMP);
                bgfx::setTexture(2, u.at("s_tex0"), it->second.state[it->second.now][0]);
                bgfx::setTexture(3, u.at("s_tex1"), it->second.state[it->second.now][1]);
                const auto count = uint32_t(std::min<uint64_t>(std::min(c.most, Particles::mostInCloud), it->second.born));
                bgfx::setVertexBuffer(0, d.cloudCorners);
                bgfx::setIndexBuffer(d.cloudOrder, 0, count * 6);
                bgfx::setState(BGFX_STATE_WRITE_RGB | BGFX_STATE_DEPTH_TEST_LEQUAL | BGFX_STATE_BLEND_FUNC(BGFX_STATE_BLEND_ONE, BGFX_STATE_BLEND_INV_SRC_ALPHA));
                bgfx::submit(color, d.extra.at("cloud"));
                stats.draws++, stats.objects += count, stats.triangles += count * 2;
            }
    }
    if (d.sample) {
        auto& pass = depth ? d.sample->depth : over ? d.sample->overlays : d.sample->color;
        pass.draws += stats.draws;
        pass.triangles += stats.triangles;
        pass.impostors += stats.impostors;
    }
    return stats;
}
void Lighting::choose(size_t which) { data->choose(which); }
void Lighting::cut() { data->invalidate(), data->farDrawn.reset(), data->pastVP.reset(), data->pastKept = data->fogAir.kept = false, data->pastPoses.clear(), data->adapted.reset(); }
float balance(PostSettings& look, Color seen) {
    if (!(std::min({seen.r, seen.g, seen.b}) >= 0 && std::max({seen.r, seen.g, seen.b}) >= .02f))
        throw std::invalid_argument("Give the color of something white or grey that is not black");
    float m[12];
    auto column = [&](int i) { return Vec3{m[i * 4], m[i * 4 + 1], m[i * 4 + 2]}; };
    // The light before the white balance that the scene has now.
    whiteBalance(look.warmth, look.magenta, m);
    const Vec3 a = column(0), b = column(1), c = column(2), now{std::pow(seen.r, 2.2f), std::pow(seen.g, 2.2f), std::pow(seen.b, 2.2f)};
    const Vec3 light = Vec3{dot(now, cross(b, c)), dot(a, cross(now, c)), dot(a, cross(b, now))} * (1 / dot(a, cross(b, c)));
    auto left = [&](float k, float t) { // How far it is from grey.
        whiteBalance(k, t, m);
        const Vec3 v = column(0) * light.x + column(1) * light.y + column(2) * light.z;
        const float most = std::max({v.x, v.y, v.z});
        return most > 0 ? std::min(1.f, 1 - std::min({v.x, v.y, v.z}) / most) : 1.f;
    };
    float k = 0, t = 0, best = left(0, 0);
    for (float step = .5f; step > 1e-4f; step *= .6f) { // Around the best place so far, in smaller and smaller steps.
        const float k0 = k, t0 = t;
        for (int i = 0; i < 25; i++) {
            const float x = std::clamp(k0 + float(i % 5 - 2) * step, -1.f, 1.f), y = std::clamp(t0 + float(i / 5 - 2) * step, -1.f, 1.f);
            if (const float cast = left(x, y); cast < best)
                best = cast, k = x, t = y;
        }
    }
    look.warmth = k, look.magenta = t;
    return best;
}
static PostSettings bare(PostSettings post) { // What needs the lens in its middle, costs much, or would come twice with that of the whole picture.
    post.ssao = post.steady = false, post.motion = post.mirrors = post.contact = post.focus = post.shafts = post.adapt = post.ink = post.bloom = post.flare = post.grain = post.fringe = post.vignette = 0;
    post.exposure = post.contrast = post.saturation = 1, post.tint = {1, 1, 1}, post.sight = 0, post.tones = 0;
    return post;
}
uint16_t Lighting::monitor(const std::string& image, const Level& level, std::span<const Matrix> poses, const Camera& camera, uint16_t w, uint16_t h, PostSettings post, uint16_t first) {
    return drawInto(image, level, poses, camera, w, h, bare(post), first);
}
std::optional<uint16_t> Lighting::mirrorWater(const Level& level, std::span<const Matrix> poses, const Camera& cam, uint16_t w, uint16_t h, const PostSettings& shown, uint16_t first) {
    auto& d = *data;
    const auto sea = *d.sea;
    const float top = sea.place.m[13];
    const bool homogeneous = bgfx::getCaps()->homogeneousDepth;
    auto toPicture = [&](const Camera& c) {
        Matrix view, proj, both;
        bx::mtxLookAt(view.m, vec(c.eye), vec(c.target), vec(c.up));
        lens(proj.m, c, float(w) / h, homogeneous);
        bx::mtxMul(both.m, view.m, proj.m);
        return both;
    };
    if (cam.eye.y <= top || outside({{0, 0, 0}, {.5f, .5f, .5f}}, poses[sea.object], toPicture(cam), homogeneous))
        return {};
    Camera under = cam;
    under.eye.y = 2 * top - cam.eye.y, under.target.y = 2 * top - cam.target.y, under.up.y = -cam.up.y;
    under.shift[0] = under.shift[1] = 0;
    d.sea->mirrored = toPicture(under);
    under.above = top - .02f; // What is in the water does not hide what is over it.
    PostSettings post = bare({});
    if (shown.fogLight > 0)
        post.fog = shown.fog, post.fogBase = shown.fogBase, post.fogHeight = shown.fogHeight, post.fogStart = shown.fogStart, post.fogLight = shown.fogLight, post.fogShade = shown.fogShade;
    post.antialias = false, post.exposure = .125f; // So that bright light fits. lit.sh takes it back.
    const auto levels = d.graphics;
    struct Back {
        Data& d;
        GraphicsSettings levels;
        Data::Sea sea;
        ~Back() { d.graphics = levels, d.sea = sea; }
    } back{d, levels, *d.sea};
    d.graphics.reflections = 0, d.graphics.shadows = std::min(levels.shadows, 1);
    const int part = levels.reflections > 2 ? 1 : 2;
    const auto next = drawInto(seaImage(d.current), level, poses, under, uint16_t(std::max(1, w / part)), uint16_t(std::max(1, h / part)), post, first);
    back.sea.shown = true;
    return next;
}
// Draws the scene into a texture of its own.
uint16_t Lighting::drawInto(const std::string& image, const Level& level, std::span<const Matrix> poses, const Camera& camera, uint16_t w, uint16_t h, const PostSettings& post, uint16_t first) {
    auto& d = *data;
    const auto shown = d.current;
    if (!image.starts_with(monitorImage) || !w || !h)
        throw std::invalid_argument("Invalid monitor: " + image);
    auto it = d.monitors.find(image);
    if (it != d.monitors.end() && (it->second.size[0] != w || it->second.size[1] != h || !d.images.contains(image))) {
        d.releaseMonitor(it->second);
        if (auto old = d.images.find(image); old != d.images.end())
            bgfx::destroy(old->second), d.images.erase(old);
        d.monitors.erase(it), it = d.monitors.end();
    }
    if (it == d.monitors.end()) {
        auto t = bgfx::createTexture2D(w, h, false, 1, camera.above ? bgfx::TextureFormat::RGBA16F : bgfx::TextureFormat::RGBA8, BGFX_TEXTURE_RT | BGFX_SAMPLER_UVW_CLAMP);
        auto target = bgfx::createFrameBuffer(1, &t, false);
        if (!bgfx::isValid(target))
            throw std::runtime_error("Monitor target allocation failed");
        d.images[image] = t, d.imageBytes[image] = size_t(w) * h * (camera.above ? 8 : 4);
        it = d.monitors.emplace(image, Data::Monitor{d.nextPicture++, target, {w, h}}).first;
    }
    d.choose(it->second.picture);
    d.plain = true;
    struct Back {
        Data& d;
        size_t to;
        ~Back() { d.plain = false, d.choose(to); }
    } back{d, shown};
    return uint16_t(first + render(level, poses, camera, w, h, post, first, it->second.target.idx).views);
}
Stats Lighting::render(const Level& level, std::span<const Matrix> poses, const Camera& camera, uint16_t shownWide,
                       uint16_t shownHigh, const PostSettings& settings, uint16_t first, uint16_t output, uint16_t x,
                       uint16_t y, GeometrySample* sample) {
    ENGINE_PROFILE("Render frame");
    if (data->jobs && data->exact != level.look.exact)
        request(level, *data->jobs);
    const auto start = sample ? Data::Clock::now() : Data::Clock::time_point{};
    if (!shownWide || !shownHigh)
        throw std::invalid_argument("Invalid render size");
    uint16_t w = shownWide, h = shownHigh; // What is drawn. "Steady edges" makes it as large as what is shown.
    if (!data->plain) {
        const int size = data->show == View::Shaded || data->show == View::Clay ? data->graphics.size : 0;
        if (const auto* s = bgfx::getStats(); size == 4 && s->cpuTimeBegin != data->paced)
            data->paced = s->cpuTimeBegin, data->pace.next(s->gpuTimerFreq > 0 ? double(s->gpuTimeEnd - s->gpuTimeBegin) * 1000 / double(s->gpuTimerFreq) : 0, 1000 / data->held);
        data->drawn = camera.ortho > 0 ? 1 : std::array{1.f, .77f, .67f, .5f, float(data->pace.steps) / 20, .9f, .83f, .6f, .4f, 1.f / 3}[size_t(size)];
    }
    struct Back { // A picture in the picture, such as a mirror, is drawn as it is.
        float& now;
        float was;
        ~Back() { now = was; }
    } back{data->drawn, data->drawn};
    if (data->plain)
        data->drawn = 1;
    const float drawn = data->drawn;
    if (drawn < 1)
        w = uint16_t(std::max(1.f, std::round(w * drawn))), h = uint16_t(std::max(1.f, std::round(h * drawn)));
    settings.validate();
    auto post = settings;
    auto cam = camera;
    const auto levels = data->graphics;
    const uint16_t begin = first;
    Matrix waterView, waterProj, waterClip;
    const bool waterDepth = bgfx::getCaps()->homogeneousDepth;
    bx::mtxLookAt(waterView.m, vec(cam.eye), vec(cam.target), vec(cam.up));
    lens(waterProj.m, cam, float(w) / std::max(1, int(h)), waterDepth);
    bx::mtxMul(waterClip.m, waterView.m, waterProj.m);
    data->findSea(level, poses, waterClip, waterDepth);
    data->updateBeach(level,poses);
    if (data->sea && levels.reflections > 1 && cam.ortho <= 0 && !data->plain && data->show == View::Shaded)
        first = mirrorWater(level, poses, cam, w, h, settings, first).value_or(first);
    struct Sampling {
        Data& d;
        ~Sampling() { d.sample = nullptr; }
    } sampling{*data};
    if (data->lastWidth != w || data->lastHeight != h || first != begin || data->plain)
        data->invalidate();
    data->lastWidth = w;
    data->lastHeight = h;
    data->sample = sample;
    if (sample)
        *sample = {};
    data->view = data->show;
    data->updateGrounds(level, poses);
    data->updateLaid(level, poses, cam);
    // The plain views show stored values: no light, so no bloom, exposure or tone mapping.
    const bool raw = data->view != View::Shaded && data->view != View::Clay;
    if (raw)
        post.bloom = 0, post.adapt = 0;
    if (raw || cam.ortho > 0)
        post.focus = post.shafts = 0;
    if (!level.shadows || level.sunlight <= 0)
        post.shafts = post.contact = 0; // Nothing would stop the light, so there is nothing to see.
    // Also without AO: light on hidden leaves costs more than drawing the depth first. A prepass would hide the edges of a wireframe.
    const bool depthFirst = data->view != View::Wireframe && cam.ortho <= 0;
    if (!depthFirst)
        post.ssao = false;
    if (raw || cam.ortho > 0)
        post.steady = false, post.motion = post.mirrors = post.contact = post.ink = 0;
    if (raw)
        post.flare = 0;
    if (!levels.occlusion)
        post.ssao = false, post.contact = 0;
    if (!levels.rays)
        post.shafts = 0;
    const int bloomed = levels.bloom * 2 + 1; // How often it is made smaller. The sum of all has the same light.
    post.bloom *= levels.bloom ? 5.f / bloomed : 0;
    const auto clouds = data->plain || cam.ortho > 0 && raw ? 0 : std::ranges::count_if(data->particles, [](auto& p) { return bool(p.cloud); });
    const bool stopped = clouds && cam.ortho <= 0 && data->view != View::Wireframe && std::ranges::any_of(data->particles, [](auto& p) { return p.cloud && p.cloud->solid; });
    if ((post.mirrors > 0 || post.contact > 0 || stopped) && !post.ssao)
        post.ssao = true, post.aoStrength = 0;
    auto& d = *data;
    auto& u = d.uniform;
    Matrix look, still, nowVP; // still: the lens without the move
    bx::mtxLookAt(look.m, vec(cam.eye), vec(cam.target), vec(cam.up));
    lens(still.m, cam, float(w) / h, bgfx::getCaps()->homogeneousDepth);
    bx::mtxMul(nowVP.m, look.m, still.m);
    if (drawn < 1)
        post.steady = true;
    if (post.rows) // The edges of big pixels stay hard.
        post.antialias = false;
    if (post.steady) {
        post.antialias = false;
        auto part = [](uint32_t n, uint32_t base) { // Halton's numbers.
            float f = 1, sum = 0;
            for (; n; n /= base)
                f /= float(base), sum += f * float(n % base);
            return sum - .5f;
        };
        const uint32_t n = d.turns++ % uint32_t(8 / (drawn * drawn)) + 1; // A smaller picture needs more places to fill the large one.
        cam.shift[0] = 2 * part(n, 2) / w, cam.shift[1] = 2 * part(n, 3) / h;
    }
    if (post.steady || post.mirrors > 0) {
        if (!bgfx::isValid(d.past) || d.pastSize[0] != shownWide || d.pastSize[1] != shownHigh) {
            if (bgfx::isValid(d.past))
                bgfx::destroy(d.past);
            d.past = bgfx::createTexture2D(shownWide, shownHigh, false, 1, bgfx::TextureFormat::RGBA16F, BGFX_TEXTURE_BLIT_DST | BGFX_SAMPLER_UVW_CLAMP);
            d.pastSize[0] = shownWide, d.pastSize[1] = shownHigh, d.pastKept = false;
        }
    } else
        d.pastKept = false;
    const Matrix before = d.before = d.pastVP.value_or(nowVP);
    d.mirrors = post.mirrors, d.mirrored = post.mirrors > 0 && d.pastKept;
    d.pastVP = nowVP;
    const float fog[] = {post.fog, post.fogBase, 1 / post.fogHeight, post.fogSun};
    std::copy(fog, fog + 4, d.fog), d.fogStart = post.fogStart, d.fogLight = post.fogLight, d.fogShade = level.look.natural > 0 ? post.fogShade : 0;
    if (cam.above) // The eye is below the water, where fog has no meaning. Only its light shows in the water, see below.
        d.fog[0] = 0;
    FrameGraph g;
    using F = TextureFormat;
    auto out = g.import("Output");
    auto hdr = g.create("HDR color", {w, h, F::RGBA16F});
    auto depth = g.create("Depth", {w, h, F::D32F});
    Stats stats;
    uint32_t casters = 0;
    auto atlas = g.import("Sun shadow atlas");
    // Wireframe shows the real triangles, so it has no impostors. One is made in a frame, and used from the next.
    const auto gathering = sample ? Data::Clock::now() : Data::Clock::time_point{};
    if (auto missing = d.gather(level, poses, cam, w, h, d.view != View::Wireframe)) {
        auto made = g.import("Impostor");
        g.pass("Make impostor", {}, {made}, [&, missing](const FrameGraph::Context& c) { d.bake(level.objects[*missing], c.view); });
        g.output(made);
    }
    if (sample)
        sample->gatherMs = Data::elapsed(gathering);
    if (cam.above) // shortcut: water does not mirror other water, decals, mist and glass. They need the depth, and this lens changes it.
        d.water.clear(), d.decals.clear(), d.mists.clear(), d.glass.clear();
    const bool rays = post.shafts > 0;
    d.after = !raw && cam.ortho <= 0 && (!d.water.empty() || !d.decals.empty() || rays);
    d.lampPanes = std::ranges::any_of(d.panes, [&](auto& p) {
        for (size_t k = size_t(d.roof + 1); k < d.lampVP.size(); k++)
            if (!outside(d.bounds.at(level.objects[p.first].model), poses[p.first], d.lampVP[k], bgfx::getCaps()->homogeneousDepth))
                return true;
        return false;
    });
    const bool sunPanes = !d.panes.empty() && level.shadows && level.sunlight > 0;
    d.tinted = sunPanes || d.lampPanes;
    bool split = d.wantsLayers(level);
    if (split && !bgfx::isValid(d.fixedSun)) {
        d.fixedSun = bgfx::createFrameBuffer(3 * resolution, resolution, bgfx::TextureFormat::D32F, BGFX_TEXTURE_RT);
        split = bgfx::isValid(d.fixedSun);
    }
    if (split != d.layered) {
        d.clearTiles();
        d.layered = split;
    }
    const uint16_t sunViews = split ? 6 : 3;
    g.pass("Sun cascades", {}, {atlas}, [&](const FrameGraph::Context& c) {
        casters += drawShadows(level, poses, c.view);
        if (sunPanes)
            for (uint16_t k = 0; k < 3; k++)
                drawPanes(level, poses, uint16_t(c.view + sunViews + k), k);
    }, uint16_t(sunViews + (sunPanes ? 3 : 0)));
    auto lamps = g.import("Lamp shadow atlas");
    if (!d.lampVP.empty())
        g.pass("Lamp shadows", {}, {lamps}, [&](const FrameGraph::Context& c) {
            casters += drawLamps(level, poses, c.view);
            if (d.lampPanes)
                for (size_t k = 0; k < d.lampVP.size(); k++)
                    drawPanes(level, poses, uint16_t(c.view + d.lampVP.size() + k), 3 + k);
        }, uint16_t(d.lampVP.size() * (d.lampPanes ? 2 : 1)));
    auto vec4 = [&](const char* key, float a, float b, float c, float f) {
        float values[] = {a, b, c, f};
        bgfx::setUniform(u.at(key), values);
    };
    constexpr uint32_t clamp = BGFX_SAMPLER_U_CLAMP | BGFX_SAMPLER_V_CLAMP;
    // Draws one screen triangle. Texel offsets are in units of the first input's size.
    const bool sharpen = levels.sharp > 0 && !raw && !d.plain;
    auto screen = [&](const FrameGraph::Context& c, const char* name, const char* program, uint16_t ow, uint16_t oh,
                      std::vector<FrameGraph::Resource> inputs, TextureDesc source,
                      uint32_t sampler = BGFX_SAMPLER_U_CLAMP | BGFX_SAMPLER_V_CLAMP, bool final = false, uint64_t state = BGFX_STATE_WRITE_RGB | BGFX_STATE_WRITE_A) {
        bgfx::setViewName(c.view, name);
        bgfx::setViewFrameBuffer(c.view, {c.framebuffer});
        bgfx::setViewRect(c.view, final ? x : 0, final ? y : 0, ow, oh); // Only the output is offset.
        bgfx::setViewClear(c.view, BGFX_CLEAR_NONE);
        vec4("u_texel", 1.f / source.width, 1.f / source.height, float(post.sight), sharpen);
        vec4("u_grade", post.contrast, post.saturation, post.vignette, post.adapt);
        vec4("u_gradeTint", post.tint.r, post.tint.g, post.tint.b, 0);
        float white[12];
        whiteBalance(post.warmth, post.magenta, white);
        bgfx::setUniform(u.at("u_white"), white, 3);
        const float split[]{post.shade.r, post.shade.g, post.shade.b, 0, post.shine.r, post.shine.g, post.shine.b, 0};
        bgfx::setUniform(u.at("u_split"), split, 2);
        vec4("u_film", post.grain, post.fringe, post.flare, float(d.grains++ % 61) * 7.31f);
        vec4("u_screen", float(post.rows), float(shownWide) / float(shownHigh), post.screen, 0);
        if (std::string_view(program) == "ink")
            vec4("u_ink", post.ink, std::max(1.f, shownHigh / 900.f), 2 * std::tan(bx::toRad(cam.fov) / 2) / h, 1 / cam.nearPlane);
        else
            vec4("u_ink", float(post.tones), 0, 0, 0);
        vec4("u_post", post.threshold, post.bloom, post.exposure, raw ? 1.f : d.plain || level.plane != Plane::None ? 2.f : std::array{2.f, 3.f, 0.f, 4.f}[size_t(levels.tones)]);
        for (size_t i = 0; i < inputs.size(); i++)
            bgfx::setTexture(uint8_t(i), u.at(i ? "s_tex1" : "s_tex0"), {c.texture(inputs[i])}, sampler);
        bgfx::setVertexBuffer(0, final && d.plain ? d.upside : d.screen);
        bgfx::setState(state);
        bgfx::submit(c.view, d.post.at(program));
    };
    std::optional<FrameGraph::Resource> copied; // The depth, for passes that write to the depth buffer.
    auto copyDepth = [&] {
        copied = g.create("Nearest depth", {w, h, F::R32F});
        g.pass("Nearest depth", {depth}, {*copied}, [&, depth](const FrameGraph::Context& c) {
            screen(c, "Nearest depth", "copy", w, h, {depth}, {w, h}, clamp | BGFX_SAMPLER_POINT);
        });
    };
    const TextureDesc half{uint16_t(std::max(1, w / 2)), uint16_t(std::max(1, h / 2)), F::RGBA8}, measured{half.width, half.height, F::RG16F}; // measured: with the distance.
    auto moveClouds = [&] { // Before they are drawn.
        if (!clouds)
            return;
        auto made = g.import("Particles on the card");
        g.pass("Particles on the card", copied ? std::vector{*copied} : std::vector<FrameGraph::Resource>{}, {made}, [&](const FrameGraph::Context& c) {
            Matrix lensNow;
            lens(lensNow.m, cam, float(w) / h, bgfx::getCaps()->homogeneousDepth);
            d.moveClouds(c.view, cam, look, lensNow, w, h, copied ? bgfx::TextureHandle{c.texture(*copied)} : bgfx::TextureHandle BGFX_INVALID_HANDLE);
        }, uint16_t(clouds));
        g.output(made);
    };
    std::optional<FrameGraph::Resource> deepSky;
    const bool fine = d.graphics.clouds > 2;
    const TextureDesc skySize{fine ? w : half.width, fine ? h : half.height, F::RGBA16F};
    if (d.cloudy() > 0 && d.graphics.clouds > 1 && !raw && cam.ortho <= 0) {
        d.fillClouds();
        g.pass("Clouds", {}, {*(deepSky = g.create("Clouds", skySize))}, [&](const FrameGraph::Context& c) {
            Matrix proj;
            lens(proj.m, cam, float(w) / h, bgfx::getCaps()->homogeneousDepth);
            bgfx::setViewName(c.view, "Clouds");
            bgfx::setViewFrameBuffer(c.view, {c.framebuffer});
            bgfx::setViewRect(c.view, 0, 0, skySize.width, skySize.height);
            bgfx::setViewClear(c.view, BGFX_CLEAR_NONE);
            bgfx::setViewTransform(c.view, look.m, proj.m);
            const auto sun = unit(level.sun);
            vec4("u_sunPower", sun.x, sun.y, sun.z, 0);
            vec4("u_sunColor", level.sunColor.r, level.sunColor.g, level.sunColor.b, 0);
            vec4("u_eyeRough", cam.eye.x, cam.eye.y, cam.eye.z, 0);
            vec4("u_clouds", d.cloudy(), float(std::fmod(d.air.cloudWay() * .01, 4096.)), level.sunlight, 1);
            vec4("u_steps", fine ? 40.f : 32.f, std::clamp(d.air.gloom, 0.f, 1.f), 0, 0);
            bgfx::setTexture(0, u.at("s_env"), bgfx::isValid(d.env) ? d.env : d.flatEnv);
            bgfx::setTexture(1, u.at("s_tex1"), d.cloudNumbers);
            bgfx::setTexture(2, u.at("s_puffs"), d.puffs);
            bgfx::setVertexBuffer(0, d.screen);
            bgfx::setState(BGFX_STATE_WRITE_RGB | BGFX_STATE_WRITE_A);
            bgfx::submit(c.view, d.deepClouds);
        });
    }
    auto showClouds = [&](const FrameGraph::Context& c) {
        d.deepSky = deepSky ? bgfx::TextureHandle{c.texture(*deepSky)} : bgfx::TextureHandle BGFX_INVALID_HANDLE;
        d.deepSkySize[0] = skySize.width, d.deepSkySize[1] = skySize.height;
    };
    Stats prepass; // Outlives the branch: passes run after compile().
    if (depthFirst) {
        g.pass("Depth prepass", {}, {depth}, [&](const FrameGraph::Context& c) {
            prepass = drawColor(level, poses, cam, w, h, c.view, true, true, c.framebuffer, Mode::Depth);
        });
        // Impostors and particles compare with a copy of the depth, because the depth buffer itself is in use.
        std::vector<FrameGraph::Resource> inputs{atlas, lamps, depth};
        std::optional<FrameGraph::Resource> shade;
        if (post.ssao) {
            const bool sharp = levels.occlusion > 2;
            const TextureDesc half{sharp ? w : measured.width, sharp ? h : measured.height, F::RGBA8}; // At the full size when it is high.
            auto raw = g.create("AO", {half.width, half.height, post.contact > 0 ? F::RGBA16F : F::RG16F}), blurred = g.create("AO blurred", half);
            g.pass("SSAO", {depth}, {raw}, [&, half, depth, sharp](const FrameGraph::Context& c) {
                auto caps = bgfx::getCaps();
                Matrix proj;
                bx::mtxProj(proj.m, cam.fov, float(w) / h, cam.nearPlane, cam.farPlane, caps->homogeneousDepth);
                vec4("u_depthProj", 1 / proj.m[0], 1 / proj.m[5], proj.m[10], proj.m[14]);
                vec4("u_steps", levels.occlusion < 2 ? 6.f : sharp ? 20.f : 12.f, sharp ? 50.f : 25.f, sharp ? 120.f : 60.f, 0);
                vec4("u_ssao", post.aoRadius, post.aoStrength, caps->homogeneousDepth ? 1.f : 0.f,
                     caps->originBottomLeft ? 1.f : -1.f);
                const auto sun = bx::mulXyz0(bx::normalize(vec(level.sun)), look.m); // As the camera sees it.
                vec4("u_contact", sun.x, sun.y, sun.z, post.contact);
                screen(c, "SSAO", "ssao", half.width, half.height, {depth}, {w, h},
                       clamp | BGFX_SAMPLER_MIN_POINT | BGFX_SAMPLER_MAG_POINT);
            });
            g.pass("AO blur", {raw}, {blurred}, [&, half, raw](const FrameGraph::Context& c) {
                screen(c, "AO blur", "blur", half.width, half.height, {raw}, half);
            });
            shade = blurred, inputs.push_back(blurred);
        }
        const bool far = d.occludeImpostors && (std::any_of(d.seen.begin(), d.seen.end(), [](auto& batch) { return batch.first.impostor; }) || std::ranges::any_of(d.cardLists, [](auto& l) { return l.look.impostor; }));
        const bool soft = post.ssao && std::any_of(d.particles.begin(), d.particles.end(), [](auto& p) { return !p.cord && (!p.all.empty() || p.cloud); });
        const bool shows = d.mirrored;
        if (far || soft || shows)
            copyDepth(), inputs.push_back(*copied);
        moveClouds();
        const auto nearest = copied.value_or(depth);
        if (deepSky)
            inputs.push_back(*deepSky);
        g.pass("Scene", inputs, {hdr, depth}, [&, shade, far, soft, shows, nearest](const FrameGraph::Context& c) {
            showClouds(c);
            stats = drawColor(level, poses, cam, w, h, c.view, true, true, c.framebuffer, Mode::AfterDepth,
                              shade ? c.texture(*shade) : UINT16_MAX, far ? c.texture(nearest) : UINT16_MAX, soft || shows ? c.texture(nearest) : UINT16_MAX);
            stats.draws += prepass.draws;
        });
    } else {
        moveClouds();
        g.pass("Scene", deepSky ? std::vector{atlas, lamps, *deepSky} : std::vector{atlas, lamps}, {hdr, depth}, [&](const FrameGraph::Context& c) {
            showClouds(c);
            stats = drawColor(level, poses, cam, w, h, c.view, true, true, c.framebuffer);
        });
    }
    if (d.after) {
        if (!copied)
            copyDepth();
        if (!d.decals.empty())
            g.pass("Decals", {atlas, lamps, *copied, hdr, depth}, {hdr, depth}, [&](const FrameGraph::Context& c) {
                stats.draws += drawColor(level, poses, cam, w, h, c.view, false, true, c.framebuffer, Mode::Decals, UINT16_MAX, UINT16_MAX, c.texture(*copied)).draws;
            });
        std::vector<FrameGraph::Resource> inputs{atlas, lamps, *copied, hdr, depth};
        std::optional<FrameGraph::Resource> scene, light;
        if (!d.water.empty()) {
            scene = inputs.emplace_back(g.create("Scene copy", {w, h, F::RGBA16F}));
            g.pass("Scene copy", {hdr}, {*scene}, [&](const FrameGraph::Context& c) {
                vec4("u_tintMetal", 1, 1, 1, 0);
                screen(c, "Scene copy", "same", w, h, {hdr}, {w, h});
            });
        }
        if (rays) {
            auto noisy = g.create("Light shafts", measured);
            light = inputs.emplace_back(g.create("Light shafts blurred", {half.width, half.height, F::RGBA16F}));
            g.pass("Light shafts", {atlas, *copied}, {noisy}, [&](const FrameGraph::Context& c) {
                auto caps = bgfx::getCaps();
                Matrix look, proj;
                bx::mtxLookAt(look.m, vec(cam.eye), vec(cam.target), vec(cam.up));
                lens(proj.m, cam, float(w) / h, caps->homogeneousDepth);
                bgfx::setViewTransform(c.view, look.m, proj.m);
                const auto ahead = bx::normalize(bx::sub(vec(cam.target), vec(cam.eye)));
                bgfx::setUniform(u.at("u_cascadeVP"), d.cascadeVP, 3);
                vec4("u_cascade", d.splits[0], d.splits[1], d.splits[2], 1);
                vec4("u_camForward", ahead.x, ahead.y, ahead.z, 0);
                vec4("u_eyeRough", cam.eye.x, cam.eye.y, cam.eye.z, 0);
                vec4("u_sunPower", level.sun.x, level.sun.y, level.sun.z, 0);
                vec4("u_shadowInfo", caps->originBottomLeft ? 1.f : -1.f, caps->homogeneousDepth ? 1.f : 0.f, 0, 0);
                vec4("u_shafts", post.shafts * .01f, d.splits[2], levels.rays < 2 ? 8.f : levels.rays < 3 ? 32.f : 64.f, 0);
                bgfx::setTexture(1, u.at("s_tex1"), bgfx::getTexture(d.shadow));
                screen(c, "Light shafts", "shafts", half.width, half.height, {*copied}, {w, h}, clamp | BGFX_SAMPLER_POINT);
            });
            g.pass("Light shafts blur", {noisy}, {*light}, [&, noisy](const FrameGraph::Context& c) {
                screen(c, "Light shafts blur", "blur", half.width, half.height, {noisy}, half);
            });
        }
        g.pass("Water and air", inputs, {hdr, depth}, [&, scene, light](const FrameGraph::Context& c) {
            const auto over = drawColor(level, poses, cam, w, h, c.view, false, true, c.framebuffer, Mode::Over, light ? c.texture(*light) : UINT16_MAX, scene ? c.texture(*scene) : UINT16_MAX, c.texture(*copied));
            stats.draws += over.draws, stats.triangles += over.triangles;
        });
    }
    if (!raw && levels.air && !d.mists.empty()) {
        if (!copied)
            copyDepth();
        const TextureDesc small{half.width, half.height, F::RGBA16F};
        auto mist = g.create("Mist", small);
        g.pass("Mist", {atlas, lamps, *copied}, {mist}, [&, half, mist](const FrameGraph::Context& c) {
            stats.draws += drawColor(level, poses, cam, half.width, half.height, c.view, false, true, c.framebuffer, Mode::Mist, UINT16_MAX, UINT16_MAX, c.texture(*copied)).draws;
            bgfx::setViewClear(c.view, BGFX_CLEAR_COLOR, 0x000000ffu);
        });
        g.pass("Mist over the scene", {mist, *copied, hdr}, {hdr}, [&, mist, small](const FrameGraph::Context& c) {
            Matrix proj;
            lens(proj.m, cam, float(w) / h, bgfx::getCaps()->homogeneousDepth);
            vec4("u_depthProj", bgfx::getCaps()->homogeneousDepth, 0, proj.m[10], proj.m[14]);
            screen(c, "Mist over the scene", "mistover", w, h, {mist, *copied}, small, clamp | BGFX_SAMPLER_POINT, false, BGFX_STATE_WRITE_RGB | BGFX_STATE_BLEND_FUNC(BGFX_STATE_BLEND_ONE, BGFX_STATE_BLEND_SRC_ALPHA));
        });
    }
    if (!raw && levels.air && post.fog > 0 && (post.fogLight > 0 || d.fogShade > 0) && cam.ortho <= 0 && Data::canFillAir()) {
        auto air = g.import("Light in the fog");
        g.pass("Light in the fog", {atlas, lamps}, {air}, [&](const FrameGraph::Context& c) {
            const float thick = std::exchange(d.fog[0], post.fog);
            drawColor(level, poses, cam, w, h, c.view, false, true, UINT16_MAX, Mode::Air);
            d.fog[0] = thick;
        });
        g.pass("Fog light over the scene", {air, depth, hdr}, {hdr}, [&](const FrameGraph::Context& c) {
            Matrix proj;
            lens(proj.m, cam, float(w) / h, bgfx::getCaps()->homogeneousDepth);
            vec4("u_depthProj", bgfx::getCaps()->homogeneousDepth, 0, proj.m[10], proj.m[14]);
            vec4("u_shadowInfo", bgfx::getCaps()->originBottomLeft ? 1.f : -1.f, 0, 0, 0);
            d.shownAir[4][3] = proj.m[2] / proj.m[0], d.shownAir[5][3] = proj.m[6] / proj.m[5]; // Not 0 for the lens of the water, which cuts at its surface.
            bgfx::setUniform(u.at("u_air"), d.shownAir, 9);
            bgfx::setTexture(1, u.at("s_air"), d.fogAir.sum);
            screen(c, "Fog light over the scene", "airover", w, h, {depth}, {w, h}, clamp | BGFX_SAMPLER_POINT, false, BGFX_STATE_WRITE_RGB | BGFX_STATE_BLEND_ADD);
        });
    } else
        d.fogAir.kept = false;
    if (!raw && !d.glass.empty()) {
        if (!copied)
            copyDepth();
        // Far ones first. One that is before another in the picture needs a new copy of it, with that one in it.
        auto away = [&](const std::pair<size_t, const Component*>& p) { // To the nearest place of its box: the middle of a large pane says little.
            const auto& box = d.bounds.at(level.objects[p.first].model);
            Matrix inverse;
            bx::mtxInverse(inverse.m, poses[p.first].m);
            auto at = bx::mul(vec(cam.eye), inverse.m);
            for (int k = 0; k < 3; k++)
                (&at.x)[k] = std::clamp((&at.x)[k], box.center[k] - box.extent[k], box.center[k] + box.extent[k]);
            return bx::length(bx::sub(bx::mul(at, poses[p.first].m), vec(cam.eye)));
        };
        std::ranges::sort(d.glass, std::greater{}, away);
        Matrix look, lens0, both;
        bx::mtxLookAt(look.m, vec(cam.eye), vec(cam.target), vec(cam.up));
        lens(lens0.m, cam, float(w) / h, bgfx::getCaps()->homogeneousDepth);
        bx::mtxMul(both.m, look.m, lens0.m);
        std::vector<std::array<float, 4>> spots; // Left, low, right, high of each.
        std::vector<std::pair<size_t, const Component*>> ordered;
        std::vector<size_t> ends;
        constexpr size_t mostLayers = 4; // Each copies the whole picture.
        std::vector<size_t> layer;
        for (auto [i, c] : d.glass) {
            const auto& box = d.bounds.at(level.objects[i].model);
            std::array<float, 4> spot{INFINITY, INFINITY, -INFINITY, -INFINITY};
            for (int k = 0; k < 8; k++) {
                const auto world = bx::mul(bx::Vec3{box.center[0] + (k & 1 ? 1 : -1) * box.extent[0], box.center[1] + (k & 2 ? 1 : -1) * box.extent[1], box.center[2] + (k & 4 ? 1 : -1) * box.extent[2]}, poses[i].m);
                const float in[]{world.x, world.y, world.z, 1};
                float out[4];
                bx::vec4MulMtx(out, in, both.m);
                if (out[3] < .01f) { // Behind the eye: anywhere.
                    spot = {-INFINITY, -INFINITY, INFINITY, INFINITY};
                    break;
                }
                const float x = out[0] / out[3], y = out[1] / out[3];
                spot = {std::min(spot[0], x), std::min(spot[1], y), std::max(spot[2], x), std::max(spot[3], y)};
            }
            size_t at = 0;
            for (size_t k = 0; k < spots.size(); k++)
                if (auto& o = spots[k]; o[0] < spot[2] && spot[0] < o[2] && o[1] < spot[3] && spot[1] < o[3])
                    at = std::max(at, layer[k] + 1);
            spots.push_back(spot), layer.push_back(at);
        }
        const size_t deepest = std::ranges::max(layer);
        for (size_t l = deepest >= mostLayers ? deepest - mostLayers + 1 : 0; l <= deepest; l++) { // Of more, the farthest ones go together.
            for (size_t k = 0; k < layer.size(); k++)
                if (layer[k] == l || (ends.empty() && layer[k] < l))
                    ordered.push_back(d.glass[k]);
            ends.push_back(ordered.size());
        }
        d.glass = std::move(ordered);
        for (size_t l = 0; l < ends.size(); l++) {
            const size_t from = l ? ends[l - 1] : 0, count = ends[l] - from;
            auto behind = g.create("Behind the glass", {w, h, F::RGBA16F});
            g.pass("Behind the glass", {hdr}, {behind}, [&, hdr](const FrameGraph::Context& c) {
                vec4("u_tintMetal", 1, 1, 1, 0);
                screen(c, "Behind the glass", "same", w, h, {hdr}, {w, h});
            });
            g.pass("Glass", {atlas, lamps, *copied, behind, hdr, depth}, {hdr, depth}, [&, behind, from, count](const FrameGraph::Context& c) {
                d.glassNow = std::span(d.glass).subspan(from, count);
                const auto over = drawColor(level, poses, cam, w, h, c.view, false, true, c.framebuffer, Mode::Glass, UINT16_MAX, c.texture(behind), c.texture(*copied));
                stats.draws += over.draws, stats.triangles += over.triangles;
            });
        }
    }
    auto shown = hdr;
    // What moves by itself: how far each of its pixels went in the picture.
    std::vector<size_t> movers;
    std::optional<FrameGraph::Resource> moves;
    if (post.motion > 0 || post.steady) {
        for (size_t i = 0; i < poses.size() && d.pastPoses.size() == poses.size(); i++) {
            if (d.posed.empty() && !std::memcmp(&poses[i], &d.pastPoses[i], sizeof(Matrix)))
                continue;
            auto& key = level.objects[i].model;
            if (!d.shown[i] || level.objects[i].open >= .5f || level.objects[i].terrain || key.empty() || !d.loaded(key) || d.worn.contains(i) || d.laid.contains(i))
                continue;
            const auto bones = d.posed.find(key);
            const auto was = d.pastBones.find(key);
            if (std::memcmp(&poses[i], &d.pastPoses[i], sizeof(Matrix)) || (bones != d.posed.end() && was != d.pastBones.end() && was->second != bones->second.bones))
                movers.push_back(i);
        }
        if (!movers.empty()) {
            moves = g.create("Moves", {w, h, F::RG16F});
            g.pass("What moves", {depth}, {*moves, depth}, [&](const FrameGraph::Context& c) {
                auto caps = bgfx::getCaps();
                Matrix moved;
                lens(moved.m, cam, float(w) / h, caps->homogeneousDepth);
                bgfx::setViewName(c.view, "What moves");
                bgfx::setViewFrameBuffer(c.view, {c.framebuffer});
                bgfx::setViewRect(c.view, 0, 0, w, h);
                const float none[4]{1000, 1000, 0, 0};
                bgfx::setPaletteColor(14, none);
                bgfx::setViewClear(c.view, BGFX_CLEAR_COLOR, 1.f, uint8_t(0), uint8_t(14));
                bgfx::setViewTransform(c.view, look.m, moved.m);
                bgfx::touch(c.view);
                for (size_t i : movers) {
                    auto& key = level.objects[i].model;
                    const auto bones = d.posed.find(key);
                    const auto was = d.pastBones.find(key);
                    bgfx::setTransform(poses[i].m);
                    bgfx::setUniform(u.at("u_was"), d.pastPoses[i].m), bgfx::setUniform(u.at("u_before"), before.m), bgfx::setUniform(u.at("u_now"), nowVP.m);
                    vec4("u_shadowInfo", caps->originBottomLeft ? 1.f : -1.f, 0, 0, 0);
                    d.bind(key, 0, bones == d.posed.end() && !Data::hasHoles(level.objects[i].material));
                    d.setCut(level.objects[i].material);
                    if (bones != d.posed.end()) {
                        auto& old = was != d.pastBones.end() && was->second.size() == bones->second.bones.size() ? was->second : bones->second.bones;
                        d.setBones("u_bonesWas", "u_shapesWas", bones->second, old);
                    }
                    bgfx::setState(BGFX_STATE_WRITE_RGB | BGFX_STATE_DEPTH_TEST_LEQUAL);
                    bgfx::submit(c.view, d.extra.at(bones != d.posed.end() ? "moving skin" : "moving"));
                }
            });
        }
    }
    auto followed = [&](const FrameGraph::Context& c, float part) {
        auto caps = bgfx::getCaps();
        Matrix moved;
        lens(moved.m, cam, float(w) / h, caps->homogeneousDepth);
        bgfx::setViewTransform(c.view, look.m, moved.m);
        bgfx::setUniform(u.at("u_before"), before.m), bgfx::setUniform(u.at("u_now"), nowVP.m);
        vec4("u_shadowInfo", caps->originBottomLeft ? 1.f : -1.f, caps->homogeneousDepth ? 1.f : 0.f, 0, 0);
        vec4("u_steady", part, 0, 0, 0);
        bgfx::setTexture(3, u.at("s_moves"), moves ? bgfx::TextureHandle{c.texture(*moves)} : d.nothingMoves, clamp | BGFX_SAMPLER_POINT);
    };
    const std::vector<FrameGraph::Resource> followedFrom = moves ? std::vector{hdr, depth, *moves} : std::vector{hdr, depth};
    if (post.steady) {
        auto steady = shown = g.create("Steady", {shownWide, shownHigh, F::RGBA16F});
        g.pass("Steady edges", followedFrom, {steady}, [&](const FrameGraph::Context& c) {
            followed(c, d.pastKept ? .1f : 1.f);
            bgfx::setTexture(2, u.at("s_visible"), d.past);
            vec4("u_steady", d.pastKept ? .1f : 1.f, drawn, cam.shift[0] / 2, cam.shift[1] / 2 * (bgfx::getCaps()->originBottomLeft ? 1 : -1));
            screen(c, "Steady edges", "steady", shownWide, shownHigh, {hdr, depth}, {w, h}, clamp);
        });
    }
    if (post.steady || post.mirrors > 0) {
        const auto steady = shown;
        auto kept = g.import("Picture before");
        g.pass("Keep picture", {steady}, {kept}, [&, steady](const FrameGraph::Context& c) {
            d.pastKept = true;
            bgfx::setViewName(c.view, "Keep picture");
            bgfx::setViewFrameBuffer(c.view, BGFX_INVALID_HANDLE);
            bgfx::setViewClear(c.view, BGFX_CLEAR_NONE);
            bgfx::touch(c.view);
            bgfx::blit(c.view, {.handle = d.past}, {.handle = {c.texture(steady)}});
        });
        g.output(kept);
    }
    if (!raw && cam.ortho <= 0)
        for (size_t i = 0; i < poses.size(); i++) {
            auto* pool = level.objects[i].components.empty() || !d.shown[i] ? nullptr : findComponent(level.objects[i], "Water");
            const auto top = pool ? waterOver(*pool, poses[i], cam.eye, d.air.seconds) : std::nullopt;
            if (!top || *top < cam.eye.y)
                continue;
            const auto dry = shown;
            shown = g.create("Under water", {shownWide, shownHigh, F::RGBA16F});
            g.pass("Under water", {dry, depth}, {shown}, [&, dry, i, pool](const FrameGraph::Context& c) {
                Matrix proj;
                lens(proj.m, cam, float(w) / h, bgfx::getCaps()->homogeneousDepth);
                vec4("u_depthProj", bgfx::getCaps()->homogeneousDepth, 0, proj.m[10], proj.m[14]);
                auto& body = level.objects[i].material.color;
                vec4("u_water", body.r, body.g, body.b, std::max(.05f, valueOf(*pool, "clear", 5)));
                const float sun = std::max(level.sunColor.r, std::max(level.sunColor.g, level.sunColor.b)) * level.sunlight * std::max(0.f, unit(level.sun).y);
                vec4("u_waterMore", float(std::fmod(d.air.seconds, 4096.)), (d.sh[0][1] * level.ambient + sun * .6f) / 3.14159f, 0, 0);
                screen(c, "Under water", "under", shownWide, shownHigh, {dry, depth}, {shownWide, shownHigh}, clamp);
            });
            break;
        }
    if (post.ink > 0) {
        const auto plain = shown;
        shown = g.create("Ink", {shownWide, shownHigh, F::RGBA16F});
        g.pass("Ink", {plain, depth}, {shown}, [&, plain](const FrameGraph::Context& c) {
            screen(c, "Ink", "ink", shownWide, shownHigh, {plain, depth}, {shownWide, shownHigh}, clamp | BGFX_SAMPLER_POINT, false, BGFX_STATE_WRITE_RGB | BGFX_STATE_WRITE_A);
        });
    }
    if (post.focus > 0) {
        const auto sharp = shown;
        shown = g.create("In focus", {shownWide, shownHigh, F::RGBA16F});
        g.pass("Depth of field", {sharp, depth}, {shown}, [&, sharp](const FrameGraph::Context& c) {
            Matrix proj;
            lens(proj.m, cam, float(w) / h, bgfx::getCaps()->homogeneousDepth);
            vec4("u_depthProj", bgfx::getCaps()->homogeneousDepth, 0, proj.m[10], proj.m[14]);
            vec4("u_dof", post.focus, post.blur * .03f * shownHigh, .014f * shownHigh, 0);
            screen(c, "Depth of field", "dof", shownWide, shownHigh, {sharp, depth}, {shownWide, shownHigh}, clamp | BGFX_SAMPLER_POINT);
        });
    }
    if (post.motion > 0) {
        const auto sharp = shown;
        shown = g.create("Moved", {shownWide, shownHigh, F::RGBA16F});
        auto from = followedFrom;
        from[0] = sharp;
        g.pass("Motion blur", from, {shown}, [&, sharp](const FrameGraph::Context& c) {
            followed(c, post.motion);
            screen(c, "Motion blur", "motion", shownWide, shownHigh, {sharp, depth}, {shownWide, shownHigh}, clamp);
        });
    }
    std::vector<FrameGraph::Resource> tonemapInputs{shown};
    if (post.adapt > 0) {
        auto exposure = g.import("Exposure");
        g.pass("Exposure", {hdr}, {exposure}, [&](const FrameGraph::Context& c) {
            for (auto& t : d.eyeUsed)
                if (!bgfx::isValid(t))
                    t = bgfx::createFrameBuffer(1, 1, bgfx::TextureFormat::R32F, BGFX_TEXTURE_RT | BGFX_SAMPLER_POINT | clamp);
            std::swap(d.eyeUsed[0], d.eyeUsed[1]);
            const auto now = std::chrono::steady_clock::now();
            vec4("u_adapt", d.adapted ? 1 - std::exp(-1.5f * std::chrono::duration<float>(now - *d.adapted).count()) : 1, 0, 0, 0);
            d.adapted = now;
            bgfx::setTexture(1, u.at("s_tex1"), bgfx::getTexture(d.eyeUsed[1]));
            auto own = c;
            own.framebuffer = d.eyeUsed[0].idx;
            screen(own, "Exposure", "adapt", 1, 1, {hdr}, {w, h});
        });
        tonemapInputs.push_back(exposure);
    } else
        d.adapted.reset();
    if (post.bloom > 0 || post.flare > 0) {
        std::vector<std::pair<FrameGraph::Resource, TextureDesc>> chain{{shown, {shownWide, shownHigh, F::RGBA16F}}};
        for (int level = 0; level < std::max(bloomed, 3); level++) {
            auto [src, desc] = chain.back();
            TextureDesc next{uint16_t(std::max(1, desc.width / 2)), uint16_t(std::max(1, desc.height / 2)), F::RGBA16F};
            if (level && std::min(next.width, next.height) < 8)
                break;
            auto r = g.create("Bloom down " + std::to_string(level), next);
            g.pass(level ? "Bloom downsample" : "Bloom prefilter", {src}, {r},
                   [=](const FrameGraph::Context& c) {
                       screen(c, level ? "Bloom downsample" : "Bloom prefilter", level ? "down" : "bright", next.width,
                              next.height, {src}, desc);
                   });
            chain.push_back({r, next});
        }
        auto up = chain.back();
        for (size_t i = chain.size() - 2; i >= 1; i--) {
            auto [same, desc] = chain[i];
            auto r = g.create("Bloom up " + std::to_string(i), desc);
            auto small = up;
            g.pass("Bloom upsample", {small.first, same}, {r}, [=](const FrameGraph::Context& c) {
                screen(c, "Bloom upsample", "up", desc.width, desc.height, {small.first, same}, small.second);
            });
            up = {r, desc};
        }
        tonemapInputs.insert(tonemapInputs.begin() + 1, up.first);
    }
    const auto ldr = post.antialias || sharpen ? g.create("Tone mapped", {shownWide, shownHigh, sharpen ? F::RGBA16F : F::RGBA8}) : out;
    g.pass("Tone mapping", tonemapInputs, {ldr}, [&, tonemapInputs](const FrameGraph::Context& c) {
        auto inputs = tonemapInputs;
        if (post.adapt > 0)
            inputs.pop_back();
        bgfx::setTexture(2, u.at("s_visible"), post.adapt > 0 ? bgfx::getTexture(d.eyeUsed[0]) : d.images.at(""), BGFX_SAMPLER_POINT | clamp);
        if (inputs.size() == 1)
            inputs.push_back(shown); // Bloom is off: u_post.y is 0, so the second input adds nothing.
        screen(c, "Tone mapping", "tonemap", shownWide, shownHigh, inputs, {shownWide, shownHigh}, BGFX_SAMPLER_U_CLAMP | BGFX_SAMPLER_V_CLAMP,
               ldr == out);
    });
    const auto smooth = !post.antialias ? ldr : sharpen ? g.create("Smooth edges", {shownWide, shownHigh, F::RGBA16F}) : out;
    if (post.antialias)
        g.pass("FXAA", {ldr, hdr}, {smooth}, [&](const FrameGraph::Context& c) {
            screen(c, "FXAA", "fxaa", shownWide, shownHigh, {ldr, hdr}, {shownWide, shownHigh}, BGFX_SAMPLER_U_CLAMP | BGFX_SAMPLER_V_CLAMP, smooth == out);
        });
    if (sharpen)
        g.pass("Sharpness", {smooth}, {out}, [&](const FrameGraph::Context& c) {
            vec4("u_steps", (levels.sharp - 1) / 2.f, 0, 0, 0);
            screen(c, "Sharpness", "sharp", shownWide, shownHigh, {smooth}, {shownWide, shownHigh}, clamp | BGFX_SAMPLER_POINT, true);
        });
    std::vector<size_t> marked;
    if (!d.plain)
        for (size_t i : d.marked)
            if (i < level.objects.size() && d.shown[i] && !level.objects[i].terrain && !level.objects[i].model.empty() && d.loaded(level.objects[i].model) && !d.worn.contains(i) && !d.laid.contains(i))
                marked.push_back(i);
    if (!marked.empty()) {
        auto mask = g.create("Selected", {shownWide, shownHigh, F::RGBA8});
        g.pass("Selected", {}, {mask}, [&](const FrameGraph::Context& c) {
            bgfx::setViewName(c.view, "Selected");
            bgfx::setViewFrameBuffer(c.view, {c.framebuffer});
            bgfx::setViewRect(c.view, 0, 0, shownWide, shownHigh);
            bgfx::setViewClear(c.view, BGFX_CLEAR_COLOR, 0);
            bgfx::setViewTransform(c.view, look.m, still.m);
            bgfx::touch(c.view);
            for (size_t i : marked) {
                auto& o = level.objects[i];
                bgfx::setTransform(poses[i].m);
                d.bind(o.model, 0, false);
                d.setCut(o.material);
                bgfx::setState(BGFX_STATE_WRITE_RGB | BGFX_STATE_WRITE_A);
                bgfx::submit(c.view, d.extra.at(d.posed.contains(o.model) ? "marked skin" : "marked"));
            }
        });
        g.pass("Outline", {mask}, {out}, [&, mask](const FrameGraph::Context& c) {
            screen(c, "Outline", "outline", shownWide, shownHigh, {mask}, {shownWide, shownHigh}, clamp | BGFX_SAMPLER_POINT, true);
        });
    }
    g.output(out);
    auto& plan = g.compile();
    if (first + plan.views > bgfx::getCaps()->limits.maxViews)
        throw std::invalid_argument("Not enough bgfx views for the frame graph");
    // Keep textures whose slot description is unchanged. Recreate the rest, and every framebuffer with them.
    bool changed = d.targets.size() != plan.slots.size();
    for (size_t i = 0; i < plan.slots.size() && !changed; i++)
        changed = !(d.targets[i].first == plan.slots[i]);
    if (changed) {
        d.releaseTargets();
        for (auto& desc : plan.slots) {
            auto format = desc.format == F::D32F      ? bgfx::TextureFormat::D32F
                          : desc.format == F::R32F    ? bgfx::TextureFormat::R32F
                          : desc.format == F::RG16F   ? bgfx::TextureFormat::RG16F
                          : desc.format == F::RGBA16F ? bgfx::TextureFormat::RGBA16F
                                                      : bgfx::TextureFormat::RGBA8;
            auto t = bgfx::createTexture2D(desc.width, desc.height, false, 1, format, BGFX_TEXTURE_RT | clamp);
            if (!bgfx::isValid(t))
                throw std::runtime_error("Render target allocation failed");
            d.targets.push_back({desc, t});
        }
    }
    uint16_t view = first;
    for (auto p : plan.passes) {
        auto& pass = g.passes()[p];
        uint16_t fb = UINT16_MAX; // Passes that write only other imported resources bind their own target.
        std::vector<uint16_t> key;
        std::vector<bgfx::TextureHandle> attachments;
        for (auto r : pass.writes)
            if (plan.slot.at(r) >= 0) {
                attachments.push_back(d.targets.at(plan.slot.at(r)).second);
                key.push_back(attachments.back().idx);
            }
        if (std::find(pass.writes.begin(), pass.writes.end(), out) != pass.writes.end())
            fb = output;
        else if (!attachments.empty()) {
            auto it = d.framebuffers.find(key);
            if (it == d.framebuffers.end())
                it = d.framebuffers.emplace(key, bgfx::createFrameBuffer(uint8_t(attachments.size()), attachments.data()))
                         .first;
            fb = it->second.idx;
        }
        for (uint16_t i = 0; i < pass.views; i++)
            bgfx::setViewMode(uint16_t(view + i), bgfx::ViewMode::Default); // The view can have been the depth prepass before.
        pass.execute({view, fb, [&](FrameGraph::Resource r) {
                          if (plan.slot.at(r) < 0)
                              throw std::logic_error(pass.name + " reads " + g.resources().at(r).name +
                                                     ", which has no texture");
                          return d.targets.at(plan.slot.at(r)).second.idx;
                      }});
        view = uint16_t(view + pass.views);
    }
    d.pastPoses.clear(), d.pastBones.clear();
    if (post.motion > 0 || post.steady) {
        d.pastPoses.assign(poses.begin(), poses.end());
        for (auto& [key, p] : d.posed)
            d.pastBones[key] = p.bones;
    }
    stats.draws += casters;
    stats.passes = uint32_t(plan.passes.size());
    stats.culledPasses = plan.culled;
    stats.targets = uint32_t(plan.slots.size());
    if (sample) {
        sample->lists = uint32_t(d.cardLists.size());
        sample->counts = d.cardCounts.idx;
        sample->candidates = uint32_t(d.cardPicks);
        sample->duplicates = uint32_t(d.twice);
        sample->skinBytes = d.skinBytes;
        sample->renderMs = Data::elapsed(start);
    }
    stats.views = uint32_t(plan.views + first - begin);
    return stats;
}
} // namespace engine
