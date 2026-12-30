// glTF 2.0 and GLB import through cgltf 1.15 (bgfx/3rdparty/cgltf, MIT). FBX and BVH files come here as a GLB, see fbx.cpp and bvh.cpp.
#include "internal.hpp"
#include <engine/animation.hpp>
#include <engine/log.hpp>
#include <bx/math.h>
#define CGLTF_IMPLEMENTATION
#include <cgltf.h>
#include <algorithm>
#include <cstring>
#include <format>
#include <future>
#include <map>
#include <mutex>

namespace engine {
std::vector<Rig::Clip> readClips(const Rig& rig, const std::string& file); // In animation.cpp.
namespace {
struct Gltf {
    cgltf_data* data = nullptr;
    std::string file, made; // made: the GLB of an FBX or a BVH file. data points into it.
    std::vector<bool> moves;   // The nodes that a clip or a skin moves.
    std::vector<bool> follows; // The nodes whose mesh a Rig changes: with shapes, with a skin, held by a joint or moved by a clip.
    ~Gltf() { cgltf_free(data); }
};
using Shared = std::shared_ptr<const Gltf>;
std::mutex cacheLock;
std::map<std::string, std::shared_future<Shared>> cache;

// Also for the .bin files. cgltf gives the memory free.
cgltf_result readBytes(const cgltf_memory_options*, const cgltf_file_options*, const char* path, cgltf_size* size, void** data) {
    try {
        auto bytes = readFile(path);
        if (*size > bytes.size())
            return cgltf_result_data_too_short;
        *data = std::malloc(std::max<size_t>(bytes.size(), 1));
        if (!*data)
            return cgltf_result_out_of_memory;
        std::memcpy(*data, bytes.data(), bytes.size());
        if (!*size)
            *size = bytes.size();
        return cgltf_result_success;
    } catch (const std::exception&) {
        return cgltf_result_file_not_found;
    }
}
size_t shapesOf(const cgltf_node& node) { return node.mesh && node.mesh->primitives_count ? node.mesh->primitives[0].targets_count : 0; }
void markFollowers(Gltf& g) {
    auto& d = *g.data;
    auto& moves = g.moves;
    moves.resize(d.nodes_count);
    for (size_t s = 0; s < d.skins_count; s++)
        for (size_t j = 0; j < d.skins[s].joints_count; j++)
            moves[cgltf_node_index(&d, d.skins[s].joints[j])] = true;
    for (size_t a = 0; a < d.animations_count; a++)
        for (size_t c = 0; c < d.animations[a].channels_count; c++)
            if (auto& channel = d.animations[a].channels[c]; channel.target_node && channel.target_path != cgltf_animation_path_type_weights)
                moves[cgltf_node_index(&d, channel.target_node)] = true;
    g.follows.resize(d.nodes_count);
    for (size_t i = 0; i < d.nodes_count; i++) {
        auto& node = d.nodes[i];
        bool held = node.skin || shapesOf(node);
        for (auto* n = &node; n && !held; n = n->parent)
            held = moves[cgltf_node_index(&d, n)];
        g.follows[i] = node.mesh && held;
    }
}
Shared parse(const std::string& file) {
    auto g = std::make_shared<Gltf>();
    g->file = file;
    cgltf_options options{};
    options.file.read = readBytes;
    if (const auto type = extensionOf(file); type == ".fbx" || type == ".bvh")
        g->made = type == ".fbx" ? glbFromFbx(file) : glbFromBvh(file);
    if ((!g->made.empty() ? cgltf_parse(&options, g->made.data(), g->made.size(), &g->data) : cgltf_parse_file(&options, file.c_str(), &g->data)) != cgltf_result_success)
        throw std::runtime_error("glTF parse failed: " + file);
    if (cgltf_load_buffers(&options, g->data, file.c_str()) != cgltf_result_success)
        throw std::runtime_error("glTF buffers missing: " + file);
    if (cgltf_validate(g->data) != cgltf_result_success)
        throw std::runtime_error("glTF validation failed: " + file);
    markFollowers(*g);
    return g;
}
// Concurrent jobs for the same file share one parse. releaseImports() drops the cache.
Shared open(const std::string& file) {
    std::promise<Shared> promise;
    std::shared_future<Shared> future;
    bool owner = false;
    {
        std::lock_guard guard(cacheLock);
        auto [it, inserted] = cache.try_emplace(file);
        if (inserted) {
            it->second = promise.get_future().share();
            owner = true;
        }
        future = it->second;
    }
    if (owner) {
        try {
            promise.set_value(parse(file));
        } catch (...) {
            promise.set_exception(std::current_exception());
            std::lock_guard guard(cacheLock);
            cache.erase(file); // Allow a retry after the file is fixed.
        }
    }
    return future.get();
}
std::pair<std::string, std::string> split(const std::string& key) {
    auto hash = key.rfind('#');
    return {key.substr(0, hash), key.substr(hash + 1)};
}
std::string texture(const Gltf& g, const cgltf_texture_view& view) {
    if (!view.texture || !view.texture->image)
        return {};
    if (view.texcoord != 0 || view.has_transform)
        warn("assets", "{}: texture coordinate sets and texture transforms are ignored", g.file);
    auto image = view.texture->image;
    if (image->uri && std::string_view(image->uri).substr(0, 5) != "data:") {
        std::string uri = image->uri;
        cgltf_decode_uri(uri.data());
        uri.resize(std::strlen(uri.c_str()));
        return (std::filesystem::path(g.file).parent_path() / std::filesystem::u8path(uri)).string();
    }
    return g.file + "#image" + std::to_string(cgltf_image_index(g.data, image));
}
// Files from before 2022 can say how much a surface shines in a color, and not how much it is a metal.
bool isOldKind(const cgltf_material& m) { return m.has_pbr_specular_glossiness && !m.has_pbr_metallic_roughness; }
struct MetallicBaseColor {
    Vec3 color;
    float metallic;
};
constexpr float dielectric = .04f; // What all but metals reflect.
// From Oxylus, SpecularGlossiness.cpp, Apache-2.0, (c) 2026 Hatrickek. Changed: other types. See Docs/Borrowed-code.md.
float perceivedBrightness(Vec3 c) { return std::sqrt(dot({c.x * c.x, c.y * c.y, c.z * c.z}, {.299f, .587f, .114f})); }
float solveMetallic(float diffuse, float specular, float oneMinusSpecularStrength) { // For the mix that gives this diffuse and specular.
    if (specular < dielectric)
        return 0;
    const float a = dielectric, b = diffuse * oneMinusSpecularStrength / (1 - dielectric) + specular - 2 * dielectric, c = dielectric - specular;
    return std::clamp((-b + std::sqrt(std::max(b * b - 4 * a * c, 0.f))) / (2 * a), 0.f, 1.f);
}
MetallicBaseColor toMetallicBaseColor(Vec3 diffuse, Vec3 specular) {
    constexpr float epsilon = 1e-6f;
    const float strength = 1 - std::max({specular.x, specular.y, specular.z});
    const float metallic = solveMetallic(perceivedBrightness(diffuse), perceivedBrightness(specular), strength);
    const float byDiffuse = strength / (1 - dielectric) / std::max(1 - metallic, epsilon), byMetal = 1 / std::max(metallic, epsilon), less = dielectric * (1 - metallic);
    auto one = [&](float d, float s) { return std::max(std::lerp(d * byDiffuse, (s - less) * byMetal, metallic * metallic), 0.f); };
    return {{one(diffuse.x, specular.x), one(diffuse.y, specular.y), one(diffuse.z, specular.z)}, metallic};
}
// The two pictures of such a material as those that AQUA uses: its color, or how rough and how metallic it is. As a TGA file.
std::vector<uint8_t> converted(const Gltf& g, const cgltf_pbr_specular_glossiness& p, bool forColor) {
    auto diffuse = readImage(texture(g, p.diffuse_texture)), shine = readImage(texture(g, p.specular_glossiness_texture)); // White without a picture.
    const int width = std::max(diffuse.width, shine.width), height = std::max(diffuse.height, shine.height);
    if (std::max(width, height) > 65535)
        throw std::runtime_error("Image too large: " + g.file);
    std::array<float, 256> linear;
    for (int i = 0; i < 256; i++)
        linear[size_t(i)] = i <= 10 ? float(i) / 255 / 12.92f : std::pow((float(i) / 255 + .055f) / 1.055f, 2.4f);
    std::vector<uint8_t> out{0, 0, 2, 0, 0, 0, 0, 0, 0, 0, 0, 0, uint8_t(width), uint8_t(width >> 8), uint8_t(height), uint8_t(height >> 8), 32, 0x28};
    const size_t start = out.size();
    out.resize(start + size_t(width) * size_t(height) * 4);
    auto byte = [](float v) { return uint8_t(std::clamp(v, 0.f, 1.f) * 255 + .5f); };
    auto bright = [&](float v) { return byte(v <= .0031308f ? v * 12.92f : 1.055f * std::pow(v, 1 / 2.4f) - .055f); };
    eachAtOnce(size_t(height), [&](size_t y) {
        auto at = [&](const Image& image, size_t x) { return &image.pixels[(y * size_t(image.height) / size_t(height) * size_t(image.width) + x * size_t(image.width) / size_t(width)) * 4]; };
        auto color = [&](const uint8_t* c, const float* by) { return Vec3{linear[c[0]] * by[0], linear[c[1]] * by[1], linear[c[2]] * by[2]}; };
        for (size_t x = 0; x < size_t(width); x++) {
            const auto *d = at(diffuse, x), *s = at(shine, x);
            const auto made = toMetallicBaseColor(color(d, p.diffuse_factor), color(s, p.specular_factor));
            auto* to = &out[start + (y * size_t(width) + x) * 4]; // Blue comes first.
            if (forColor)
                to[0] = bright(made.color.z), to[1] = bright(made.color.y), to[2] = bright(made.color.x), to[3] = d[3];
            else
                to[0] = byte(made.metallic), to[1] = byte(1 - float(s[3]) / 255 * p.glossiness_factor), to[2] = 255, to[3] = 255;
        }
    });
    return out;
}
Color color(const float* c) { return {std::clamp(c[0], 0.f, 1.f), std::clamp(c[1], 0.f, 1.f), std::clamp(c[2], 0.f, 1.f)}; }
Material material(const Gltf& g, const cgltf_material* m) {
    Material out;
    if (!m)
        return out;
    if (m->has_pbr_metallic_roughness) {
        auto& p = m->pbr_metallic_roughness;
        out.color = color(p.base_color_factor);
        out.metallic = std::clamp(p.metallic_factor, 0.f, 1.f);
        out.roughness = std::clamp(p.roughness_factor, 0.f, 1.f);
        out.texture = texture(g, p.base_color_texture);
        out.surface = texture(g, p.metallic_roughness_texture);
        if (m->alpha_mode == cgltf_alpha_mode_mask)
            out.cutout = std::clamp(m->alpha_cutoff / std::max(p.base_color_factor[3], .001f), 0.f, 1.f);
    } else if (isOldKind(*m)) {
        auto& p = m->pbr_specular_glossiness;
        const Vec3 specular{p.specular_factor[0], p.specular_factor[1], p.specular_factor[2]};
        const bool shine = !texture(g, p.specular_glossiness_texture).empty();
        out.texture = texture(g, p.diffuse_texture);
        if (shine || (!out.texture.empty() && perceivedBrightness(specular) >= dielectric)) { // Each point is another mix.
            const auto id = std::to_string(cgltf_material_index(g.data, m));
            out.texture = g.file + "#imagecolor" + id, out.surface = g.file + "#imagesurface" + id;
            out.color = Color(1, 1, 1), out.metallic = out.roughness = 1;
        } else {
            const auto made = toMetallicBaseColor({p.diffuse_factor[0], p.diffuse_factor[1], p.diffuse_factor[2]}, specular);
            out.color = color(&made.color.x), out.metallic = made.metallic;
            out.roughness = std::clamp(1 - p.glossiness_factor, 0.f, 1.f);
        }
        if (m->alpha_mode == cgltf_alpha_mode_mask)
            out.cutout = std::clamp(m->alpha_cutoff / std::max(p.diffuse_factor[3], .001f), 0.f, 1.f);
    } else if (m->alpha_mode == cgltf_alpha_mode_mask) {
        out.cutout = std::clamp(m->alpha_cutoff, 0.f, 1.f);
    }
    auto part = [](float v) { return std::clamp(v, 0.f, 1.f); };
    if (m->has_clearcoat)
        out.coat = part(m->clearcoat.clearcoat_factor);
    if (m->has_sheen)
        out.sheen = part(std::max({m->sheen.sheen_color_factor[0], m->sheen.sheen_color_factor[1], m->sheen.sheen_color_factor[2]}));
    if (m->has_anisotropy)
        out.grain = part(m->anisotropy.anisotropy_strength) * std::cos(2 * m->anisotropy.anisotropy_rotation); // Along or across. Between them, less of it.
    if (m->has_iridescence)
        out.film = part(m->iridescence.iridescence_factor);
    if (m->has_specular)
        out.specular = std::clamp(m->specular.specular_factor * std::max({m->specular.specular_color_factor[0], m->specular.specular_color_factor[1], m->specular.specular_color_factor[2]}), 0.f, 2.f);
    out.normal = texture(g, m->normal_texture);
    out.normalScale = m->normal_texture.texture ? m->normal_texture.scale : 1.f;
    out.occlusion = texture(g, m->occlusion_texture);
    out.occlusionStrength = m->occlusion_texture.texture ? std::clamp(m->occlusion_texture.scale, 0.f, 1.f) : 1.f;
    out.emission = texture(g, m->emissive_texture);
    float strength = m->has_emissive_strength ? m->emissive_strength.emissive_strength : 1.f;
    out.emissive = {std::max(m->emissive_factor[0] * strength, 0.f), std::max(m->emissive_factor[1] * strength, 0.f),
                    std::max(m->emissive_factor[2] * strength, 0.f)};
    return out;
}
Matrix mirrored(Matrix m) { // Mirror Z: S * M * S with S = diag(1, 1, -1).
    for (int i : {2, 6, 8, 9, 11, 14})
        m.m[i] = -m.m[i];
    return m;
}
std::vector<LitVertex> geometry(const cgltf_primitive& prim, const std::string& key, RigSkin* skin = nullptr) {
    if (prim.type != cgltf_primitive_type_triangles)
        throw std::runtime_error("Only triangle primitives are supported: " + key);
    const cgltf_accessor *pos = nullptr, *nrm = nullptr, *uv = nullptr, *tan = nullptr, *paint = nullptr, *joints[2]{}, *weights[2]{}; // Two sets are eight bones.
    for (size_t i = 0; i < prim.attributes_count; i++) {
        auto& a = prim.attributes[i];
        if (a.type == cgltf_attribute_type_position)
            pos = a.data;
        else if (a.type == cgltf_attribute_type_normal)
            nrm = a.data;
        else if (a.type == cgltf_attribute_type_texcoord && a.index == 0)
            uv = a.data;
        else if (a.type == cgltf_attribute_type_tangent)
            tan = a.data;
        else if (a.type == cgltf_attribute_type_color && a.index == 0)
            paint = a.data;
        else if (a.type == cgltf_attribute_type_joints && a.index >= 0 && a.index < 2)
            joints[a.index] = a.data;
        else if (a.type == cgltf_attribute_type_weights && a.index >= 0 && a.index < 2)
            weights[a.index] = a.data;
    }
    if (!pos)
        throw std::runtime_error("glTF primitive has no positions: " + key);
    size_t count = prim.indices ? prim.indices->count : pos->count;
    if (count % 3 || count > 12000000)
        throw std::runtime_error("Invalid glTF index count: " + key);
    std::vector<LitVertex> out(count);
    if (skin)
        skin->joints.resize(count), skin->weights.resize(count, {1, 0, 0, 0});
    for (size_t i = 0; i < count; i++) {
        size_t index = prim.indices ? cgltf_accessor_read_index(prim.indices, i) : i;
        if (index >= pos->count)
            throw std::runtime_error("glTF index out of range: " + key);
        auto& v = out[i];
        cgltf_accessor_read_float(pos, index, &v.pos.x, 3);
        if (nrm)
            cgltf_accessor_read_float(nrm, index, &v.normal.x, 3);
        if (uv) {
            float t[2]{};
            cgltf_accessor_read_float(uv, index, t, 2);
            v.u = t[0];
            v.v = t[1];
        }
        if (tan)
            cgltf_accessor_read_float(tan, index, v.tangent, 4);
        if (paint) { // Linear. Kept as the bytes of a color picture, so that dark greens have enough steps.
            float c[4]{1, 1, 1, 1};
            cgltf_accessor_read_float(paint, index, c, cgltf_num_components(paint->type));
            for (size_t k = 0; k < 4; k++)
                v.color[k] = uint8_t(std::pow(std::isfinite(c[k]) ? std::clamp(c[k], 0.f, 1.f) : 1.f, k < 3 ? 1 / 2.2f : 1.f) * 255 + .5f);
        }
        // glTF is right-handed. The engine uses bx's left-handed space, so mirror Z.
        v.pos.z = -v.pos.z;
        v.normal.z = -v.normal.z;
        v.tangent[2] = -v.tangent[2];
        v.tangent[3] = -v.tangent[3];
        if (skin && joints[0] && weights[0]) {
            cgltf_uint j[8]{};
            float all[8]{};
            const bool eight = joints[1] && weights[1];
            for (int set = 0; set < 1 + eight; set++)
                cgltf_accessor_read_uint(joints[set], index, j + 4 * set, 4), cgltf_accessor_read_float(weights[set], index, all + 4 * set, 4);
            for (int k = 0; eight && k < 4; k++) { // The four that move it the most. The picture has room for four.
                const auto most = std::max_element(all + k, all + 8) - all;
                std::swap(all[k], all[most]), std::swap(j[k], j[most]);
            }
            auto& w = skin->weights[i];
            std::copy(all, all + 4, w.begin());
            float sum = w[0] + w[1] + w[2] + w[3];
            for (int k = 0; k < 4; k++) {
                if (w[k] != 0 && j[k] >= skin->nodes.size())
                    throw std::runtime_error("glTF joint out of range: " + key);
                skin->joints[i][k] = w[k] != 0 ? uint16_t(j[k]) : uint16_t(0);
                w[k] = sum > 1e-6f ? w[k] / sum : k == 0;
            }
        }
    }
    for (size_t t = 0; skin && t < prim.targets_count; t++) {
        auto& target = prim.targets[t];
        std::vector<float> moves[2]; // Of the position and the normal. unpack also reads sparse data, which Blender writes.
        for (size_t a = 0; a < target.attributes_count; a++) {
            auto& from = target.attributes[a];
            if (from.type != cgltf_attribute_type_position && from.type != cgltf_attribute_type_normal)
                continue;
            auto& to = moves[from.type == cgltf_attribute_type_normal];
            to.resize(pos->count * 3);
            if (from.data->type != cgltf_type_vec3 || cgltf_accessor_unpack_floats(from.data, to.data(), to.size()) != to.size())
                throw std::runtime_error("Invalid glTF morph target: " + key);
        }
        auto& shape = skin->shapes.emplace_back();
        for (size_t i = 0; i < count; i++) {
            size_t from = i % 3 == 0 ? i : i % 3 == 1 ? i + 1 : i - 1; // The winding is reversed below.
            size_t index = prim.indices ? cgltf_accessor_read_index(prim.indices, from) : from;
            auto read = [&](const std::vector<float>& v) { return v.empty() ? Vec3{} : Vec3{v[index * 3], v[index * 3 + 1], -v[index * 3 + 2]}; };
            RigSkin::Move m{uint32_t(i), read(moves[0]), read(moves[1])};
            if (dot(m.pos, m.pos) + dot(m.normal, m.normal) > 0)
                shape.push_back(m);
        }
    }
    for (size_t i = 0; i + 2 < count; i += 3) { // Mirroring reverses the winding.
        std::swap(out[i + 1], out[i + 2]);
        if (skin)
            std::swap(skin->joints[i + 1], skin->joints[i + 2]), std::swap(skin->weights[i + 1], skin->weights[i + 2]);
    }
    return out;
}
} // namespace

bool gltfSays(const std::string& key, const std::string& what) {
    const auto [file, part] = split(key);
    unsigned n = 0, p = 0;
    if (std::sscanf(part.c_str(), "mesh%u.%u", &n, &p) != 2)
        return false;
    const auto g = open(file);
    if (n >= g->data->meshes_count || !g->data->meshes[n].extras.data)
        return false;
    std::string said = g->data->meshes[n].extras.data;
    std::erase_if(said, [](char c) { return c == ' ' || c == '\n' || c == '\t' || c == '\r'; });
    return said.find("\"aqua_vegetation\":\"" + what + "\"") != std::string::npos;
}
static RigSkin makeSkin(const std::string& key) {
    auto [file, part] = split(key);
    unsigned n = 0, p = 0;
    if (std::sscanf(part.c_str(), "pose%u.%u", &n, &p) != 2)
        throw std::runtime_error("Invalid glTF pose reference: " + key);
    auto g = open(file);
    auto& d = *g->data;
    if (n >= d.nodes_count || !d.nodes[n].mesh || p >= d.nodes[n].mesh->primitives_count)
        throw std::runtime_error("glTF pose reference out of range: " + key);
    RigSkin out;
    out.node = n;
    if (auto* skin = d.nodes[n].skin)
        for (size_t j = 0; j < skin->joints_count; j++) {
            out.nodes.push_back(cgltf_node_index(&d, skin->joints[j]));
            auto& bind = out.binds.emplace_back();
            if (skin->inverse_bind_matrices)
                cgltf_accessor_read_float(skin->inverse_bind_matrices, j, bind.m, 16);
        }
    else
        out.nodes = {n}, out.binds.resize(1);
    out.vertices = geometry(d.nodes[n].mesh->primitives[p], key, &out);
    auto& v = out.vertices;
    for (size_t i = 0; i + 2 < v.size(); i += 3)
        for (int k = 0; k < 3; k++)
            if (length(v[i + k].normal) < 1e-6f)
                v[i + k].normal = unit(cross(v[i + 1].pos - v[i].pos, v[i + 2].pos - v[i].pos), {0, 1, 0});
    computeTangents(v);
    return out;
}
static void skinBytes(auto& f, auto& s) { // Both ways: f is ToBytes or FromBytes.
    f(s.vertices), f(s.joints), f(s.weights), f(s.nodes), f(s.binds), f(s.shapes), f(s.node);
}
RigSkin RigSkin::load(const std::string& key) {
    RigSkin out;
    const auto bytes = kept("skin", key, [&](auto& from) {
        ToBytes to;
        skinBytes(to, out = makeSkin(key)), buffersOf(key, from);
        return std::move(to.bytes);
    });
    if (out.vertices.empty()) {
        FromBytes f{bytes};
        skinBytes(f, out);
    }
    return out;
}
static void rigBytes(auto& f, auto& r) {
    f.list(r.rest, [&](auto& n) { f(n.move), f(n.turn), f(n.scale), f(n.shapes); });
    f(r.names), f(r.parents), f(r.order), f(r.shapes);
    f.list(r.clips, [&](auto& c) {
        f(c.name), f(c.length), f(c.byHand);
        f.list(c.tracks, [&](auto& t) { f(t.node), f(t.part), f(t.step), f(t.cubic), f(t.times), f(t.values), f(t.shape); });
    });
}
static std::shared_ptr<const Rig> makeRig(const std::string& file);
std::shared_ptr<const Rig> Rig::load(const std::string& path) {
    const auto file = path.substr(0, fileEnd(path));
    std::shared_ptr<const Rig> made;
    const auto bytes = kept("rig", file, [&](auto& from) {
        ToBytes to;
        rigBytes(to, *(made = makeRig(file))), buffersOf(file, from), from.push_back(borrowedFile(file));
        return std::move(to.bytes);
    });
    if (made)
        return made;
    auto out = std::make_shared<Rig>();
    FromBytes f{bytes};
    rigBytes(f, *out);
    return out;
}
static std::shared_ptr<const Rig> makeRig(const std::string& path) {
    using Part = Rig::Part;
    using Track = Rig::Track;
    auto g = open(path);
    auto& d = *g->data;
    auto out = std::make_shared<Rig>();
    for (size_t i = 0; i < d.nodes_count; i++) {
        auto& n = d.nodes[i];
        auto& node = out->rest.emplace_back();
        out->names.push_back(n.name ? n.name : "");
        out->parents.push_back(n.parent ? int(cgltf_node_index(&d, n.parent)) : -1);
        if (n.has_matrix) { // Joints with a clip have no matrix.
            Matrix local;
            std::copy_n(n.matrix, 16, local.m);
            auto t = decompose(local);
            auto turn = Transform{{}, t.rotation}.matrix();
            Vec3 z{turn.m[8], turn.m[9], turn.m[10]};
            auto q = Quat::between({0, 0, 1}, unit(z));
            Vec3 x{turn.m[0], turn.m[1], turn.m[2]}, from = q.rotate({1, 0, 0});
            float angle = std::atan2(dot(cross(from, x), z), dot(from, x));
            node = {t.position, unit(Quat::axis(unit(z), angle) * q), t.scale};
        } else {
            if (n.has_translation)
                node.move = {n.translation[0], n.translation[1], n.translation[2]};
            if (n.has_rotation)
                node.turn = unit(Quat{n.rotation[0], n.rotation[1], n.rotation[2], n.rotation[3]});
            if (n.has_scale)
                node.scale = {n.scale[0], n.scale[1], n.scale[2]};
        }
        auto& names = out->shapes.emplace_back();
        for (size_t s = 0; s < shapesOf(n); s++) {
            auto& m = *n.mesh;
            names.push_back(s < m.target_names_count && m.target_names[s] ? m.target_names[s] : "shape" + std::to_string(s));
            node.shapes.push_back(s < n.weights_count ? n.weights[s] : s < m.weights_count ? m.weights[s] : 0);
        }
    }
    std::vector<std::vector<size_t>> children(d.nodes_count);
    for (size_t i = 0; i < d.nodes_count; i++)
        if (int parent = out->parents[i]; parent < 0)
            out->order.push_back(i);
        else
            children[parent].push_back(i);
    for (size_t k = 0; k < out->order.size(); k++)
        for (auto child : std::vector(children[out->order[k]]))
            out->order.push_back(child);
    for (size_t a = 0; a < d.animations_count; a++) {
        auto& from = d.animations[a];
        auto& clip = out->clips.emplace_back();
        clip.name = from.name && *from.name ? from.name : "clip" + std::to_string(a);
        std::replace_if(clip.name.begin(), clip.name.end(), [](unsigned char c) { return std::isspace(c); }, '_');
        for (size_t c = 0; c < from.channels_count; c++) {
            auto& channel = from.channels[c];
            auto path = channel.target_path;
            const size_t shapes = channel.target_node && path == cgltf_animation_path_type_weights ? shapesOf(*channel.target_node) : 0;
            if (!channel.target_node || (!shapes && path != cgltf_animation_path_type_translation && path != cgltf_animation_path_type_rotation && path != cgltf_animation_path_type_scale)) {
                warn("assets", "{}: clip {} changes something other than its bones and shapes, which is not supported", g->file, clip.name);
                continue;
            }
            auto& s = *channel.sampler;
            if (shapes) { // The file has all of them in each key. A track has one.
                const bool cubic = s.interpolation == cgltf_interpolation_type_cubic_spline;
                std::vector<float> times(s.input->count);
                for (size_t k = 0; k < times.size(); k++)
                    cgltf_accessor_read_float(s.input, k, &times[k], 1);
                const size_t values = times.size() * (cubic ? 3 : 1);
                if (times.empty() || s.output->count != values * shapes || !std::is_sorted(times.begin(), times.end()))
                    throw std::runtime_error("Invalid keys in clip " + clip.name + ": " + g->file);
                clip.length = std::max(clip.length, times.back());
                for (size_t shape = 0; shape < shapes; shape++) {
                    auto& t = clip.tracks.emplace_back(Track{cgltf_node_index(&d, channel.target_node), Part::Shape, s.interpolation == cgltf_interpolation_type_step, cubic, times, std::vector<Quat>(values), shape});
                    for (size_t k = 0; k < values; k++)
                        cgltf_accessor_read_float(s.output, k * shapes + shape, &t.values[k].x, 1);
                }
                continue;
            }
            Track t{cgltf_node_index(&d, channel.target_node),
                    path == cgltf_animation_path_type_translation ? Part::Move : path == cgltf_animation_path_type_rotation ? Part::Turn : Part::Scale,
                    s.interpolation == cgltf_interpolation_type_step, s.interpolation == cgltf_interpolation_type_cubic_spline, {}, {}};
            t.times.resize(s.input->count), t.values.resize(s.output->count);
            for (size_t k = 0; k < t.times.size(); k++)
                cgltf_accessor_read_float(s.input, k, &t.times[k], 1);
            for (size_t k = 0; k < t.values.size(); k++)
                cgltf_accessor_read_float(s.output, k, &t.values[k].x, t.part == Part::Turn ? 4 : 3);
            if (t.times.empty() || t.values.size() != t.times.size() * (t.cubic ? 3 : 1) || !std::is_sorted(t.times.begin(), t.times.end()))
                throw std::runtime_error("Invalid keys in clip " + clip.name + ": " + g->file);
            clip.length = std::max(clip.length, t.times.back());
            clip.tracks.push_back(std::move(t));
        }
    }
    if (const auto more = Rig::borrowedFile(path); fileSize(more))
        for (auto& clip : readClips(*out, more))
            out->clips.push_back(std::move(clip));
    return out;
}
void releaseImports() {
    std::lock_guard guard(cacheLock);
    cache.clear();
}

std::vector<LitVertex> readGltfPrimitive(const std::string& key) {
    if (isRigModel(key)) {
        std::vector<LitVertex> out;
        auto skin = RigSkin::load(key);
        auto rig = Rig::load(key);
        deform(skin, rig->solve(), out, rig->rest[skin.node].shapes);
        return out;
    }
    auto [file, part] = split(key);
    unsigned m = 0, p = 0;
    if (std::sscanf(part.c_str(), "mesh%u.%u", &m, &p) != 2)
        throw std::runtime_error("Invalid glTF mesh reference: " + key);
    auto g = open(file);
    if (m >= g->data->meshes_count || p >= g->data->meshes[m].primitives_count)
        throw std::runtime_error("glTF mesh reference out of range: " + key);
    return geometry(g->data->meshes[m].primitives[p], key);
}

std::vector<std::string> gltfBuffers(const std::string& path) {
    auto g = open(path);
    std::vector<std::string> files;
    auto add = [&](const char* uri) {
        if (!uri || std::string_view(uri).substr(0, 5) == "data:")
            return;
        std::string name = uri;
        cgltf_decode_uri(name.data());
        name.resize(std::strlen(name.c_str()));
        files.push_back(std::move(name));
    };
    for (size_t i = 0; i < g->data->buffers_count; i++)
        add(g->data->buffers[i].uri);
    for (size_t i = 0; i < g->data->materials_count; i++) // Pictures that are made from these.
        if (auto& m = g->data->materials[i]; isOldKind(m))
            for (auto* t : {m.pbr_specular_glossiness.diffuse_texture.texture, m.pbr_specular_glossiness.specular_glossiness_texture.texture})
                if (t && t->image)
                    add(t->image->uri);
    return files;
}
std::vector<std::string> gltfImageNames(const std::string& path) {
    std::vector<std::string> names;
    FromBytes{kept("images", path, [&](auto&) {
        auto g = open(path);
        ToBytes to;
        to(uint64_t(g->data->images_count));
        for (size_t i = 0; i < g->data->images_count; i++)
            to(std::string(g->data->images[i].name ? g->data->images[i].name : ""));
        return std::move(to.bytes);
    })}(names);
    return names;
}
std::vector<uint8_t> readGltfImage(const std::string& key) {
    auto [file, part] = split(key);
    unsigned i = 0;
    if (const bool forColor = std::sscanf(part.c_str(), "imagecolor%u", &i) == 1; forColor || std::sscanf(part.c_str(), "imagesurface%u", &i) == 1) {
        auto g = open(file);
        if (i >= g->data->materials_count || !isOldKind(g->data->materials[i]))
            throw std::runtime_error("glTF material reference out of range: " + key);
        return converted(*g, g->data->materials[i].pbr_specular_glossiness, forColor);
    }
    if (std::sscanf(part.c_str(), "image%u", &i) != 1)
        throw std::runtime_error("Invalid glTF image reference: " + key);
    auto g = open(file);
    if (i >= g->data->images_count)
        throw std::runtime_error("glTF image reference out of range: " + key);
    auto& image = g->data->images[i];
    if (image.buffer_view) {
        auto bytes = cgltf_buffer_view_data(image.buffer_view);
        if (!bytes)
            throw std::runtime_error("glTF image data missing: " + key);
        return {bytes, bytes + image.buffer_view->size};
    }
    std::string_view uri = image.uri ? image.uri : "";
    auto comma = uri.find(";base64,");
    if (uri.substr(0, 5) != "data:" || comma == uri.npos)
        throw std::runtime_error("Unsupported glTF image source: " + key);
    auto text = uri.substr(comma + 8);
    size_t size = text.size() / 4 * 3;
    for (size_t n = text.size(); n && text[n - 1] == '='; n--)
        size--;
    void* decoded = nullptr;
    cgltf_options options{};
    if (cgltf_load_buffer_base64(&options, size, text.data(), &decoded) != cgltf_result_success)
        throw std::runtime_error("glTF image decode failed: " + key);
    std::vector<uint8_t> out(static_cast<uint8_t*>(decoded), static_cast<uint8_t*>(decoded) + size);
    std::free(decoded);
    return out;
}

// The Lamp component of a light. It shines along -Z, which is +Z after the mirror, as the component does.
Component lamp(const cgltf_data& d, const cgltf_light& from) {
    // glTF counts light as people see it: 683 lumens for each watt. Blender writes that, and other programs mostly write
    // numbers for a picture without exposure, as the engine uses.
    const float scale = d.asset.generator && std::string(d.asset.generator).find("Blender") != std::string::npos ? 1 / 683.f : 1.f;
    auto part = [](float v) { return std::clamp(v, 0.f, 1.f); };
    Component c{"Lamp", {{"red", part(from.color[0])}, {"green", part(from.color[1])}, {"blue", part(from.color[2])},
                         {"intensity", std::clamp(from.intensity * scale, 0.f, 100000.f)}, {"range", std::clamp(from.range, 0.f, 100000.f)}}};
    if (from.type == cgltf_light_type_spot) {
        const float outer = std::max(from.spot_outer_cone_angle, .01f);
        c.values["kind"] = 1, c.values["angle"] = std::clamp(outer * 360 / pi, 1.f, 178.f), c.values["soft"] = part(1 - from.spot_inner_cone_angle / outer);
    } else if (from.type == cgltf_light_type_directional)
        c.values["kind"] = 2;
    return c;
}
std::vector<Object> importGltf(const std::string& file) {
    auto g = open(file);
    auto& d = *g->data;
    const bool rig = d.skins_count || std::find(g->follows.begin(), g->follows.end(), true) != g->follows.end();
    auto follows = [&](const cgltf_node* node) { return bool(g->follows[cgltf_node_index(&d, node)]); };
    std::vector<Object> out;
    int top = -1;
    if (rig) { // A character: one object to move and animate, with its parts below it.
        Object o;
        o.name = std::filesystem::path(file).stem().string();
        o.model.clear();
        o.parent = -1;
        if (d.animations_count)
            o.components.push_back({"Animate", {}});
        out.push_back(o);
        o.name = "Model";
        o.components.clear();
        o.parent = 0;
        o.transform.rotation.y = pi; // glTF faces +Z, which is -Z after the mirror. The engine's forward is +Z.
        out.push_back(o);
        top = 1;
    }
    auto still = [&](auto& self, const cgltf_node* node) -> bool { // Something in it is an ordinary object.
        if (node->mesh ? !follows(node) : !rig || node->camera || node->light)
            return true;
        for (size_t c = 0; c < node->children_count; c++)
            if (self(self, node->children[c]))
                return true;
        return false;
    };
    auto visit = [&](auto& self, const cgltf_node* node, int parent) -> void {
        std::string name = node->name && *node->name ? node->name : "Node " + std::to_string(cgltf_node_index(&d, node));
        name.resize(cgltf_decode_string(name.data())); // The file has \" for a quote.
        auto mesh = node->mesh;
        bool bones = follows(node);
        auto model = bones ? std::format("{}#pose{}", file, cgltf_node_index(&d, node)) : std::format("{}#mesh{}", file, mesh ? cgltf_mesh_index(&d, mesh) : 0);
        int self_index = parent;
        if (!bones && still(still, node)) {
            Object o;
            o.name = name;
            o.model.clear();
            o.parent = parent;
            Matrix local;
            cgltf_node_transform_local(node, local.m);
            o.transform = decompose(mirrored(local));
            if (mesh && mesh->primitives_count == 1 && mesh->primitives[0].type == cgltf_primitive_type_triangles) {
                o.model = model + ".0";
                o.material = material(*g, mesh->primitives[0].material);
            }
            if (node->camera) // Without `on`: the file's cameras do not take the view by themselves.
                o.components.push_back({"Camera", {{"on", 0}}});
            if (node->camera && node->camera->type == cgltf_camera_type_perspective)
                o.components.back().values["angle"] = std::clamp(bx::toDeg(node->camera->data.perspective.yfov), 5.f, 150.f);
            if (node->light)
                o.components.push_back(lamp(d, *node->light));
            if (rig && (node->camera || node->light)) // A lamp on a helmet goes along.
                for (auto *n = node, *named = node; n; n = n->parent) {
                    if (!named->name || !*named->name)
                        named = n;
                    if (g->moves[cgltf_node_index(&d, n)]) {
                        if (named->name && *named->name)
                            o.components.push_back({"BoneFollow", {}, "", named->name});
                        break;
                    }
                }
            self_index = int(out.size());
            out.push_back(o);
        }
        if (mesh && (bones || mesh->primitives_count > 1))
            for (size_t p = 0; p < mesh->primitives_count; p++) {
                if (mesh->primitives[p].type != cgltf_primitive_type_triangles) {
                    warn("assets", "{}: skipped a non-triangle primitive", file);
                    continue;
                }
                Object part;
                part.name = mesh->primitives_count > 1 ? std::format("{} part {}", name, p) : name;
                part.model = std::format("{}.{}", model, p);
                part.material = material(*g, mesh->primitives[p].material);
                part.parent = bones ? top : self_index; // Bones place it in the scene, not the nodes above it.
                out.push_back(part);
            }
        for (size_t c = 0; c < node->children_count; c++)
            self(self, node->children[c], self_index);
    };
    auto scene = d.scene ? d.scene : d.scenes_count ? &d.scenes[0] : nullptr;
    if (scene)
        for (size_t i = 0; i < scene->nodes_count; i++)
            visit(visit, scene->nodes[i], top);
    else
        for (size_t i = 0; i < d.nodes_count; i++)
            if (!d.nodes[i].parent)
                visit(visit, &d.nodes[i], top);
    if (out.empty())
        throw std::runtime_error("The file has no objects: " + file);
    info("assets", "Imported {} objects from {}", out.size(), file);
    return out;
}
} // namespace engine
