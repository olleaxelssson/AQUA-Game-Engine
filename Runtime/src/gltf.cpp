// glTF 2.0 and GLB import through cgltf 1.15 (bgfx/3rdparty/cgltf, MIT).
#include "internal.hpp"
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
namespace {
struct Gltf {
    cgltf_data* data = nullptr;
    std::string file;
    ~Gltf() { cgltf_free(data); }
};
using Shared = std::shared_ptr<const Gltf>;
std::mutex cacheLock;
std::map<std::string, std::shared_future<Shared>> cache;

Shared parse(const std::string& file) {
    auto g = std::make_shared<Gltf>();
    g->file = file;
    cgltf_options options{};
    if (cgltf_parse_file(&options, file.c_str(), &g->data) != cgltf_result_success)
        throw std::runtime_error("glTF parse failed: " + file);
    if (cgltf_load_buffers(&options, g->data, file.c_str()) != cgltf_result_success)
        throw std::runtime_error("glTF buffers missing: " + file);
    if (cgltf_validate(g->data) != cgltf_result_success)
        throw std::runtime_error("glTF validation failed: " + file);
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
    }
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
} // namespace

void releaseImports() {
    std::lock_guard guard(cacheLock);
    cache.clear();
}

std::vector<LitVertex> readGltfPrimitive(const std::string& key) {
    auto [file, part] = split(key);
    unsigned m = 0, p = 0;
    if (std::sscanf(part.c_str(), "mesh%u.%u", &m, &p) != 2)
        throw std::runtime_error("Invalid glTF mesh reference: " + key);
    auto g = open(file);
    if (m >= g->data->meshes_count || p >= g->data->meshes[m].primitives_count)
        throw std::runtime_error("glTF mesh reference out of range: " + key);
    auto& prim = g->data->meshes[m].primitives[p];
    if (prim.type != cgltf_primitive_type_triangles)
        throw std::runtime_error("Only triangle primitives are supported: " + key);
    const cgltf_accessor *pos = nullptr, *nrm = nullptr, *uv = nullptr, *tan = nullptr;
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
    }
    if (!pos)
        throw std::runtime_error("glTF primitive has no positions: " + key);
    size_t count = prim.indices ? prim.indices->count : pos->count;
    if (count % 3 || count > 12000000)
        throw std::runtime_error("Invalid glTF index count: " + key);
    std::vector<LitVertex> out(count);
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
        // glTF is right-handed. The engine uses bx's left-handed space, so mirror Z.
        v.pos.z = -v.pos.z;
        v.normal.z = -v.normal.z;
        v.tangent[2] = -v.tangent[2];
        v.tangent[3] = -v.tangent[3];
    }
    for (size_t i = 0; i + 2 < count; i += 3) // Mirroring reverses the winding.
        std::swap(out[i + 1], out[i + 2]);
    return out;
}

std::vector<std::string> gltfBuffers(const std::string& path) {
    auto g = open(path);
    std::vector<std::string> files;
    for (size_t i = 0; i < g->data->buffers_count; i++)
        if (auto* uri = g->data->buffers[i].uri; uri && std::string_view(uri).substr(0, 5) != "data:") {
            std::string name = uri;
            cgltf_decode_uri(name.data());
            name.resize(std::strlen(name.c_str()));
            files.push_back(std::move(name));
        }
    return files;
}
std::vector<uint8_t> readGltfImage(const std::string& key) {
    auto [file, part] = split(key);
    unsigned i = 0;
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

std::vector<Object> importGltf(const std::string& file) {
    auto g = open(file);
    auto& d = *g->data;
    if (d.skins_count || d.animations_count || d.cameras_count || d.lights_count)
        warn("assets", "{}: skins, animations, cameras and lights are not imported yet", file);
    std::vector<Object> out;
    auto visit = [&](auto& self, const cgltf_node* node, int parent) -> void {
        Object o;
        o.name = node->name && *node->name ? node->name : "Node " + std::to_string(cgltf_node_index(&d, node));
        o.model.clear();
        o.parent = parent;
        Matrix local;
        cgltf_node_transform_local(node, local.m);
        for (int i : {2, 6, 8, 9, 11, 14}) // Mirror Z: S * M * S with S = diag(1, 1, -1).
            local.m[i] = -local.m[i];
        o.transform = decompose(local);
        auto mesh = node->mesh;
        size_t index = mesh ? cgltf_mesh_index(&d, mesh) : 0;
        if (mesh && mesh->primitives_count == 1 && mesh->primitives[0].type == cgltf_primitive_type_triangles) {
            o.model = std::format("{}#mesh{}.0", file, index);
            o.material = material(*g, mesh->primitives[0].material);
        }
        int self_index = int(out.size());
        out.push_back(o);
        if (mesh && mesh->primitives_count > 1)
            for (size_t p = 0; p < mesh->primitives_count; p++) {
                if (mesh->primitives[p].type != cgltf_primitive_type_triangles) {
                    warn("assets", "{}: skipped a non-triangle primitive", file);
                    continue;
                }
                Object part;
                part.name = std::format("{} part {}", o.name, p);
                part.model = std::format("{}#mesh{}.{}", file, index, p);
                part.material = material(*g, mesh->primitives[p].material);
                part.parent = self_index;
                out.push_back(part);
            }
        for (size_t c = 0; c < node->children_count; c++)
            self(self, node->children[c], self_index);
    };
    auto scene = d.scene ? d.scene : d.scenes_count ? &d.scenes[0] : nullptr;
    if (scene)
        for (size_t i = 0; i < scene->nodes_count; i++)
            visit(visit, scene->nodes[i], -1);
    else
        for (size_t i = 0; i < d.nodes_count; i++)
            if (!d.nodes[i].parent)
                visit(visit, &d.nodes[i], -1);
    if (out.empty())
        throw std::runtime_error("glTF file has no nodes: " + file);
    info("assets", "Imported {} objects from {}", out.size(), file);
    return out;
}
} // namespace engine
