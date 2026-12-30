#pragma once
// A height field with four painted surface layers. An Object whose model is "@terrain" holds one. Treat a Terrain in a
// level as read-only: to change it, copy it, edit the copy and store the copy. Undo then keeps the old one, and the
// renderer uploads only the parts that differ.
#include "field.hpp"
#include "runtime.hpp"
#include <array>
#include <optional>
#include <string>
#include <vector>
namespace engine {
struct LitVertex;
struct DetailedMesh; // studio.hpp
struct Terrain {
    struct Layer {
        Color color = 0xffffff;
        std::string texture; // Multiplies the color. Empty: the color alone.
        float tile = 4;      // Meters that one copy of the texture covers.
        bool vary = false;   // Hides that the texture repeats. Not for bricks or stones with clear edges: they get blurry where two parts join.
        bool soft = false;   // Mud, sand or loose earth: it keeps the marks of feet, wheels and things, see Tracks in studio.hpp.
        std::string normal;  // Its bumps, as the normal map of a material. The terrain itself has no tangents, so the normal map of its material does not show.
        std::string surface; // Roughness in green and shade in red, linear. Metal is not used.
        bool operator==(const Layer& o) const {
            return color.r == o.color.r && color.g == o.color.g && color.b == o.color.b && texture == o.texture && tile == o.tile && vary == o.vary && soft == o.soft && normal == o.normal && surface == o.surface;
        }
    };
    static constexpr int mostCells = 2048;
    int cells = 128;  // Along each side: 32, 64, 128, 256, 512, 1024 or 2048.
    float size = 128; // Meters along each side, 8 to 4096. The middle is at the object's origin.
    Field<float> heights;                  // (cells + 1)^2 meters, row by row along +Z, each row along +X.
    Field<std::array<uint8_t, 4>> weights; // The share of each layer at the same points. Each sums to 255.
    // Empty, or 1 at each point that is cut out. The cells around it have no ground: nothing is drawn there, and things fall through.
    Field<uint8_t> holes;
    std::array<Layer, 4> layers;           // Grass, earth, rock and sand to start with.
    // 0 to 1. 0: the layers fade into each other. More: what stands high in a layer's texture sticks out of the next layer. The height
    // is the alpha of the texture, or its brightness when it has no alpha.
    float blend = 0;

    explicit Terrain(int cells = 128, float size = 128); // Flat, all in the first layer.
    void validate(const Terrain* known = nullptr) const; // known: one that is valid. What they share is not looked at again.
    std::pair<float, float> extent() const;              // The lowest and the highest height.
    Terrain coarse(int most) const;                      // The same land with at most this many cells, for things that need no more.
    float height(float x, float z) const; // Local meters. Positions outside use the nearest edge.
    bool hole(int x, int z) const; // In cells.
    // The distance to the surface in lengths of ray, from local eye along ray. filled: as if it had no holes.
    std::optional<float> raycast(Vec3 eye, Vec3 ray, bool filled = false) const;
    // Triangles of part of the field, in cells. The texture coordinates go from 0 to 1 over the whole field.
    std::vector<LitVertex> mesh(int x, int z, int width, int depth) const;
    std::vector<LitVertex> mesh() const;
    // A square part, then the same with 2, 4 and 8 cells as one. Skirts hang from its sides, so that parts of different levels
    // have no gap between them. With a hole, only the full one.
    DetailedMesh detailed(int x, int z, int width) const;
    // A square of width * width squares, each of step * step cells. Skirts of this length hang from its sides.
    std::vector<LitVertex> tile(int x, int z, int width, int step, float skirt) const;

