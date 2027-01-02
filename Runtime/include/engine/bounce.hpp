#pragma once
// Light that bounces in a room: the component RoomLight. The CPU follows rays from points in the box, so the walls light each other
// and the sky only comes in through openings and between leaves. Lighting runs it on a job, again when something near the room changes.
#include "studio.hpp"
#include "terrain.hpp"
#include <map>
#include <optional>
namespace engine {
struct Room {
    size_t object;
    Vec3 low, high;
    float spacing; // Meters between points. More when the box would have too many.
    bool mirror;   // Smooth things show the room.
    float strength;
    bool outdoors = false; // The box goes along with the camera, and its edge is soft.
    bool bake = false;
    Vec3 eye{};
    float pixelSlope=0, pixelWidth=0; // Perspective metres per metre, or orthographic metres per pixel.
};
constexpr size_t mostRooms = 4, naturalRoom = SIZE_MAX; // naturalRoom: the object of the box that PostSettings::natural makes.
// The nearest, at most mostRooms, and then the one of PostSettings::natural. follow: what boxes outdoors go along with, or the eye.
std::vector<Room> roomsOf(const Level& level, std::span<const Matrix> poses, Vec3 eye, std::optional<Vec3> follow = {});
struct RoomLight {
    static constexpr int wide = 126, tall = 64, blurs = 6; // Of the mirror. Blur k is for roughness k / 5.
    int size[3];
    // For each point and each of red, green and blue: a, x, y, z. The light on a surface there is a + dot(xyz, normal).
    std::vector<float> points;
    // For each point: how far a wall is on the way to the next one, in parts of that way. To less x, y and z, and to more. 1: none.
    std::vector<float> walls;
    std::vector<float> sees; // For each point: 1 when it sees the middle, so that the mirror is right there. Of naturalRoom: 1 when walls make a corner near it.
    // Legacy AQUAGI02 projection dimensions.
    static constexpr int side = 128, charts = 6;
    std::vector<float> atlas; // AQUAGI03 stores one metadata page then 256² RGB + chart ID.
    std::vector<float> mirror; // rgb, seen from the middle, with the directions of Environment. Empty: none.
};
struct PlantShape { // The surface of a model that plants show, in up to 10 parts along its longest side.
    struct Clump {
        Vec3 at;
        float area; // Square meters, one side.
    };
    std::vector<Clump> clumps;
};
struct RoomFiles { // What was read, for the next time.
    std::map<std::string, PlantShape> plants;
    std::map<std::string, std::vector<LitVertex>> meshes;
    std::map<std::string, Color> means;
    struct LayerImage {
        Image image;
        std::array<float,4> mean;
        struct Mip { int width,height; size_t offset; };
        std::vector<Mip> levels;
    };
    std::map<std::string,LayerImage> layers; // Shared across sectors of one bake.
};
// plantLimit: as Lighting::plantLimit.
RoomLight lightRoom(const Room& room, const Level& level, std::span<const Matrix> poses, std::span<const Light> lights, const Environment& sky, RoomFiles& files, size_t plantLimit = Terrain::mostPlants);
struct GroundState { // Of one terrain near a room. It takes a while, so it is kept until the terrain is another one.
    std::shared_ptr<const Terrain> of;
    Matrix pose;
    size_t limit = 0;
    uint64_t state = 0;
};
// A number that changes when the light in the room can change. known: by the object, for the next time with the same room.
uint64_t roomState(const Room& room, const Level& level, std::span<const Matrix> poses, std::span<const Light> lights, size_t plantLimit = Terrain::mostPlants, std::map<size_t, GroundState>* known = nullptr);
std::vector<Object> bakeWorldLighting(const Level& level, const std::string& path);
void applyWorldLighting(Level& level, std::vector<Object> volumes);
Object bakeSceneLight(const Level& level, const std::string& path);
RoomLight readSceneLight(const std::string& path);
} // namespace engine
