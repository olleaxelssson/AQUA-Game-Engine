#pragma once
// Plants that cover the ground by rules: grass, ferns, reeds, twigs. A level keeps the rules and the brush strokes, not the plants. The
// same rules on the same land always give the same plants, for any part of it, so they are made where somebody looks.
#include "terrain.hpp"
#include <memory>
#include <span>
namespace engine {
struct CoverPlant {
    float x, z, turn, size; // As Terrain::Plant.
    int kind;
    float rank; // 0 to 1. Those with the lowest are the last to go, with distance and with less density: 30 % are all part of 60 %.
    bool operator==(const CoverPlant&) const = default;
};
struct CoverBlock { // Nothing grows in this round thing. Local meters.
    float x, z, wide, deep, turn; // Half as wide along its own X and Z.
    bool operator==(const CoverBlock&) const = default;
};
enum class CoverSays : uint8_t { Grows, Outside, Hole, Low, High, Steep, Layer, Shade, Trunk, Erased, Clump, Count };
inline constexpr const char* coverSays[]{"It grows here", "Outside the terrain", "A hole", "Too low", "Too high", "Too steep", "Not on this layer", "The shade does not suit it", "A trunk or a thing stands here", "Taken away with the brush", "A gap between two groups"};
class Cover {
  public:
    explicit Cover(std::shared_ptr<const Terrain> land);
    // Adds the plants of one kind whose cells begin in x0 <= x < x1 and z0 <= z < z1. Two parts that touch share none and miss none.
    void grow(int kind, float x0, float z0, float x1, float z1, std::span<const CoverBlock> blocks, std::vector<CoverPlant>& out) const;
    // How much of a kind grows at a place, 0 to 1, and what holds it back the most.
    std::pair<float, CoverSays> at(int kind, float x, float z) const;
    float shade(float x, float z) const; // Of the trees, 0 to 1. See Terrain::Kind::canopy.
    // True where the trees shade another part than in o, in this square.
    bool shadesChanged(const Cover& o, float x0, float z0, float x1, float z1) const;
    const std::shared_ptr<const Terrain>& terrain() const { return land; }

  private:
    std::shared_ptr<const Terrain> land;
    int side = 0; // Points of the shade along each side. 0: no trees that shade.
    float step = 1;
    std::vector<std::array<uint8_t, 2>> trees; // The shade, and a trunk.
};
} // namespace engine
