#pragma once
// Play that is written down and done again: the keys of each step, where the player was each second, and the kept numbers at the
// end. AQUA records it, and checks later that a level still goes the same way after a change.
#include <engine/component.hpp>
#include <engine/flat.hpp>
#include <engine/interface.hpp>
#include <engine/simulation.hpp>
#include <engine/world.hpp>
#include <filesystem>
namespace engine {
struct PlayMoment { // What the player does in one step.
    enum : uint16_t { Run = 1 << 7, Jump = 1 << 8, Hold = 1 << 9, Skip = 1 << 10 }; // Below them a bit for each Act. Hold: the jump key is down.
    float side = 0, ahead = 0, yaw = 0, pitch = 0; // -1 to 1, and radians.
    uint16_t keys = 0;
    bool operator==(const PlayMoment&) const = default;
};
PlayMoment led(PlayMoment moment, const Components& parts); // With the way of Components::go when no key says one, and the keys of Components::tap. As keys, so that a record has it too.
struct PlayPerson { // Who walks in a level that plays.
    Physics& sim;
    Components& parts;
    Character& body;
    FlatPlayer* flat; // In a 2D level.
    Vec3 &velocity, &home;
};
bool fellOut(const Physics& sim, const Level& level, Vec3 feet, Vec3 home); // Far below where the player came in, and not above a terrain.
struct PlayTurn { // What all players do in one step.
    std::array<PlayMoment, 4> who{}; // The first player, and those of the SecondPlayers.
    std::vector<ScreenTouch> touches{};
    std::optional<Pointer> click{}; // In the world, for scripts. In this step only.
    std::array<uint16_t, 4> used{}; // For Match: the number of the moment that counts here, of each guest.
};
struct PlayExtra {
    std::vector<std::string> keys{}; // Their names by Act, for hints. Empty: those of AQUA.
    std::optional<Vec3> way{};       // In place of side and ahead, in meters per second.
};
// One whole step of a level with a player. Returns how much the camera turns by itself.
std::array<float, 2> playMoment(PlayPerson who, const PlayMoment& moment, float seconds, const PlayExtra& extra = {});
std::array<float, 2> playTurn(PlayPerson who, const PlayTurn& turn, float seconds, const PlayExtra& extra = {}); // The same with the others.
struct PlayRecord {
    static constexpr size_t rate = size_t(1 / FixedClock<>::step + .5); // Steps in a second.
    static constexpr size_t most = rate * 60 * 10;                    // Ten minutes.
    std::string level; // Its file, from the folder of the project.
    Vec3 start{};      // The feet.
    float yaw = 0;
    std::vector<PlayMoment> moments;
    std::map<size_t, std::vector<ScreenTouch>> touches; // Before the step with this number.
    std::map<size_t, Pointer> clicks; // In the world: the step in which the button goes down.
    std::vector<std::string> names; // Of the level's objects, for touches. Empty: not known.
    std::vector<Vec3> places; // Of the feet, after each second.
    std::map<std::string, float> kept; // At the end, without the settings of the player.
    PlayTurn turn(size_t step) const; // What the player did in it.
    void add(const PlayMoment& moment, Vec3 feet); // After the step.
    void meet(const Level& level); // At the beginning: these are its objects.
    void fit(const Level& level);  // Before it plays again: the level can have other objects before the touched ones.
    void save(const std::filesystem::path& file) const; // Keeps the old file when it fails.
    static PlayRecord load(const std::filesystem::path& file);
};
struct PlayWorld { // A level that plays without a picture or sound.
    Level shown; // With its regions.
    Physics sim;
    Components parts{sim};
    Sounds quiet{shown, false};
    Jobs jobs;
    Regions regions{shown, sim, parts, quiet, jobs};
    std::optional<FlatPlayer> flat;
    std::optional<Character> body;
    Vec3 velocity{}, home;
    PlayWorld(const Level& level, Vec3 start);
    void step(const PlayTurn& turn);
};
void playByNumbers(); // Behaviour::any gives the same numbers from here on. Call it before the level starts, to record and to check.
// Plays it in this level, as fast as it goes. Empty: all is as it was. Else what differs first.
std::string checkPlay(PlayRecord record, const Level& level);
} // namespace engine
