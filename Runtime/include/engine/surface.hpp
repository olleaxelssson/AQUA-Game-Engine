#pragma once
// Shapes that components make: the waves of Water, the ribbon of a Road, and what stands in for a Region that is far away.
#include "studio.hpp"
#include <functional>
#include <future>
namespace engine {
// The waves of a Water component. water.sh has the same sum.
struct Waves {
    float height, length, speed;
    explicit Waves(const Component& water);
    std::array<float, 4> phases(double seconds) const;
    float at(float x, float z, double seconds) const; // Over the surface at rest.
};
Matrix waterPlace(const Matrix& pose); // The surface is the top of the object's box: this has its middle.
// How high the surface is at a place. No value: that is beside the water, or deeper than its box.
std::optional<float> waterOver(const Component& water, const Matrix& pose, Vec3 at, double seconds);
// A ribbon through the points. ground: the height of the ground at x and z, where there is some.
std::vector<LitVertex> roadMesh(std::span<const Vec3> points, float width, bool loop, const std::function<std::optional<float>(float x, float z)>& ground);
struct StandIn {
    std::vector<LitVertex> mesh; // In the level's own place.
    Image colors;                // One pixel for each color.
};
StandIn standIn(const Level& level); // Few triangles, without small things. Empty when nothing is large.
} // namespace engine
