#pragma once
// A height field with four painted surface layers. An Object whose model is "@terrain" holds one. Treat a Terrain in a
// level as read-only: to change it, copy it, edit the copy and store the copy. Undo then keeps the old one, and the
// renderer uploads only the parts that differ.
#include "runtime.hpp"
#include <array>
#include <optional>
#include <string>
#include <vector>
namespace engine {
struct LitVertex;
struct Terrain {
    struct Layer {
        Color color = 0xffffff;
        std::string texture; // Multiplies the color. Empty: the color alone.
        float tile = 4;      // Meters that one copy of the texture covers.
        bool operator==(const Layer& o) const {
            return color.r == o.color.r && color.g == o.color.g && color.b == o.color.b && texture == o.texture && tile == o.tile;
        }
    };
    int cells = 128;  // Along each side: 32, 64, 128 or 256.
    float size = 128; // Meters along each side, 8 to 4096. The middle is at the object's origin.
    std::vector<float> heights;                  // (cells + 1)^2 meters, row by row along +Z, each row along +X.
    std::vector<std::array<uint8_t, 4>> weights; // The share of each layer at the same points. Each sums to 255.
    std::array<Layer, 4> layers;                 // Grass, earth, rock and sand to start with.

    explicit Terrain(int cells = 128, float size = 128); // Flat, all in the first layer.
    void validate() const;
    float height(float x, float z) const; // Local meters. Positions outside use the nearest edge.
    // The distance to the surface in lengths of ray, from local eye along ray.
    std::optional<float> raycast(Vec3 eye, Vec3 ray) const;
    // Triangles of part of the field, in cells. The texture coordinates go from 0 to 1 over the whole field.
    std::vector<LitVertex> mesh(int x, int z, int width, int depth) const;
    std::vector<LitVertex> mesh() const;

    struct Brush {
        enum class Kind : uint8_t { Raise, Smooth, Flatten, Paint } kind = Kind::Raise;
        float x = 0, z = 0, radius = 5; // Local meters. The effect fades towards the radius.
        float amount = 1; // Raise: meters, negative to lower. The others: 0 to 1, the part of the way in one call.
        float height = 0; // Flatten: the height to reach.
        int layer = 0;    // Paint.
    };
    void apply(const Brush& brush);
    // Replaces the heights with rolling hills from noise. width is the size of the largest hills in meters.
    void hills(uint32_t seed, float height, float width);
    void paintBySlope(); // Rock on steep ground, earth below it, sand in the lowest places, grass elsewhere.
};
} // namespace engine