    struct Brush {
        enum class Kind : uint8_t { Raise, Smooth, Flatten, Paint, Hole, Grow } kind = Kind::Raise;
        float x = 0, z = 0, radius = 5; // Local meters. The effect fades towards the radius.
        float amount = 1; // Raise: meters, negative to lower. Hole: cut, or 0 and less to fill. Grow: -1 to 1, less or more of what covers the ground. The others: 0 to 1, the part of the way in one call.
        float height = 0; // Flatten: the height to reach.
        int layer = 0;    // Paint.
    };
    void apply(const Brush& brush);
    // Brings the ground to the height of a line, in local meters: fully up to half from it, and less up to half + soft.
    // bridges: not where the ground is far below the line.
    void follow(const std::vector<Vec3>& line, float half, float soft, bool bridges);
    // Heights from a picture: black is 0, and white is top. 16 bits give smooth ground. Throws when it cannot be read.
    void fromImage(const std::string& file, float top);
    // Rain that carries soil down: valleys, gullies and flat ground below them. 100000 drops change a field of 128 cells clearly.
    void erode(int drops, uint32_t seed);
    // Soil on slopes steeper than this slides down, a little in each pass. It moves soil and takes none away.
    void slump(int passes, float degrees);
    // Replaces the heights with rolling hills from noise. width is the size of the largest hills in meters.
    void hills(uint32_t seed, float height, float width);
    // The same with mountains that have ridges, and lower land between them.
    void mountains(uint32_t seed, float height, float width);
    void paintBySlope(); // Rock on steep ground, earth below it, sand in the lowest places, grass elsewhere.
    // Plants: many copies of a few objects, standing on the ground. They follow the heights. They are not objects of the
    // level, so they do not count against its limit. Only their trunks are solid.
    struct Kind {
        int object = -1;               // Index in the level of the object that is copied, with its children. It can be hidden.
        float spacing = 3;             // Meters to the next plant of this kind.
        float smallest = .8f, largest = 1.25f; // Limits of the size, times the size of the object.
        float steep = .7f;             // The steepest ground, height for each meter.
        float distance = 400;          // Not drawn farther away. Plants shrink in the last part.
        float trunk = 0;               // Meters: the radius of the solid part, for plants of size 1, as high as the object. 0: nothing collides.
        float sway = 0;                // 0 to 0.5: how far the wind moves the top, as a part of the plant's height.
        float canopy = 0;              // Meters: how far its crown shades the ground around it, for plants of size 1. For the kinds below.
        // Above 0, the kind covers the ground by rules: so many for each square meter. It then has no plants in the list, see cover.hpp.
        float density = 0;
        float clump = 3, gather = .5f; // Meters of a group, and 0 to 1: how empty it is between two groups.
        std::array<float, 4> layers{1, 0, 0, 0}; // 0 to 1: how well it grows on each layer.
        float lowest = -4000, highest = 4000;    // Meters: the lowest and the highest ground, such as the shore for reeds.
        float shade = 0;               // -1: only in the open. 0: everywhere. 1: only under trees.
        uint32_t seed = 1;             // Another one gives other places.
        bool operator==(const Kind&) const = default;
    };
    struct Plant {
        float x, z, turn, size; // Local meters and radians.
        int kind;
        bool operator==(const Plant&) const = default;
    };
    static constexpr size_t mostKinds = 32, mostPlants = 200000;
    std::vector<Kind> kinds;
    std::vector<Plant> plants;
    Field<uint8_t> cover; // Empty, or how much the kinds that cover the ground grow at each point: 0 not at all, 128 as their rules say, 255 twice.
    // Adds plants inside a circle where the ground and the spacing permit. tries is 1 for a natural density and about 4 to
    // fill all gaps. The same seed on the same terrain gives the same plants. Returns the number added.
    size_t plant(int kind, float x, float z, float radius, float tries, uint32_t seed);
    size_t clear(int kind, float x, float z, float radius); // -1: every kind. Returns the number removed.
    // Gives every kind the object index that fn returns for its old one. Kinds that get -1 go away with their plants.
    template <class Fn> void remap(Fn fn) {
        std::vector<int> to;
        std::vector<Kind> kept;
        for (auto k : kinds) {
            k.object = fn(k.object);
            to.push_back(k.object < 0 ? -1 : int(kept.size()));
            if (k.object >= 0)
                kept.push_back(k);
        }
        std::erase_if(plants, [&](auto& p) { return to[p.kind] < 0; });
        for (auto& p : plants)
            p.kind = to[p.kind];
        kinds = std::move(kept);
    }
};
} // namespace engine
