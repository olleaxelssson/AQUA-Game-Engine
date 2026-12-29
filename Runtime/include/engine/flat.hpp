#pragma once
// What a 2D level has on top of the shared engine: pictures in layers, maps of tiles and the way its player moves. The level
// lies in the plane z = 0, seen along +Z. See Level::plane.
#include "component.hpp"
#include <array>
namespace engine {
// The cells of a Tiles component, kept in its text. A cell has the number of its picture on the sheet plus 1, and 0 is empty.
// Cell 0, 0 has its lower left corner at the object, and is as large as the object's scale.
struct TileMap {
    static constexpr int most = 1 << 18, kinds = 4096; // Cells of a map, and numbers.
    int left = 0, bottom = 0, width = 0, height = 0;
    std::vector<uint16_t> cells; // Rows from the bottom up.
    TileMap() = default;
    explicit TileMap(const std::string& text); // Throws for a bad text.
    std::string text() const;                  // Without the empty edges.
    int at(int x, int y) const;
    void set(int x, int y, int tile); // Grows the map. Throws when it gets too large.
    struct Box {
        int x, y, width, height;
    };
    void fitEdges(const Component& tiles); // Gives each tile of its `edges` and `corners` the picture for the sides that are open.
    std::vector<Box> boxes() const; // Boxes that together cover each filled cell once.
};
// What is solid of a Tiles component. A slope fills its cell from below up to a line.
struct SolidTiles {
    std::vector<TileMap::Box> boxes;
    struct Slope {
        int x, y;
        float left, right; // How high the line is at the sides of the cell, 0 to 1.
        std::vector<Vec3> corners() const; // 3 or 4, around it.
    };
    std::vector<Slope> slopes;
    explicit SolidTiles(const Component& tiles);
};
// The object's Tiles or Sprite component, or null. Such an object shows pictures in place of its model.
const Component* findPicture(const Object& object);
const Component* findComponent(const Object& object, const char* type);
float sightOf(const Level& level); // How many meters the player sees: `far` of the farthest Camera, and 1800 or more.
// From the player's feet up to the middle of its object.
float overFeet(const Object& object, const Component& player, Plane plane);
float valueOf(const Component& component, const char* field, float otherwise);
// All pictures of a level, for Lighting::sprites. hidden: from Components. Cells outside a flat camera's view are left out.
std::vector<Sprites> sprites(const Level& level, std::span<const Matrix> poses, const Camera& camera, float aspect, const std::set<size_t>& hidden = {});
// Where a ray in the object's space goes through a picture, in lengths of the direction.
std::optional<float> hitPicture(const Object& object, const Component& picture, Vec3 origin, Vec3 direction);
// Around the parts of a Sprite's picture that are not clear, in the object's space, with what is solid at the left of the way.
// Holes count as solid. None: a picture that is clear, repeats or cannot be read.
std::vector<std::vector<Vec3>> pictureOutlines(const Object& object);
// A map of the free editor Tiled (.tmx): Tiles for each layer, Sprites for its pictures, and triggers for its
// rectangles. A layer with the property solid gets a body. Its picture files stay where they are.
struct TiledMap {
    std::vector<Object> objects;
    std::string left; // What did not come along, as sentences with ". " before each.
};
TiledMap importTiled(const std::filesystem::path& file);
// A map of Quake or of the free editor TrenchBroom (.map), for 3D: HandShapes for its brushes, triggers, lamps and named places.
// 32 of its units are a meter. Pictures come from its folder, or from a folder textures there or beside it.
TiledMap importQuake(const std::filesystem::path& file);
Level flatLevel(Plane plane); // An empty one, for a new scene: no lamp and no shadows.
// How the player of a 2D level moves: the values of the level's Player2D component, or their defaults.
class FlatPlayer {
    Plane plane;
    float speed, run, jump, gravity, width, height, late = 0, early = 0;
    int jumps, left = 0;
    bool thrown = false;

  public:
    float bottom; // Lower than this, the player fell out of the level.
    explicit FlatPlayer(const Level& level);
    void enter(std::optional<Character>& body, Physics& physics, Vec3 feet) const;
    float launch(float height) { return thrown = true, std::sqrt(2 * gravity * height); } // The speed up for that height, also without the jump key.
    // One step, like walk(). side and ahead: -1 to 1. From the side, ahead -1 with a jump goes down through a OneWay floor. held: the jump key is still down, which makes the jump higher.
    Vec3 walk(Character& body, Vec3 velocity, float side, float ahead, bool fast, bool jumped, bool held, float seconds);
};
} // namespace engine
