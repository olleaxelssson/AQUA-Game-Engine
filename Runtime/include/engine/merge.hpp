#pragma once
// What differs between two versions of a level, and joining two versions that began from the same one. Objects are the same
// when they have the same Object::id.
#include "studio.hpp"
namespace engine {
struct LevelChange {
    enum class Kind : uint8_t { Added, Removed, Changed, Scene } kind = Kind::Changed; // Scene: of the level itself, without an object.
    uint64_t id = 0;
    std::string name;
    std::vector<std::string> fields; // Such as "position" and "Lamp power".
};
std::vector<LevelChange> compareLevels(const Level& from, const Level& to);
struct MergedLevel {
    Level level;
    std::vector<std::string> conflicts; // What both sides changed in another way. The value of ours is in the level.
};
// Takes every change of both sides, field by field. ours decides the order of the objects.
MergedLevel mergeLevels(const Level& base, const Level& ours, const Level& theirs);
// Makes this one object of the level as it is in other: changed, new or gone. Its children stay as they are.
void takeObject(Level& level, const Level& other, uint64_t id);
// For version control: joins files and writes the result over ours. place is where the file belongs, because the paths in it
// start there. Returns the conflicts.
std::vector<std::string> mergeFiles(const std::filesystem::path& base, const std::filesystem::path& ours, const std::filesystem::path& theirs, const std::filesystem::path& place);
// Makes the Git repository of this folder use `program --merge` for levels and prefabs. Throws when there is none.
void mergeWithGit(const std::filesystem::path& folder, const std::filesystem::path& program);
} // namespace engine
