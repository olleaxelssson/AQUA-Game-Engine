#include "internal.hpp"
#include "pipeline_cache.hpp"
#include <algorithm>
#include <bgfx/bgfx.h>
#include <bimg/bimg.h>
#include <bx/file.h>
#include <bx/math.h>
#include <cmath>
#include <engine/log.hpp>
#include <engine/studio.hpp>
#include <fstream>
#include <map>
#include <stdexcept>

namespace engine {
namespace {
constexpr int layers = int(Layer::Count);
struct Instance {
    Matrix model;
    float tint[4];
};
static_assert(sizeof(Instance) == 80);
struct Geometry {
    bgfx::VertexBufferHandle buffer = BGFX_INVALID_HANDLE;
    Bounds bounds{};
    std::array<std::vector<Instance>, layers> batches;
};
const char* format() {
    switch (bgfx::getRendererType()) {
    case bgfx::RendererType::Direct3D11:
        return "dxbc";
    case bgfx::RendererType::Direct3D12:
        return "dxil";
    case bgfx::RendererType::OpenGL:
        return "glsl";
    case bgfx::RendererType::Vulkan:
        return "spirv";
    case bgfx::RendererType::Metal:
        return "metal";
    case bgfx::RendererType::OpenGLES:
        return "essl";
    default:
        throw std::runtime_error("No instancing shaders for this backend");
    }
}
std::string readShader(const std::filesystem::path& file) {
    auto bytes = readFile(file);
    if (bytes.empty() || bytes.size() > 16 * 1024 * 1024)
        throw std::runtime_error("Invalid shader " + file.string());
    return bytes;
}
} // namespace
struct Renderer::Data {
    bgfx::ProgramHandle program = BGFX_INVALID_HANDLE;
    bgfx::VertexLayout layout;
    std::map<Mesh, Geometry> geometry;
    uint32_t next = 0;
    ~Data() {
        for (auto& [key, g] : geometry)
            if (bgfx::isValid(g.buffer))
                bgfx::destroy(g.buffer);
        if (bgfx::isValid(program))
            bgfx::destroy(program);
    }
};
Renderer::~Renderer() = default;
Mesh Renderer::upload(std::span<const Vertex> vertices) {
    if (vertices.empty() || vertices.size() % 3 || vertices.size() > UINT32_MAX / sizeof(Vertex))
        throw std::invalid_argument("Expected a triangle list");
    float lo[3] = {INFINITY, INFINITY, INFINITY}, hi[3] = {-INFINITY, -INFINITY, -INFINITY};
    for (auto& v : vertices) {
        float p[] = {v.x, v.y, v.z};
        for (int i = 0; i < 3; i++) {
            if (!std::isfinite(p[i]))
                throw std::invalid_argument("Invalid vertex");
            lo[i] = std::min(lo[i], p[i]);
            hi[i] = std::max(hi[i], p[i]);
        }
    }
    if (data->next == UINT32_MAX)
        throw std::overflow_error("Mesh ID space exhausted");
    Mesh id = Mesh(data->next);
    auto& geo = data->geometry[id];
    for (int i = 0; i < 3; i++) {
        geo.bounds.center[i] = .5f * lo[i] + .5f * hi[i];
        geo.bounds.extent[i] = .5f * hi[i] - .5f * lo[i];
    }
    geo.buffer =
        bgfx::createVertexBuffer(bgfx::copy(vertices.data(), uint32_t(vertices.size_bytes())), data->layout);
    if (!bgfx::isValid(geo.buffer)) {
        data->geometry.erase(id);
        throw std::runtime_error("Vertex upload failed");
    }
    ++data->next;
    return id;
}
bool Renderer::release(Mesh id) {
    auto it = data->geometry.find(id);
    if (id < FirstCustom || it == data->geometry.end())
        return false;
    for (auto& batch : it->second.batches)
        if (!batch.empty())
            return false;
    bgfx::destroy(it->second.buffer);
    data->geometry.erase(it);
    return true;
}
Renderer::Renderer(const std::filesystem::path& root) : data(std::make_unique<Data>()) {
    auto dir = root / format();
    auto vs = readShader(dir / "vs_instancing.bin"), fs = readShader(dir / "fs_instancing.bin");
    auto vertex = bgfx::createShader(bgfx::copy(vs.data(), uint32_t(vs.size())));
    auto fragment = bgfx::createShader(bgfx::copy(fs.data(), uint32_t(fs.size())));
    if (bgfx::isValid(vertex) && bgfx::isValid(fragment))
        data->program = bgfx::createProgram(vertex, fragment, false);
    if (bgfx::isValid(vertex))
        bgfx::destroy(vertex);
    if (bgfx::isValid(fragment))
        bgfx::destroy(fragment);
    if (!bgfx::isValid(data->program))
        throw std::runtime_error("Cannot link instancing shaders");
    auto& layout = data->layout;
    layout.begin()
        .add(bgfx::Attrib::Position, 3, bgfx::AttribType::Float)
        .add(bgfx::Attrib::Color0, 4, bgfx::AttribType::Uint8, true)
        .end();
    std::vector<Vertex> verts;
    auto builtin = [&](Mesh expected) {
        if (upload(verts) != expected)
            throw std::logic_error("Built-in mesh ordering");
        verts.clear();
    };
    auto quad = [&](Vertex a, Vertex b, Vertex c, Vertex d) {
        verts.insert(verts.end(), {a, b, c, a, c, d});
    };
    for (int axis = 0; axis < 3; axis++)
        for (int sign : {-1, 1}) {
            Vertex v[4];
            unsigned shade = axis == 1 ? (sign > 0 ? 255 : 105) : axis == 0 ? (sign > 0 ? 218 : 146) : 187;
            for (int i = 0; i < 4; i++) {
                float p[3];
                p[axis] = sign * .5f;
                p[(axis + 1) % 3] = (i == 1 || i == 2) ? .5f : -.5f;
                p[(axis + 2) % 3] = i >= 2 ? .5f : -.5f;
                v[i] = {p[0], p[1], p[2], 0xff000000u + shade * 0x010101};
            }
            quad(v[0], v[1], v[2], v[3]);
        }
    builtin(Box);
    for (int i = 0; i < 7; i++) {
        float a = i * 6.283185f / 7, b = (i + 1) * 6.283185f / 7;
        unsigned color = 0xff000000u + unsigned(186 + 60 * std::cos(a)) * 0x010101;
        verts.insert(
            verts.end(),
            {{0, 1, 0, color}, {std::cos(a), 0, std::sin(a), color}, {std::cos(b), 0, std::sin(b), color}});
    }
    builtin(Peak);
    for (int i = 0; i < 48; i++) {
        float a = i * 6.283185f / 48, b = (i + 1) * 6.283185f / 48;
        verts.insert(
            verts.end(),
            {{0, 0, 0, ~0u}, {std::cos(a), std::sin(a), 0, ~0u}, {std::cos(b), std::sin(b), 0, ~0u}});
    }
    builtin(Disc);
    quad({-1, 0, 0, 0xffffffff}, {1, 0, 0, 0xffffffff}, {1, 1, 0, 0xffffa455}, {-1, 1, 0, 0xffffa455});
    builtin(Sky);
}
void lens(float* out, const Camera& cam, float aspect, bool homogeneous) {
    if (cam.ortho > 0)
        bx::mtxOrtho(out, -cam.ortho * aspect / 2, cam.ortho * aspect / 2, -cam.ortho / 2, cam.ortho / 2, cam.nearPlane, cam.farPlane, 0, homogeneous);
    else
        bx::mtxProj(out, cam.fov, aspect, cam.nearPlane, cam.farPlane, homogeneous), out[8] += cam.shift[0], out[9] += cam.shift[1];
    if (!cam.above || cam.ortho > 0)
        return;
    // The near plane lies on the water: Lengyel, "Oblique View Frustum Depth Projection and Clipping", 2005.
    float view[16];
    bx::mtxLookAt(view, {cam.eye.x, cam.eye.y, cam.eye.z}, {cam.target.x, cam.target.y, cam.target.z}, {cam.up.x, cam.up.y, cam.up.z});
    const float plane[4]{view[4], view[5], view[6], cam.eye.y - *cam.above};
    const auto side = [](float v) { return v < 0 ? -1.f : 1.f; };
    const float corner = side(plane[0]) / out[0] * plane[0] + side(plane[1]) / out[5] * plane[1] + plane[2] + (1 - out[10]) / out[14] * plane[3];
    for (int i = 0; i < 4; i++)
        out[i * 4 + 2] = plane[i] * (homogeneous ? 2 : 1) / corner - (homogeneous && i == 2 ? 1.f : 0.f);
}
void Renderer::enqueue(Surface s, const Matrix& model) {
    if (int(s.layer) >= layers)
        throw std::invalid_argument("Invalid layer");
    data->geometry.at(s.mesh).batches[int(s.layer)].push_back({model, {s.tint.r, s.tint.g, s.tint.b, 1}});
}
Stats Renderer::submit(uint16_t width, uint16_t height, const Camera& cam, uint16_t first) {
    if (!width || !height ||
        !(cam.nearPlane > 0 && cam.farPlane > cam.nearPlane && cam.fov > 0 && cam.fov < 180) ||
        first + layers > bgfx::getCaps()->limits.maxViews)
        throw std::invalid_argument("Invalid camera or viewport");
    auto finite = [](Vec3 v) { return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z); };
    if (!finite(cam.eye) || !finite(cam.target) || !finite(cam.up) || !std::isfinite(cam.farPlane))
        throw std::invalid_argument("Non-finite camera");
    const auto vec = [](Vec3 v) { return bx::Vec3{v.x, v.y, v.z}; };
    auto direction = bx::sub(vec(cam.target), vec(cam.eye));
    if (!(bx::length(bx::cross(direction, vec(cam.up))) > 1e-6f))
        throw std::invalid_argument("Invalid camera orientation");
    bool homogeneous = bgfx::getCaps()->homogeneousDepth;
    Matrix view, proj, vp;
    bx::mtxLookAt(view.m, vec(cam.eye), vec(cam.target), vec(cam.up));
    bx::mtxProj(proj.m, cam.fov, float(width) / height, cam.nearPlane, cam.farPlane, homogeneous);
    bx::mtxMul(vp.m, view.m, proj.m);
    Stats stats;
    const char* names[] = {"Background", "Opaque", "Shadows", "Detail"};
    for (int p = 0; p < layers; p++) {
        auto id = uint16_t(first + p);
        bgfx::setViewName(id, names[p]);
        bgfx::setViewRect(id, 0, 0, width, height);
        bgfx::setViewTransform(id, view.m, proj.m);
        bgfx::setViewClear(id, p ? BGFX_CLEAR_NONE : BGFX_CLEAR_COLOR | BGFX_CLEAR_DEPTH, cam.clear, 1);
        if (!p)
            bgfx::touch(id);
        for (auto& [key, g] : data->geometry) {
            auto& batch = g.batches[p];
            if (batch.empty())
                continue;
            stats.queued += uint32_t(batch.size());
            stats.culled += uint32_t(std::erase_if(
                batch, [&](const Instance& i) { return outside(g.bounds, i.model, vp, homogeneous); }));
            if (batch.empty())
                continue;
            uint32_t n = bgfx::getAvailInstanceDataBuffer(uint32_t(batch.size()), sizeof(Instance));
            stats.dropped += uint32_t(batch.size()) - n;
            if (n) {
                bgfx::InstanceDataBuffer instances;
                bgfx::allocInstanceDataBuffer(&instances, n, sizeof(Instance));
                bx::memCopy(instances.data, batch.data(), n * sizeof(Instance));
                bgfx::setInstanceDataBuffer(&instances);
                bgfx::setVertexBuffer(0, g.buffer);
                bgfx::setState(BGFX_STATE_WRITE_RGB | BGFX_STATE_WRITE_Z | BGFX_STATE_DEPTH_TEST_LESS |
                               BGFX_STATE_MSAA);
                bgfx::submit(id, data->program);
                stats.objects += n;
                ++stats.draws;
            }
            batch.clear();
        }
    }
    return stats;
}
bgfx::CallbackI& graphicsCallback(bool cacheD3D12) {
    struct Callback final : bgfx::CallbackI {
        PipelineCache cache;
        explicit Callback(bool enabled) : cache(enabled) {}
        uint32_t cacheReadSize(uint64_t key) override { return cache.size(key); }
        bool cacheRead(uint64_t key, void* data, uint32_t size) override { return cache.read(key, data, size); }
        void cacheWrite(uint64_t key, const void* data, uint32_t size) override { cache.write(key, data, size); }
        void fatal(const char*, uint16_t, bgfx::Fatal::Enum, const char* text) override {
            error("graphics", "{}", text); // Such as: Device is lost, with the reason.
            std::abort();                  // Nothing can be drawn from here on. reportCrashes writes the report.
        }
        void traceVargs(const char*, uint16_t, const char*, va_list) override {}
        void screenShot(const char* path, uint32_t w, uint32_t h, uint32_t pitch, bgfx::TextureFormat::Enum format, const void* data, uint32_t, bool flip) override {
            std::vector<uint8_t> pixels(size_t(w) * h * 4);
            for (uint32_t y = 0; y < h; y++) {
                auto* from = static_cast<const uint8_t*>(data) + size_t(y) * pitch;
                auto* to = pixels.data() + size_t(y) * w * 4;
                if (format == bgfx::TextureFormat::BGRA8)
                    std::copy_n(from, size_t(w) * 4, to);
                else if (format == bgfx::TextureFormat::RGBA8)
                    for (size_t x = 0; x < size_t(w) * 4; x += 4)
                        to[x] = from[x + 2], to[x + 1] = from[x + 1], to[x + 2] = from[x], to[x + 3] = from[x + 3];
                else
                    return warn("graphics", "No picture: the window has the format {}", int(format));
            }
            bx::FileWriter out;
            if (!bx::open(&out, (std::string(path) + ".tga").c_str()))
                return warn("graphics", "Cannot write {}.tga", path);
            bimg::imageWriteTga(&out, w, h, w * 4, pixels.data(), false, flip);
            bx::close(&out);
        }
    };
    if (cacheD3D12) {
        static Callback cached(true);
        return cached;
    }
    static Callback plain(false);
    return plain;
}
} // namespace engine
