#pragma once
// Private to Engine::Runtime. The way of a sound around walls and through doors, on a coarse grid of the level.
#include <cstdint>
#include <engine/component.hpp>
#include <map>
#include <optional>
#include <unordered_map>
#include <vector>
namespace engine {
class SoundWays {
    static constexpr float size = .75f; // Meters of a cell: a door is never narrower.
    std::unordered_map<uint64_t, uint8_t> cells; // For the three ways up from a cell: 1, 4, 16 known, 2, 8, 32 open.
    std::map<size_t, std::optional<Physics::Box>> doors; // Walls that can move, and where they were.
    size_t objects = 0;
    double cleared = 0;

  public:
    static bool wall(Components& world, Vec3 from, Vec3 to, size_t without = SIZE_MAX); // Something that keeps sound out is between them.
    // Once each update, before find: forgets what is not true any more, as a door moved. True: then find all ways again.
    bool look(Components& world, double seconds);
    void clear() { cells.clear(), doors.clear(), objects = 0; }
    struct Way {
        std::vector<Vec3> bends; // From the ear to the sound, without these two.
        float length = 0, turn = 0; // Meters, and radians of all bends together.
        bool stands(Components& world, Vec3 ear, Vec3 sound, size_t object);
        void measure(Vec3 ear, Vec3 sound);
    };
    enum class Found { Yes, No, Later }; // Later: it looked at enough of the level for one frame. Call it again.
    // most: meters of the way. flat: the axis that a 2D level does not have, 0 to 2, or -1.
    Found find(Components& world, Vec3 ear, Vec3 sound, size_t object, float most, int flat, Way& out);
};
} // namespace engine
