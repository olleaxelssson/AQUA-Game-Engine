#include "internal.hpp"
#include "pictures.hpp"
#include <engine/animation.hpp>
#include <engine/book.hpp>
#include <engine/brain.hpp>
#include <engine/component.hpp>
#include <engine/log.hpp>
#include <engine/picturefont.hpp>
#include <engine/shading.hpp>
#include <engine/states.hpp>
#include <algorithm>
#include <execution>
#include <cmath>
#include <fstream>
#include <sstream>
#include <iomanip>
#include <bimg/bimg.h>
#include <bx/file.h>
#include <mikktspace.h>
#include <random>
#include <unordered_set>
#include <stdexcept>
#define TINYOBJLOADER_IMPLEMENTATION
#include <tiny_obj_loader.h>
#define STB_IMAGE_STATIC
#define STB_IMAGE_IMPLEMENTATION
#define STBI_MAX_DIMENSIONS 8192
#include <stb_image.h>
namespace engine {
#include "old_names.inl"
void inParts(size_t count, const std::function<void(size_t from, size_t to)>& fn) {
    constexpr size_t part = 2048; // Under some 0.1 ms of work, other threads do not help.
    if (count <= part)
        return fn(0, count);
    std::vector<size_t> starts;
    for (size_t at = 0; at < count; at += part)
        starts.push_back(at);
    std::for_each(std::execution::par, starts.begin(), starts.end(), [&](size_t at) { fn(at, std::min(count, at + part)); });
}
void eachAtOnce(size_t count, const std::function<void(size_t)>& fn) {
    if (count == 1)
        return fn(0);
    std::vector<size_t> all(count);
    std::iota(all.begin(), all.end(), size_t(0));
    std::for_each(std::execution::par, all.begin(), all.end(), fn);
}
Jobs::Jobs(unsigned count) {
    if (!count || count > 64)
        throw std::invalid_argument("Invalid worker count");
    try {
        for (unsigned i = 0; i < count; i++)
            pool.emplace_back([this, i] {
                nameProfileThread("Worker " + std::to_string(i + 1));
                while (true) {
                    std::function<void()> job;
                    {
                        std::unique_lock guard(lock);
                        signal.wait(guard, [this] { return stopping || !queue.empty(); });
                        if (stopping && queue.empty())
                            return;
                        job = std::move(queue.front());
                        queue.pop_front();
                    }
                    job();
                }
            });
    } catch (...) {
        {
            std::lock_guard guard(lock);
            stopping = true;
        }
        signal.notify_all();
        for (auto& worker : pool)
            worker.join();
        throw;
    }
}
Jobs::~Jobs() {
    {
        std::lock_guard guard(lock);
        stopping = true;
    }
    signal.notify_all();
    for (auto& worker : pool)
        worker.join();
}
Image readImage(const std::string& path) {
    ENGINE_PROFILE("Decode image");
    if (path.empty())
        return {1, 1, {255, 255, 255, 255}};
    if (path == "@normal")
        return {1, 1, {128, 128, 255, 255}};
    if (path == "@puffs")
        return puffs();
    return decodeImage(imageSource(path), path);
}
std::vector<uint8_t> imageSource(const std::string& key) {
    if (fileEnd(key) != key.size())
        return readGltfImage(key);
    const auto bytes = readFile(key);
    return {bytes.begin(), bytes.end()};
}
Image decodeImage(std::span<const uint8_t> source, const std::string& path) {
    if (source.size() > INT32_MAX)
        throw std::runtime_error("Image too large: " + path);
    int w, h, n;
    auto* decoded = stbi_load_from_memory(source.data(), int(source.size()), &w, &h, &n, 4);
    std::unique_ptr<unsigned char, decltype(&stbi_image_free)> ptr(decoded, stbi_image_free);
    if (!ptr)
        throw std::runtime_error("Cannot decode " + path);
    return {w, h, {ptr.get(), ptr.get() + size_t(w) * h * 4}};
}
void imageExtent(const std::string& key, int& width, int& height) {
    const auto source = imageSource(key);
    int n;
    if (source.size() > INT32_MAX || !stbi_info_from_memory(source.data(), int(source.size()), &width, &height, &n))
        throw std::runtime_error("Cannot decode " + key);
}
// Without the size and the type.
static std::string sizesOf(const std::filesystem::path& file, const std::string& name) {
    if (name.empty() || name.find_first_of("/\\:") != name.npos) // From a file that somebody else can have made.
        return {};
    return (file.parent_path() / ".sizes" / name).string();
}
static std::map<int, std::string> findSizes(const std::string& base) {
    std::map<int, std::string> found;
    for (int size = 64; size <= 4096 && !base.empty(); size *= 2)
        for (auto type : {".png", ".jpg"})
            if (auto file = base + "." + std::to_string(size) + type; hasFile(file))
                found[size] = file;
    return found;
}
std::map<int, std::string> imageSizes(const std::string& key) {
    if (key.empty() || key[0] == '@')
        return {};
    const auto end = fileEnd(key);
    const std::filesystem::path file = key.substr(0, end);
    if (end == key.size())
        return findSizes(sizesOf(file, file.stem().string()));
    auto names = gltfImageNames(file.string());
    unsigned i = 0;
    return std::sscanf(key.c_str() + end, "#image%u", &i) == 1 && i < names.size() ? findSizes(sizesOf(file, names[i])) : std::map<int, std::string>{};
}
std::vector<std::filesystem::path> sizeFiles(const std::filesystem::path& asset) {
    auto ext = extensionOf(asset);
    std::vector<std::string> names;
    if (ext == ".gltf" || ext == ".glb" || ext == ".fbx")
        names = gltfImageNames(asset.string());
    else if (ext == ".png" || ext == ".jpg" || ext == ".jpeg" || ext == ".tga" || ext == ".bmp")
        names = {asset.stem().string()};
    std::vector<std::filesystem::path> files;
    for (auto& name : names)
        for (auto& [size, file] : findSizes(sizesOf(asset, name)))
            files.push_back(file);
    return files;
}
Image thumbnail(const Image& image, int size) {
    int longest = std::max(image.width, image.height);
    if (longest <= size)
        return image;
    Image out{std::max(1, image.width * size / longest), std::max(1, image.height * size / longest), {}};
    out.pixels.resize(size_t(out.width) * out.height * 4);
    for (int y = 0; y < out.height; y++)
        for (int x = 0; x < out.width; x++) {
            int x0 = x * image.width / out.width, x1 = std::max(x0 + 1, (x + 1) * image.width / out.width);
            int y0 = y * image.height / out.height, y1 = std::max(y0 + 1, (y + 1) * image.height / out.height);
            for (int c = 0; c < 4; c++) {
                uint32_t sum = 0;
                for (int sy = y0; sy < y1; sy++)
                    for (int sx = x0; sx < x1; sx++)
                        sum += image.pixels[(size_t(sy) * image.width + sx) * 4 + c];
                out.pixels[(size_t(y) * out.width + x) * 4 + c] = uint8_t(sum / ((x1 - x0) * (y1 - y0)));
            }
        }
    return out;
}
static constexpr Vec3 roundAhead[]{{0, 0, 1}, {1, 0, 0}, {0, 0, -1}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}}, roundUp[]{{0, 1, 0}, {0, 1, 0}, {0, 1, 0}, {0, 1, 0}, {0, 0, -1}, {0, 0, 1}};
static float roundReach(float aspect) { return 1.15f * std::max(1.f, 1 / aspect); } // From the middle to the upper edge, at 1 m. 1 is a right angle.
Camera roundCamera(Vec3 eye, float yaw, size_t side, float aspect) {
    const auto turned = [&](Vec3 v) { return heading(yaw) * v.z + heading(yaw + pi / 2) * v.x + Vec3{0, v.y, 0}; };
    Camera c;
    c.eye = eye, c.target = eye + turned(roundAhead[side]), c.up = turned(roundUp[side]);
    c.fov = 2 * std::atan(roundReach(aspect)) * 180 / pi, c.nearPlane = .05f;
    return c;
}
// From OSPRay, PanoramicCamera_initRay, Apache-2.0, (c) 2009 Intel Corporation. See Docs/Borrowed-code.md.
// Changed: the way of a pixel finds its place in one of six pictures and not a ray, ahead is in the middle, and no stereo.
Image roundPicture(const std::array<Image, 6>& sides) {
    for (auto& s : sides)
        if (s.width < 2 || s.height < 2 || s.width != sides[0].width || s.height != sides[0].height)
            throw std::invalid_argument("The six pictures need the same size");
    const int w = sides[0].width, h = sides[0].height;
    const float aspect = float(w) / float(h), reach = roundReach(aspect);
    const int high = std::clamp(int(float(h) * pi / 2 / reach), 1, 4096); // As fine as the middle of a side.
    Image out{high * 2, high, {}};
    out.pixels.resize(size_t(out.width) * size_t(high) * 4, 255);
    for (int y = 0; y < high; y++)
        for (int x = 0; x < out.width; x++) {
            const float phi = 2 * pi * (float(x) + .5f) / float(out.width), theta = pi * (float(y) + .5f) / float(high);
            const Vec3 way{-std::sin(phi) * std::sin(theta), std::cos(theta), -std::cos(phi) * std::sin(theta)};
            size_t side = 0;
            for (size_t i = 1; i < 6; i++)
                if (dot(way, roundAhead[i]) > dot(way, roundAhead[side]))
                    side = i;
            const float deep = dot(way, roundAhead[side]) * reach;
            const float u = std::clamp((dot(way, cross(roundUp[side], roundAhead[side])) / deep / aspect * .5f + .5f) * float(w) - .5f, 0.f, float(w) - 1.001f);
            const float v = std::clamp((.5f - dot(way, roundUp[side]) / deep * .5f) * float(h) - .5f, 0.f, float(h) - 1.001f);
            const int left = int(u), top = int(v);
            const float a = u - float(left), b = v - float(top);
            const auto* from = &sides[side].pixels[(size_t(top) * size_t(w) + size_t(left)) * 4];
            for (size_t c = 0; c < 3; c++)
                out.pixels[(size_t(y) * size_t(out.width) + size_t(x)) * 4 + c] =
                    uint8_t(std::lround(mix(mix(float(from[c]), float(from[c + 4]), a), mix(float(from[size_t(w) * 4 + c]), float(from[size_t(w) * 4 + c + 4]), a), b)));
        }
    return out;
}
void Terrain::fromImage(const std::string& file, float top) {
    if (!(std::abs(top) <= 4000))
        throw std::invalid_argument("Terrain heights go from -4000 to 4000 meters");
    std::ifstream f(std::filesystem::path(file), std::ios::binary);
    const std::vector<char> bytes{std::istreambuf_iterator<char>(f), {}};
    int w = 0, h = 0, n = 0;
    std::unique_ptr<stbi_us, decltype(&stbi_image_free)> pixels(stbi_load_16_from_memory(reinterpret_cast<const stbi_uc*>(bytes.data()), int(bytes.size()), &w, &h, &n, 1), stbi_image_free);
    if (!pixels)
        throw std::runtime_error("Cannot read the picture " + file);
    for (int z = 0; z <= cells; z++)
        for (int x = 0; x <= cells; x++) { // The mean of the pixels around it, so that a large picture does not lose its ridges to chance.
            const float px = float(x) / float(cells) * float(w - 1), pz = float(z) / float(cells) * float(h - 1), wide = std::max(1.f, float(w - 1) / float(cells)), deep = std::max(1.f, float(h - 1) / float(cells));
            double sum = 0, all = 0;
            for (int j = std::max(0, int(std::ceil(pz - deep))); j <= std::min(h - 1, int(std::floor(pz + deep))); j++)
                for (int i = std::max(0, int(std::ceil(px - wide))); i <= std::min(w - 1, int(std::floor(px + wide))); i++) {
                    const double part = (1 - std::abs(float(i) - px) / wide) * (1 - std::abs(float(j) - pz) / deep);
                    sum += part * pixels.get()[size_t(j) * size_t(w) + size_t(i)], all += part;
                }
            heights[size_t(z) * size_t(cells + 1) + size_t(x)] = float(sum / std::max(all, 1e-9) / 65535) * top;
        }
}
std::vector<float> readRadiance(const std::string& file, int& w, int& h) {
    auto bytes = readFile(file);
    int n;
    // LDR images are converted to linear light with gamma 2.2. Radiance HDR files stay linear.
    std::unique_ptr<float, decltype(&stbi_image_free)> pixels(
        stbi_loadf_from_memory(reinterpret_cast<const unsigned char*>(bytes.data()), int(bytes.size()), &w, &h, &n, 3), stbi_image_free);
    if (!pixels)
        throw std::runtime_error("Cannot decode " + file);
    return {pixels.get(), pixels.get() + size_t(w) * h * 3};
}
static Vec3 sub(Vec3 a, Vec3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
static Vec3 normal(Vec3 a, Vec3 b) {
    Vec3 n{a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
    float len = std::sqrt(n.x * n.x + n.y * n.y + n.z * n.z);
    if (!(len > 1e-10f))
        return {};
    return {n.x / len, n.y / len, n.z / len};
}
// The tangents of MikkTSpace, as in Blender and the programs that bake normal maps, for the triangles that have none.
void computeTangents(std::vector<LitVertex>& out) {
    struct Work {
        std::vector<LitVertex>& all;
        std::vector<int> first; // The first corner of each triangle.
    } work{out, {}};
    for (size_t i = 0; i + 2 < out.size(); i += 3)
        if (auto& t = out[i].tangent; !t[0] && !t[1] && !t[2])
            work.first.push_back(int(i));
    if (work.first.empty())
        return;
    static constexpr auto corner = [](const SMikkTSpaceContext* c, int face, int k) -> LitVertex& {
        auto& w = *static_cast<Work*>(c->m_pUserData);
        return w.all[size_t(w.first[size_t(face)] + k)];
    };
    SMikkTSpaceInterface calls{};
    calls.m_getNumFaces = [](const SMikkTSpaceContext* c) { return int(static_cast<Work*>(c->m_pUserData)->first.size()); };
    calls.m_getNumVerticesOfFace = [](const SMikkTSpaceContext*, int) { return 3; };
    calls.m_getPosition = [](const SMikkTSpaceContext* c, float* to, int face, int k) { std::memcpy(to, &corner(c, face, k).pos, 12); };
    calls.m_getNormal = [](const SMikkTSpaceContext* c, float* to, int face, int k) { std::memcpy(to, &corner(c, face, k).normal, 12); };
    calls.m_getTexCoord = [](const SMikkTSpaceContext* c, float* to, int face, int k) { to[0] = corner(c, face, k).u, to[1] = corner(c, face, k).v; };
    calls.m_setTSpace = [](const SMikkTSpaceContext* c, const float* tangent, const float* across, float, float, tbool, int face, int k) {
        auto& v = corner(c, face, k);
        const auto n = v.normal;
        const Vec3 t{tangent[0], tangent[1], tangent[2]}, b{across[0], across[1], across[2]};
        auto o = t - n * dot(n, t);
        if (!(length(o) > 1e-3f)) // No usable UVs: any axis perpendicular to the normal.
            o = std::abs(n.x) < .9f ? Vec3{0, -n.z, n.y} : Vec3{n.z, 0, -n.x};
        o = unit(o, {1, 0, 0});
        v.tangent[0] = o.x, v.tangent[1] = o.y, v.tangent[2] = o.z;
        v.tangent[3] = dot(cross(n, o), b) < 0 ? 1.f : -1.f; // Green in a normal map is up, as in glTF, and v goes down.
    };
    const SMikkTSpaceContext context{&calls, &work};
    if (!genTangSpaceDefault(&context))
        throw std::runtime_error("Not enough memory for the tangents of a mesh");
}
// One side of a box: the direction (axis i, sign) and the corners.
static void side(std::vector<LitVertex>& out, Vec3 lo, Vec3 hi, int i, int sign, std::optional<std::pair<float, float>> uv = {}) {
    const float a[] = {lo.x, lo.y, lo.z}, b[] = {hi.x, hi.y, hi.z};
    for (int corner : {0, 1, 2, 0, 2, 3}) {
        float p[3]{}, n[3]{};
        float u = corner == 1 || corner == 2 ? 1.f : 0.f, v = corner >= 2 ? 1.f : 0.f;
        p[i] = sign > 0 ? b[i] : a[i];
        n[i] = float(sign);
        p[(i + 1) % 3] = u > 0 ? b[(i + 1) % 3] : a[(i + 1) % 3];
        p[(i + 2) % 3] = v > 0 ? b[(i + 2) % 3] : a[(i + 2) % 3];
        out.push_back({{p[0], p[1], p[2]}, {n[0], n[1], n[2]}, uv ? uv->first : u, uv ? uv->second : v});
    }
}
// A shape turned around the Y axis. Each row is a radius and a height, from the top down, with its normal. Two rows in one
// place make a sharp edge.
struct Row {
    float r, y, nr, ny;
};
static void turned(std::vector<LitVertex>& out, const std::vector<Row>& rows, int sides = 20) {
    for (size_t j = 0; j + 1 < rows.size(); j++) {
        if (rows[j].r == rows[j + 1].r && rows[j].y == rows[j + 1].y)
            continue;
        // A pole or cap center has one triangle per sector.
        constexpr int corners[] = {0, 1, 2, 0, 2, 3};
        for (int i = 0; i < sides; i++)
            for (int c = rows[j].r == 0 ? 3 : 0; c < (rows[j + 1].r == 0 ? 3 : 6); ++c) {
                int k = corners[c];
                auto& row = rows[j + size_t(k >= 2)];
                float u = float(i + int(k == 1 || k == 2)) / sides, a = u * 6.2831853f, v = float(j + size_t(k >= 2)) / float(rows.size() - 1);
                Vec3 p{std::cos(a) * row.r, row.y, std::sin(a) * row.r};
                if (!rows[j].nr && !rows[j + 1].nr) // A flat end shows the picture straight.
                    u = .5f + (row.ny < 0 ? p.x : -p.x), v = .5f - p.z;
                out.push_back({p, {std::cos(a) * row.nr, row.ny, std::sin(a) * row.nr}, u, v});
            }
    }
}
static void flatSides(std::vector<LitVertex>& out, const std::vector<Vec3>& points, const std::vector<std::vector<int>>& sides) {
    Vec3 middle;
    for (auto& p : points)
        middle = {middle.x + p.x / points.size(), middle.y + p.y / points.size(), middle.z + p.z / points.size()};
    for (auto& s : sides) {
        auto a = points[s[0]], out0 = sub(a, middle);
        auto n = normal(sub(points[s[1]], a), sub(points[s[2]], a));
        if (n.x * out0.x + n.y * out0.y + n.z * out0.z < 0)
            n = {-n.x, -n.y, -n.z};
        const float u[] = {0, 1, s.size() == 3 ? .5f : 1, 0}, v[] = {1, 1, 0, 0};
        for (size_t k = 1; k + 1 < s.size(); k++)
            for (size_t c : {size_t(0), k, k + 1})
                out.push_back({points[s[c]], n, u[c], v[c]});
    }
}
// A picture as a thing that stands up: a small block for each pixel that is not clear. The long side is 1 m.
static void blocks(std::vector<LitVertex>& out, const std::string& path) {
    auto image = readImage(path);
    const int w = image.width, h = image.height;
    if (std::max(w, h) > 128)
        throw std::runtime_error("A picture that becomes an object can have 128 x 128 pixels at most: " + path);
    auto solid = [&](int x, int y) { return x >= 0 && y >= 0 && x < w && y < h && image.pixels[(size_t(y) * w + x) * 4 + 3] >= 128; };
    const float s = 1.f / std::max(w, h);
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            if (!solid(x, y))
                continue;
            Vec3 lo{(x - w * .5f) * s, (h * .5f - y - 1) * s, -s / 2}, hi{lo.x + s, lo.y + s, s / 2};
            std::pair uv{(x + .5f) / w, (y + .5f) / h};
            for (int sign : {-1, 1}) {
                side(out, lo, hi, 2, sign, uv);
                if (!solid(x + sign, y))
                    side(out, lo, hi, 0, sign, uv);
                if (!solid(x, y - sign))
                    side(out, lo, hi, 1, sign, uv);
            }
        }
    if (out.empty())
        throw std::runtime_error("The picture has no pixels to show: " + path);
}
// From StereoKit, modelfmt_stl_binary_flat and modelfmt_stl_text_flat (StereoKitC/asset_types/model_stl.cpp), MIT, (c) 2019 Nick Klingensmith.
// See Docs/Borrowed-code.md.
static void readStl(std::vector<LitVertex>& out, const std::string& bytes, const std::string& path) {
    auto wrong = [&] { return std::runtime_error("STL read failed: " + path); };
    // Z is up in these files and they are right-handed. Y and Z change places, which makes both right, but turns each triangle around.
    auto add = [&](Vec3 n, Vec3 a, Vec3 b, Vec3 c) {
        for (auto* p : {&n, &a, &b, &c})
            std::swap(p->y, p->z);
        if (!std::isfinite(a.x + a.y + a.z + b.x + b.y + b.z + c.x + c.y + c.z))
            throw std::runtime_error("Invalid geometry");
        const Vec3 own = normal(sub(c, a), sub(b, a));
        if (!own.x && !own.y && !own.z)
            return;
        const float length = std::sqrt(n.x * n.x + n.y * n.y + n.z * n.z);
        n = length > 0 && std::isfinite(length) ? n * (1 / length) : own; // Many programs write 0 0 0.
        for (auto& p : {a, c, b})
            out.push_back({p, n});
    };
    constexpr size_t header = 84, each = 50;
    uint32_t count = 0;
    if (bytes.size() >= header)
        std::memcpy(&count, bytes.data() + 80, 4);
    if (bytes.size() >= header && (bytes.size() - header) / each >= count && (!bytes.starts_with("solid") || bytes.size() == header + size_t(count) * each)) {
        if (count > 4000000)
            throw std::runtime_error("Invalid model size");
        for (uint32_t i = 0; i < count; i++) {
            Vec3 v[4]; // The normal, and the corners.
            std::memcpy(v, bytes.data() + header + size_t(i) * each, sizeof(v));
            add(v[0], v[1], v[2], v[3]);
        }
        return;
    }
    if (!bytes.starts_with("solid"))
        throw wrong();
    std::istringstream file(bytes);
    Vec3 n, corners[4];
    int filled = 0;
    for (std::string line, word; std::getline(file, line);) {
        std::istringstream words(line);
        auto numbers = [&] {
            Vec3 v;
            if (!(words >> v.x >> v.y >> v.z))
                throw wrong();
            return v;
        };
        if (!(words >> word))
            continue;
        if (word == "facet") {
            n = {}, filled = 0;
            if (words >> word && word == "normal")
                n = numbers();
        } else if (word == "vertex" && filled < 4)
            corners[filled++] = numbers();
        else if (word == "endfacet") {
            if (filled < 3)
                throw wrong();
            add(n, corners[0], corners[1], corners[2]);
            if (filled == 4)
                add(n, corners[0], corners[2], corners[3]);
        }
    }
}
static std::vector<LitVertex> makeModel(const std::string& path) {
    if (path.ends_with(".vpaint")) {
        static_assert(sizeof(LitVertex) == 52);
        auto bytes = readFile(path);
        if (!bytes.starts_with("AQUAVP01") || bytes.size() <= 8 || (bytes.size()-8) % (3*sizeof(LitVertex)) ||
            (bytes.size()-8)/sizeof(LitVertex) > 12000000)
            throw std::runtime_error("Invalid painted mesh: " + path);
        std::vector<LitVertex> mesh((bytes.size()-8)/sizeof(LitVertex));
        std::memcpy(mesh.data(), bytes.data()+8, bytes.size()-8);
        for (auto& v : mesh)
            if (!std::isfinite(v.pos.x+v.pos.y+v.pos.z+v.normal.x+v.normal.y+v.normal.z+v.u+v.v+
                               v.tangent[0]+v.tangent[1]+v.tangent[2]+v.tangent[3]))
                throw std::runtime_error("Invalid painted vertex: " + path);
        return mesh;
    }
    std::vector<LitVertex> out;
    if (path.find('#') != path.npos) {
        out = readGltfPrimitive(path);
        std::vector<LitVertex> kept;
        kept.reserve(out.size());
        for (size_t i = 0; i + 2 < out.size(); i += 3) {
            Vec3 n = normal(sub(out[i + 1].pos, out[i].pos), sub(out[i + 2].pos, out[i].pos));
            if (!n.x && !n.y && !n.z)
                continue;
            for (int j = 0; j < 3; j++) {
                auto v = out[i + j];
                if (!v.normal.x && !v.normal.y && !v.normal.z)
                    v.normal = n;
                if (!std::isfinite(v.pos.x + v.pos.y + v.pos.z + v.u + v.v + v.normal.x + v.normal.y +
                                   v.normal.z + v.tangent[0] + v.tangent[1] + v.tangent[2] + v.tangent[3]))
                    throw std::runtime_error("Invalid geometry");
                kept.push_back(v);
            }
        }
        out = std::move(kept);
    } else if (path == "@box") {
        for (int i = 0; i < 3; i++)
            for (int sign : {-1, 1})
                side(out, {-.5f, -.5f, -.5f}, {.5f, .5f, .5f}, i, sign);
    } else if (path == "@sphere" || path == "@bean") {
        const bool bean = path == "@bean";
        const int steps = bean ? 8 : 10;
        std::vector<Row> rows;
        for (int j = 0; j <= steps; ++j) {
            float a = float(j) / steps * 3.14159265f;
            float r = j == 0 || j == steps ? 0.f : std::sin(a);
            float y = j == steps / 2 ? 0.f : std::cos(a);
            rows.push_back({r * .5f, y * .5f + (bean ? (j <= steps / 2 ? .5f : -.5f) : 0.f), r, y});
            if (bean && j == steps / 2)
                rows.push_back({.5f, -.5f, 1, 0});
        }
        turned(out, rows, bean ? 16 : 20);
    } else if (path == "@cylinder" || path == "@circle") {
        const float y = path == "@circle" ? .02f : .5f;
        turned(out, {{0, y, 0, 1}, {.5f, y, 0, 1}, {.5f, y, 1, 0}, {.5f, -y, 1, 0}, {.5f, -y, 0, -1}, {0, -y, 0, -1}});
        if (path == "@circle") // It stands up.
            for (auto& v : out)
                std::swap(v.pos.y, v.pos.z), std::swap(v.normal.y, v.normal.z);
    } else if (path == "@cone") {
        turned(out, {{0, .5f, .8944272f, .4472136f}, {.5f, -.5f, .8944272f, .4472136f}, {.5f, -.5f, 0, -1}, {0, -.5f, 0, -1}});
    } else if (path == "@ring") {
        std::vector<Row> rows;
        for (int j = 0; j <= 8; j++) {
            float a = j / 8.f * 6.2831853f;
            rows.push_back({.35f + .15f * std::sin(a), .15f * std::cos(a), std::sin(a), std::cos(a)});
        }
        turned(out, rows, 24);
    } else if (path == "@square") {
        for (int i = 0; i < 3; i++)
            for (int sign : {-1, 1})
                side(out, {-.5f, -.5f, -.02f}, {.5f, .5f, .02f}, i, sign);
        for (auto& v : out)
            if (v.normal.z)
                v.u = .5f - v.pos.x * v.normal.z, v.v = .5f - v.pos.y;
    } else if (path == "@sheet") {
        side(out, {-.5f, -.5f, 0}, {.5f, .5f, 0}, 2, -1);
        for (auto& v : out)
            v.u = .5f + v.pos.x, v.v = .5f - v.pos.y;
    } else if (path == "@pyramid") {
        flatSides(out, {{-.5f, -.5f, -.5f}, {.5f, -.5f, -.5f}, {.5f, -.5f, .5f}, {-.5f, -.5f, .5f}, {0, .5f, 0}},
                  {{0, 1, 2, 3}, {0, 1, 4}, {1, 2, 4}, {2, 3, 4}, {3, 0, 4}});
    } else if (path == "@ramp") {
        flatSides(out, {{-.5f, -.5f, -.5f}, {.5f, -.5f, -.5f}, {.5f, -.5f, .5f}, {-.5f, -.5f, .5f}, {-.5f, .5f, .5f}, {.5f, .5f, .5f}},
                  {{0, 1, 2, 3}, {3, 2, 5, 4}, {0, 1, 5, 4}, {0, 3, 4}, {1, 2, 5}});
    } else if (path.ends_with(".png") || path.ends_with(".PNG")) {
        blocks(out, path);
    } else if (extensionOf(path) == ".stl") {
        readStl(out, readFile(path), path);
        float size = 0; // The file does not have its unit. Programs for 3D printers write millimeters.
        for (auto& v : out)
            size = std::max({size, std::abs(v.pos.x), std::abs(v.pos.y), std::abs(v.pos.z)});
        for (auto& v : out)
            v.pos = size > 10 ? v.pos * .001f : v.pos;
    } else {
        tinyobj::ObjReader reader;
        if (!reader.ParseFromString(readFile(path), ""))
            throw std::runtime_error("OBJ read failed: " + path);
        auto& a = reader.GetAttrib();
        auto get = [](auto& values, int i) {
            return Vec3{values.at(3ull * i), values.at(3ull * i + 1), values.at(3ull * i + 2)};
        };
        for (auto& shape : reader.GetShapes()) {
            auto& indices = shape.mesh.indices;
            for (size_t i = 0; i + 2 < indices.size(); i += 3) {
                LitVertex t[3]{};
                for (int j = 0; j < 3; j++) {
                    auto idx = indices[i + j];
                    t[j].pos = get(a.vertices, idx.vertex_index);
                    if (idx.normal_index >= 0)
                        t[j].normal = get(a.normals, idx.normal_index);
                    if (idx.texcoord_index >= 0) {
                        t[j].u = a.texcoords.at(2ull * idx.texcoord_index);
                        t[j].v = 1 - a.texcoords.at(2ull * idx.texcoord_index + 1);
                    }
                }
                Vec3 n = normal(sub(t[1].pos, t[0].pos), sub(t[2].pos, t[0].pos));
                if (!n.x && !n.y && !n.z)
                    continue;
                for (auto& vertex : t) {
                    if (!vertex.normal.x && !vertex.normal.y && !vertex.normal.z)
                        vertex.normal = n;
                    auto p = vertex.pos;
                    if (!std::isfinite(p.x + p.y + p.z + vertex.u + vertex.v + vertex.normal.x +
                                       vertex.normal.y + vertex.normal.z))
                        throw std::runtime_error("Invalid geometry");
                    out.push_back(vertex);
                }
            }
        }
    }
    if (out.empty() || out.size() > 12000000)
        throw std::runtime_error("Invalid model size");
    computeTangents(out);
    return out;
}
void buffersOf(const std::string& key, std::vector<std::filesystem::path>& from) {
    const std::filesystem::path file = key.substr(0, fileEnd(key));
    if (extensionOf(file) == ".gltf")
        for (auto& name : gltfBuffers(file.string()))
            from.push_back(file.parent_path() / name);
}
std::vector<LitVertex> readModel(const std::string& path) {
    ENGINE_PROFILE("Read model");
    if (path.empty() || path[0] == '@')
        return makeModel(path);
    std::vector<LitVertex> out;
    const auto bytes = kept("model", path, [&](auto& from) {
        ToBytes to;
        to(out = makeModel(path)), buffersOf(path, from);
        return std::move(to.bytes);
    });
    if (out.empty())
        FromBytes{bytes}(out);
    return out;
}
static bool good(Vec3 v) { return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z); }
void PostSettings::validate() const {
    auto in = [](float v, float lo, float hi) { return v >= lo && v <= hi; }; // Also false for NaN.
    if (!(exposure > 0 && in(exposure, 0, 100) && in(bloom, 0, 10) && in(threshold, 0, 1000)))
        throw std::invalid_argument("Invalid post settings");
    if (!(aoRadius > 0 && in(aoRadius, 0, 10) && in(aoStrength, 0, 4)))
        throw std::invalid_argument("Invalid ambient occlusion settings");
    if (!(in(fog, 0, 10) && in(fogBase, -1e5f, 1e5f) && fogHeight > 0 && in(fogHeight, 0, 1e5f) && in(fogSun, 0, 100) && in(fogStart, 0, 1e5f) && in(fogLight, 0, 100)))
        throw std::invalid_argument("Invalid fog");
    if (!in(fogShade, 0, 1))
        throw std::invalid_argument("The shade in the fog goes from 0 to 1");
    if (natural != 0 && !in(natural, 8, 200))
        throw std::invalid_argument("Natural light goes from 8 to 200 meters, or is 0");
    if (!(in(contrast, 0, 4) && in(saturation, 0, 4) && in(vignette, 0, 1) && in(warmth, -1, 1) && in(magenta, -1, 1) && in(shade.r, 0, 4) && in(shade.g, 0, 4) && in(shade.b, 0, 4) && in(shine.r, 0, 4) && in(shine.g, 0, 4) && in(shine.b, 0, 4) && in(tint.r, 0, 4) && in(tint.g, 0, 4) && in(tint.b, 0, 4)))
        throw std::invalid_argument("Invalid color grading");
    if (!(in(shafts, 0, 10) && in(focus, 0, 1e5f) && in(blur, 0, 1) && in(adapt, 0, 1) && in(motion, 0, 1) && in(mirrors, 0, 1) && in(contact, 0, 1) && sight >= 0 && sight <= 3 && in(grain, 0, 1) && in(fringe, 0, 1) && in(flare, 0, 1) && in(ink, 0, 1) && in(screen, 0, 1) && rows >= 0 && rows <= 4096 && tones >= 0 && tones <= 16))
        throw std::invalid_argument("Invalid lens settings");
}
void Level::validate() const {
    ENGINE_PROFILE("Check scene");
    look.validate();
    auto color = [](Color c) { return c.r >= 0 && c.r <= 1 && c.g >= 0 && c.g <= 1 && c.b >= 0 && c.b <= 1; };
    if (objects.size() > maxObjects || !good(sun) || sun.y < .01f || !(sunlight >= 0 && sunlight <= 100) ||
        !(shadowDistance >= 1 && shadowDistance <= 5000) || lights.size() > 128 || !(ambient >= 0 && ambient <= 16) ||
        !(std::abs(turn) <= 180) || !color(zenith) || !color(horizon) || !color(ground) || !color(sunColor))
        throw std::runtime_error("Invalid lighting or scene size");
    for (auto& l : lights) {
        auto d = l.direction;
        bool aimed = l.type == Light::Type::Point || d.x * d.x + d.y * d.y + d.z * d.z > 1e-8f;
        if (!color(l.color) || !good(l.position) || !good(d) || !aimed || l.type > Light::Type::Area ||
            !(l.intensity >= 0 && l.intensity <= 100000 && l.range >= 0 && l.range <= 100000 && l.inner >= 0 &&
              l.inner <= l.outer && l.outer <= 1.56f && l.channel >= 0 && l.channel <= 64))
            throw std::runtime_error("Invalid light");
    }
    for (size_t i = 0; i < objects.size(); i++) {
        auto& o = objects[i];
        auto& t = o.transform;
        auto s = t.scale;
        auto& mat = o.material;
        auto e = mat.emissive;
        if (!color(mat.color) || !(e.r >= 0 && e.g >= 0 && e.b >= 0 && e.r + e.g + e.b <= 3000) ||
            !(mat.normalScale >= -10 && mat.normalScale <= 10 && mat.occlusionStrength >= 0 &&
              mat.occlusionStrength <= 1 && std::ranges::all_of(materialValues, [&](auto& v) { return mat.*v.value >= v.low && mat.*v.value <= v.high; })))
            throw std::runtime_error("Invalid material on " + o.name);
        if (o.role >= GameRole::Sweeper && !(o.body==Body::Fixed && o.trigger && o.parent<0 &&
            o.travel>=0 && o.travel<=50 && o.period>=.5f && o.period<=30 && o.phase>=0 && o.phase<=1 &&
            o.duration>=.25f && o.duration<=60 && o.boost>=1 && o.boost<=3 && o.penalty>=0 && o.penalty<=60))
            throw std::runtime_error("Invalid course component: "+o.name);
        if (o.role == GameRole::Player && !(o.driveSpeed >= 1 && o.driveSpeed <= 30 && o.response >= 1 && o.response <= 40))
            throw std::runtime_error("Invalid player handling");
        if (o.layer > 15 || (o.trigger && o.body != Body::Fixed))
            throw std::runtime_error("Use layer 0 to 15. A trigger must be a Fixed body: " + o.name);
        if (o.model.empty() && o.body != Body::None && o.collider != Collider::Parts)
            throw std::runtime_error("A group has no shape for a physics body: " + o.name);
        if (o.parent < -1 || o.parent >= int(i) || (o.parent >= 0 && o.body != Body::None))
            throw std::runtime_error("Use an earlier parent. Physics bodies must be roots.");
        if (!good(t.position) || !good(t.rotation) || !good(s) || std::min({s.x, s.y, s.z}) < (o.body == Body::None ? 1e-4f : .05f) ||
            std::max({s.x, s.y, s.z}) > (o.body == Body::None ? 1e4f : 1000) ||
            !(o.mass > 0 && o.mass <= 100000 && o.friction >= 0 && o.friction <= 2 && o.bounce >= 0 &&
              o.bounce <= 1) ||
            !(o.material.roughness >= 0 && o.material.roughness <= 1 && o.material.metallic >= 0 &&
              o.material.metallic <= 1) ||
            int(o.body) < 0 || int(o.body) > 2)
            throw std::runtime_error("Invalid object " + o.name);
        for (size_t k = 0; k < o.details.size(); k++)
            if (auto& s = o.details[k]; k >= 7 || s.show >= DetailStep::Show::Count || !(s.below > 0 && s.below <= 10) || (k && s.below >= o.details[k - 1].below) ||
                s.level < 0 || s.level > 15 || s.model == "@terrain")
                throw std::runtime_error("Invalid detail group on " + o.name + ": each step needs a smaller size than the one before");
        if (!(o.detailBand >= 0 && o.detailBand <= .5f))
            throw std::runtime_error("Invalid detail group on " + o.name);
        auto validPart = [](const ColliderPart& p) {
            auto s = p.size;
            return p.kind >= Collider::Box && p.kind <= Collider::Capsule && good(p.center) && good(p.rotation) && good(s) &&
                s.x >= .01f && s.y >= .01f && s.z >= .01f && std::max({s.x,s.y,s.z}) <= 10000 &&
                (p.kind != Collider::Capsule || s.y >= 2 * s.x);
        };
        if (o.colliders.size() > 15 || (o.terrain && (o.customShape || !o.colliders.empty())) ||
            (o.customShape && (!validPart(*o.customShape) || o.customShape->kind != o.collider || o.customShape->trigger)) ||
            std::any_of(o.colliders.begin(), o.colliders.end(), [&](auto& p) { return !validPart(p) || (o.trigger && !p.trigger); }))
            throw std::runtime_error("Invalid collider component on " + o.name);
        if (o.collider >= Collider::Count)
            throw std::runtime_error("Unknown collision shape on " + o.name);
        if (o.collider == Collider::Mesh && (o.body == Body::Dynamic || o.trigger))
            throw std::runtime_error("An exact mesh shape needs a static body that is not a trigger: " + o.name);
        if ((o.model == "@terrain") != bool(o.terrain))
            throw std::runtime_error("The model @terrain needs a terrain, and a terrain needs that model: " + o.name);
        if (o.terrain)
            for (auto& k : o.terrain->kinds)
                if (k.object < 0 || k.object >= int(objects.size()) || k.object == int(i))
                    throw std::runtime_error("A plant must be a copy of another object: " + o.name);
        if (o.terrain && (o.body == Body::Dynamic || o.trigger || o.collider != Collider::Auto))
            throw std::runtime_error("Terrain needs a static body with the automatic shape, or no body: " + o.name);
        if (!o.joints.empty() && (o.body != Body::Dynamic || o.joints.size() > 8))
            throw std::runtime_error("Joints need a dynamic body, at most 8 for each: " + o.name);
        for (auto& j : o.joints) {
            bool turns = j.type == BodyJoint::Type::Hinge;
            if (j.type >= BodyJoint::Type::Count || !good(j.anchor) || !good(j.axis) || !good(j.rope) || std::hypot(j.axis.x, j.axis.y, j.axis.z) < 1e-3f ||
                std::hypot(j.rope.x, j.rope.y, j.rope.z) < .01f || !std::isfinite(j.low) || !std::isfinite(j.high) || j.low > 0 || j.high < 0 ||
                (j.limited && j.low >= j.high) || (turns && (j.low < -3.1416f || j.high > 3.1416f)) ||
                std::any_of(j.axes.begin(), j.axes.end(), [&](auto& a) {
                    return a.mode >= JointAxis::Mode::Count || a.drive >= JointAxis::Drive::Count || !(a.low <= 0 && a.high >= 0 && a.low >= -1e4f && a.high <= 1e4f) ||
                           (a.mode == JointAxis::Mode::Limited && a.low >= a.high) || (&a - j.axes.data() >= 3 && (a.low < -3.1416f || a.high > 3.1416f)) ||
                           !std::isfinite(a.target) || !(a.force >= 0 && a.force <= 1e9f) || !(a.bounces > 0 && a.bounces <= 60) || !(a.damping >= 0 && a.damping <= 100);
                }))
                throw std::runtime_error("Invalid joint on " + o.name);
            if (j.to < -1 || j.to >= int(objects.size()) || j.to == int(i))
                throw std::runtime_error("A joint must lead to another object or the world: " + o.name);
            if (j.to >= 0 && (objects[j.to].body == Body::None || objects[j.to].trigger))
                throw std::runtime_error("A joint must lead to a solid body: " + o.name);
        }
        if (o.components.size() > 8)
            throw std::runtime_error("Use at most 8 components: " + o.name);
        for (auto& c : o.components)
            if (!validComponentName(c.type) || c.values.size() > 32 || c.words.size() > 32 || std::ranges::any_of(c.words, [](auto& w) { return !validComponentName(w.first) || w.second.size() > 1000; }) || c.text.size() > (c.type == "Voxels" ? 1u << 26 : c.type == "HandShape" ? 1u << 22 : c.type == "Tiles" ? 1u << 20 : 1000u) ||
                std::any_of(c.values.begin(), c.values.end(), [](auto& v) { return !validComponentName(v.first) || !std::isfinite(v.second); }))
                throw std::runtime_error("Invalid component on " + o.name);
        if (o.sound.start >= SoundSource::Start::Count || !(o.sound.volume >= 0 && o.sound.volume <= 1) || !(o.sound.reach >= 0 && o.sound.reach <= 10000) ||
            o.sound.channel < 1 || o.sound.channel > 64)
            throw std::runtime_error("Invalid sound on " + o.name);
        if (o.body != Body::None && o.model == "@sphere" && o.collider == Collider::Auto && (s.x != s.y || s.y != s.z))
            throw std::runtime_error("Sphere collider requires uniform scale");
    }
}
bool validComponentName(const std::string& name) {
    return !name.empty() && name.size() <= 40 && std::all_of(name.begin(), name.end(), [](unsigned char c) { return c < 128 && (std::isalnum(c) || c == '_'); });
}
std::vector<Matrix> Level::matrices() const {
    std::vector<Matrix> out;
    matrices(out);
    return out;
}
void Level::matrices(std::vector<Matrix>& out) const {
    validate();
    placeObjects(objects, out);
}
static auto& operator<<(std::ostream& f, Vec3 v) { return f << v.x << " " << v.y << " " << v.z << " "; }
static auto& operator>>(std::istream& f, Vec3& v) { return f >> v.x >> v.y >> v.z; }
static auto& operator<<(std::ostream& f, Color c) { return f << c.r << " " << c.g << " " << c.b << " "; }
static auto& operator>>(std::istream& f, Color& c) { return f >> c.r >> c.g >> c.b; }
// Applies fn to the file part of an asset key. Keeps "@" built-ins and glTF suffixes.
template <class Fn> static std::string mapFile(const std::string& key, Fn fn) {
    if (key.empty() || key[0] == '@')
        return key;
    auto hash = fileEnd(key);
    return fn(std::filesystem::path(key.substr(0, hash))) + key.substr(hash);
}
template <class Fn> static void mapFiles(Material& m, Fn fn) {
    for (auto* key : {&m.texture, &m.surface, &m.normal, &m.occlusion, &m.emission, &m.graph})
        *key = mapFile(*key, fn);
}
template <class Fn> static void mapTerrain(Object& o, Fn fn) {
    if (!o.terrain)
        return;
    auto copy = std::make_shared<Terrain>(*o.terrain);
    for (auto& l : copy->layers)
        l.texture = mapFile(l.texture, fn), l.normal = mapFile(l.normal, fn), l.surface = mapFile(l.surface, fn);
    if (copy->layers != o.terrain->layers)
        o.terrain = std::move(copy);
}
template <class Fn> static void mapFiles(Object& o, Fn fn) {
    o.model = mapFile(o.model, fn);
    for (auto& s : o.details)
        s.model = mapFile(s.model, fn);
    mapTerrain(o, fn);
    mapFiles(o.material, fn);
    for (auto* file : {&o.materialFile, &o.physicsFile, &o.prefab, &o.sound.file})
        if (!file->empty())
            *file = fn(*file);
    for (auto& c : o.components)
        if (!c.file.empty() && c.file[0] != '@') // "@Boom": an effect of the engine.
            c.file = fn(c.file);
}
void mapFiles(Level& level, const std::function<std::string(const std::filesystem::path&)>& fn) {
    level.environment = mapFile(level.environment, fn);
    std::map<std::shared_ptr<const PrefabParts>, std::shared_ptr<const PrefabParts>> moved; // Else each path counts as a change.
    for (auto& o : level.objects) {
        mapFiles(o, fn);
        if (!o.parts)
            continue;
        auto& parts = moved[o.parts];
        if (!parts) {
            auto next = std::make_shared<PrefabParts>(*o.parts);
            for (auto& p : next->objects)
                mapFiles(p, fn);
            parts = std::move(next);
        }
        o.parts = parts;
    }
}
// The fields that a prefab instance can have of its own. Levels store their numbers: add new ones at the end.
template <class A, class B, class Fn> static void prefabFields(A& a, B& b, Fn fn) {
    fn("name", std::tie(a.name), std::tie(b.name));
    fn("model", std::tie(a.model), std::tie(b.model));
    fn("position", std::tie(a.transform.position), std::tie(b.transform.position));
    fn("rotation", std::tie(a.transform.rotation), std::tie(b.transform.rotation));
    fn("scale", std::tie(a.transform.scale), std::tie(b.transform.scale));
    fn("material", std::tie(a.materialFile, a.material), std::tie(b.materialFile, b.material));
    fn("friction", std::tie(a.physicsFile, a.friction, a.bounce), std::tie(b.physicsFile, b.friction, b.bounce));
    fn("body", std::tie(a.body, a.mass, a.trigger, a.layer, a.collides, a.collider, a.customShape, a.colliders),
       std::tie(b.body, b.mass, b.trigger, b.layer, b.collides, b.collider, b.customShape, b.colliders));
    fn("visible", std::tie(a.visible), std::tie(b.visible));
    fn("shadow", std::tie(a.cast), std::tie(b.cast));
    fn("distance", std::tie(a.impostor, a.impostorAbove, a.details, a.detailBand), std::tie(b.impostor, b.impostorAbove, b.details, b.detailBand));
    fn("components", std::tie(a.components), std::tie(b.components));
    fn("sound", std::tie(a.sound), std::tie(b.sound));
    fn("role", std::tie(a.role, a.driveSpeed, a.response, a.travel, a.period, a.phase, a.duration, a.boost, a.penalty),
       std::tie(b.role, b.driveSpeed, b.response, b.travel, b.period, b.phase, b.duration, b.boost, b.penalty));
    fn("parent", std::tie(a.parent), std::tie(b.parent));
}
constexpr uint32_t ownModel = 1 << 1, ownMaterial = 1 << 5, ownFriction = 1 << 6, ownParent = 1 << 14, ownAll = (1 << 15) - 1;
constexpr uint32_t ownRoot = 1 | 1 << 2 | 1 << 3 | 1 << 4 | ownParent; // A root always has these of its own.
// What o has of its own, without its parent.
static uint32_t ownFields(const Object& o, const PrefabParts& parts) {
    if (parts.names)
        return o.own;
    auto& file = parts.objects[size_t(o.part)];
    uint32_t own = 0, bit = 1;
    prefabFields(o, file, [&](const char*, auto a, auto b) { own |= a == b ? 0 : bit, bit <<= 1; });
    if (!o.materialFile.empty() && o.materialFile == file.materialFile) // The values follow that file.
        own &= ~ownMaterial;
    if (!o.physicsFile.empty() && o.physicsFile == file.physicsFile)
        own &= ~ownFriction;
    if (o.terrain != file.terrain && o.terrain && file.terrain) {
        auto &a = *o.terrain, &b = *file.terrain;
        auto kinds = a.kinds;
        for (size_t k = 0; k < kinds.size() && k < b.kinds.size(); k++)
            kinds[k].object = b.kinds[k].object; // One counts in the level, the other in the file.
        if (a.cells != b.cells || a.size != b.size || a.heights != b.heights || a.holes != b.holes || a.weights != b.weights || a.layers != b.layers || a.blend != b.blend || a.cover != b.cover || a.plants != b.plants || kinds != b.kinds)
            own |= ownModel;
    }
    return own & ~ownParent;
}
namespace {
struct PrefabInstance {
    std::vector<int> at;       // The object of each part of the file. -1: removed here.
    std::vector<uint32_t> own; // For each part, see prefabFields.
    std::vector<int> added;    // Objects that the file does not have.
    bool plain() const {
        return added.empty() && std::ranges::find(at, -1) == at.end() && std::ranges::all_of(own, [](auto v) { return !v; });
    }
};
} // namespace
// By root. Without the instances whose parts are not known. only: this one alone.
static std::map<int, PrefabInstance> prefabInstances(const Level& level, int only = -1) {
    std::map<int, PrefabInstance> all;
    auto& objects = level.objects;
    std::vector<int> owner(objects.size(), -1);
    for (int i = 0; i < int(objects.size()); i++) {
        auto& o = objects[size_t(i)];
        if (o.parent >= 0)
            owner[size_t(i)] = objects[size_t(o.parent)].prefab.empty() ? owner[size_t(o.parent)] : o.parent;
        if (auto it = all.find(owner[size_t(i)]); it != all.end()) {
            auto& in = it->second;
            if (o.prefab.empty() && o.parts == objects[size_t(it->first)].parts && o.part > 0 && o.part < int(in.at.size()) && in.at[size_t(o.part)] < 0)
                in.at[size_t(o.part)] = i;
            else
                in.added.push_back(i);
        }
        if (!o.prefab.empty() && o.parts && !o.parts->objects.empty() && (only < 0 || only == i))
            all[i].at.assign(o.parts->objects.size(), -1), all[i].at[0] = i;
    }
    for (auto& [root, in] : all) {
        auto& parts = *objects[size_t(root)].parts;
        in.own.assign(in.at.size(), 0);
        for (size_t k = 0; k < in.at.size(); k++)
            if (in.at[k] >= 0) {
                auto& o = objects[size_t(in.at[k])];
                in.own[k] = ownFields(o, parts);
                if (k == 0)
                    in.own[k] &= ~ownRoot;
                else if (parts.names)
                    in.own[k] |= o.own & ownParent;
                else if (const int p = parts.objects[k].parent; p < 0 || o.parent != in.at[size_t(p)])
                    in.own[k] |= ownParent;
            }
    }
    return all;
}
std::vector<std::string> prefabChanges(const Level& level, int root) {
    std::vector<std::string> lines;
    auto all = prefabInstances(level, root);
    auto it = all.find(root);
    if (it == all.end())
        return lines;
    auto& in = it->second;
    for (size_t k = 0; k < in.at.size(); k++) {
        if (in.at[k] < 0) {
            lines.push_back(level.objects[size_t(root)].parts->objects[k].name + ": removed");
            continue;
        }
        auto& o = level.objects[size_t(in.at[k])];
        std::string fields;
        uint32_t bit = 1;
        prefabFields(o, o, [&](const char* name, auto, auto) {
            if (in.own[k] & bit)
                fields += (fields.empty() ? ": " : ", ") + std::string(name);
            bit <<= 1;
        });
        if (!fields.empty())
            lines.push_back(o.name + fields);
    }
    for (int i : in.added)
        lines.push_back(level.objects[size_t(i)].name + ": added");
    return lines;
}
const Object* prefabPart(const Level& level, int object) {
    auto& o = level.objects.at(size_t(object));
    int root = object;
    while (root >= 0 && level.objects[size_t(root)].prefab.empty())
        root = level.objects[size_t(root)].parent;
    if (root < 0 || !o.parts || o.parts->names || o.parts != level.objects[size_t(root)].parts || o.part < 0 || o.part >= int(o.parts->objects.size()))
        return nullptr;
    return &o.parts->objects[size_t(o.part)];
}
// Path helpers for files that store paths relative to themselves.
static auto relativeTo(const std::filesystem::path& file) {
    return [dir = std::filesystem::absolute(file).parent_path()](const std::filesystem::path& p) {
        return std::filesystem::absolute(p).lexically_proximate(dir).generic_string();
    };
}
static auto resolvedFrom(const std::filesystem::path& file) {
    return [dir = std::filesystem::absolute(file).parent_path()](const std::filesystem::path& p) {
        return p.is_absolute() ? p.string() : (dir / p).lexically_normal().string();
    };
}
std::string assetId(const std::filesystem::path& file) {
    auto meta = file;
    meta += ".meta";
    std::string magic, id;
    if (std::ifstream in(meta); in >> magic >> id) {
        if (magic != "ASSET1" || id.size() != 32 || id.find_first_not_of("0123456789abcdef") != id.npos)
            throw std::runtime_error("Invalid asset metadata: " + meta.string());
        return id;
    }
    if (!std::filesystem::is_regular_file(file))
        throw std::runtime_error("No asset at " + file.string());
    std::random_device random;
    char hex[33];
    for (int i = 0; i < 4; i++)
        snprintf(hex + i * 8, 9, "%08x", unsigned(random()));
    std::ofstream out(meta);
    out.exceptions(std::ios::failbit | std::ios::badbit);
    out << "ASSET1 " << hex << "\n";
    return hex;
}
std::map<std::string, std::filesystem::path> findAssets(const std::filesystem::path& root) {
    namespace fs = std::filesystem;
    std::map<std::string, fs::path> found;
    std::error_code ec;
    size_t visited = 0;
    for (auto it = fs::recursive_directory_iterator(root, fs::directory_options::skip_permission_denied, ec);
         !ec && it != fs::recursive_directory_iterator() && ++visited < 200000; it.increment(ec)) {
        auto name = it->path().filename().string();
        if (name.starts_with(".")) {
            it.disable_recursion_pending();
            continue;
        }
        if (it->path().extension() != ".meta")
            continue;
        auto asset = it->path();
        asset.replace_extension();
        try {
            if (fs::is_regular_file(asset))
                found[assetId(asset)] = fs::absolute(asset).lexically_normal();
        } catch (const std::exception& e) {
            warn("assets", "{}", e.what());
        }
    }
    return found;
}
void copyAssets(const std::vector<std::pair<std::filesystem::path, std::filesystem::path>>& copies) {
    namespace fs = std::filesystem;
    std::map<fs::path, fs::path> moved;
    for (auto& [from, to] : copies)
        moved[fs::absolute(from).lexically_normal()] = fs::absolute(to).lexically_normal();
    auto follow = [&](const fs::path& p) {
        auto it = moved.find(fs::absolute(p).lexically_normal());
        return it == moved.end() ? p.string() : it->second.string();
    };
    for (auto& [from, to] : copies) {
        fs::create_directories(fs::absolute(to).parent_path());
        auto ext = extensionOf(from);
        if (ext == ".material") {
            auto m = loadMaterial(from); // Paths come back resolved, so they can be looked up.
            mapFiles(m, follow);
            saveMaterial(m, to);
        } else if (ext == ".level" || ext == ".prefab") {
            auto level = Level::load(from);
            level.environment = mapFile(level.environment, follow);
            for (auto& o : level.objects)
                mapFiles(o, follow);
            level.save(to);
        } else
            fs::copy_file(from, to);
        if (const auto clips = Rig::borrowedFile(from.string()); fs::exists(clips))
            fs::copy_file(clips, Rig::borrowedFile(to.string()), fs::copy_options::overwrite_existing);
        auto meta = fs::path(from.string() + ".meta");
        if (fs::exists(meta)) // The copy keeps the ID: a project starts as a copy of the samples.
            fs::copy_file(meta, to.string() + ".meta", fs::copy_options::overwrite_existing);
    }
}
void moveAsset(const std::filesystem::path& from, const std::filesystem::path& to) {
    namespace fs = std::filesystem;
    bool same = fs::exists(to) && fs::canonical(from) == fs::canonical(to); // Only the case of the letters changes.
    if (fs::exists(to) && !same)
        throw std::runtime_error("Already exists: " + to.string());
    assetId(from); // Give it an ID first, so references saved earlier can find it.
    auto fromMeta = from, toMeta = to;
    fromMeta += ".meta";
    toMeta += ".meta";
    auto move = [&](const fs::path& a, const fs::path& b) {
        auto middle = a;
        if (same) // exFAT drives ignore a change of case, so go through another name.
            fs::rename(a, middle += ".renaming");
        fs::rename(middle, b);
    };
    move(from, to);
    move(fromMeta, toMeta);
    if (const auto clips = Rig::borrowedFile(from.string()); fs::exists(clips))
        move(clips, Rig::borrowedFile(to.string()));
}
namespace {
// The ID table stored after a level's objects or a material's fields.
struct AssetLinks {
    std::map<std::string, std::string> ids; // Stored (relative) path to ID.
    std::map<std::filesystem::path, std::map<std::string, std::filesystem::path>> scans;
    // Wraps a save-side path mapper: records the ID of each existing file it maps.
    template <class Fn> auto recorder(Fn relative) {
        return [this, relative](const std::filesystem::path& p) {
            std::string stored = relative(p);
            std::error_code ec;
            if (std::filesystem::is_regular_file(p, ec)) {
                try {
                    ids[stored] = assetId(p);
                } catch (const std::exception& e) { // Read-only folder: the reference keeps its path only.
                    warn("assets", "No asset ID for {}: {}", p.string(), e.what());
                }
            }
            return stored;
        };
    }
    void write(std::ostream& f) const {
        f << "ASSETS " << ids.size() << "\n";
        for (auto& [stored, id] : ids)
            f << std::quoted(stored) << " " << id << "\n";
    }
    void read(std::istream& f) {
        std::string word;
        size_t count;
        if (!(f >> word >> count) || word != "ASSETS" || count > 100000)
            throw std::runtime_error("Invalid asset table");
        for (size_t i = 0; i < count; i++) {
            std::string stored, id;
            if (!(f >> std::quoted(stored) >> id))
                throw std::runtime_error("Invalid asset table");
            ids[stored] = id;
        }
    }
    std::map<std::string, std::string> answers; // Of relinker, by path.
    // Load-side mapper for resolved paths: a missing file is looked up by ID under the nearest folder that
    // holds both the referencing file and the old location. Not a whole drive: then only the folder of the file.
    template <class Fn> auto relinker(Fn resolve, const std::filesystem::path& owner) {
        auto byPath = std::make_shared<std::map<std::string, std::string>>(); // Shared, as each object gets a copy of the function.
        for (auto& [stored, id] : ids)
            (*byPath)[std::filesystem::path(resolve(stored)).lexically_normal().string()] = id;
        auto home = std::filesystem::absolute(owner).parent_path();
        auto find = [this, byPath, home](const std::filesystem::path& p) -> std::string {
            namespace fs = std::filesystem;
            std::error_code ec;
            auto it = byPath->find(p.lexically_normal().string());
            if (it == byPath->end() || fs::exists(p, ec))
                return p.string();
            auto root = home;
            while (root.has_relative_path() && p.lexically_normal().lexically_relative(root).string().starts_with(".."))
                root = root.parent_path();
            if (!root.has_relative_path())
                root = home;
            auto [at, added] = scans.try_emplace(root);
            auto& scan = at->second;
            if (added) // Once, also when it finds nothing.
                scan = findAssets(root);
            auto found = scan.find(it->second);
            if (found == scan.end())
                return p.string();
            info("assets", "Found moved asset {} at {}", p.filename().string(), found->second.string());
            return found->second.string();
        };
        return [this, find](const std::filesystem::path& p) -> std::string { // Thousands of objects have the same few files.
            auto [it, fresh] = answers.try_emplace(p.string());
            if (fresh)
                it->second = find(p);
            return it->second;
        };
    }
};
} // namespace
static std::ostream& writeMaterial(std::ostream& f, const Material& m) {
    return f << std::quoted(m.texture) << " " << m.color << m.metallic << " " << m.roughness << " "
             << std::quoted(m.surface) << " " << std::quoted(m.normal) << " " << std::quoted(m.occlusion) << " "
             << std::quoted(m.emission) << " " << m.emissive << m.normalScale << " " << m.occlusionStrength;
}
static bool hasMore(const Material& m) { return !m.graph.empty() || std::ranges::any_of(materialValues, [&](auto& v) { return m.*v.value != v.usual(); }); } // Only then files have these values.
static void writeMore(std::ostream& f, const Material& m) {
    f << std::ranges::count_if(materialValues, [&](auto& v) { return m.*v.value != v.usual(); }) + !m.graph.empty();
    if (!m.graph.empty())
        f << " graph " << std::quoted(m.graph);
    for (auto& v : materialValues)
        if (m.*v.value != v.usual())
            f << " " << v.key << " " << m.*v.value;
}
static bool readMore(std::istream& f, Material& m) {
    size_t n = 0;
    std::string key;
    if (!(f >> n) || n > std::size(materialValues) + 1)
        return false;
    while (n--) {
        if (!(f >> key))
            return false;
        if (key == "graph") {
            if (!(f >> std::quoted(m.graph)))
                return false;
            continue;
        }
        auto v = std::ranges::find_if(materialValues, [&](auto& one) { return key == one.key; });
        if (v == std::end(materialValues) || !(f >> m.*v->value))
            return false;
    }
    return true;
}
Material loadMaterial(const std::filesystem::path& path) {
    std::istringstream f(readText(path));
    std::string version, extra;
    Material m;
    if (!(f >> version) || (version != "MATERIAL1" && version != "MATERIAL2" && version != "MATERIAL3"))
        throw std::runtime_error("Not a material file: " + path.string());
    AssetLinks links;
    if (!(f >> std::quoted(m.texture) >> m.color >> m.metallic >> m.roughness >> std::quoted(m.surface) >>
          std::quoted(m.normal) >> std::quoted(m.occlusion) >> std::quoted(m.emission) >> m.emissive >>
          m.normalScale >> m.occlusionStrength))
        throw std::runtime_error("Invalid material file: " + path.string());
    if (version == "MATERIAL3" && !readMore(f, m))
        throw std::runtime_error("Invalid material file: " + path.string());
    if (version != "MATERIAL1")
        links.read(f);
    if (f >> extra)
        throw std::runtime_error("Invalid material file: " + path.string());
    if (!(m.metallic >= 0 && m.metallic <= 1 && m.roughness >= 0 && m.roughness <= 1))
        throw std::runtime_error("Invalid material file: " + path.string());
    Level check; // Shares the level's value checks.
    check.objects.push_back({.material = m});
    check.validate();
    mapFiles(m, resolvedFrom(path));
    mapFiles(m, links.relinker(resolvedFrom(path), path));
    return m;
}
void saveMaterial(const Material& material, const std::filesystem::path& path) {
    auto stored = material;
    AssetLinks links;
    mapFiles(stored, links.recorder(relativeTo(path)));
    std::ostringstream f;
    f << std::setprecision(9) << (hasMore(stored) ? "MATERIAL3\n" : "MATERIAL2\n");
    writeMaterial(f, stored);
    if (hasMore(stored))
        writeMore(f << " ", stored);
    f << "\n";
    links.write(f);
    writeFile(path, f.str());
}
Effect Effect::load(const std::filesystem::path& file) {
    const auto text = readText(file);
    auto e = parse(text, file.filename().string());
    AssetLinks links;
    if (const auto at = text.rfind("\nASSETS "); at != text.npos) {
        std::istringstream f(text.substr(at));
        links.read(f);
    }
    for (auto* key : e.files())
        *key = mapFile(mapFile(*key, resolvedFrom(file)), links.relinker(resolvedFrom(file), file));
    return e;
}
void Effect::save(const std::filesystem::path& file) const {
    check();
    auto stored = *this;
    AssetLinks links;
    for (auto* key : stored.files())
        *key = mapFile(*key, links.recorder(relativeTo(file)));
    std::ostringstream f;
    f << stored.text();
    links.write(f);
    writeFile(file, f.str());
}
PhysicsMaterial loadPhysicsMaterial(const std::filesystem::path& path) {
    std::istringstream f(readText(path));
    std::string version, extra;
    PhysicsMaterial m;
    if (!(f >> version >> m.friction >> m.bounce) || version != "PHYSICS1" || f >> extra || !(m.friction >= 0 && m.friction <= 2 && m.bounce >= 0 && m.bounce <= 1))
        throw std::runtime_error("Invalid physics material file: " + path.string());
    return m;
}
void savePhysicsMaterial(const PhysicsMaterial& m, const std::filesystem::path& path) {
    std::ostringstream f;
    f << std::setprecision(9) << "PHYSICS1\n" << m.friction << " " << m.bounce << "\n";
    writeFile(path, f.str());
}
void Level::save(const std::filesystem::path& path) const {
    validate();
    // LEVEL3 stores asset paths relative to the level file, so a project folder can move.
    AssetLinks links;
    auto relative = links.recorder(relativeTo(path));
    std::ostringstream f;
    const bool game = std::any_of(objects.begin(), objects.end(), [](const Object& o){ return o.role != GameRole::None; });
    const bool extended = std::any_of(objects.begin(), objects.end(), [](const Object& o){return o.role>=GameRole::Sweeper;});
    f << std::setprecision(9) << (extended ? "LEVEL11 " : game ? "LEVEL10 " : "LEVEL9 ") << objects.size() << " " << sun << sunlight << " " << shadowDistance
      << " " << shadows << " " << lights.size() << " " << ambient << " " << zenith << horizon << ground
      << std::quoted(mapFile(environment, relative)) << "\n";
    for (auto& l : lights)
        f << int(l.type) << " " << l.position << l.direction << l.color << l.intensity << " " << l.range << " "
          << l.inner << " " << l.outer << "\n";
    for (auto stored : objects) {
        mapFiles(stored, relative);
        auto& o = stored;
        auto& t = o.transform;
        auto& m = o.material;
        f << std::quoted(o.name) << " " << std::quoted(o.model) << " " << std::quoted(m.texture) << " "
          << t.position << t.rotation << t.scale << m.color << m.metallic << " " << m.roughness << " "
          << int(o.body) << " " << o.mass << " " << o.friction << " " << o.bounce << " " << o.visible << " "
          << o.cast << " " << o.parent << " " << std::quoted(m.surface) << " " << std::quoted(m.normal) << " "
          << std::quoted(m.occlusion) << " " << std::quoted(m.emission) << " " << m.emissive << m.normalScale
          << " " << m.occlusionStrength << " " << std::quoted(o.materialFile) << " " << std::quoted(o.prefab)
          << " " << int(o.layer) << " " << o.collides << " " << o.trigger;
        if (game) f << " " << int(o.role);
        if (o.role >= GameRole::Sweeper)
            f << " " << o.travel << " " << o.period << " " << o.phase << " " << o.duration << " " << o.boost << " " << o.penalty;
        if (o.role == GameRole::Player) f << " " << o.driveSpeed << " " << o.response;
        f << "\n";
    }
    links.write(f); // LEVEL8 and later: the asset ID table.
    if (look != PostSettings{})
        f << "LOOK " << look.exposure << " " << look.bloom << " " << look.threshold << " " << look.antialias << " "
          << look.ssao << " " << look.aoRadius << " " << look.aoStrength << " " << look.fog << " " << look.fogBase
          << " " << look.fogHeight << " " << look.fogSun << "\n";
    if (auto n = std::count_if(objects.begin(), objects.end(), [](auto& o) { return o.collider != Collider::Auto; })) {
        f << "COLLIDERS " << n;
        for (size_t i = 0; i < objects.size(); i++)
            if (objects[i].collider != Collider::Auto)
                f << " " << i << " " << int(objects[i].collider);
        f << "\n";
    }
    size_t parts = 0;
    for (auto& o : objects)
        parts += o.customShape.has_value() + o.colliders.size();
    if (parts) {
        f << "SHAPES " << parts << "\n";
        for (size_t i = 0; i < objects.size(); ++i) {
            auto write = [&](const ColliderPart& p, bool primary) {
                f << i << " " << primary << " " << int(p.kind) << " " << p.trigger << " " << p.center << p.rotation << p.size << "\n";
            };
            if (objects[i].customShape)
                write(*objects[i].customShape, true);
            for (auto& p : objects[i].colliders)
                write(p, false);
        }
    }
    size_t joints = 0;
    for (auto& o : objects)
        joints += o.joints.size();
    if (joints) {
        f << "JOINTS " << joints << "\n";
        for (size_t i = 0; i < objects.size(); i++)
            for (auto& j : objects[i].joints)
                f << i << " " << int(j.type) << " " << j.to << " " << j.anchor << j.axis << j.limited << " " << j.low << " " << j.high
                  << " " << j.rope << "\n";
    }
    size_t components = 0;
    for (auto& o : objects)
        components += o.components.size();
    if (components) {
        f << "COMPONENTS " << components << "\n";
        for (size_t i = 0; i < objects.size(); i++)
            for (auto& c : objects[i].components) {
                f << i << " " << c.type << " " << c.values.size();
                for (auto& [name, value] : c.values)
                    f << " " << name << " " << value;
                f << "\n";
            }
    }
    if (auto n = std::count_if(objects.begin(), objects.end(), [](auto& o) { return bool(o.terrain); })) {
        f << "TERRAIN " << n << "\n";
        for (size_t i = 0; i < objects.size(); i++) {
            auto stored = objects[i];
            if (!stored.terrain)
                continue;
            mapTerrain(stored, relative);
            auto& t = *stored.terrain;
            t.validate();
            f << i << " " << t.cells << " " << t.size;
            for (auto& l : t.layers)
                f << " " << l.color << std::quoted(l.texture) << " " << l.tile;
            if (t.cells > 256) { // As text it takes tens of megabytes.
                std::vector<uint32_t> bits(t.heights.size()), shares(t.weights.size());
                for (size_t k = 0; k < bits.size(); k++)
                    bits[k] = std::bit_cast<uint32_t>(t.heights[k]), shares[k] = std::bit_cast<uint32_t>(t.weights[k]);
                f << "\n" << packRows(bits, size_t(t.cells) + 1) << "\n" << packRows(shares, size_t(t.cells) + 1) << "\n";
                continue;
            }
            for (size_t k = 0; k < t.heights.size(); k++)
                f << (k % size_t(t.cells + 1) ? " " : "\n") << t.heights[k];
            for (size_t k = 0; k < t.weights.size(); k++) {
                f << (k % size_t(t.cells + 1) ? " " : "\n");
                for (int c = 1; c < 4; c++) // The first is what the others leave of 255.
                    f << int(t.weights[k][c]) << (c < 3 ? " " : "");
            }
            f << "\n";
        }
    }
    for (auto [name, on] : {std::pair{"IMPOSTORS", &Object::impostor}, {"ABOVE", &Object::impostorAbove}})
        if (auto n = std::count_if(objects.begin(), objects.end(), [&](auto& o) { return o.*on; })) {
            f << name << " " << n;
            for (size_t i = 0; i < objects.size(); i++)
                if (objects[i].*on)
                    f << " " << i;
            f << "\n";
        }
    if (auto n = std::count_if(objects.begin(), objects.end(), [](auto& o) { return o.terrain && !o.terrain->kinds.empty(); })) {
        f << "PLANTS " << n << "\n";
        for (size_t i = 0; i < objects.size(); i++) {
            if (!objects[i].terrain || objects[i].terrain->kinds.empty())
                continue;
            auto& t = *objects[i].terrain;
            f << i << " " << t.kinds.size() << " " << t.plants.size() << "\n";
            for (auto& k : t.kinds)
                f << k.object << " " << k.spacing << " " << k.smallest << " " << k.largest << " " << k.steep << " " << k.distance << "\n";
            for (auto& p : t.plants)
                f << p.kind << " " << p.x << " " << p.z << " " << p.turn << " " << p.size << "\n";
        }
    }
    std::ostringstream trunks;
    size_t solid = 0;
    for (size_t i = 0; i < objects.size(); i++)
        for (size_t k = 0; objects[i].terrain && k < objects[i].terrain->kinds.size(); k++)
            if (float r = objects[i].terrain->kinds[k].trunk; r > 0)
                trunks << i << " " << k << " " << r << "\n", solid++;
    if (solid)
        f << "TRUNKS " << solid << "\n" << trunks.str();
    if (auto n = std::count_if(objects.begin(), objects.end(), [](auto& o) { return !o.sound.file.empty(); })) {
        f << "SOUNDS " << n << "\n";
        for (size_t i = 0; i < objects.size(); i++)
            if (auto& s = objects[i].sound; !s.file.empty())
                f << i << " " << std::quoted(relative(s.file)) << " " << int(s.start) << " " << s.loop << " " << s.channel << " " << s.volume << " " << s.reach << "\n";
    }
    size_t files = 0;
    for (auto& o : objects)
        files += size_t(std::count_if(o.components.begin(), o.components.end(), [](auto& c) { return !c.file.empty(); }));
    if (files) {
        f << "FILES " << files << "\n";
        for (size_t i = 0; i < objects.size(); i++)
            for (size_t k = 0; k < objects[i].components.size(); k++)
                if (auto& file = objects[i].components[k].file; !file.empty())
                    f << i << " " << k << " " << std::quoted(file[0] == '@' ? file : relative(file)) << "\n";
    }
    size_t texts = 0;
    for (auto& o : objects)
        texts += size_t(std::count_if(o.components.begin(), o.components.end(), [](auto& c) { return !c.text.empty(); }));
    if (texts) {
        f << "TEXTS " << texts << "\n";
        for (size_t i = 0; i < objects.size(); i++)
            for (size_t k = 0; k < objects[i].components.size(); k++)
                if (auto& text = objects[i].components[k].text; !text.empty())
                    f << i << " " << k << " " << std::quoted(text) << "\n";
    }
    size_t named = 0;
    for (auto& o : objects)
        for (auto& c : o.components)
            named += c.words.size();
    if (named) {
        f << "WORDS " << named << "\n";
        for (size_t i = 0; i < objects.size(); i++)
            for (size_t k = 0; k < objects[i].components.size(); k++)
                for (auto& [name, words] : objects[i].components[k].words)
                    f << i << " " << k << " " << name << " " << std::quoted(words) << "\n";
    }
    auto special = [](const Light& l) { return l.shadows || l.channel; };
    auto lamps = std::count_if(lights.begin(), lights.end(), special);
    if (lamps || sunColor.r != 1 || sunColor.g != 1 || sunColor.b != 1) {
        f << "LAMPS " << sunColor << lamps << "\n";
        for (size_t i = 0; i < lights.size(); i++)
            if (special(lights[i]))
                f << i << " " << lights[i].shadows << " " << lights[i].channel << "\n";
    }
    std::string axes;
    size_t configured = 0;
    for (size_t i = 0; i < objects.size(); i++)
        for (size_t k = 0; k < objects[i].joints.size(); k++) {
            auto& j = objects[i].joints[k];
            if (j.type != BodyJoint::Type::Configurable)
                continue;
            configured++, axes += std::format("{} {}", i, k);
            for (auto& a : j.axes)
                axes += std::format("  {} {} {} {} {} {} {} {}", int(a.mode), a.low, a.high, int(a.drive), a.target, a.force, a.bounces, a.damping);
            axes += "\n";
        }
    if (configured)
        f << "AXES " << configured << "\n" << axes;
    if (auto n = std::count_if(objects.begin(), objects.end(), [](auto& o) { return !o.details.empty(); })) {
        f << "DETAILS " << n << "\n";
        for (size_t i = 0; i < objects.size(); i++) {
            if (objects[i].details.empty())
                continue;
            f << i << " " << objects[i].detailBand << " " << objects[i].details.size() << "\n";
            for (auto& s : objects[i].details)
                f << int(s.show) << " " << s.below << " " << s.level << " " << std::quoted(mapFile(s.model, relative)) << "\n";
        }
    }
    if (auto n = std::count_if(objects.begin(), objects.end(), [](auto& o) { return !o.physicsFile.empty(); })) {
        f << "PHYSICS " << n << "\n";
        for (size_t i = 0; i < objects.size(); i++)
            if (!objects[i].physicsFile.empty())
                f << i << " " << std::quoted(relative(objects[i].physicsFile)) << "\n";
    }
    if (plane != Plane::None)
        f << "PLANE " << int(plane) << "\n";
    if (turn)
        f << "TURN " << turn << "\n";
    if (PostSettings plain; look.contrast != plain.contrast || look.saturation != plain.saturation || look.vignette != plain.vignette || !(look.tint == plain.tint))
        f << "GRADE " << look.contrast << " " << look.saturation << " " << look.vignette << " " << look.tint << "\n";
    if (PostSettings plain; look.shafts != plain.shafts || look.focus != plain.focus || look.blur != plain.blur || look.adapt != plain.adapt)
        f << "LENS " << look.shafts << " " << look.focus << " " << look.blur << " " << look.adapt << "\n";
    if (look.steady || look.motion > 0)
        f << "MOTION " << look.steady << " " << look.motion << "\n";
    if (look.mirrors > 0)
        f << "MIRRORS " << look.mirrors << "\n";
    if (look.contact > 0)
        f << "CONTACT " << look.contact << "\n";
    if (look.grain > 0 || look.fringe > 0 || look.flare > 0 || look.ink > 0 || look.tones)
        f << "FILM " << look.grain << " " << look.fringe << " " << look.flare << " " << look.ink << " " << look.tones << "\n";
    if (look.warmth || look.magenta)
        f << "WHITE " << look.warmth << " " << look.magenta << "\n";
    if (look.screen > 0 || look.rows)
        f << "SCREEN " << look.screen << " " << look.rows << "\n";
    if (look.fogStart > 0)
        f << "FOGSTART " << look.fogStart << "\n";
    if (look.fogLight > 0)
        f << "FOGLIGHT " << look.fogLight << "\n";
    if (look.natural > 0)
        f << "NATURAL " << look.natural << "\n";
    if (look.exact || look.fogShade != 1)
        f << "EXACT " << look.exact << " " << look.fogShade << "\n";
    if (look.lively)
        f << "LIVELY 1\n";
    if (PostSettings plain; !(look.shade == plain.shade && look.shine == plain.shine))
        f << "SPLIT " << look.shade << " " << look.shine << "\n";
    if (auto n = std::count_if(objects.begin(), objects.end(), [](auto& o) { return o.sound.vary > 0 && !o.sound.file.empty(); })) {
        f << "PITCH " << n << "\n";
        for (size_t i = 0; i < objects.size(); i++)
            if (auto& s = objects[i].sound; s.vary > 0 && !s.file.empty())
                f << i << " " << s.vary << "\n";
    }
    if (auto n = std::count_if(objects.begin(), objects.end(), [](auto& o) { return o.sound.bus > 0 && !o.sound.file.empty(); })) {
        f << "BUS " << n << "\n";
        for (size_t i = 0; i < objects.size(); i++)
            if (auto& s = objects[i].sound; s.bus > 0 && !s.file.empty())
                f << i << " " << s.bus << "\n";
    }
    if (auto n = std::count_if(objects.begin(), objects.end(), [](auto& o) { return o.terrain && !o.terrain->holes.empty(); })) {
        f << "HOLES " << n << "\n";
        for (size_t i = 0; i < objects.size(); i++) {
            if (!objects[i].terrain || objects[i].terrain->holes.empty())
                continue;
            auto& holes = objects[i].terrain->holes;
            f << i << " " << std::ranges::count(holes, 1);
            for (size_t k = 0; k < holes.size(); k++)
                if (holes[k])
                    f << " " << k;
            f << "\n";
        }
    }
    if (auto n = std::ranges::count_if(objects, [](auto& o) { return o.terrain && o.terrain->blend > 0; })) {
        f << "BLENDS " << n << "\n";
        for (size_t i = 0; i < objects.size(); i++)
            if (objects[i].terrain && objects[i].terrain->blend > 0)
                f << i << " " << objects[i].terrain->blend << "\n";
    }
    auto varies = [](auto& o) { return o.terrain && std::ranges::any_of(o.terrain->layers, &Terrain::Layer::vary); };
    if (auto n = std::ranges::count_if(objects, varies)) {
        f << "VARIED " << n << "\n"; // The object, then 0 or 1 for each layer.
        for (size_t i = 0; i < objects.size(); i++)
            if (varies(objects[i])) {
                f << i;
                for (auto& l : objects[i].terrain->layers)
                    f << " " << l.vary;
                f << "\n";
            }
    }
    auto softens = [](auto& o) { return o.terrain && std::ranges::any_of(o.terrain->layers, &Terrain::Layer::soft); };
    if (auto n = std::ranges::count_if(objects, softens)) {
        f << "SOFTGROUND " << n << "\n"; // The object, then 0 or 1 for each layer.
        for (size_t i = 0; i < objects.size(); i++)
            if (softens(objects[i])) {
                f << i;
                for (auto& l : objects[i].terrain->layers)
                    f << " " << l.soft;
                f << "\n";
            }
    }
    if (auto n = std::ranges::count_if(objects, [](auto& o) { return o.terrain && hasMaps(*o.terrain); })) {
        f << "GROUNDMAPS " << n << "\n"; // The object, then the bumps and the roughness of each layer.
        for (size_t i = 0; i < objects.size(); i++)
            if (objects[i].terrain && hasMaps(*objects[i].terrain)) {
                auto stored = objects[i];
                mapTerrain(stored, relative);
                f << i;
                for (auto& l : stored.terrain->layers)
                    f << " " << std::quoted(l.normal) << " " << std::quoted(l.surface);
                f << "\n";
            }
    }
    std::ostringstream swaying;
    size_t sways = 0;
    for (size_t i = 0; i < objects.size(); i++)
        for (size_t k = 0; objects[i].terrain && k < objects[i].terrain->kinds.size(); k++)
            if (float s = objects[i].terrain->kinds[k].sway; s > 0)
                swaying << i << " " << k << " " << s << "\n", sways++;
    if (sways)
        f << "SWAY " << sways << "\n" << swaying.str();
    std::ostringstream growing;
    size_t grows = 0;
    for (size_t i = 0; i < objects.size(); i++)
        for (size_t k = 0; objects[i].terrain && k < objects[i].terrain->kinds.size(); k++)
            if (auto& kind = objects[i].terrain->kinds[k]; kind.density > 0 || kind.canopy > 0) {
                growing << i << " " << k << " " << kind.canopy << " " << kind.density << " " << kind.clump << " " << kind.gather;
                for (float l : kind.layers)
                    growing << " " << l;
                growing << " " << kind.lowest << " " << kind.highest << " " << kind.shade << " " << kind.seed << "\n", grows++;
            }
    if (grows)
        f << "COVER " << grows << "\n" << growing.str();
    if (auto n = std::ranges::count_if(objects, [](auto& o) { return o.terrain && !o.terrain->cover.empty(); })) {
        f << "COVERMASK " << n << "\n"; // The object, then how many points in a row have which value.
        for (size_t i = 0; i < objects.size(); i++) {
            if (!objects[i].terrain || objects[i].terrain->cover.empty())
                continue;
            f << i;
            auto& all = objects[i].terrain->cover;
            for (size_t from = 0, to = 0; from < all.size(); from = to) {
                while (to < all.size() && all[to] == all[from])
                    to++;
                f << " " << to - from << " " << int(all[from]);
            }
            f << "\n";
        }
    }
    if (auto n = std::ranges::count_if(objects, [](auto& o) { return hasMore(o.material); })) {
        f << "SURFACES " << n << "\n";
        for (size_t i = 0; i < objects.size(); i++)
            if (auto m = objects[i].material; hasMore(m))
                m.graph = mapFile(m.graph, relative), writeMore(f << i << " ", m), f << "\n";
    }
    // What each prefab instance has of its own. For each part of the file: its object, its own fields, and its name in the file.
    auto instances = prefabInstances(*this);
    std::erase_if(instances, [](auto& p) { return p.second.plain(); });
    if (!instances.empty()) {
        f << "PREFABS " << instances.size() << "\n";
        for (auto& [root, in] : instances) {
            f << in.at.size() << "\n";
            for (size_t k = 0; k < in.at.size(); k++)
                f << in.at[k] << " " << in.own[k] << " " << std::quoted(objects[size_t(root)].parts->objects[k].name) << "\n";
        }
    }
    if (std::ranges::any_of(objects, [](auto& o) { return o.id != 0; })) {
        f << "IDS" << std::hex;
        for (auto& o : objects)
            f << " " << o.id;
        f << std::dec << "\n";
    }
    writeFile(path, f.str());
}
// For the objects of files without ids: from the names on the way to the object, and how many had the same before it.
static void idsFromNames(Level& level) {
    std::unordered_set<uint64_t> used;
    for (auto& o : level.objects)
        if (o.id && !used.insert(o.id).second)
            o.id = 0;
    for (auto& o : level.objects) {
        if (o.id)
            continue;
        uint64_t id = 14695981039346656037ull ^ (o.parent >= 0 ? level.objects[size_t(o.parent)].id : 0);
        for (unsigned char c : o.name)
            id = (id ^ c) * 1099511628211ull;
        while (!id || !used.insert(id).second)
            id = (id ^ 0x9e3779b97f4a7c15ull) * 1099511628211ull;
        o.id = id;
    }
}
Level Level::load(const std::filesystem::path& path, bool asSaved) {
    Level level;
    std::istringstream f(readText(path));
    std::string magic, version;
    size_t count;
    if (!(f >> version >> count) || count > maxObjects)
        throw std::runtime_error("Invalid level");
    level.lights.clear();
    auto local = resolvedFrom(path);
    // LEVEL6 adds each object's material file, LEVEL7 its prefab file, LEVEL8 the asset ID table, LEVEL9
    // collision layers and triggers.
    bool layered = version == "LEVEL9" || version == "LEVEL10" || version == "LEVEL11", tabled = version == "LEVEL8" || layered;
    bool modern = version == "LEVEL5" || version == "LEVEL6" || version == "LEVEL7" || tabled;
    bool linked = version == "LEVEL7" || tabled;
    if (version == "LEVEL4" || modern) {
        size_t lights = 0;
        if (!(f >> level.sun >> level.sunlight >> level.shadowDistance >> level.shadows >> lights) || lights > 16 ||
            (modern && !(f >> level.ambient >> level.zenith >> level.horizon >> level.ground >>
                                      std::quoted(level.environment))))
            throw std::runtime_error("Invalid level header");
        level.environment = mapFile(level.environment, local);
        level.lights.resize(lights);
        for (auto& l : level.lights) {
            int type;
            if (!(f >> type >> l.position >> l.direction >> l.color >> l.intensity >> l.range >> l.inner >> l.outer))
                throw std::runtime_error("Invalid light record");
            l.type = Light::Type(type);
        }
    } else if (version == "LEVEL1" || version == "LEVEL2" || version == "LEVEL3") {
        Light lamp; // Older formats had one point light.
        if (!(f >> level.sun >> lamp.position >> lamp.color >> level.sunlight >> lamp.intensity >> level.shadows))
            throw std::runtime_error("Invalid level header");
        level.lights.push_back(lamp);
    } else
        throw std::runtime_error("Unknown level version " + version);
    level.objects.resize(count);
    for (auto& o : level.objects) {
        int body;
        auto& t = o.transform;
        auto& m = o.material;
        if (!(f >> std::quoted(o.name) >> std::quoted(o.model) >> std::quoted(m.texture) >> t.position >>
              t.rotation >> t.scale >> m.color >> m.metallic >> m.roughness >> body >> o.mass >> o.friction >>
              o.bounce >> o.visible >> o.cast >> o.parent) ||
            (version != "LEVEL1" && !(f >> std::quoted(m.surface) >> std::quoted(m.normal) >>
                                      std::quoted(m.occlusion) >> std::quoted(m.emission) >> m.emissive >>
                                      m.normalScale >> m.occlusionStrength)) ||
            ((version == "LEVEL6" || linked) && !(f >> std::quoted(o.materialFile))) ||
            (linked && !(f >> std::quoted(o.prefab))))
            throw std::runtime_error("Invalid object record");
        if (layered) {
            int layer;
            if (!(f >> layer >> o.collides >> o.trigger) || layer < 0 || layer > 15)
                throw std::runtime_error("Invalid collision layer");
            o.layer = uint8_t(layer);
            if (version == "LEVEL10" || version == "LEVEL11") {
                int role;
                if (!(f >> role) || role < 0 || role > int(version=="LEVEL11" ? GameRole::Checkpoint : GameRole::Finish))
                    throw std::runtime_error("Invalid game role");
                o.role = GameRole(role);
                if (o.role >= GameRole::Sweeper && !(f >> o.travel >> o.period >> o.phase >> o.duration >> o.boost >> o.penalty))
                    throw std::runtime_error("Missing course component");
                if (o.role == GameRole::Player && !(f >> o.driveSpeed >> o.response))
                    throw std::runtime_error("Missing player handling");
            }
        }
        o.body = Body(body);
        // LEVEL1 and LEVEL2 paths are relative to the working folder and stay as written.
        if (version != "LEVEL1" && version != "LEVEL2")
            mapFiles(o, local);
    }
    AssetLinks links;
    if (tabled) { // Find files that moved since the save.
        links.read(f);
        auto relink = links.relinker(local, path);
        level.environment = mapFile(level.environment, relink);
        for (auto& o : level.objects)
            mapFiles(o, relink);
    }
    // Optional sections after the table, in this order.
    bool more = bool(f >> magic);
    if (more && magic == "LOOK") {
        auto& k = level.look;
        if (!(f >> k.exposure >> k.bloom >> k.threshold >> k.antialias >> k.ssao >> k.aoRadius >> k.aoStrength >> k.fog >>
              k.fogBase >> k.fogHeight >> k.fogSun))
            throw std::runtime_error("Invalid look");
        more = bool(f >> magic);
    }
    if (more && magic == "COLLIDERS") {
        size_t n = 0, index = 0;
        int kind = 0;
        if (!(f >> n) || n > level.objects.size())
            throw std::runtime_error("Invalid collision shapes");
        while (n--) {
            if (!(f >> index >> kind) || index >= level.objects.size() || kind < 0 || kind >= int(Collider::Count))
                throw std::runtime_error("Invalid collision shapes");
            level.objects[index].collider = Collider(kind);
        }
        more = bool(f >> magic);
    }
    if (more && magic == "SHAPES") {
        size_t n, index;
        if (!(f >> n) || n > level.objects.size() * 16)
            throw std::runtime_error("Invalid collider count");
        while (n--) {
            ColliderPart p;
            int kind;
            bool primary;
            if (!(f >> index >> primary >> kind >> p.trigger >> p.center >> p.rotation >> p.size) ||
                index >= level.objects.size() || kind < int(Collider::Box) || kind > int(Collider::Capsule))
                throw std::runtime_error("Invalid collider component");
            p.kind = Collider(kind);
            auto& o = level.objects[index];
            if (primary) {
                if (o.customShape)
                    throw std::runtime_error("Duplicate primary collider");
                o.customShape = p;
            } else
                o.colliders.push_back(p);
        }
        more = bool(f >> magic);
    }
    if (more && magic == "JOINTS") {
        size_t n = 0, index = 0;
        if (!(f >> n) || n > level.objects.size() * 8)
            throw std::runtime_error("Invalid joints");
        while (n--) {
            BodyJoint j;
            int type = 0;
            if (!(f >> index >> type >> j.to >> j.anchor >> j.axis >> j.limited >> j.low >> j.high >> j.rope) ||
                index >= level.objects.size() || type < 0 || type >= int(BodyJoint::Type::Count))
                throw std::runtime_error("Invalid joints");
            j.type = BodyJoint::Type(type);
            level.objects[index].joints.push_back(j);
        }
        more = bool(f >> magic);
    }
    if (more && magic == "COMPONENTS") {
        size_t n = 0, index = 0, values = 0;
        if (!(f >> n) || n > level.objects.size() * 8)
            throw std::runtime_error("Invalid components");
        while (n--) {
            Component c;
            if (!(f >> index >> c.type >> values) || index >= level.objects.size() || values > 64)
                throw std::runtime_error("Invalid components");
            if (auto* now = std::ranges::find(oldNames, c.type, [](auto& p) { return p.first; }); now != std::end(oldNames) && !findComponent(c.type))
                c.type = now->second;
            while (values--) {
                std::string name;
                float value = 0;
                if (!(f >> name >> value))
                    throw std::runtime_error("Invalid components");
                c.values[name] = value;
            }
            level.objects[index].components.push_back(std::move(c));
        }
        more = bool(f >> magic);
    }
    if (more && magic == "TERRAIN") {
        size_t n = 0, index = 0;
        if (!(f >> n) || n > level.objects.size())
            throw std::runtime_error("Invalid terrain");
        while (n--) {
            int cells = 0;
            float size = 0;
            if (!(f >> index >> cells >> size) || index >= level.objects.size() || level.objects[index].terrain)
                throw std::runtime_error("Invalid terrain");
            auto t = std::make_shared<Terrain>(cells, size); // Refuses sizes that it does not support.
            for (auto& l : t->layers)
                f >> l.color >> std::quoted(l.texture) >> l.tile;
            if (cells > 256) {
                std::string heights, shares;
                f >> heights >> shares;
                const auto bits = unpackRows(heights, t->heights.size(), size_t(cells) + 1), parts = unpackRows(shares, t->weights.size(), size_t(cells) + 1);
                t->heights = Field<float>(std::span(reinterpret_cast<const float*>(bits.data()), bits.size()));
                t->weights = Field<std::array<uint8_t, 4>>(std::span(reinterpret_cast<const std::array<uint8_t, 4>*>(parts.data()), parts.size()));
            }
            for (auto& h : t->heights) {
                if (cells > 256)
                    break;
                f >> h;
            }
            for (auto& w : t->weights) {
                if (cells > 256)
                    break;
                int a = 0, b = 0, c = 0;
                if (!(f >> a >> b >> c) || std::min({a, b, c}) < 0 || std::max({a, b, c}) > 255 || a + b + c > 255)
                    throw std::runtime_error("Invalid terrain");
                w = {uint8_t(255 - a - b - c), uint8_t(a), uint8_t(b), uint8_t(c)};
            }
            t->validate();
            auto& o = level.objects[index];
            o.terrain = std::move(t);
            mapTerrain(o, local);
            mapTerrain(o, links.relinker(local, path));
        }
        more = bool(f >> magic);
    }
    for (auto [name, on] : {std::pair{"IMPOSTORS", &Object::impostor}, {"ABOVE", &Object::impostorAbove}})
        if (more && magic == name) {
            size_t n = 0, index = 0;
            if (!(f >> n) || n > level.objects.size())
                throw std::runtime_error("Invalid impostors");
            while (n--) {
                if (!(f >> index) || index >= level.objects.size())
                    throw std::runtime_error("Invalid impostors");
                level.objects[index].*on = true;
            }
            more = bool(f >> magic);
        }
    if (more && magic == "PLANTS") {
        size_t n = 0, index = 0, kinds = 0, plants = 0;
        if (!(f >> n) || n > level.objects.size())
            throw std::runtime_error("Invalid plants");
        while (n--) {
            if (!(f >> index >> kinds >> plants) || index >= level.objects.size() || !level.objects[index].terrain || kinds > Terrain::mostKinds ||
                plants > Terrain::mostPlants)
                throw std::runtime_error("Invalid plants");
            auto t = std::make_shared<Terrain>(*level.objects[index].terrain);
            t->kinds.resize(kinds), t->plants.resize(plants);
            for (auto& k : t->kinds)
                f >> k.object >> k.spacing >> k.smallest >> k.largest >> k.steep >> k.distance;
            for (auto& p : t->plants)
                f >> p.kind >> p.x >> p.z >> p.turn >> p.size;
            if (!f)
                throw std::runtime_error("Invalid plants");
            t->validate();
            level.objects[index].terrain = std::move(t);
        }
        more = bool(f >> magic);
    }
    if (more && magic == "TRUNKS") {
        size_t n = 0, index = 0, kind = 0;
        float radius = 0;
        if (!(f >> n) || n > level.objects.size() * Terrain::mostKinds)
            throw std::runtime_error("Invalid trunks");
        while (n--) {
            if (!(f >> index >> kind >> radius) || index >= level.objects.size() || !level.objects[index].terrain || kind >= level.objects[index].terrain->kinds.size())
                throw std::runtime_error("Invalid trunks");
            auto t = std::make_shared<Terrain>(*level.objects[index].terrain);
            t->kinds[kind].trunk = radius;
            t->validate();
            level.objects[index].terrain = std::move(t);
        }
        more = bool(f >> magic);
    }
    if (more && magic == "SOUNDS") {
        size_t n = 0, index = 0;
        int start = 0;
        if (!(f >> n) || n > level.objects.size())
            throw std::runtime_error("Invalid sounds");
        while (n--) {
            SoundSource s;
            if (!(f >> index >> std::quoted(s.file) >> start >> s.loop >> s.channel >> s.volume >> s.reach) || index >= level.objects.size() ||
                s.file.empty() || start < 0 || start >= int(SoundSource::Start::Count))
                throw std::runtime_error("Invalid sounds");
            s.start = SoundSource::Start(start);
            s.file = links.relinker(local, path)(local(s.file));
            level.objects[index].sound = std::move(s);
        }
        more = bool(f >> magic);
    }
    if (more && magic == "FILES") {
        size_t n = 0, index = 0, k = 0;
        if (!(f >> n) || n > level.objects.size() * 8)
            throw std::runtime_error("Invalid component files");
        while (n--) {
            std::string file;
            if (!(f >> index >> k >> std::quoted(file)) || index >= level.objects.size() || k >= level.objects[index].components.size() || file.empty())
                throw std::runtime_error("Invalid component files");
            level.objects[index].components[k].file = file[0] == '@' ? file : links.relinker(local, path)(local(file));
        }
        more = bool(f >> magic);
    }
    if (more && magic == "TEXTS") {
        size_t n = 0, index = 0, k = 0;
        if (!(f >> n) || n > level.objects.size() * 8)
            throw std::runtime_error("Invalid component texts");
        while (n--) {
            std::string text;
            if (!(f >> index >> k >> std::quoted(text)) || index >= level.objects.size() || k >= level.objects[index].components.size() || text.empty())
                throw std::runtime_error("Invalid component texts");
            level.objects[index].components[k].text = text;
        }
        more = bool(f >> magic);
    }
    if (more && magic == "WORDS") {
        size_t n = 0, index = 0, k = 0;
        if (!(f >> n) || n > level.objects.size() * 8 * 32)
            throw std::runtime_error("Invalid component words");
        while (n--) {
            std::string name, words;
            if (!(f >> index >> k >> name >> std::quoted(words)) || index >= level.objects.size() || k >= level.objects[index].components.size())
                throw std::runtime_error("Invalid component words");
            level.objects[index].components[k].words[name] = words;
        }
        more = bool(f >> magic);
    }
    if (more && magic == "LAMPS") {
        size_t n = 0, index = 0;
        if (!(f >> level.sunColor >> n) || n > level.lights.size())
            throw std::runtime_error("Invalid lamps");
        while (n--) {
            if (!(f >> index) || index >= level.lights.size() || !(f >> level.lights[index].shadows >> level.lights[index].channel))
                throw std::runtime_error("Invalid lamps");
        }
        more = bool(f >> magic);
    }
    if (more && magic == "AXES") {
        size_t n = 0, index = 0, k = 0;
        if (!(f >> n) || n > level.objects.size() * 8)
            throw std::runtime_error("Invalid joint axes");
        while (n--) {
            if (!(f >> index >> k) || index >= level.objects.size() || k >= level.objects[index].joints.size())
                throw std::runtime_error("Invalid joint axes");
            for (auto& a : level.objects[index].joints[k].axes) {
                int mode = 0, drive = 0;
                if (!(f >> mode >> a.low >> a.high >> drive >> a.target >> a.force >> a.bounces >> a.damping) || mode < 0 || mode >= int(JointAxis::Mode::Count) || drive < 0 || drive >= int(JointAxis::Drive::Count))
                    throw std::runtime_error("Invalid joint axes");
                a.mode = JointAxis::Mode(mode), a.drive = JointAxis::Drive(drive);
            }
        }
        more = bool(f >> magic);
    }
    if (more && magic == "DETAILS") {
        size_t n = 0, index = 0, steps = 0;
        if (!(f >> n) || n > level.objects.size())
            throw std::runtime_error("Invalid detail groups");
        while (n--) {
            if (!(f >> index) || index >= level.objects.size() || !(f >> level.objects[index].detailBand >> steps) || steps > 7 || !level.objects[index].details.empty())
                throw std::runtime_error("Invalid detail groups");
            while (steps--) {
                DetailStep s;
                int show = 0;
                if (!(f >> show >> s.below >> s.level >> std::quoted(s.model)) || show < 0 || show >= int(DetailStep::Show::Count))
                    throw std::runtime_error("Invalid detail groups");
                s.show = DetailStep::Show(show);
                s.model = mapFile(mapFile(s.model, local), links.relinker(local, path));
                level.objects[index].details.push_back(std::move(s));
            }
        }
        more = bool(f >> magic);
    }
    if (more && magic == "PHYSICS") {
        size_t n = 0, index = 0;
        if (!(f >> n) || n > level.objects.size())
            throw std::runtime_error("Invalid physics materials");
        while (n--) {
            std::string file;
            if (!(f >> index >> std::quoted(file)) || index >= level.objects.size() || file.empty())
                throw std::runtime_error("Invalid physics materials");
            level.objects[index].physicsFile = links.relinker(local, path)(local(file));
        }
        more = bool(f >> magic);
    }
    if (more && magic == "PLANE") {
        int plane = 0;
        if (!(f >> plane) || plane < 1 || plane >= int(Plane::Count))
            throw std::runtime_error("Invalid plane");
        level.plane = Plane(plane);
        more = bool(f >> magic);
    }
    if (more && magic == "TURN") {
        if (!(f >> level.turn) || !(std::abs(level.turn) <= 180))
            throw std::runtime_error("Invalid turn of the environment");
        more = bool(f >> magic);
    }
    if (more && magic == "GRADE") {
        auto& k = level.look;
        if (!(f >> k.contrast >> k.saturation >> k.vignette >> k.tint))
            throw std::runtime_error("Invalid color grading");
        more = bool(f >> magic);
    }
    if (more && magic == "LENS") {
        if (!(f >> level.look.shafts >> level.look.focus >> level.look.blur >> level.look.adapt))
            throw std::runtime_error("Invalid lens settings");
        more = bool(f >> magic);
    }
    if (more && magic == "MOTION") {
        if (!(f >> level.look.steady >> level.look.motion))
            throw std::runtime_error("Invalid motion settings");
        more = bool(f >> magic);
    }
    if (more && magic == "MIRRORS") {
        if (!(f >> level.look.mirrors))
            throw std::runtime_error("Invalid reflections");
        more = bool(f >> magic);
    }
    if (more && magic == "CONTACT") {
        if (!(f >> level.look.contact))
            throw std::runtime_error("Invalid contact shadows");
        more = bool(f >> magic);
    }
    if (more && magic == "FILM") {
        auto& k = level.look;
        if (!(f >> k.grain >> k.fringe >> k.flare >> k.ink >> k.tones))
            throw std::runtime_error("Invalid film settings");
        more = bool(f >> magic);
    }
    if (more && magic == "WHITE") {
        if (!(f >> level.look.warmth >> level.look.magenta))
            throw std::runtime_error("Invalid white balance");
        more = bool(f >> magic);
    }
    if (more && magic == "SCREEN") {
        if (!(f >> level.look.screen >> level.look.rows))
            throw std::runtime_error("Invalid old screen");
        more = bool(f >> magic);
    }
    if (more && magic == "FOGSTART") {
        if (!(f >> level.look.fogStart))
            throw std::runtime_error("Invalid start of the fog");
        more = bool(f >> magic);
    }
    if (more && magic == "FOGLIGHT") {
        if (!(f >> level.look.fogLight))
            throw std::runtime_error("Invalid light in the fog");
        more = bool(f >> magic);
    }
    if (more && magic == "NATURAL") {
        if (!(f >> level.look.natural))
            throw std::runtime_error("Invalid natural light");
        more = bool(f >> magic);
    }
    if (more && magic == "EXACT") {
        if (!(f >> level.look.exact >> level.look.fogShade))
            throw std::runtime_error("Invalid small sizes of pictures");
        more = bool(f >> magic);
    }
    if (more && magic == "LIVELY") {
        if (!(f >> level.look.lively))
            throw std::runtime_error("Invalid lively plants");
        more = bool(f >> magic);
    }
    if (more && magic == "SPLIT") {
        if (!(f >> level.look.shade >> level.look.shine))
            throw std::runtime_error("Invalid colors of dark and bright");
        more = bool(f >> magic);
    }
    if (more && magic == "PITCH") {
        size_t n = 0, index = 0;
        float vary = 0;
        if (!(f >> n) || n > level.objects.size())
            throw std::runtime_error("Invalid pitch");
        while (n--) {
            if (!(f >> index >> vary) || index >= level.objects.size() || !(vary >= 0 && vary <= .5f))
                throw std::runtime_error("Invalid pitch");
            level.objects[index].sound.vary = vary;
        }
        more = bool(f >> magic);
    }
    if (more && magic == "BUS") {
        size_t n = 0, index = 0;
        if (!(f >> n) || n > level.objects.size())
            throw std::runtime_error("Invalid channels of the mixer");
        for (int bus = 0; n--; level.objects[index].sound.bus = bus)
            if (!(f >> index >> bus) || index >= level.objects.size() || bus < 1 || bus > int(SoundBus::Count))
                throw std::runtime_error("Invalid channels of the mixer");
        more = bool(f >> magic);
    }
    if (more && magic == "HOLES") {
        size_t n = 0, index = 0, count = 0, at = 0;
        if (!(f >> n) || n > level.objects.size())
            throw std::runtime_error("Invalid holes");
        while (n--) {
            if (!(f >> index >> count) || index >= level.objects.size() || !level.objects[index].terrain)
                throw std::runtime_error("Invalid holes");
            auto t = std::make_shared<Terrain>(*level.objects[index].terrain);
            t->holes.assign(t->heights.size(), 0);
            while (count--) {
                if (!(f >> at) || at >= t->holes.size())
                    throw std::runtime_error("Invalid holes");
                t->holes[at] = 1;
            }
            level.objects[index].terrain = std::move(t);
        }
        more = bool(f >> magic);
    }
    if (more && magic == "BLENDS") {
        size_t n = 0, index = 0;
        float blend = 0;
        if (!(f >> n) || n > level.objects.size())
            throw std::runtime_error("Invalid blend of layers");
        while (n--) {
            if (!(f >> index >> blend) || index >= level.objects.size() || !level.objects[index].terrain)
                throw std::runtime_error("Invalid blend of layers");
            auto t = std::make_shared<Terrain>(*level.objects[index].terrain);
            t->blend = blend;
            t->validate();
            level.objects[index].terrain = std::move(t);
        }
        more = bool(f >> magic);
    }
    if (more && magic == "VARIED") {
        size_t n = 0, index = 0;
        if (!(f >> n) || n > level.objects.size())
            throw std::runtime_error("Invalid layers that hide their repeats");
        while (n--) {
            if (!(f >> index) || index >= level.objects.size() || !level.objects[index].terrain)
                throw std::runtime_error("Invalid layers that hide their repeats");
            auto t = std::make_shared<Terrain>(*level.objects[index].terrain);
            for (auto& l : t->layers)
                if (!(f >> l.vary))
                    throw std::runtime_error("Invalid layers that hide their repeats");
            level.objects[index].terrain = std::move(t);
        }
        more = bool(f >> magic);
    }
    if (more && magic == "SOFTGROUND") {
        size_t n = 0, index = 0;
        if (!(f >> n) || n > level.objects.size())
            throw std::runtime_error("Invalid layers that keep tracks");
        while (n--) {
            if (!(f >> index) || index >= level.objects.size() || !level.objects[index].terrain)
                throw std::runtime_error("Invalid layers that keep tracks");
            auto t = std::make_shared<Terrain>(*level.objects[index].terrain);
            for (auto& l : t->layers)
                if (!(f >> l.soft))
                    throw std::runtime_error("Invalid layers that keep tracks");
            level.objects[index].terrain = std::move(t);
        }
        more = bool(f >> magic);
    }
    if (more && magic == "GROUNDMAPS") {
        size_t n = 0, index = 0;
        if (!(f >> n) || n > level.objects.size())
            throw std::runtime_error("Invalid maps of terrain layers");
        while (n--) {
            if (!(f >> index) || index >= level.objects.size() || !level.objects[index].terrain)
                throw std::runtime_error("Invalid maps of terrain layers");
            auto t = std::make_shared<Terrain>(*level.objects[index].terrain);
            for (auto& l : t->layers)
                if (!(f >> std::quoted(l.normal) >> std::quoted(l.surface)))
                    throw std::runtime_error("Invalid maps of terrain layers");
                else
                    for (auto* key : {&l.normal, &l.surface})
                        *key = mapFile(mapFile(*key, local), links.relinker(local, path));
            level.objects[index].terrain = std::move(t);
        }
        more = bool(f >> magic);
    }
    if (more && magic == "SWAY") {
        size_t n = 0, index = 0, kind = 0;
        float sway = 0;
        if (!(f >> n) || n > level.objects.size() * Terrain::mostKinds)
            throw std::runtime_error("Invalid wind of plants");
        while (n--) {
            if (!(f >> index >> kind >> sway) || index >= level.objects.size() || !level.objects[index].terrain || kind >= level.objects[index].terrain->kinds.size())
                throw std::runtime_error("Invalid wind of plants");
            auto t = std::make_shared<Terrain>(*level.objects[index].terrain);
            t->kinds[kind].sway = sway;
            t->validate();
            level.objects[index].terrain = std::move(t);
        }
        more = bool(f >> magic);
    }
    if (more && magic == "COVER") {
        size_t n = 0, index = 0, kind = 0;
        if (!(f >> n) || n > level.objects.size() * Terrain::mostKinds)
            throw std::runtime_error("Invalid cover of the ground");
        while (n--) {
            if (!(f >> index >> kind) || index >= level.objects.size() || !level.objects[index].terrain || kind >= level.objects[index].terrain->kinds.size())
                throw std::runtime_error("Invalid cover of the ground");
            auto t = std::make_shared<Terrain>(*level.objects[index].terrain);
            auto& k = t->kinds[kind];
            f >> k.canopy >> k.density >> k.clump >> k.gather;
            for (float& l : k.layers)
                f >> l;
            if (!(f >> k.lowest >> k.highest >> k.shade >> k.seed))
                throw std::runtime_error("Invalid cover of the ground");
            t->validate();
            level.objects[index].terrain = std::move(t);
        }
        more = bool(f >> magic);
    }
    if (more && magic == "COVERMASK") {
        size_t n = 0, index = 0;
        if (!(f >> n) || n > level.objects.size())
            throw std::runtime_error("Invalid brush of the cover");
        while (n--) {
            if (!(f >> index) || index >= level.objects.size() || !level.objects[index].terrain)
                throw std::runtime_error("Invalid brush of the cover");
            auto t = std::make_shared<Terrain>(*level.objects[index].terrain);
            t->cover.assign(t->heights.size(), 128);
            for (size_t from = 0, count = 0; from < t->cover.size(); from += count) {
                int value = 0;
                if (!(f >> count >> value) || !count || count > t->cover.size() - from || value < 0 || value > 255)
                    throw std::runtime_error("Invalid brush of the cover");
                for (size_t k = from; value != 128 && k < from + count; k++)
                    t->cover[k] = uint8_t(value);
            }
            level.objects[index].terrain = std::move(t);
        }
        more = bool(f >> magic);
    }
    if (more && magic == "SURFACES") {
        size_t n = 0, index = 0;
        if (!(f >> n) || n > level.objects.size())
            throw std::runtime_error("Invalid surfaces");
        while (n--) {
            if (!(f >> index) || index >= level.objects.size() || !readMore(f, level.objects[index].material))
                throw std::runtime_error("Invalid surfaces");
            auto& graph = level.objects[index].material.graph;
            graph = mapFile(mapFile(graph, local), links.relinker(local, path));
        }
        more = bool(f >> magic);
    }
    if (more && magic == "PREFABS") {
        size_t n = 0, count = 0;
        if (!(f >> n) || n > level.objects.size())
            throw std::runtime_error("Invalid prefab changes");
        while (n--) {
            if (!(f >> count) || !count || count > maxObjects)
                throw std::runtime_error("Invalid prefab changes");
            auto parts = std::make_shared<PrefabParts>();
            parts->names = true;
            for (size_t k = 0; k < count; k++) {
                int at = 0;
                uint32_t own = 0;
                Object named;
                if (!(f >> at >> own >> std::quoted(named.name)) || at < (k ? -1 : 0) || at >= int(level.objects.size()) || own > ownAll ||
                    (at >= 0 && (level.objects[size_t(at)].parts || level.objects[size_t(at)].prefab.empty() != bool(k))))
                    throw std::runtime_error("Invalid prefab changes");
                parts->objects.push_back(std::move(named));
                if (at >= 0) {
                    auto& o = level.objects[size_t(at)];
                    o.parts = parts, o.part = int(k), o.own = own;
                }
            }
        }
        more = bool(f >> magic);
    }
    if (more && magic == "IDS") {
        f >> std::hex;
        for (auto& o : level.objects)
            if (!(f >> o.id))
                throw std::runtime_error("Invalid ids of objects");
        f >> std::dec;
        more = bool(f >> magic);
    }
    if (more)
        throw std::runtime_error("Trailing data");
    if (asSaved) {
        level.validate();
        idsFromNames(level);
        return level;
    }
    for (auto& o : level.objects)
        try { // On failure, keep the stored copy so the level still opens.
            if (!o.physicsFile.empty())
                o.use(loadPhysicsMaterial(o.physicsFile));
            if (!o.materialFile.empty())
                o.material = loadMaterial(o.materialFile);
        } catch (const std::exception& e) {
            warn("assets", "{}: {}. Using the values saved in the level.", o.name, e.what());
        }
    level.validate();
    auto saved = level;
    try {
        refreshPrefabs(level, true);
    } catch (const std::exception& e) { // For example, more objects than a level can have.
        warn("assets", "{}: a changed prefab does not fit: {} Keeping the saved parts of all prefabs.", path.string(), e.what());
        level = std::move(saved);
    }
    idsFromNames(level);
    return level;
}
static bool leadsTo(const std::filesystem::path& prefab, const std::filesystem::path& to, int deep = 0) { // By the prefabs inside it.
    if (std::filesystem::weakly_canonical(prefab) == std::filesystem::weakly_canonical(to))
        return true;
    if (deep > 8 || !std::filesystem::exists(prefab))
        return false;
    return std::ranges::any_of(assetDependencies(prefab), [&](auto& p) { return extensionOf(p) == ".prefab" && leadsTo(p, to, deep + 1); });
}
void savePrefab(const Level& level, int root, const std::filesystem::path& path) {
    Level prefab;
    const auto outer = level.objects.at(size_t(root)).parts;
    std::vector<int> index(level.objects.size(), -1);
    for (int i : familyOf(level, root)) {
        auto o = level.objects[i];
        o.parent = o.parent >= 0 && index[o.parent] >= 0 ? index[o.parent] : -1;
        if (i == root)
            o.prefab.clear(), o.parts.reset(), o.part = -1;
        else if (o.parts && o.parts == outer) { // In a level it is a part of this one. In the file it is a part of the prefab inside it again.
            const auto& was = outer->objects[size_t(o.part)];
            const auto parts = was.parts;
            const int part = was.part;
            o.prefab = was.prefab, o.parts = parts, o.part = part, o.own = 0;
        }
        if (!o.prefab.empty() && leadsTo(o.prefab, path))
            throw std::runtime_error(std::filesystem::path(o.prefab).filename().string() + " would be inside itself");
        std::erase_if(o.joints, [](auto& j) { return j.to >= 0; }); // Bodies are roots, so it leads outside the prefab.
        index[i] = int(prefab.objects.size());
        prefab.objects.push_back(std::move(o));
    }
    for (auto& o : prefab.objects)
        mapPlants(o, [&](int k) { return index[k]; }); // Plants copied from an object outside the prefab stay behind.
    prefab.objects[0].transform.position = {};
    prefab.lights.clear();
    prefab.save(path);
}
// With the links of the prefabs inside it, which savePrefab needs.
static std::vector<Object> loadParts(const std::filesystem::path& path) {
    static thread_local int depth = 0; // A hand-edited prefab could name itself.
    if (depth > 8)
        throw std::runtime_error("Prefabs nest too deeply: " + path.string());
    ++depth;
    struct Leave {
        ~Leave() { --depth; }
    } leave;
    auto objects = Level::load(path).objects;
    if (objects.empty() || objects[0].parent != -1 ||
        std::any_of(objects.begin() + 1, objects.end(), [](auto& o) { return o.parent < 0; }))
        throw std::runtime_error("A prefab needs exactly one root object: " + path.string());
    return objects;
}
std::vector<Object> loadPrefab(const std::filesystem::path& path) {
    auto objects = loadParts(path);
    for (auto& o : objects)
        o.prefab.clear(), o.parts.reset(), o.part = -1, o.own = 0;
    return objects;
}
static void linkParts(Level& level, int root, std::shared_ptr<const PrefabParts> parts) {
    int part = 0;
    for (int i : familyOf(level, root)) {
        auto& o = level.objects[size_t(i)];
        o.parts = parts, o.part = part++;
        if (i != root)
            o.prefab.clear();
    }
}
void linkPrefab(Level& level, int root, const std::filesystem::path& path) {
    linkParts(level, root, std::make_shared<PrefabParts>(loadParts(path)));
    level.objects.at(size_t(root)).prefab = std::filesystem::absolute(path).lexically_normal().string();
}
void refreshPrefabs(Level& level, bool keepMissing) {
    for (int i = 0; i < int(level.objects.size()); i++) {
        if (level.objects[i].prefab.empty())
            continue;
        auto now = std::make_shared<PrefabParts>();
        auto& file = now->objects;
        try {
            file = loadParts(level.objects[i].prefab);
        } catch (const std::exception& e) {
            if (!keepMissing)
                throw;
            warn("assets", "{}: {}. Keeping the saved parts.", level.objects[i].name, e.what());
            continue;
        }
        if (!level.objects[i].parts) { // Not changed when it was saved: all of it is as the file was.
            auto old = std::make_shared<PrefabParts>();
            old->names = true;
            for (int k : familyOf(level, i)) {
                old->objects.emplace_back().name = level.objects[size_t(k)].name;
                level.objects[size_t(k)].own = 0;
            }
            linkParts(level, i, old);
        }
        const auto in = prefabInstances(level, i).at(i);
        const auto before = level.objects[i].parts;
        auto& old = before->objects;
        // Which old part each part of the file is: the same name, best in the same place, or else a new name in the same place
        // below the same parent.
        std::vector<int> from(file.size(), -1);
        std::vector<bool> used(old.size());
        const auto pair = [&](size_t n, size_t k) { from[n] = int(k), used[k] = true; };
        pair(0, 0);
        for (size_t n = 1; n < file.size() && n < old.size(); n++)
            if (file[n].name == old[n].name)
                pair(n, n);
        for (size_t n = 1; n < file.size(); n++)
            for (size_t k = 1; k < old.size() && from[n] < 0; k++)
                if (!used[k] && file[n].name == old[k].name)
                    pair(n, k);
        for (size_t n = 1; n < file.size() && n < old.size(); n++)
            if (const int o = in.at[n], up = from[size_t(file[n].parent)]; from[n] < 0 && !used[n] && o >= 0 && up >= 0 && level.objects[size_t(o)].parent == in.at[size_t(up)])
                pair(n, n);
        std::vector<int> at(file.size(), -1); // The object of each part of the file.
        int count = int(level.objects.size());
        for (size_t n = 0; n < file.size(); n++)
            if (from[n] >= 0)
                at[n] = in.at[size_t(from[n])];
            else if (at[size_t(file[n].parent)] >= 0) // Not below a part that was removed here.
                at[n] = count++;
        level.objects.resize(size_t(count));
        std::vector<int> moved; // Parts with a parent of their own.
        for (size_t n = 0; n < file.size(); n++) {
            if (at[n] < 0)
                continue;
            auto next = file[n];
            mapReferences(next, [&](int k) { return at[size_t(k)]; });
            if (n && next.parent < 0)
                next.parent = i;
            auto& o = level.objects[size_t(at[n])];
            const uint32_t own = (from[n] >= 0 ? in.own[size_t(from[n])] : 0) | (n ? 0 : ownRoot);
            uint32_t bit = 1;
            prefabFields(next, o, [&](const char*, auto to, auto kept) {
                if (own & bit)
                    to = kept;
                bit <<= 1;
            });
            if (own & ownModel)
                next.terrain = o.terrain;
            if (n && own & ownParent)
                moved.push_back(int(n));
            if (!n)
                next.joints = o.joints;
            next.prefab = n ? "" : o.prefab;
            next.parts = now, next.part = int(n), next.own = 0;
            next.id = o.id;
            o = std::move(next);
        }
        for (int n : moved) { // The file can have a new order that makes a circle with these.
            auto& o = level.objects[size_t(at[size_t(n)])];
            int p = o.parent;
            for (int steps = 0; p >= 0 && p != at[size_t(n)] && steps < count; steps++)
                p = level.objects[size_t(p)].parent;
            if (p >= 0)
                o.parent = i;
        }
        std::vector<int> gone;
        for (size_t k = 1; k < old.size(); k++)
            if (!used[k] && in.at[k] >= 0)
                gone.push_back(in.at[k]);
        if (std::ranges::any_of(at, [&](int k) { return k >= 0 && level.objects[size_t(k)].parent >= k; })) {
            const auto index = orderObjects(level);
            for (int& k : gone)
                k = index[size_t(k)];
        }
        if (!gone.empty())
            removeObjects(level, gone); // Objects that were added below these move up.
        removeInvalidJoints(level); // The file may have changed the body.
    }
    level.validate();
}
Level previewLevel(const std::filesystem::path& file) {
    auto ext = extensionOf(file);
    Level level;
    if (ext == ".obj" || ext == ".stl") {
        Object o;
        o.model = file.string();
        level.objects.push_back(o);
    } else if (ext == ".gltf" || ext == ".glb" || ext == ".fbx")
        level.objects = importGltf(file.string());
    else if (ext == ".prefab")
        level.objects = loadPrefab(file);
    else if (ext == ".material" || ext == ".surface" || ext == ".png" || ext == ".jpg" || ext == ".jpeg" || ext == ".bmp" || ext == ".tga" || ext == ".ppm") {
        Object ball;
        ball.model = "@sphere";
        if (ext == ".material")
            ball.material = loadMaterial(file);
        else if (ext == ".surface")
            useSurface(ball.material, file);
        else {
            ball.material.texture = file.string();
            ball.material.color = 0xffffff;
            ball.material.roughness = .48f;
            level.lights.clear();
        }
        level.objects.push_back(ball);
    } else
        throw std::runtime_error("No preview for " + file.filename().string());
    if (level.objects.empty())
        throw std::runtime_error("Nothing to show in " + file.filename().string());
    for (auto& o : level.objects)
        o.body = Body::None, o.joints.clear(); // A preview never simulates.
    level.shadows = false;
    level.validate();
    return level;
}
Camera previewCamera(const Level& level, float fov) {
    Vec3 lo{1e30f, 1e30f, 1e30f}, hi{-1e30f, -1e30f, -1e30f};
    auto poses = level.matrices();
    for (size_t i = 0; i < level.objects.size(); i++) {
        auto& o = level.objects[i];
        if (o.model.empty() || !o.visible)
            continue;
        auto& m = poses[i].m;
        for (auto& v : readMesh(o)) { // Row vectors: world = local * M.
            auto p = v.pos;
            Vec3 w{p.x * m[0] + p.y * m[4] + p.z * m[8] + m[12], p.x * m[1] + p.y * m[5] + p.z * m[9] + m[13],
                   p.x * m[2] + p.y * m[6] + p.z * m[10] + m[14]};
            lo = {std::min(lo.x, w.x), std::min(lo.y, w.y), std::min(lo.z, w.z)};
            hi = {std::max(hi.x, w.x), std::max(hi.y, w.y), std::max(hi.z, w.z)};
        }
    }
    if (lo.x > hi.x)
        throw std::runtime_error("Nothing visible to frame");
    Vec3 centre{(lo.x + hi.x) / 2, (lo.y + hi.y) / 2, (lo.z + hi.z) / 2};
    float dx = hi.x - lo.x, dy = hi.y - lo.y, dz = hi.z - lo.z;
    float radius = std::max(.01f, std::sqrt(dx * dx + dy * dy + dz * dz) / 2);
    float distance = radius / std::sin(fov * .5f * 3.14159265f / 180) * 1.05f; // The bounding sphere fits.
    Vec3 dir{.55f, .45f, -.7f}; // Unit length: from the front-right and above.
    float len = std::sqrt(dir.x * dir.x + dir.y * dir.y + dir.z * dir.z);
    Camera c;
    c.fov = fov;
    c.target = centre;
    c.eye = {centre.x + dir.x / len * distance, centre.y + dir.y / len * distance, centre.z + dir.z / len * distance};
    c.nearPlane = std::max(.001f, distance - radius * 1.5f);
    c.farPlane = distance + radius * 1.5f;
    return c;
}
// The note by which viewers and web sites know a picture of all directions: XMP in a text chunk of the PNG file.
static void noteRound(const std::string& file, int width, int height) {
    auto bytes = readFile(file);
    constexpr size_t after = 33; // The signature and the first chunk, which must stay the first.
    if (bytes.size() < after)
        throw std::runtime_error("Cannot write " + file);
    std::string chunk = "iTXtXML:com.adobe.xmp";
    chunk.append(5, '\0'); // The end of the name, not compressed, and no language.
    chunk += "<x:xmpmeta xmlns:x=\"adobe:ns:meta/\"><rdf:RDF xmlns:rdf=\"http://www.w3.org/1999/02/22-rdf-syntax-ns#\"><rdf:Description rdf:about=\"\" xmlns:GPano=\"http://ns.google.com/photos/1.0/panorama/\" GPano:ProjectionType=\"equirectangular\" GPano:UsePanoramaViewer=\"True\"";
    for (auto [name, value] : {std::pair{"CroppedAreaImageWidthPixels", width}, {"CroppedAreaImageHeightPixels", height}, {"FullPanoWidthPixels", width}, {"FullPanoHeightPixels", height}, {"CroppedAreaLeftPixels", 0}, {"CroppedAreaTopPixels", 0}})
        chunk += std::string(" GPano:") + name + "=\"" + std::to_string(value) + "\"";
    chunk += "/></rdf:RDF></x:xmpmeta>";
    uint32_t sum = ~0u; // The CRC-32 of PNG.
    for (unsigned char c : chunk) {
        sum ^= c;
        for (int k = 0; k < 8; k++)
            sum = sum >> 1 ^ (sum & 1 ? 0xedb88320u : 0);
    }
    auto number = [](uint32_t v) { return std::string{char(v >> 24), char(v >> 16), char(v >> 8), char(v)}; };
    writeFile(file, bytes.insert(after, number(uint32_t(chunk.size() - 4)) + chunk + number(~sum)));
}
void savePng(const Image& image, const std::filesystem::path& file, bool round) {
    const auto temp = file.string() + ".tmp";
    bx::FileWriter out;
    bx::Error problem;
    if (!bx::open(&out, temp.c_str(), false, &problem))
        throw std::runtime_error("Cannot write " + file.string());
    bimg::imageWritePng(&out, uint32_t(image.width), uint32_t(image.height), uint32_t(image.width) * 4, image.pixels.data(), bimg::TextureFormat::RGBA8, false, &problem);
    bx::close(&out);
    if (!problem.isOk())
        throw std::runtime_error("Cannot write " + file.string());
    if (round)
        noteRound(temp, image.width, image.height);
    std::filesystem::rename(temp, file);
}
size_t packLevel(Level level, const std::filesystem::path& folder) {
    std::vector<std::pair<std::string, Level>> one;
    one.emplace_back("game.level", std::move(level));
    return packLevels(std::move(one), folder);
}
size_t packLevels(std::vector<std::pair<std::string, Level>> levels, const std::filesystem::path& folder, const std::string& assets) {
    namespace fs = std::filesystem;
    std::map<fs::path, std::string> packed;
    std::set<fs::path> parts; // See partsOfModel.
    auto copy = [](const fs::path& from, const fs::path& to) {
        std::error_code ec;
        fs::create_directories(to.parent_path());
        if (!fs::copy_file(from, to, fs::copy_options::overwrite_existing, ec))
            throw std::runtime_error("Cannot copy " + from.string() + ": " + ec.message());
    };
    std::function<std::string(const fs::path&)> pack = [&](const fs::path& p) {
        if (extensionOf(p) == ".level")
            return p.string();
        auto from = fs::absolute(p).lexically_normal();
        auto& to = packed[from];
        if (to.empty()) {
            // A folder for each file: names stay the same, and none can clash.
            auto place = folder / assets / std::to_string(packed.size()) / from.filename();
            copy(from, place);
            auto ext = extensionOf(from);
            if (ext == ".gltf")
                for (auto& name : gltfBuffers(from.string())) {
                    auto beside = fs::path(name).lexically_normal();
                    if (beside.is_absolute() || beside.generic_string().starts_with(".."))
                        throw std::runtime_error("Keep " + name + " in the folder of " + from.string());
                    copy(from.parent_path() / beside, place.parent_path() / beside);
                }
            if (ext == ".fnt")
                for (auto& [id, name] : PictureFont::load(from).pages)
                    copy(from.parent_path() / name, place.parent_path() / name);
            if (ext == ".states") // One file has all its inner graphs.
                StateGraph::load(from).flat(from).save(place);
            if (ext == ".brain")
                Brain::load(from).flat(from).save(place);
            if (ext == ".effect") {
                auto effect = Effect::load(from);
                for (auto* key : effect.files())
                    *key = mapFile(*key, pack);
                effect.save(place);
            }
            if (ext == ".book")
                Book::copy(from, place, pack);
            if (const auto clips = Rig::borrowedFile(from.string()); fs::exists(clips))
                copy(clips, Rig::borrowedFile(place.string()));
            if (ext == ".surface") {
                if (!fs::exists(madeSurface(from)))
                    throw std::runtime_error("The shaders of " + from.string() + " are not made. Open the project in AQUA first.");
                copy(madeSurface(from), madeSurface(place));
            }
            for (auto& file : sizeFiles(from))
                copy(file, place.parent_path() / ".sizes" / file.filename());
            for (auto& file : parts)
                if (file.parent_path().parent_path() == from.parent_path() && file.filename().string().starts_with(from.filename().string() + "."))
                    copy(file, place.parent_path() / ".parts" / file.filename());
            to = place.string();
        }
        return to;
    };
    fs::create_directories(folder);
    for (auto& [name, level] : levels) {
        std::set<int> solid; // Those with Parts, and all below: the files with their parts go along.
        for (size_t i = 0; i < level.objects.size(); i++)
            if (auto& o = level.objects[i]; (o.body != Body::None && o.collider == Collider::Parts) || solid.contains(o.parent))
                if (solid.insert(int(i)); !o.model.empty() && o.model[0] != '@' && o.model.find("#pose") == std::string::npos)
                    partsOfModel(o.model), parts.insert(partsFile(o.model));
        for (auto& o : level.objects)
            o.prefab.clear(), o.materialFile.clear(), o.physicsFile.clear(); // The level holds their contents.
        mapFiles(level, pack);
        level.save(folder / name);
    }
    std::set<std::string> pictures; // Ready for the graphics card, see pictureFolder.
    for (auto& [name, level] : levels)
        for (auto& key : picturesOf(level))
            if (auto [plain, role] = roleOf(key); imageSizes(plain).empty())
                pictures.insert(key);
            else
                for (auto& [_, file] : imageSizes(plain))
                    pictures.insert(withRole(file, role));
    for (auto& key : pictures)
        packPicture(key, folder / ".pictures");
    for (auto& [name, level] : levels)
        for (auto& o : level.objects)
            if (o.terrain && hasMaps(*o.terrain))
                packLayerMaps(o.terrain->layers, folder / ".pictures");
    releaseImports();
    for (auto& [from, to] : packed) // Saving gives IDs to files, for editors.
        fs::remove(to + ".meta");
    for (auto& [name, level] : levels)
        fs::remove(folder / (name + ".meta"));
    return packed.size();
}
// The prefabs too: which files of an object count depends on them.
static std::vector<std::filesystem::path> readDependencies(const std::filesystem::path& file) {
    namespace fs = std::filesystem;
    auto ext = extensionOf(file);
    std::vector<fs::path> found;
    auto add = [&](const fs::path& p) {
        auto clean = fs::absolute(p).lexically_normal();
        if (std::find(found.begin(), found.end(), clean) == found.end())
            found.push_back(clean);
        return p.string();
    };
    if (ext == ".gltf") {
        for (auto& name : gltfBuffers(file.string()))
            add(file.parent_path() / name);
        releaseImports();
    } else if (ext == ".fnt") {
        for (auto& [id, name] : PictureFont::load(file).pages)
            add(file.parent_path() / name);
    } else if (ext == ".states") {
        for (auto& s : StateGraph::load(file).states)
            if (s.graph())
                add(file.parent_path() / s.clip);
    } else if (ext == ".brain") {
        for (auto& n : Brain::load(file).nodes)
            if (n.kind == "brain" && !n.text.empty())
                add(file.parent_path() / (n.text + ".brain"));
    } else if (ext == ".effect") {
        auto e = Effect::load(file);
        for (auto* key : e.files())
            mapFile(*key, add);
    } else if (ext == ".book") {
        for (auto& picture : Book::load(file).pictures())
            add(picture);
    } else if (ext == ".material") {
        auto m = loadMaterial(file);
        mapFiles(m, add);
    } else if (ext == ".level" || ext == ".prefab") {
        auto level = Level::load(file);
        mapFile(level.environment, add);
        // Only direct references: an instance refers to its prefab, whose parts come from that file, and an
        // object with a material file refers to the file rather than to its textures.
        std::vector<bool> fromPrefab(level.objects.size());
        for (auto& [root, in] : prefabInstances(level))
            for (size_t k = 0; k < in.at.size(); k++)
                if (in.at[k] >= 0 && !in.own[k]) // One with changes can have files of its own.
                    fromPrefab[size_t(in.at[k])] = true;
        for (size_t i = 0; i < level.objects.size(); i++) {
            auto& o = level.objects[i];
            if (!o.prefab.empty())
                add(o.prefab);
            if (fromPrefab[i])
                continue;
            o.model = mapFile(o.model, add);
            for (auto& s : o.details)
                mapFile(s.model, add);
            mapTerrain(o, add);
            if (!o.sound.file.empty())
                add(o.sound.file);
            for (auto& c : o.components)
                if (!c.file.empty() && c.file[0] != '@')
                    add(c.file);
            if (!o.physicsFile.empty())
                add(o.physicsFile);
            if (!o.materialFile.empty())
                add(o.materialFile);
            else
                mapFiles(o.material, add);
        }
    }
    return found;
}
static const std::set<std::string> usesOthers{".level", ".prefab", ".material", ".gltf", ".states", ".brain", ".effect", ".book", ".fnt"};
std::vector<std::filesystem::path> assetDependencies(const std::filesystem::path& file) {
    if (!usesOthers.contains(extensionOf(file)))
        return {};
    std::vector<std::string> names;
    FromBytes{kept("uses", file.string(), [&](auto& from) {
        for (auto& p : readDependencies(file))
            names.push_back(p.string());
        std::set<std::string> prefabs;
        const std::function<void(const std::vector<std::string>&)> follow = [&](auto& list) {
            for (auto& name : list)
                if (extensionOf(name) == ".prefab" && prefabs.insert(name).second) {
                    from.push_back(name);
                    std::error_code ec;
                    std::vector<std::string> more;
                    if (std::filesystem::exists(name, ec))
                        for (auto& p : assetDependencies(name))
                            more.push_back(p.string());
                    follow(more);
                }
        };
        follow(names);
        ToBytes to;
        to(names), names.clear();
        return std::move(to.bytes);
    })}(names);
    return {names.begin(), names.end()};
}
std::vector<std::filesystem::path> findDependents(const std::filesystem::path& root, const std::filesystem::path& file) {
    namespace fs = std::filesystem;
    auto target = fs::absolute(file).lexically_normal();
    std::vector<fs::path> users;
    std::error_code ec;
    size_t visited = 0;
    for (auto it = fs::recursive_directory_iterator(root, fs::directory_options::skip_permission_denied, ec);
         !ec && it != fs::recursive_directory_iterator() && ++visited < 200000; it.increment(ec)) {
        if (it->path().filename().string().starts_with(".")) {
            it.disable_recursion_pending();
            continue;
        }
        if (!usesOthers.contains(extensionOf(it->path())))
            continue;
        try {
            auto deps = assetDependencies(it->path());
            if (std::find(deps.begin(), deps.end(), target) != deps.end())
                users.push_back(fs::absolute(it->path()).lexically_normal());
        } catch (const std::exception& e) {
            warn("assets", "Skipped {} while finding users: {}", it->path().string(), e.what());
        }
    }
    std::sort(users.begin(), users.end());
    return users;
}
} // namespace engine
