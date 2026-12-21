#include "internal.hpp"
#include <engine/log.hpp>
#include <engine/graph.hpp>
#include <bgfx/bgfx.h>
#include <bx/math.h>
#include <format>
#include <fstream>
#include <future>
#include <map>
#include <set>
#include <tuple>
namespace engine {
namespace {
constexpr uint16_t resolution = 1024;
bgfx::ShaderHandle shader(const std::filesystem::path& path) {
    std::ifstream input(path, std::ios::binary | std::ios::ate);
    auto n = input.tellg();
    if (n <= 0 || n > 16777216)
        throw std::runtime_error("Shader unavailable: " + path.string());
    std::vector<char> bytes(static_cast<size_t>(n));
    input.seekg(0);
    if (!input.read(bytes.data(), n))
        throw std::runtime_error("Incomplete shader");
    auto h = bgfx::createShader(bgfx::copy(bytes.data(), uint32_t(n)));
    if (!bgfx::isValid(h))
        throw std::runtime_error("Invalid shader");
    return h;
}
bgfx::ProgramHandle program(const std::filesystem::path& path, std::string name, std::string vertex = {}) {
    auto vs = shader(path / ("vs_" + (vertex.empty() ? name : vertex) + ".bin"));
    bgfx::ShaderHandle fs;
    try {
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
bx::Vec3 octDir(float x, float y) { // As in impostor.sh.
    x = x * 2 - 1, y = y * 2 - 1;
    bx::Vec3 d{x, 1 - std::abs(x) - std::abs(y), y};
    if (d.y < 0) {
        d.x = (1 - std::abs(y)) * (x >= 0 ? 1 : -1);
        d.z = (1 - std::abs(x)) * (y >= 0 ? 1 : -1);
    }
    return bx::normalize(d);
}
std::string impostorKey(const Object& o) {
    auto& m = o.material;
    return std::format("{}|{}|{}|{}|{}|{}|{}", o.model, m.texture, m.surface, m.normal, m.occlusion, m.emission, m.normalScale);
}
float largestScale(const Matrix& m) {
    float most = 0;
    for (int i : {0, 4, 8})
        most = std::max(most, bx::length({m.m[i], m.m[i + 1], m.m[i + 2]}));
    return most;
}
// The image followed by its mipmaps, each half the size of the one before, as bgfx expects them.
Image mipmaps(Image image) {
    int w = image.width, h = image.height;
    for (size_t from = 0; w > 1 || h > 1;) {
        int nw = std::max(1, w / 2), nh = std::max(1, h / 2);
        size_t to = image.pixels.size();
        image.pixels.resize(to + size_t(nw) * nh * 4);
        auto* p = image.pixels.data();
        for (int y = 0; y < nh; y++)
            for (int x = 0; x < nw; x++)
                for (int c = 0; c < 4; c++) {
                    int x1 = std::min(2 * x + 1, w - 1), y1 = std::min(2 * y + 1, h - 1);
                    auto at = [&](int sx, int sy) { return int(p[from + (size_t(sy) * w + sx) * 4 + c]); };
                    p[to + (size_t(y) * nw + x) * 4 + c] = uint8_t((at(2 * x * (w > 1), 2 * y * (h > 1)) + at(x1, 2 * y * (h > 1)) + at(2 * x * (w > 1), y1) + at(x1, y1) + 2) / 4);
                }
        from = to, w = nw, h = nh;
    }
    return image;
}
} // namespace
struct Lighting::Data {
    bgfx::ProgramHandle lit = BGFX_INVALID_HANDLE, depth = BGFX_INVALID_HANDLE;
    bgfx::ProgramHandle prepass = BGFX_INVALID_HANDLE, sky = BGFX_INVALID_HANDLE, ground = BGFX_INVALID_HANDLE;
    // Image-based lighting. envKey names the uploaded environment; envJobKey the one being built.
    bgfx::TextureHandle env = BGFX_INVALID_HANDLE, flatEnv = BGFX_INVALID_HANDLE;
    float sh[9][4]{};
    std::string envKey, envJobKey, wantedEnv;
    std::future<Environment> envJob;
    void flatLighting() {
        // Until an environment arrives: uniform radiance that matches the old constant ambient at ambient 0.4.
        for (auto& c : sh)
            std::fill(c, c + 4, 0.f);
        std::fill(sh[0], sh[0] + 3, .746f);
    }
    bgfx::FrameBufferHandle shadow = BGFX_INVALID_HANDLE; // Atlas of three cascades side by side.
    Matrix cascadeVP[3];
    float splits[3]{};
    View show = View::Shaded; // Set by show().
    View view = View::Shaded; // Of the frame being rendered. draw() is always shaded.
    bgfx::IndexBufferHandle edges = BGFX_INVALID_HANDLE; // Triangle list to line list, shared by all meshes.
    uint32_t edgeVertices = 0;
    float fog[4]{0, 0, 1, 0}; // Of the frame being rendered. draw() has none.
    bgfx::VertexLayout layout;
    std::map<std::string, bgfx::UniformHandle> uniform;
    std::map<std::string, bgfx::VertexBufferHandle> models;
    struct Dynamic {
        bgfx::DynamicVertexBufferHandle buffer;
        uint32_t capacity, count;
    };
    std::map<std::string, Dynamic> dynamics; // Meshes from updateMesh. The others are in models.
    struct Shape { // Of a mesh in models.
        std::vector<DetailedMesh::Level> levels;
        float radius; // Around the center of its bounds.
    };
    std::map<std::string, Shape> shapes;
    struct Impostor {
        std::string model;
        std::vector<std::string> images;
        bgfx::TextureHandle maps[4]; // Base color and coverage, normal and depth, surface, emission.
        bgfx::FrameBufferHandle target;
    };
    std::map<std::string, Impostor> impostors;
    bgfx::TextureHandle bakeDepth = BGFX_INVALID_HANDLE; // Shared by the targets of all impostors.
    bgfx::VertexBufferHandle quad = BGFX_INVALID_HANDLE;
    float detail = 1; // Set by detail().
    struct Choice {
        uint8_t level = 0;
        const Impostor* impostor = nullptr;
    };
    std::vector<Choice> choices; // For each object of the frame being rendered.
    void release(Impostor& i) {
        bgfx::destroy(i.target);
        for (auto t : i.maps)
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
    }
    void upload(const std::string& key, DetailedMesh mesh) {
        auto& v = mesh.vertices;
        auto h = bgfx::createVertexBuffer(bgfx::copy(v.data(), uint32_t(v.size() * sizeof(LitVertex))), layout);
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
        shapes[key] = {std::move(mesh.levels), radius};
        triangles[key] = std::move(v);
        forget(key);
    }
    // Picks how each object is drawn. Returns an object that needs an impostor that does not exist yet.
    std::optional<size_t> choose(const Level& level, std::span<const Matrix> poses, const Camera& cam, uint16_t height, bool far) {
        if (poses.size() != level.objects.size())
            throw std::invalid_argument("Invalid transform count");
        choices.assign(poses.size(), {});
        std::optional<size_t> wanted;
        if (detail <= 0)
            return wanted;
        const float perMeter = height / (2 * std::tan(bx::toRad(cam.fov) / 2)); // Pixels one meter fills at 1 m.
        for (size_t i = 0; i < poses.size(); i++) {
            auto& o = level.objects[i];
            auto s = shapes.find(o.model);
            if (s == shapes.end())
                continue;
            const bool flat = far && o.impostor && s->second.radius > 0;
            if (s->second.levels.size() == 1 && !flat)
                continue;
            auto& c = bounds.at(o.model).center;
            float scale = largestScale(poses[i]), radius = s->second.radius * scale;
            float distance = bx::length(bx::sub(bx::mul(bx::Vec3{c[0], c[1], c[2]}, poses[i].m), vec(cam.eye)));
            float allowed = detail * std::max(distance - radius, cam.nearPlane) / (perMeter * scale); // Error in the mesh's own units.
            auto& levels = s->second.levels;
            while (choices[i].level + 1u < levels.size() && levels[choices[i].level + 1].error <= allowed)
                choices[i].level++;
            if (!flat || 2 * radius * perMeter > detail * used * picture * distance)
                continue;
            // The tint, roughness, metal and glow strength are not in the pictures, so objects that differ in those share them.
            auto& m = o.material;
            auto key = impostorKey(o);
            if (auto it = impostors.find(key); it != impostors.end())
                choices[i].impostor = &it->second;
            else if (!wanted) {
                auto ready = [&](const std::string& image) { return images.contains(image) || failed.contains(image); };
                if (ready(m.texture) && ready(m.surface) && ready(m.normal) && ready(m.occlusion) && ready(m.emission))
                    wanted = i;
            }
        }
        return wanted;
    }
    void bake(const Object& o, uint16_t view) {
        ENGINE_PROFILE("Make impostor");
        auto& m = o.material;
        constexpr auto side = uint16_t(pictures * picture);
        constexpr uint32_t clamp = BGFX_SAMPLER_U_CLAMP | BGFX_SAMPLER_V_CLAMP;
        if (!bgfx::isValid(bakeDepth))
            bakeDepth = bgfx::createTexture2D(side, side, false, 1, bgfx::TextureFormat::D32F, BGFX_TEXTURE_RT | clamp);
        Impostor made{o.model, {m.texture, m.surface, m.normal, m.occlusion, m.emission}, {}, BGFX_INVALID_HANDLE};
        bgfx::TextureHandle all[5];
        for (int i = 0; i < 4; i++)
            all[i] = made.maps[i] = bgfx::createTexture2D(side, side, true, 1, bgfx::TextureFormat::RGBA8, BGFX_TEXTURE_RT | clamp);
        all[4] = bakeDepth;
        made.target = bgfx::createFrameBuffer(5, all);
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
                auto f = octDir(float(x) / (pictures - 1), float(y) / (pictures - 1));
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
                float maps[4] = {m.normalScale, 0, 0, 0};
                bgfx::setUniform(uniform.at("u_frame"), frame);
                bgfx::setUniform(uniform.at("u_maps"), maps);
                bgfx::setTexture(0, uniform.at("s_base"), image(m.texture, ""));
                bgfx::setTexture(2, uniform.at("s_normal"), image(m.normal.empty() ? "@normal" : m.normal, "@normal"));
                bgfx::setTexture(3, uniform.at("s_surface"), image(m.surface, ""));
                bgfx::setTexture(4, uniform.at("s_occlusion"), image(m.occlusion, ""));
                bgfx::setTexture(5, uniform.at("s_emission"), image(m.emission, ""));
                bgfx::setState(BGFX_STATE_WRITE_RGB | BGFX_STATE_WRITE_A | BGFX_STATE_WRITE_Z | BGFX_STATE_DEPTH_TEST_LESS);
                bgfx::submit(view, far.at("bake"));
            }
        impostors.emplace(impostorKey(o), std::move(made));
        info("assets", "Made an impostor of {}", o.model);
    }
    std::map<std::string, bgfx::ProgramHandle> far; // Programs for impostors.
    bool loaded(const std::string& key) const { return models.contains(key) || dynamics.contains(key); }
    void bind(const std::string& key, uint8_t level) const {
        if (auto m = models.find(key); m != models.end()) {
            auto& l = shapes.at(key).levels.at(level);
            return bgfx::setVertexBuffer(0, m->second, l.first, l.count);
        }
        auto& m = dynamics.at(key);
        bgfx::setVertexBuffer(0, m.buffer, 0, m.count);
    }
    uint32_t vertices(const std::string& key, uint8_t level) const {
        auto dynamic = dynamics.find(key);
        return dynamic != dynamics.end() ? dynamic->second.count : shapes.at(key).levels.at(level).count;
    }
    // The uploaded terrain of each object index, in square parts. Compared with the level before each frame, and
    // only the parts that differ are uploaded again.
    static constexpr int part = 32;
    struct Ground {
        std::shared_ptr<const Terrain> shown;
        struct Part {
            bgfx::DynamicVertexBufferHandle buffer;
            Bounds bounds;
        };
        std::vector<Part> parts;
        bgfx::TextureHandle weights = BGFX_INVALID_HANDLE;
    };
    std::map<size_t, Ground> grounds;
    static void release(Ground& g) {
        for (auto& p : g.parts)
            bgfx::destroy(p.buffer);
        if (bgfx::isValid(g.weights))
            bgfx::destroy(g.weights);
        g = {};
    }
    void updateGrounds(const Level& level) {
        std::erase_if(grounds, [&](auto& g) {
            if (g.first < level.objects.size() && level.objects[g.first].terrain)
                return false;
            release(g.second);
            return true;
        });
        for (size_t i = 0; i < level.objects.size(); i++) {
            auto& t = level.objects[i].terrain;
            if (!t)
                continue;
            auto& g = grounds[i];
            if (g.shown == t)
                continue;
            ENGINE_PROFILE("Upload terrain");
            t->validate();
            int side = t->cells / part, row = t->cells + 1;
            if (g.shown && (g.shown->cells != t->cells || g.shown->size != t->size))
                release(g);
            bool fresh = !g.shown;
            for (int z = 0; z < side; z++)
                for (int x = 0; x < side; x++) {
                    if (!fresh) { // Normals also use the points one step outside.
                        bool same = true;
                        int x0 = std::max(0, x * part - 1), x1 = std::min(row, (x + 1) * part + 2);
                        for (int k = std::max(0, z * part - 1); k < std::min(row, (z + 1) * part + 2) && same; k++)
                            same = std::equal(&t->heights[size_t(k) * row + x0], &t->heights[size_t(k) * row + x0] + (x1 - x0), &g.shown->heights[size_t(k) * row + x0]);
                        if (same)
                            continue;
                    }
                    auto v = t->mesh(x * part, z * part, part, part);
                    if (fresh) {
                        auto h = bgfx::createDynamicVertexBuffer(uint32_t(v.size()), layout);
                        if (!bgfx::isValid(h))
                            throw std::runtime_error("Terrain upload failed");
                        g.parts.push_back({h, {}});
                    }
                    auto& p = g.parts[size_t(z) * side + x];
                    p.bounds = boundsOf(v);
                    bgfx::update(p.buffer, 0, bgfx::copy(v.data(), uint32_t(v.size() * sizeof(LitVertex))));
                }
            if (fresh)
                g.weights = bgfx::createTexture2D(uint16_t(row), uint16_t(row), false, 1, bgfx::TextureFormat::RGBA8, BGFX_SAMPLER_U_CLAMP | BGFX_SAMPLER_V_CLAMP);
            if (!bgfx::isValid(g.weights))
                throw std::runtime_error("Terrain upload failed");
            if (fresh || g.shown->weights != t->weights)
                bgfx::updateTexture2D(g.weights, 0, 0, 0, 0, uint16_t(row), uint16_t(row), bgfx::copy(t->weights.data(), uint32_t(t->weights.size() * 4)));
            g.shown = t;
        }
    }
    // Binds the edges of the mesh's triangles for drawing as lines.
    void bindEdges(uint32_t count) {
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
    std::map<std::string, std::future<DetailedMesh>> meshJobs;
    std::map<std::string, std::future<Image>> imageJobs;
    std::set<std::string> wantedMeshes, wantedImages{"", "@normal"};
    std::map<std::string, std::string> failed;
    std::map<std::string, std::filesystem::file_time_type> stamps; // File time when each load started.
    // Frame graph resources. Targets are indexed by graph slot and kept while the slot's size matches.
    std::map<std::string, bgfx::ProgramHandle> post;
    bgfx::VertexBufferHandle screen = BGFX_INVALID_HANDLE;
    bgfx::VertexLayout screenLayout;
    std::vector<std::pair<TextureDesc, bgfx::TextureHandle>> targets;
    std::map<std::vector<uint16_t>, bgfx::FrameBufferHandle> framebuffers;
    void releaseTargets() {
        for (auto& [key, fb] : framebuffers)
            bgfx::destroy(fb);
        framebuffers.clear();
        for (auto& [desc, t] : targets)
            bgfx::destroy(t);
        targets.clear();
    }
    ~Data() {
        releaseTargets();
        for (auto& [key, p] : post)
            bgfx::destroy(p);
        for (auto& [key, g] : grounds)
            release(g);
        for (auto& [key, p] : far)
            bgfx::destroy(p);
        for (auto& [key, i] : impostors)
            release(i);
        for (auto h : {prepass, sky, ground})
            if (bgfx::isValid(h))
                bgfx::destroy(h);
        if (bgfx::isValid(quad))
            bgfx::destroy(quad);
        for (auto t : {env, flatEnv, bakeDepth})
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
        for (auto& [key, v] : images)
            bgfx::destroy(v);
        for (auto& [key, v] : uniform)
            if (bgfx::isValid(v))
                bgfx::destroy(v);
        if (bgfx::isValid(shadow))
            bgfx::destroy(shadow);
        if (bgfx::isValid(lit))
            bgfx::destroy(lit);
        if (bgfx::isValid(depth))
            bgfx::destroy(depth);
    }
};
Lighting::~Lighting() = default;
Lighting::Lighting(const std::filesystem::path& shaders) : data(std::make_unique<Data>()) {
    auto& d = *data;
    auto type = bgfx::getRendererType();
    auto root =
        shaders /
        (type == bgfx::RendererType::Vulkan ? "spirv" : type == bgfx::RendererType::OpenGL ? "glsl" : "dxbc");
    d.lit = program(root, "lit");
    d.depth = program(root, "depth");
    d.prepass = program(root, "prepass", "lit");
    d.sky = program(root, "sky");
    d.ground = program(root, "ground", "lit");
    uint16_t flat[4] = {bx::halfFromFloat(.237f), bx::halfFromFloat(.237f), bx::halfFromFloat(.237f),
                        bx::halfFromFloat(1)};
    d.flatEnv = bgfx::createTexture2D(1, 1, false, 1, bgfx::TextureFormat::RGBA16F, 0, bgfx::copy(flat, sizeof(flat)));
    d.flatLighting();
    for (auto name : {"bright", "down", "up", "tonemap", "fxaa", "ssao", "blur"})
        d.post[name] = program(root, name, "screen");
    d.far["bake"] = program(root, "bake");
    d.far["color"] = program(root, "impostor");
    d.far["depth"] = program(root, "farpass", "impostor");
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
    const float quad[6][5] = {{-1, -1}, {1, -1}, {1, 1}, {-1, -1}, {1, 1}, {-1, 1}};
    d.quad = bgfx::createVertexBuffer(bgfx::copy(quad, sizeof(quad)), d.screenLayout);
    d.layout.begin()
        .add(bgfx::Attrib::Position, 3, bgfx::AttribType::Float)
        .add(bgfx::Attrib::Normal, 3, bgfx::AttribType::Float)
        .add(bgfx::Attrib::TexCoord0, 2, bgfx::AttribType::Float)
        .add(bgfx::Attrib::Tangent, 4, bgfx::AttribType::Float)
        .end();
    static_assert(sizeof(LitVertex) == 12 * sizeof(float));
    for (auto key : {"s_base", "s_depth", "s_normal", "s_surface", "s_occlusion", "s_emission", "s_tex0", "s_tex1", "s_ao", "s_env", "s_weights", "s_layer0", "s_layer1", "s_layer2", "s_layer3"})
        d.uniform[key] = bgfx::createUniform(key, bgfx::UniformType::Sampler);
    d.uniform["u_normalMtx"] = bgfx::createUniform("u_normalMtx", bgfx::UniformType::Mat4);
    d.uniform["u_cascadeVP"] = bgfx::createUniform("u_cascadeVP", bgfx::UniformType::Mat4, 3);
    d.uniform["u_layer"] = bgfx::createUniform("u_layer", bgfx::UniformType::Vec4, 4);
    d.uniform["u_sh"] = bgfx::createUniform("u_sh", bgfx::UniformType::Vec4, 9);
    for (auto key : {"u_lightPos", "u_lightDir", "u_lightColor", "u_lightCone"})
        d.uniform[key] = bgfx::createUniform(key, bgfx::UniformType::Vec4, 16);
    for (auto key : {"u_tintMetal", "u_eyeRough", "u_sunPower", "u_lightCount", "u_cascade", "u_camForward", "u_shadowInfo", "u_emissive",
                     "u_maps", "u_post", "u_texel", "u_depthProj", "u_ssao", "u_env", "u_fog", "u_ground", "u_impostor", "u_atlas", "u_frame"})
        d.uniform[key] = bgfx::createUniform(key, bgfx::UniformType::Vec4);
    auto flags = BGFX_TEXTURE_RT | BGFX_SAMPLER_MIN_POINT | BGFX_SAMPLER_MAG_POINT | BGFX_SAMPLER_U_CLAMP |
                 BGFX_SAMPLER_V_CLAMP;
    bgfx::TextureHandle targets[] = {
        bgfx::createTexture2D(3 * resolution, resolution, false, 1, bgfx::TextureFormat::R32F, flags),
        bgfx::createTexture2D(3 * resolution, resolution, false, 1, bgfx::TextureFormat::D32F, flags)};
    d.shadow = bgfx::createFrameBuffer(2, targets, true);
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
std::filesystem::path sourceFile(const std::string& key) {
    if (key.empty() || key[0] == '@')
        return {};
    auto hash = key.rfind('#');
    if (hash != key.npos && (!key.compare(hash + 1, 4, "mesh") || !key.compare(hash + 1, 5, "image")))
        return key.substr(0, hash);
    return key;
}
std::filesystem::file_time_type stamp(const std::string& key) {
    std::error_code ec;
    auto file = sourceFile(key);
    auto t = file.empty() ? std::filesystem::file_time_type{} : std::filesystem::last_write_time(file, ec);
    return ec ? std::filesystem::file_time_type{} : t;
}
} // namespace
void Lighting::request(const Level& level, Jobs& jobs) {
    ENGINE_PROFILE("Request assets");
    level.validate();
    auto& d = *data;
    std::set<std::string> meshes, images{"", "@normal"};
    for (auto& o : level.objects) {
        if (o.terrain)
            for (auto& l : o.terrain->layers)
                images.insert(l.texture);
        else if (!o.model.empty())
            meshes.insert(o.model);
        auto& m = o.material;
        for (auto* key : {&m.texture, &m.surface, &m.normal, &m.occlusion, &m.emission})
            images.insert(*key);
    }
    for (auto& key : meshes)
        if (!d.loaded(key) && !d.meshJobs.contains(key)) {
            d.failed.erase(key); // A new request retries an earlier failure.
            d.stamps[key] = stamp(key);
            d.meshJobs.emplace(key, jobs.run([key] { return withDetail(readModel(key)); }));
        }
    for (auto& key : images)
        if (!d.images.contains(key) && !d.imageJobs.contains(key)) {
            d.failed.erase(key);
            d.stamps[key] = stamp(key);
            d.imageJobs.emplace(key, jobs.run([key] { return mipmaps(readImage(key)); }));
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
    prune(d.images, images);
    std::erase_if(d.stamps, [&](auto& p) { return !meshes.contains(p.first) && !images.contains(p.first); });
    std::erase_if(d.failed, [&](auto& p) { return !meshes.contains(p.first) && !images.contains(p.first); });
    d.wantedMeshes = std::move(meshes);
    d.wantedImages = std::move(images);
    auto c = [](Color k) { return std::format("{} {} {} ", k.r, k.g, k.b); };
    d.wantedEnv = level.environment.empty() ? "@sky " + c(level.zenith) + c(level.horizon) + c(level.ground)
                                            : level.environment;
    if (d.wantedEnv != d.envKey && d.wantedEnv != d.envJobKey) {
        d.failed.erase(d.wantedEnv);
        d.envJobKey = d.wantedEnv;
        d.envJob = jobs.run([file = level.environment, z = level.zenith, h = level.horizon, g = level.ground] {
            return buildEnvironment(file, z, h, g);
        });
    }
}
void Lighting::setMesh(const std::string& key, std::vector<LitVertex> v, bool detail) {
    if (key.size() < 2 || key[0] != '@' || key == "@box" || key == "@sphere" || v.empty() || v.size() % 3)
        throw std::invalid_argument("A mesh made in code needs whole triangles and its own @ name: " + key);
    auto count = uint32_t(v.size());
    data->upload(key, detail ? withDetail(std::move(v)) : DetailedMesh{std::move(v), {{0, count, 0}}});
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
    data->images[key] = h;
    data->forget(key);
}
size_t Lighting::poll() {
    ENGINE_PROFILE("Upload assets");
    auto& d = *data;
    auto ready = [](auto& job) { return job.wait_for(std::chrono::seconds(0)) == std::future_status::ready; };
    size_t meshes = 0, images = 0;
    bool finished = false;
    for (auto it = d.meshJobs.begin(); it != d.meshJobs.end();) {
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
    for (auto it = d.imageJobs.begin(); it != d.imageJobs.end();) {
        if (!ready(it->second)) {
            ++it;
            continue;
        }
        auto key = it->first;
        auto job = std::move(it->second);
        it = d.imageJobs.erase(it);
        finished = true;
        try {
            auto img = job.get();
            if (!d.wantedImages.contains(key))
                continue;
            if (img.width < 1 || img.height < 1 || uint32_t(img.width) > limit || uint32_t(img.height) > limit)
                throw std::runtime_error("Texture size unsupported by this GPU: " + key);
            auto h = bgfx::createTexture2D(uint16_t(img.width), uint16_t(img.height), true, 1,
                                           bgfx::TextureFormat::RGBA8, 0,
                                           bgfx::copy(img.pixels.data(), uint32_t(img.pixels.size())));
            if (!bgfx::isValid(h))
                throw std::runtime_error("Texture upload failed: " + key);
            d.images.emplace(key, h);
            d.forget(key);
            images++;
        } catch (const std::exception& e) {
            d.failed[key] = e.what();
            error("assets", "{}", e.what());
        }
    }
    if (d.envJob.valid() && ready(d.envJob)) {
        auto key = std::exchange(d.envJobKey, {});
        finished = true;
        try {
            auto e = d.envJob.get();
            if (key == d.wantedEnv) {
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
                d.env = t;
                for (int k = 0; k < 9; k++)
                    for (int c = 0; c < 3; c++)
                        d.sh[k][c] = e.sh[k][c];
                d.envKey = key;
                info("assets", "Built environment {}", key.starts_with("@sky") ? "sky" : key);
            }
        } catch (const std::exception& e) {
            d.failed[key] = e.what();
            d.envKey = key; // Keep the flat stand-in. A new request with another key retries.
            if (bgfx::isValid(d.env))
                bgfx::destroy(d.env);
            d.env = BGFX_INVALID_HANDLE;
            d.flatLighting();
            error("assets", "{}", e.what());
        }
    }
    if (meshes || images)
        info("assets", "Uploaded {} meshes and {} images", meshes, images);
    if (finished && d.meshJobs.empty() && d.imageJobs.empty())
        releaseImports(); // The batch is done. Free the parsed glTF files.
    return d.meshJobs.size() + d.imageJobs.size() + (d.envJob.valid() ? 1 : 0);
}
size_t Lighting::reload(const Level& level, Jobs& jobs) {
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
    if (changed)
        request(level, jobs);
    return changed;
}
size_t Lighting::pending() const {
    return data->meshJobs.size() + data->imageJobs.size() + (data->envJob.valid() ? 1 : 0);
}
void Lighting::show(View view) {
    if (view >= View::Count)
        throw std::invalid_argument("Unknown view");
    data->show = view;
}
void Lighting::detail(float pixels) {
    if (!(pixels >= 0 && pixels <= 100))
        throw std::invalid_argument("Detail is an error from 0 to 100 pixels");
    data->detail = pixels;
}
std::optional<Lighting::MeshInfo> Lighting::mesh(const std::string& key) const {
    auto box = data->bounds.find(key);
    if (box == data->bounds.end())
        return {};
    auto &c = box->second.center, &e = box->second.extent;
    auto moving = data->dynamics.find(key);
    auto vertices = moving != data->dynamics.end() ? moving->second.count : data->triangles.at(key).size();
    MeshInfo out{{c[0], c[1], c[2]}, {e[0], e[1], e[2]}, vertices / 3, {}};
    if (auto s = data->shapes.find(key); s != data->shapes.end())
        for (auto& l : s->second.levels)
            out.levels.push_back({l.count / 3, l.error});
    return out;
}
std::map<std::string, std::string> Lighting::failures() const { return data->failed; }
void Lighting::prepare(const Level& level, Jobs& jobs) {
    ENGINE_PROFILE("Prepare assets");
    request(level, jobs);
    for (auto& [key, job] : data->meshJobs)
        job.wait();
    for (auto& [key, job] : data->imageJobs)
        job.wait();
    if (data->envJob.valid())
        data->envJob.wait();
    poll();
    for (auto& [key, message] : data->failed)
        if (data->wantedMeshes.contains(key) || data->wantedImages.contains(key) || key == data->wantedEnv)
            throw std::runtime_error(message);
}
std::optional<size_t> Lighting::pick(const Level& level, std::span<const Matrix> poses, Vec3 eye,
                                     Vec3 ray, float* distance) const {
    if (poses.size() != level.objects.size())
        throw std::invalid_argument("Invalid pose count");
    level.validate();
    float closest = INFINITY;
    std::optional<size_t> found;
    for (size_t i = 0; i < poses.size(); i++) {
        bool shown = true;
        for (int p = int(i); p >= 0; p = level.objects.at(p).parent) {
            if (!level.objects[p].visible) {
                shown = false;
                break;
            }
        }
        auto& terrain = level.objects[i].terrain;
        if (!shown || (!terrain && !data->triangles.contains(level.objects[i].model)))
            continue;
        Matrix inverse;
        bx::mtxInverse(inverse.m, poses[i].m);
        auto origin = bx::mul(vec(eye), inverse.m);
        // Keep the inverse-transformed ray unnormalized so distances compare across scales.
        auto direction = bx::sub(bx::mul(bx::add(vec(eye), vec(ray)), inverse.m), origin);
        if (terrain) {
            if (auto hit = terrain->raycast({origin.x, origin.y, origin.z}, {direction.x, direction.y, direction.z}); hit && *hit < closest)
                found = i, closest = *hit;
            continue;
        }
        auto& mesh = data->triangles.at(level.objects[i].model); // Loaded meshes only, checked above.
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
    data->view = View::Shaded;
    data->updateGrounds(level);
    data->choose(level, poses, cam, h, false);
    auto casters = drawShadows(level, poses, cam, float(w) / h, first);
    auto stats = drawColor(level, poses, cam, w, h, uint16_t(first + 3), clear, false, UINT16_MAX);
    stats.draws += casters;
    return stats;
}
namespace {
// Splits the camera frustum up to the shadow distance into three slices ("practical" split: 75% logarithmic).
// Each slice gets an orthographic sun view around its bounding sphere, snapped to whole shadow-map texels so
// the shadows do not shimmer while the camera moves.
void cascades(const Level& level, const Camera& cam, float aspect, bool homogeneous, Matrix vp[3], float splits[3]) {
    auto sun = bx::normalize(vec(level.sun));
    auto eye = vec(cam.eye);
    auto forward = bx::normalize(bx::sub(vec(cam.target), eye));
    auto right = bx::normalize(bx::cross(vec(cam.up), forward));
    auto up = bx::cross(forward, right);
    float ty = std::tan(bx::toRad(cam.fov) * .5f), tx = ty * aspect;
    float n = cam.nearPlane, f = std::max(n + 1, std::min(cam.farPlane, level.shadowDistance));
    float from = n;
    for (int i = 0; i < 3; i++) {
        float t = float(i + 1) / 3;
        float to = .75f * n * std::pow(f / n, t) + .25f * (n + (f - n) * t);
        splits[i] = to;
        std::vector<bx::Vec3> corners;
        for (float dist : {from, to})
            for (float sx : {-1.f, 1.f})
                for (float sy : {-1.f, 1.f})
                    corners.push_back(bx::add(bx::add(eye, bx::mul(forward, dist)),
                                           bx::add(bx::mul(right, sx * dist * tx), bx::mul(up, sy * dist * ty))));
        bx::Vec3 center{0, 0, 0};
        for (auto& c : corners)
            center = bx::add(center, bx::mul(c, 1.f / 8));
        float radius = 0;
        for (auto& c : corners)
            radius = std::max(radius, bx::length(bx::sub(c, center)));
        radius = std::ceil(radius * 16) / 16; // A stable size keeps the texel grid fixed while turning.
        Matrix lv, lp;
        auto lightUp = std::abs(sun.y) > .99f ? bx::Vec3{1, 0, 0} : bx::Vec3{0, 1, 0};
        float pull = radius + 60; // Room for casters between the sun and the slice.
        bx::mtxLookAt(lv.m, bx::add(center, bx::mul(sun, pull)), center, lightUp);
        bx::mtxOrtho(lp.m, -radius, radius, -radius, radius, .1f, pull + radius, 0, homogeneous);
        bx::mtxMul(vp[i].m, lv.m, lp.m);
        float texels = resolution / 2.f; // Snap the projected world origin to a texel.
        float ox = std::round(vp[i].m[12] * texels) / texels - vp[i].m[12];
        float oy = std::round(vp[i].m[13] * texels) / texels - vp[i].m[13];
        lp.m[12] += ox;
        lp.m[13] += oy;
        bx::mtxMul(vp[i].m, lv.m, lp.m);
        from = to;
    }
}
} // namespace
uint32_t Lighting::drawShadows(const Level& level, std::span<const Matrix> poses, const Camera& cam, float aspect,
                               uint16_t first) {
    ENGINE_PROFILE("Shadow cascades");
    if (poses.size() != level.objects.size())
        throw std::invalid_argument("Invalid transform count");
    auto& d = *data;
    auto caps = bgfx::getCaps();
    cascades(level, cam, aspect, caps->homogeneousDepth, d.cascadeVP, d.splits);
    uint32_t draws = 0;
    for (uint16_t c = 0; c < 3; c++) {
        auto view = uint16_t(first + c);
        bgfx::setViewName(view, c == 0 ? "Sun cascade 0" : c == 1 ? "Sun cascade 1" : "Sun cascade 2");
        bgfx::setViewRect(view, uint16_t(c * resolution), 0, resolution, resolution);
        bgfx::setViewFrameBuffer(view, d.shadow);
        bgfx::setViewClear(view, BGFX_CLEAR_COLOR | BGFX_CLEAR_DEPTH, 0xffffffff, 1);
        Matrix identity;
        bgfx::setViewTransform(view, identity.m, d.cascadeVP[c].m);
        bgfx::touch(view);
    }
    if (!level.shadows)
        return 0;
    std::vector<bool> visible;
    for (size_t i = 0; i < poses.size(); i++) {
        auto& o = level.objects[i];
        visible.push_back(o.visible && (o.parent < 0 || visible.at(o.parent)));
        if (!visible.back() || !o.cast || (!o.terrain && !d.loaded(o.model)))
            continue;
        auto submit = [&](const Bounds& box, auto bind) {
            for (uint16_t c = 0; c < 3; c++) {
                if (outside(box, poses[i], d.cascadeVP[c], caps->homogeneousDepth))
                    continue;
                bgfx::setTransform(poses[i].m);
                bind();
                bgfx::setState(BGFX_STATE_WRITE_RGB | BGFX_STATE_WRITE_A | BGFX_STATE_WRITE_Z | BGFX_STATE_DEPTH_TEST_LESS);
                bgfx::submit(uint16_t(first + c), d.depth);
                draws++;
            }
        };
        if (o.terrain)
            for (auto& p : d.grounds.at(i).parts)
                submit(p.bounds, [&] { bgfx::setVertexBuffer(0, p.buffer); });
        else
            submit(d.bounds.at(o.model), [&] { d.bind(o.model, d.choices[i].level); });
    }
    return draws;
}
Stats Lighting::drawColor(const Level& level, std::span<const Matrix> poses, const Camera& cam, uint16_t w,
                          uint16_t h, uint16_t color, bool clear, bool linear, uint16_t framebuffer, Mode mode,
                          uint16_t ao) {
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
    bx::mtxProj(proj.m, cam.fov, float(w) / h, cam.nearPlane, cam.farPlane, caps->homogeneousDepth);
    Matrix cameraVP;
    bx::mtxMul(cameraVP.m, view.m, proj.m);
    bgfx::setViewName(color, mode == Mode::Depth ? "Depth prepass" : "Metallic roughness");
    // After a prepass the depth buffer is complete, so only color is cleared.
    uint16_t clearFlags = !clear ? BGFX_CLEAR_NONE
                          : mode == Mode::Depth      ? BGFX_CLEAR_DEPTH
                          : mode == Mode::AfterDepth ? BGFX_CLEAR_COLOR
                                                     : BGFX_CLEAR_COLOR | BGFX_CLEAR_DEPTH;
    bgfx::setViewRect(color, 0, 0, w, h);
    if (framebuffer != UINT16_MAX)
        bgfx::setViewFrameBuffer(color, {framebuffer});
    if (linear) {
        // Clear to the linear value that tone mapping turns back into the camera's sRGB clear color.
        float c[4] = {float(cam.clear >> 24) / 255, float((cam.clear >> 16) & 255) / 255,
                      float((cam.clear >> 8) & 255) / 255, 1};
        for (int i = 0; i < 3; i++) {
            float y = std::min(std::pow(c[i], 2.2f), .999f); // Inverse gamma, then inverse ACES fit.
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
    // Light arrays for the shader. Directions are normalized here so the shader can trust them.
    float pos[16][4]{}, dir[16][4]{}, rgb[16][4]{}, cone[16][4]{};
    auto lights = std::min<size_t>(level.lights.size(), 16);
    for (size_t i = 0; i < lights; i++) {
        auto& l = level.lights[i];
        auto n = l.type == Light::Type::Point ? bx::Vec3{0, -1, 0} : bx::normalize(vec(l.direction));
        float p[4] = {l.position.x, l.position.y, l.position.z, float(int(l.type))};
        float q[4] = {n.x, n.y, n.z, l.range};
        float c[4] = {l.color.r * l.intensity, l.color.g * l.intensity, l.color.b * l.intensity, 0};
        float k[4] = {std::cos(l.inner), std::cos(l.outer), 0, 0};
        std::copy(p, p + 4, pos[i]);
        std::copy(q, q + 4, dir[i]);
        std::copy(c, c + 4, rgb[i]);
        std::copy(k, k + 4, cone[i]);
    }
    auto forward = bx::normalize(bx::sub(focus, vec(cam.eye)));
    auto environment = bgfx::isValid(d.env) ? d.env : d.flatEnv;
    Stats stats;
    // What every lit draw needs, apart from the object's own values.
    auto lighting = [&](const Material& m) {
        bgfx::setUniform(u.at("u_cascadeVP"), d.cascadeVP, 3);
        bgfx::setUniform(u.at("u_lightPos"), pos, 16);
        bgfx::setUniform(u.at("u_lightDir"), dir, 16);
        bgfx::setUniform(u.at("u_lightColor"), rgb, 16);
        bgfx::setUniform(u.at("u_lightCone"), cone, 16);
        vec4("u_lightCount", float(lights), float(int(d.view)), 0, 0);
        vec4("u_cascade", d.splits[0], d.splits[1], d.splits[2], level.shadows ? 1.f : 0.f);
        vec4("u_camForward", forward.x, forward.y, forward.z, 0);
        vec4("u_eyeRough", cam.eye.x, cam.eye.y, cam.eye.z, m.roughness);
        vec4("u_tintMetal", m.color.r, m.color.g, m.color.b, m.metallic);
        vec4("u_sunPower", sun.x, sun.y, sun.z, level.sunlight);
        vec4("u_shadowInfo", caps->originBottomLeft ? 1.f : -1.f, caps->homogeneousDepth ? 1.f : 0.f, 0,
             1.f / resolution);
        vec4("u_emissive", m.emissive.r, m.emissive.g, m.emissive.b, 0);
        vec4("u_maps", m.normalScale, m.occlusionStrength, linear ? 1.f : 0.f, 0);
        bgfx::setTexture(1, u.at("s_depth"), bgfx::getTexture(d.shadow));
        bgfx::setTexture(6, u.at("s_ao"), ao == UINT16_MAX ? d.images.at("") : bgfx::TextureHandle{ao});
        bgfx::setTexture(7, u.at("s_env"), environment);
        bgfx::setUniform(u.at("u_sh"), d.sh, 9);
        vec4("u_env", level.ambient, 0, 0, 0);
        vec4("u_fog", d.fog[0], d.fog[1], d.fog[2], d.fog[3]);
    };
    const uint64_t lit = BGFX_STATE_WRITE_RGB | BGFX_STATE_WRITE_A |
                         (mode == Mode::AfterDepth ? BGFX_STATE_DEPTH_TEST_LEQUAL : BGFX_STATE_WRITE_Z | BGFX_STATE_DEPTH_TEST_LESS);
    // Impostors that differ only in place, tint and roughness are one draw.
    using Look = std::tuple<const Data::Impostor*, float, float, float, float, float>;
    std::map<Look, std::vector<size_t>> far;
    std::vector<bool> visible;
    for (size_t i = 0; i < poses.size(); i++) {
        auto& o = level.objects[i];
        visible.push_back(o.visible && (o.parent < 0 || visible.at(o.parent)));
        if (!visible.back() || o.model.empty())
            continue;
        if (!o.terrain && !d.loaded(o.model)) {
            stats.loading++; // Still loading or failed. Draw it once its mesh arrives.
            continue;
        }
        auto submit = [&](const Bounds& box, uint32_t vertices, auto bind) {
            stats.queued++;
            if (outside(box, poses[i], cameraVP, caps->homogeneousDepth)) {
                stats.culled++;
                return;
            }
            bgfx::setTransform(poses[i].m);
            bind();
            auto& m = o.material;
            Matrix inverse, normal;
            bx::mtxInverse(inverse.m, poses[i].m);
            bx::mtxTranspose(normal.m, inverse.m);
            bgfx::setUniform(u.at("u_normalMtx"), normal.m);
            if (mode == Mode::Depth) {
                bgfx::setState(BGFX_STATE_WRITE_Z | BGFX_STATE_DEPTH_TEST_LESS);
                bgfx::submit(color, d.prepass);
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
            auto image = [&](const std::string& key, const char* fallback) {
                auto it = d.images.find(key);
                return it != d.images.end() ? it->second : d.images.at(fallback);
            };
            bgfx::setTexture(0, u.at("s_base"), image(m.texture, ""));
            bgfx::setTexture(2, u.at("s_normal"), image(normalKey(m), "@normal"));
            bgfx::setTexture(3, u.at("s_surface"), image(m.surface, ""));
            bgfx::setTexture(4, u.at("s_occlusion"), image(m.occlusion, ""));
            bgfx::setTexture(5, u.at("s_emission"), image(m.emission, ""));
            if (o.terrain) {
                auto& t = *o.terrain;
                constexpr uint32_t sharp = BGFX_SAMPLER_MIN_ANISOTROPIC | BGFX_SAMPLER_MAG_ANISOTROPIC;
                float layers[4][4];
                for (int k = 0; k < 4; k++) {
                    auto& l = t.layers[k];
                    float v[4] = {l.color.r, l.color.g, l.color.b, t.size / l.tile};
                    std::copy(v, v + 4, layers[k]);
                    bgfx::setTexture(uint8_t(9 + k), u.at("s_layer" + std::to_string(k)), image(l.texture, ""), sharp);
                }
                bgfx::setTexture(8, u.at("s_weights"), d.grounds.at(i).weights);
                bgfx::setUniform(u.at("u_layer"), layers, 4);
                vec4("u_ground", float(t.cells), t.size, 0, 0);
            }
            bgfx::submit(color, o.terrain ? d.ground : d.lit);
            stats.draws++;
            stats.objects++;
            stats.triangles += vertices / 3;
        };
        if (o.terrain)
            for (auto& p : d.grounds.at(i).parts)
                submit(p.bounds, Data::part * Data::part * 6, [&] { bgfx::setVertexBuffer(0, p.buffer); });
        else if (auto& choice = d.choices[i]; choice.impostor) {
            stats.queued++;
            auto& m = o.material;
            if (outside(d.bounds.at(o.model), poses[i], cameraVP, caps->homogeneousDepth))
                stats.culled++;
            else
                far[{choice.impostor, m.metallic, m.occlusionStrength, m.emissive.r, m.emissive.g, m.emissive.b}].push_back(i);
        } else
            submit(d.bounds.at(o.model), d.vertices(o.model, choice.level), [&] { d.bind(o.model, choice.level); });
    }
    for (auto& [look, members] : far) {
        constexpr uint16_t stride = 20 * sizeof(float);
        auto count = bgfx::getAvailInstanceDataBuffer(uint32_t(members.size()), stride);
        stats.dropped += uint32_t(members.size()) - count;
        if (!count)
            continue;
        bgfx::InstanceDataBuffer instances;
        bgfx::allocInstanceDataBuffer(&instances, count, stride);
        auto* out = reinterpret_cast<float*>(instances.data);
        for (uint32_t k = 0; k < count; k++, out += 20) {
            auto& m = level.objects[members[k]].material;
            std::copy(poses[members[k]].m, poses[members[k]].m + 16, out);
            out[16] = m.color.r, out[17] = m.color.g, out[18] = m.color.b, out[19] = m.roughness;
        }
        auto& picked = *std::get<0>(look);
        auto& box = d.bounds.at(picked.model).center;
        bgfx::setVertexBuffer(0, d.quad);
        bgfx::setInstanceDataBuffer(&instances);
        vec4("u_impostor", box[0], box[1], box[2], d.shapes.at(picked.model).radius);
        vec4("u_atlas", pictures, used, caps->originBottomLeft ? 1.f : -1.f, used * picture / 2);
        vec4("u_eyeRough", cam.eye.x, cam.eye.y, cam.eye.z, 0);
        vec4("u_shadowInfo", caps->originBottomLeft ? 1.f : -1.f, caps->homogeneousDepth ? 1.f : 0.f, 0, 1.f / resolution);
        if (mode != Mode::Depth)
            lighting(level.objects[members[0]].material);
        bgfx::setTexture(0, u.at("s_base"), picked.maps[0]);
        bgfx::setTexture(2, u.at("s_normal"), picked.maps[1]);
        if (mode != Mode::Depth) {
            bgfx::setTexture(3, u.at("s_surface"), picked.maps[2]);
            bgfx::setTexture(5, u.at("s_emission"), picked.maps[3]);
        }
        bgfx::setState(mode == Mode::Depth ? BGFX_STATE_WRITE_Z | BGFX_STATE_DEPTH_TEST_LESS : lit);
        bgfx::submit(color, d.far.at(mode == Mode::Depth ? "depth" : "color"));
        stats.draws++;
        stats.objects += count;
        stats.impostors += count;
        stats.triangles += count * 2;
    }
    if (linear && mode != Mode::Depth && (d.view == View::Shaded || d.view == View::Clay)) {
        // The environment behind everything: drawn on the far plane where nothing else wrote depth.
        bgfx::setVertexBuffer(0, d.screen);
        bgfx::setTexture(0, u.at("s_env"), environment);
        bgfx::setState(BGFX_STATE_WRITE_RGB | BGFX_STATE_WRITE_A | BGFX_STATE_DEPTH_TEST_LEQUAL);
        bgfx::submit(color, d.sky);
    }
    return stats;
}
Stats Lighting::render(const Level& level, std::span<const Matrix> poses, const Camera& cam, uint16_t w,
                       uint16_t h, const PostSettings& settings, uint16_t first, uint16_t output, uint16_t x,
                       uint16_t y) {
    ENGINE_PROFILE("Render frame");
    if (!w || !h)
        throw std::invalid_argument("Invalid render size");
    settings.validate();
    auto post = settings;
    data->view = data->show;
    data->updateGrounds(level);
    // The plain views show stored values: no light, so no bloom, exposure or tone mapping.
    const bool raw = data->view != View::Shaded && data->view != View::Clay;
    if (raw)
        post.bloom = 0;
    if (data->view == View::Wireframe)
        post.ssao = false; // Its depth prepass would hide the edges.
    auto& d = *data;
    auto& u = d.uniform;
    const float fog[] = {post.fog, post.fogBase, 1 / post.fogHeight, post.fogSun};
    std::copy(fog, fog + 4, d.fog);
    FrameGraph g;
    using F = TextureFormat;
    auto out = g.import("Output");
    auto hdr = g.create("HDR color", {w, h, F::RGBA16F});
    auto depth = g.create("Depth", {w, h, F::D32F});
    Stats stats;
    uint32_t casters = 0;
    auto atlas = g.import("Sun shadow atlas");
    // Wireframe shows the real triangles, so it has no impostors. One is made in a frame, and used from the next.
    if (auto missing = d.choose(level, poses, cam, h, d.view != View::Wireframe)) {
        auto made = g.import("Impostor");
        g.pass("Make impostor", {}, {made}, [&, missing](const FrameGraph::Context& c) { d.bake(level.objects[*missing], c.view); });
        g.output(made);
    }
    g.pass("Sun cascades", {}, {atlas}, [&](const FrameGraph::Context& c) {
        casters = drawShadows(level, poses, cam, float(w) / h, c.view);
    }, 3);
    auto vec4 = [&](const char* key, float a, float b, float c, float f) {
        float values[] = {a, b, c, f};
        bgfx::setUniform(u.at(key), values);
    };
    constexpr uint32_t clamp = BGFX_SAMPLER_U_CLAMP | BGFX_SAMPLER_V_CLAMP;
    // Draws one screen triangle. Texel offsets are in units of the first input's size.
    auto screen = [&](const FrameGraph::Context& c, const char* name, const char* program, uint16_t ow, uint16_t oh,
                      std::vector<FrameGraph::Resource> inputs, TextureDesc source,
                      uint32_t sampler = BGFX_SAMPLER_U_CLAMP | BGFX_SAMPLER_V_CLAMP, bool final = false) {
        bgfx::setViewName(c.view, name);
        bgfx::setViewFrameBuffer(c.view, {c.framebuffer});
        bgfx::setViewRect(c.view, final ? x : 0, final ? y : 0, ow, oh); // Only the output is offset.
        bgfx::setViewClear(c.view, BGFX_CLEAR_NONE);
        vec4("u_texel", 1.f / source.width, 1.f / source.height, 0, 0);
        vec4("u_post", post.threshold, post.bloom, post.exposure, raw ? 1.f : 0.f);
        for (size_t i = 0; i < inputs.size(); i++)
            bgfx::setTexture(uint8_t(i), u.at(i ? "s_tex1" : "s_tex0"), {c.texture(inputs[i])}, sampler);
        bgfx::setVertexBuffer(0, d.screen);
        bgfx::setState(BGFX_STATE_WRITE_RGB | BGFX_STATE_WRITE_A);
        bgfx::submit(c.view, d.post.at(program));
    };
    Stats prepass; // Outlives the branch: passes run after compile().
    if (post.ssao) {
        g.pass("Depth prepass", {}, {depth}, [&](const FrameGraph::Context& c) {
            prepass = drawColor(level, poses, cam, w, h, c.view, true, true, c.framebuffer, Mode::Depth);
        });
        TextureDesc half{uint16_t(std::max(1, w / 2)), uint16_t(std::max(1, h / 2)), F::RGBA8};
        auto raw = g.create("AO", half), blurred = g.create("AO blurred", half);
        g.pass("SSAO", {depth}, {raw}, [&, half, depth](const FrameGraph::Context& c) {
            auto caps = bgfx::getCaps();
            Matrix proj;
            bx::mtxProj(proj.m, cam.fov, float(w) / h, cam.nearPlane, cam.farPlane, caps->homogeneousDepth);
            vec4("u_depthProj", 1 / proj.m[0], 1 / proj.m[5], proj.m[10], proj.m[14]);
            vec4("u_ssao", post.aoRadius, post.aoStrength, caps->homogeneousDepth ? 1.f : 0.f,
                 caps->originBottomLeft ? 1.f : -1.f);
            screen(c, "SSAO", "ssao", half.width, half.height, {depth}, {w, h},
                   clamp | BGFX_SAMPLER_MIN_POINT | BGFX_SAMPLER_MAG_POINT);
        });
        g.pass("AO blur", {raw}, {blurred}, [&, half, raw](const FrameGraph::Context& c) {
            screen(c, "AO blur", "blur", half.width, half.height, {raw}, half);
        });
        g.pass("Scene", {atlas, blurred, depth}, {hdr, depth}, [&, blurred](const FrameGraph::Context& c) {
            stats = drawColor(level, poses, cam, w, h, c.view, true, true, c.framebuffer, Mode::AfterDepth,
                              c.texture(blurred));
            stats.draws += prepass.draws;
        });
    } else
        g.pass("Scene", {atlas}, {hdr, depth}, [&](const FrameGraph::Context& c) {
            stats = drawColor(level, poses, cam, w, h, c.view, true, true, c.framebuffer);
        });
    std::vector<FrameGraph::Resource> tonemapInputs{hdr};
    if (post.bloom > 0) {
        std::vector<std::pair<FrameGraph::Resource, TextureDesc>> chain{{hdr, {w, h, F::RGBA16F}}};
        for (int level = 0; level < 5; level++) {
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
        tonemapInputs.push_back(up.first);
    }
    auto ldr = post.antialias ? g.create("Tone mapped", {w, h, F::RGBA8}) : out;
    g.pass("Tone mapping", tonemapInputs, {ldr}, [&, tonemapInputs](const FrameGraph::Context& c) {
        auto inputs = tonemapInputs;
        if (inputs.size() == 1)
            inputs.push_back(hdr); // Bloom is off: u_post.y is 0, so the second input adds nothing.
        screen(c, "Tone mapping", "tonemap", w, h, inputs, {w, h}, BGFX_SAMPLER_U_CLAMP | BGFX_SAMPLER_V_CLAMP,
               ldr == out);
    });
    if (post.antialias)
        g.pass("FXAA", {ldr}, {out}, [&](const FrameGraph::Context& c) {
            screen(c, "FXAA", "fxaa", w, h, {ldr}, {w, h}, BGFX_SAMPLER_U_CLAMP | BGFX_SAMPLER_V_CLAMP, true);
        });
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
        pass.execute({view, fb, [&](FrameGraph::Resource r) {
                          if (plan.slot.at(r) < 0)
                              throw std::logic_error(pass.name + " reads " + g.resources().at(r).name +
                                                     ", which has no texture");
                          return d.targets.at(plan.slot.at(r)).second.idx;
                      }});
        view = uint16_t(view + pass.views);
    }
    stats.draws += casters;
    stats.passes = uint32_t(plan.passes.size());
    stats.culledPasses = plan.culled;
    stats.targets = uint32_t(plan.slots.size());
    stats.views = plan.views;
    return stats;
}
} // namespace engine
