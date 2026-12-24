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
using Ground = std::function<std::optional<float>(float x, float z)>; // Its height, where there is some.
std::vector<Vec3> pathThrough(std::span<const Vec3> points, bool loop, float step); // A smooth line with a place at least at each step.
// A ribbon through the points. bridges: where the points are over the ground it stays up there, with sides and a lower face.
std::vector<LitVertex> roadMesh(std::span<const Vec3> points, float width, bool loop, const Ground& ground, bool bridges = false);
// The mesh of an object with a Road or a Row, in the world. The objects inside it are the points.
bool followsPath(const Object& object);
std::vector<Vec3> pointsOf(const Level& level, std::span<const Matrix> poses, size_t object);
std::vector<LitVertex> pathMesh(const Level& level, std::span<const Matrix> poses, size_t object);
size_t levelGround(Level& level, size_t road); // Makes the terrains level under a Road. Returns how many changed.
struct StandIn {
    std::vector<LitVertex> mesh; // In the level's own place.
    Image colors;                // One pixel for each color.
};
bool onlyPlace(const Object& object); // Its box says where something is, and does not show: RoomLight and Echo.
StandIn standIn(const Level& level); // Few triangles, without small things. Empty when nothing is large.
} // namespace engine
