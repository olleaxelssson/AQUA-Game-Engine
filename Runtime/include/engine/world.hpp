#pragma once
// Larger worlds: loads the levels of Region components while the player comes near, and takes them out again.
#include "sound.hpp"
namespace engine {
// Where a player stopped, in a text file (PROGRESS1). It has no level: only what changed since the level's start.
struct Progress {
    struct Part { // The level itself, or one of its regions.
        std::vector<Physics::Pose> poses; // Of each object. Empty: the player has not been there.
        Components::Memory memory;
        std::pair<Vec3, Vec3> ground{}; // Of a region: what stands there must not fall while it is away.
        std::string file{};             // Of a region.
        struct Row {
            uint64_t id;
            std::string name;
            std::vector<std::string> types; // Of its components.
        };
        std::vector<Row> rows{}; // What each object was, for fit(). Empty: a file of an older version.
    };
    std::string game, level; // Game::stamp, and the level's file name.
    Vec3 feet{}, home{};     // home: where the player came into the level.
    float yaw = 0;
    std::map<std::string, float> kept;
    Part own;
    std::vector<Part> regions; // In the order of the Region components.
    std::vector<int> copies;   // What each one that a script made is a copy of. They follow the level's objects in `own`.
    std::vector<size_t> sizes; // How many objects each of them has.
    std::vector<Progress> left; // Levels that stay as the player left them, without kept values.
    void save(const std::filesystem::path& file) const; // The earlier file stays when this fails.
    std::string text() const;
    static Progress read(const std::string& text);
    static Progress load(const std::filesystem::path& file); // Throws for a file that is not complete.
};
std::vector<int> addCopy(Level& level, int root); // At the end, with all below it and with the same names. Returns the new ones.
// Before the Components: puts the bodies of these objects, which can move, where they were.
void placeBodies(Physics& physics, const Level& level, const std::vector<size_t>& objects, const std::vector<Physics::Pose>& poses, const std::set<size_t>& fresh = {});
// A region's objects join the running level, moved by the position of the object with the Region component. Its lights, sky
// and own regions are not used. What moved, vanished or was switched stays so for as long as this object lives.
// Object indexes stay the same while a region is loaded. After it, they are empty groups that later regions use again.
// It also makes the copies that scripts ask for. One of an object of a region stays when the region goes, but is not saved.
class Regions {
    struct Data;
    std::unique_ptr<Data> data;

  public:
    // level is the one to draw, and all the others were made from it. All must outlive this.
    Regions(Level& level, Physics& physics, Components& parts, Sounds& sounds, Jobs& jobs);
    ~Regions();
    // Between steps, once each frame. at: the first player. Those of SecondPlayer count too. Returns true when level changed: call Lighting::request.
    // wait: load everything in reach now, for the start of a level.
    bool update(Vec3 at, bool wait = false);
    std::vector<Progress::Part> remember() const;
    void restore(const std::vector<Progress::Part>& parts); // Before the first update.
    // Progress::copies, and the objects that are those copies. When the level was made with addCopy, say so before the first update.
    std::pair<std::vector<int>, std::vector<size_t>> copies() const;
    std::vector<size_t> sizes() const; // Progress::sizes.
    void restoreCopies(const std::vector<int>& roots);
    size_t own() const; // Objects of the level itself: the first ones.
    size_t loaded() const;
    size_t waits() const; // How often the player was too fast, so that the game had to wait for a region.
};
// The running level as it is now: its file, objects, copies and regions. own: how many objects it had when it began to run.
Progress progressOf(const std::string& level, size_t own, const Physics& physics, Components& parts, const Regions* regions);
// The progress for a level that changed since then: its objects are found again by their id, or by their name, and their
// components by type. New ones begin as the level has them. Without rows it stays as it is. Before addCopies.
Progress fit(const Level& level, Progress progress);
void addCopies(Level& level, const Progress& progress); // Before the Physics. Throws when the progress is of another level.
void placeBodies(Physics& physics, const Level& level, const Progress& progress);
bool hasRegions(const Level& level);
} // namespace engine
