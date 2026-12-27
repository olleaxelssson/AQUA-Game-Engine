#pragma once
// Light that bounces in a room: the component RoomLight. The CPU follows rays from points in the box, so the walls light each other
// and the sky only comes in through openings. Lighting runs it on a job, again when something near the room changes.
#include "studio.hpp"
#include <map>
namespace engine {
struct Room {
    size_t object;
    Vec3 low, high;
    float spacing; // Meters between points. More when the box would have too many.
    bool mirror;   // Smooth things show the room.
    float strength;
    bool outdoors = false; // The box goes along with the camera, and its edge is soft.
};
std::vector<Room> roomsOf(const Level& level, std::span<const Matrix> poses, Vec3 eye); // The nearest, at most mostRooms.
constexpr size_t mostRooms = 4;
struct RoomLight {
    static constexpr int wide = 126, tall = 64, blurs = 6; // Of the mirror. Blur k is for roughness k / 5.
    int size[3];
    // For each point and each of red, green and blue: a, x, y, z. The light on a surface there is a + dot(xyz, normal).
    std::vector<float> points;
    // For each point: how far a wall is on the way to the next one, in parts of that way. To less x, y and z, and to more. 1: none.
    std::vector<float> walls;
    std::vector<float> sees; // For each point: 1 when it sees the middle, so that the mirror is right there.
    std::vector<float> mirror; // rgb, seen from the middle, with the directions of Environment. Empty: none.
};
struct RoomFiles { // What was read, for the next time.
    std::map<std::string, std::vector<LitVertex>> meshes;
    std::map<std::string, Color> means;
};
RoomLight lightRoom(const Room& room, const Level& level, std::span<const Matrix> poses, std::span<const Light> lights, const Environment& sky, RoomFiles& files);
// A number that changes when the light in the room can change.
uint64_t roomState(const Room& room, const Level& level, std::span<const Matrix> poses, std::span<const Light> lights);
} // namespace engine
