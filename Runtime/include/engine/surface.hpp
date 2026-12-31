#pragma once
// Shapes that components make: the waves of Water, the ribbon of a Road, and what stands in for a Region that is far away.
#include "studio.hpp"
#include <functional>
#include <future>
#include <map>
#include <memory>
#include <mutex>
namespace engine {
// The waves of a Water component. water.sh has the same sum.
struct Waves {
    float height, length, speed, chop, surf, beachX, beachZ, spectrum;
    explicit Waves(const Component& water);
    std::array<float, 4> phases(double seconds) const;
    float at(float x, float z, double seconds) const; // Over the surface at rest.
};
Matrix waterPlace(const Matrix& pose); // The surface is the top of the object's box: this has its middle.
// Rings on one water, in a square around the player: the wave equation on a grid. As Tracks, the map repeats, so nothing moves in
// it when the player walks. At its edge the waves die out.
class Ripples {
  public:
    static constexpr int cells = 192;
    static constexpr float cell = .25f, width = cells * cell, speed = 3; // Meters, and meters per second.
    explicit Ripples(size_t object, Vec3 middle);
    void center(Vec3 at);
    // Something at the surface that moves: water goes down below what falls into it, and up in front of what swims.
    void push(Vec3 at, float radius, Vec3 velocity, float seconds);
    void step(float seconds);
    void look(int count, const std::function<bool(float x, float z)>& blocked); // The next cells: is something in the water there?
    float at(float x, float z) const { return sample(height, x, z); } // Over the other waves.
    float rise(float x, float z) const { return sample(rises, x, z); } // Meters per second.
    float middleX() const { return float(firstX + cells / 2) * cell; }
    float middleZ() const { return float(firstZ + cells / 2) * cell; }
    size_t object;            // The one with the Water.
    std::vector<float> height; // In rows along x.
    uint32_t version = 0;     // Another number when the heights are others.

  private:
    float sample(const std::vector<float>& of, float x, float z) const;
    void edges();
    std::vector<float> rises, open; // open: 0 where something still stands in the water.
    std::array<float, cells> keepX, keepZ;
    int firstX, firstZ, next = 0;
    bool calm = true;
};
// How high the surface is at a place. No value: that is beside the water, or deeper than its box.
std::optional<float> waterOver(const Component& water, const Matrix& pose, Vec3 at, double seconds);
// The current of a Water. Its picture shows the water from above: red goes along the object's x, green along its z, and 128 is still.
// These are meters per second in the world for full red and for full green. Without a picture there is only the first, in the
// direction of the field turn.
std::pair<Vec3, Vec3> flowAxes(const Component& water, const Matrix& pose);
Vec3 flowAt(const Component& water, const Image& picture, const Matrix& pose, Vec3 at); // picture: empty without one.
// Draws that picture: water that goes into the direction turn (radians) and around the ground, and all that stands in it and does not move.
// Throws when nothing can flow. shortcut: no plants, and no objects that follow points.
Image flowAround(const Level& level, size_t water, float turn);
using Ground = std::function<std::optional<float>(float x, float z)>; // Its height, where there is some.
std::vector<Vec3> pathThrough(std::span<const Vec3> points, bool loop, float step); // A smooth line with a place at least at each step.
// A ribbon through the points. bridges: where the points are over the ground it stays up there, with sides and a lower face.
std::vector<LitVertex> roadMesh(std::span<const Vec3> points, float width, bool loop, const Ground& ground, bool bridges = false, float clearance = .03f);
// The surface of a River at a place, and where it goes in meters per second. No value: that is beside or below it.
struct Current {
    float height;
    Vec3 flow, slope; // slope: how much higher it is for each meter along x and z.
};
std::optional<Current> riverAt(const Component& river, std::span<const Vec3> way, Vec3 at);
std::vector<Vec3> riverWay(const Component& river, std::span<const Vec3> points);
// The mesh of an object with a Road, a Row, a River, a Cut, a Blend, Stairs or a Building, in the world. The objects inside it are the points, the holes or the shapes.
bool followsPath(const Object& object);
bool isHole(const Level& level, size_t object); // It cuts the object above it, which has a Cut, or is a part of its Blend. It does not show.
// Takes a closed shape out of a mesh. holes: triangles. One that is not convex takes out the box around it.
void cutHole(std::vector<LitVertex>& mesh, std::vector<LitVertex> hole);
std::vector<Vec3> pointsOf(const Level& level, std::span<const Matrix> poses, size_t object);
std::vector<LitVertex> stairsMesh(const Component& stairs, const Matrix& pose);
std::vector<LitVertex> latheMesh(const Component& lathe, const Matrix& pose);
// The rooms of a dungeon, on a floor of squares. Each room can be reached from each other one, and the first is in the middle.
struct RoomPlan {
    struct Room {
        int x, z, wide, deep;
    };
    int wide, deep;
    float side; // Meters of a square.
    std::vector<char> open; // One for each square, in rows along x.
    std::vector<Room> rooms;
    bool at(int x, int z) const { return x >= 0 && z >= 0 && x < wide && z < deep && open[size_t(z * wide + x)]; }
};
RoomPlan roomPlan(const Component& rooms, Vec3 size);
std::vector<LitVertex> roomsMesh(const Component& rooms, int part, const Matrix& pose); // part: 0 walls, 1 floor, 2 ceiling.
// The Building or the Rooms of an object. One in a part of it is of the object above, see wholeOf.
const Component* partsOf(const Object& object);
const Component* wholeOf(const Level& level, const Object& part); // Null: it is not a part of another one.
std::vector<LitVertex> buildingMesh(const Component& building, int part, const Matrix& pose); // part: 0 walls, 1 roof, 2 glass, 3 floors.
std::vector<LitVertex> blendMesh(const Level& level, std::span<const Matrix> poses, size_t object); // Without shapes: empty.
std::vector<LitVertex> pathMesh(const Level& level, std::span<const Matrix> poses, size_t object);
size_t levelGround(Level& level, size_t road); // Makes the terrains level under a Road, or digs the bed of a River. Returns how many changed.
struct StandIn {
    std::vector<LitVertex> mesh; // In the level's own place.
    Image colors;                // One pixel for each color.
};
bool onlyPlace(const Object& object); // Its box says where something is, and does not show: RoomLight, Echo and Mist.
// What the stand-ins of many levels have in common, so that it is read and made only once. For all threads.
class StandInParts {
    std::mutex lock;
    std::map<std::string, std::shared_future<Color>> means;
    std::map<std::string, std::shared_future<std::pair<DetailedMesh, float>>> meshes;
    const std::shared_future<Color>& startMean(const std::string& texture); // Makes it, unless a thread did or does.
    const std::shared_future<std::pair<DetailedMesh, float>>& startMesh(const std::string& model);

  public:
    void prepare(const Object& object) { startMean(object.material.texture), startMesh(object.model); } // Without waiting for other threads.
    Color mean(const std::string& texture) { return startMean(texture).get(); }
    const std::pair<DetailedMesh, float>& mesh(const std::string& model) { return startMesh(model).get(); } // And how far it reaches from its middle.
};
StandIn standIn(const Level& level, StandInParts& parts); // Few triangles, without small things. Empty when nothing is large.
} // namespace engine
