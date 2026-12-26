#pragma once
// Players that test a level by themselves: they walk and jump everywhere, and tell where they got stuck, fell out, met an error,
// and what they could not reach.
#include <engine/playtest.hpp>
#include <optional>
namespace engine {
struct Finding {
    enum class Kind : uint8_t { Stuck, Fell, Missed, Error, Slow, Count } kind;
    Vec3 at{};
    std::string object, text;     // object: its name, of Missed.
    std::optional<PlayRecord> how; // The keys that lead there. Not of Missed.
};
extern const std::array<const char*, size_t(Finding::Kind::Count)> findingNames;
struct Exploration {
    std::vector<Finding> found;
    std::vector<Vec3> places; // Where the feet have been, one for each cell.
    float seconds = 0;        // Of play.
    bool whole = false;       // Nothing was left to try.
    void save(const std::filesystem::path& file) const; // The recordings go beside it: <name> 1.play and on.
    static Exploration load(const std::filesystem::path& file);
};
// One player, from the Player start, for this many seconds of the game, as fast as it goes. The same seed does the same again.
// file: of the level, for the recordings. The findings are for checkPlay and for AQUA's 3D view.
Exploration explore(const Level& level, const std::string& file, unsigned seed, float seconds);
// Of many players: a thing is only Missed when nobody reached it, and faults at the same place are one.
Exploration joined(const std::vector<Exploration>& all);
} // namespace engine
