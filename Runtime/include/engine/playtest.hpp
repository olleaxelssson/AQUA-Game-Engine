#pragma once
// Play that is written down and done again: the keys of each step, where the player was each second, and the kept numbers at the
// end. AQUA records it, and checks later that a level still goes the same way after a change.
#include <engine/component.hpp>
#include <engine/flat.hpp>
#include <engine/simulation.hpp>
#include <filesystem>
namespace engine {
struct PlayMoment { // What the player does in one step.
    enum : uint16_t { Run = 1 << 7, Jump = 1 << 8, Hold = 1 << 9, Skip = 1 << 10 }; // Below them a bit for each Act. Hold: the jump key is down.
    float side = 0, ahead = 0, yaw = 0, pitch = 0; // -1 to 1, and radians.
    uint16_t keys = 0;
    bool operator==(const PlayMoment&) const = default;
};
struct PlayPerson { // Who walks in a level that plays.
    Physics& sim;
    Components& parts;
    Character& body;
    FlatPlayer* flat; // In a 2D level.
    Vec3 &velocity, &home;
};
// One whole step of a level with a player. Returns how much the camera turns by itself.
std::array<float, 2> playMoment(PlayPerson who, const PlayMoment& moment, float seconds);
struct PlayRecord {
    static constexpr size_t rate = size_t(1 / FixedClock<>::step + .5); // Steps in a second.
    static constexpr size_t most = rate * 60 * 10;                    // Ten minutes.
    std::string level; // Its file, from the folder of the project.
    Vec3 start{};      // The feet.
    float yaw = 0;
    std::vector<PlayMoment> moments;
    std::vector<Vec3> places; // Of the feet, after each second.
    std::map<std::string, float> kept; // At the end, without the settings of the player.
    void add(const PlayMoment& moment, Vec3 feet); // After the step.
    void save(const std::filesystem::path& file) const; // Keeps the old file when it fails.
    static PlayRecord load(const std::filesystem::path& file);
};
void playByNumbers(); // Behaviour::any gives the same numbers from here on. Call it before the level starts, to record and to check.
// Plays it in this level, as fast as it goes. Empty: all is as it was. Else what differs first.
std::string checkPlay(const PlayRecord& record, const Level& level);
} // namespace engine
