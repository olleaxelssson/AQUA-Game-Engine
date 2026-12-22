#pragma once
// Larger worlds: loads the levels of Region components while the player comes near, and takes them out again.
#include "sound.hpp"
namespace engine {
// A region's objects join the running level, moved by the position of the object with the Region component. Its lights, sky
// and own regions are not used. What moved, vanished or was switched stays so for as long as this object lives.
// Object indexes stay the same while a region is loaded. After it, they are empty groups that later regions use again.
class Regions {
    struct Data;
    std::unique_ptr<Data> data;

  public:
    // level is the one to draw, and all the others were made from it. All must outlive this.
    Regions(Level& level, Physics& physics, Components& parts, Sounds& sounds, Jobs& jobs);
    ~Regions();
    // Between steps, once each frame. at: the player. Returns true when level changed: call Lighting::request.
    // wait: load everything in reach now, for the start of a level.
    bool update(Vec3 at, bool wait = false);
    size_t loaded() const;
    size_t waits() const; // How often the player was too fast, so that the game had to wait for a region.
};
bool hasRegions(const Level& level);
} // namespace engine
