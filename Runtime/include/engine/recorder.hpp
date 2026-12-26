#pragma once
// Remembers how each step of play was, so that one can look back. It only reads: the game goes on as if it was not there.
#include "component.hpp"
#include <deque>
namespace engine {
class Recorder {
  public:
    static constexpr size_t none = size_t(-1);
    struct Moment { // How all was after a step.
        std::vector<Matrix> poses; // Objects with a number after these came later.
        std::set<size_t> hidden;
        std::set<int> channels; // That are on.
        std::map<std::string, float> kept;
        std::map<size_t, Motion> motions; // Clips. They hold only what was not at rest.
        Camera eye;
    };
    struct Event {
        enum Kind : uint8_t { Channel, Kept, Shown, Clip, Touch, Sound, Thought, Log, Count };
        Kind kind;
        size_t step;
        size_t object = none, other = none; // Who did it, or none. other: what it touched, or showed.
        float value = 0; // Channel: its number, below 0 when it goes off. Kept: the value. Shown, Touch: 1 or 0. Thought: the part of its Brain. Log: the severity.
        std::string text{}; // Kept: the name. Clip: the clip. Log: the line.
    };
    explicit Recorder(size_t bytes = 128 << 20) : limit(bytes) {} // Over this, the oldest go. It keeps at least the last 120 steps.
    void add(Components& world, const Camera& eye); // After each step, with the same Components each time.
    bool empty() const { return frames.empty(); }
    size_t first() const { return begin; } // The numbers of the steps that it still has.
    size_t last() const { return begin + frames.size() - 1; }
    Moment at(size_t step) const; // Throws for a step that it does not have.
    const std::deque<Event>& events() const { return all; }
    size_t bytes() const { return used; }

  private:
    struct Frame { // What changed since the one before. The first of each `apart` has everything.
        struct Moved {
            uint32_t object;
            std::array<float, 12> m; // Without the last row, which is always 0 0 0 1.
        };
        size_t objects = 0;
        std::vector<Moved> moved;
        std::optional<std::set<size_t>> hidden;
        std::optional<std::set<int>> channels;
        std::optional<std::map<std::string, float>> kept;
        std::map<size_t, Motion> motions; // Always all.
        Camera eye;
        bool whole = false;
        size_t bytes = 0;
    };
    static constexpr size_t apart = 120;
    size_t limit, used = 0, begin = 0;
    std::deque<Frame> frames;
    std::deque<Event> all;
    Moment now;
    std::vector<Matrix> poses;
    std::vector<Happening> fresh;
    std::map<std::string, std::pair<size_t, size_t>> counts; // Kept numbers: the step of their last event, and its place counted from the first ever.
    size_t dropped = 0; // Events.
    std::map<size_t, int> thoughts;
    uint64_t lines = 0;
};
} // namespace engine
