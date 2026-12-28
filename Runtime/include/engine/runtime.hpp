#pragma once
#include <array>
#include <cstdint>
#include <deque>
#include <filesystem>
#include <memory>
#include <optional>
#include <span>
#include <vector>

namespace engine {
struct Vec3 {
    float x = 0, y = 0, z = 0;
    bool operator==(const Vec3&) const = default;
};
struct Color {
    float r, g, b;
    constexpr Color(float x, float y, float z) : r(x), g(y), b(z) {}
    constexpr Color(unsigned hex)
        : Color(float((hex >> 16) & 255) / 255, float((hex >> 8) & 255) / 255, float(hex & 255) / 255) {}
    Color operator*(float f) const { return {r * f, g * f, b * f}; }
    Color operator+(Color o) const { return {r + o.r, g + o.g, b + o.b}; }
    bool operator==(const Color&) const = default;
};
inline Color mix(Color a, Color b, float t) { return a * (1 - t) + b * t; }
Color warmth(float kelvin); // Of a light: a candle has 1900, a bulb 2700, the sun at noon 5500 and a blue sky 10000. Its brightest part is 1.
std::array<Color, 5> matching(Color color); // As light and as strong to the eye, but of another hue: the opposite one, two thirds of the wheel, and the two beside it.
struct Matrix {
    float m[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
};
struct Transform {
    Vec3 position{}, rotation{}, scale{1, 1, 1}; // Rotation is bx::mtxSRT Euler angles in radians.
    Matrix matrix() const;
};
// Inverse of Transform::matrix for matrices without shear. Mirrored matrices lose the mirror.
Transform decompose(const Matrix& m);
struct Camera {
    Vec3 eye{0, 0, -5}, target{}, up{0, 1, 0};
    float fov = 58, nearPlane = .1f, farPlane = 1800;
    uint32_t clear = 0x829cc6ff;
    float ortho = 0; // Meters from the lower to the upper edge of a flat view, without perspective. 0: use fov.
    float shift[2]{}; // Moves the picture by a part of a pixel, in clip space. Lighting::render uses it for PostSettings::steady.
    float light = 1; // Of flat pictures. Below 1 they are darker, and the lamps shine on them.
    std::optional<float> above; // Cuts away what is lower than this, in meters. For the picture in a water mirror.
};
void lens(float* matrix, const Camera& camera, float aspect, bool homogeneous); // Its projection.
struct Vertex {
    float x, y, z;
    uint32_t abgr;
};
enum Mesh : uint32_t { Box, Peak, Disc, Sky, FirstCustom };
enum class Layer : uint8_t { Background, Opaque, Shadow, Detail, Count };
struct Surface {
    Mesh mesh = Box;
    Color tint = 0xffffff;
    Layer layer = Layer::Opaque;
};
struct Stats {
    uint32_t queued = 0, culled = 0, objects = 0, draws = 0, dropped = 0;
    uint32_t triangles = 0, impostors = 0; // In the color pass. impostors counts objects.
    uint32_t hidden = 0;  // Of culled: behind other objects. See Lighting::occlusion.
    uint32_t shadows = 0; // Objects that throw no shadow from the sun, because all of it would be behind others.
    uint32_t plants = 0;  // That the graphics card looked through, see Lighting::plantsOnCard. Only the card knows how many it drew: they are not in objects, triangles and impostors.
    uint32_t loading = 0; // Objects skipped because their mesh is not uploaded.
    uint32_t passes = 0, culledPasses = 0, targets = 0, views = 0; // Frame graph, from Lighting::render.
};

// The host owns bgfx init/frame/shutdown. Destroy this object before bgfx shutdown.
class Renderer {
    struct Data;
    std::unique_ptr<Data> data;

  public:
    explicit Renderer(const std::filesystem::path& shaderRoot);
    ~Renderer();
    Renderer(const Renderer&) = delete;
    Renderer& operator=(const Renderer&) = delete;
    Mesh upload(std::span<const Vertex> triangles);
    bool release(Mesh mesh);
    void enqueue(Surface surface, const Matrix& model);
    Stats submit(uint16_t width, uint16_t height, const Camera& camera, uint16_t firstView = 0);
};

struct Entity {
    uint32_t index = UINT32_MAX, generation = 0;
    bool operator==(const Entity&) const = default;
};
struct Node {
    Transform local;
    std::optional<Surface> surface;
    bool visible = true;
};
class Scene {
    struct Slot {
        Node node;
        Entity parent;
        uint32_t generation = 1;
        bool active = false;
    };
    std::deque<Slot> slots;
    std::vector<uint32_t> freeList;
    const Slot& checked(Entity e) const;

  public:
    Entity create(Node node = {});
    bool alive(Entity e) const;
    bool erase(Entity e);
    Node& get(Entity e);
    const Node& get(Entity e) const;
    bool reparent(Entity child, Entity parent = {});
    Matrix world(Entity e) const;
    void enqueue(Renderer& renderer) const;
};
} // namespace engine
