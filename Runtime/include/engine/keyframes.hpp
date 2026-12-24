#pragma once
// Keyframe animation for any object. An .anim file is a text file with the places where the object is at some times. They count
// from where the object stands in the level, so one file fits many objects.
//
//   length 2
//   key 0 move 0 0 0 turn 0 0 0 scale 1 1 1 smooth
//   key 1 move 0 2 0 turn 0 180 0 scale 1 1 1 hold      meters, degrees; then the way to the next key: smooth, straight, hold,
//                                                         in (starts slowly), out (ends slowly), over (goes too far and comes back) or bounce
#include <engine/math.hpp>
#include <string>
namespace engine {
struct Keyframes {
    enum class Way : uint8_t { Smooth, Straight, Hold, In, Out, Over, Bounce, Count };
    struct Key {
        float time = 0;
        Vec3 move, turn, scale{1, 1, 1}; // turn in radians, added to the object's rotation. scale is multiplied.
        Way way = Way::Smooth;
    };
    float length = 2;
    std::vector<Key> keys; // In order of time.
    Key sample(float time) const; // Before the first key and after the last one it stands still.
    Transform pose(const Transform& home, float time) const;
    // Changes the key at this time, or adds one, so that the object is at `pose` then. Returns its place in the list.
    size_t set(const Transform& home, float time, const Transform& pose);
    std::string text() const;
    static Keyframes parse(const std::string& text, const std::string& file = "animation");
    static Keyframes load(const std::filesystem::path& file);
    void save(const std::filesystem::path& file) const; // Keeps the old file when it fails.
};
} // namespace engine
