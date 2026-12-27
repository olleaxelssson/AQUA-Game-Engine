#pragma once
// Recorded play as a film sees it: also between two steps, for slow motion, and with a figure where the player is.
#include "component.hpp"
#include "sequence.hpp"
namespace engine {
struct TakeWalk { // Of the player.
    enum Way : uint8_t { Stands, Walks, Runs };
    Vec3 feet{};
    float yaw = 0;
    Way way = Stands, before = Stands;
    float since = 1; // Seconds that it goes this way.
    TakeWalk next(Vec3 to, float turn, float seconds) const;
};
struct TakeStep { // How all was after a step.
    std::vector<Matrix> poses;
    std::map<size_t, Motion> motions;
    Camera eye; // Of the player.
    TakeWalk walk;
};
// part: 0 is a, and 1 is b, exactly.
TakeStep between(const TakeStep& a, const TakeStep& b, float part);
class TakeFigure { // The object that shows the player. Its pivot is at the feet, or it is one of the engine's own shapes.
  public:
    TakeFigure() = default;
    TakeFigure(Level& level, const std::string& name, const std::function<std::vector<std::string>(size_t)>& clips); // Makes it visible. Throws when there is none.
    void put(const Level& level, TakeStep& step, float seconds) const; // seconds: of the play, for its clips.

  private:
    std::optional<size_t> object;
    std::string names[3]; // Of its clips, by Way. Empty: it has none.
};
Sequence::Place placesOf(const Level& level, const TakeStep& step); // For Sequence::sample. Both must live as long as it.
} // namespace engine
