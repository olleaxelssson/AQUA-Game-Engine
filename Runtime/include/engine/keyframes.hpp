#pragma once
// Keyframe animation for any object and those below it. An .anim file is a text file with the places where the object is at some
// times. They count from where the object stands in the level, so one file fits many objects.
//
//   length 2
//   key 0 move 0 0 0 turn 0 0 0 scale 1 1 1 smooth
//   key 1 move 0 2 0 turn 0 180 0 scale 1 1 1 hold      meters, degrees; then the way to the next key: smooth, straight, hold,
//                                                         in (starts slowly), out (ends slowly), over (goes too far and comes back), bounce,
//                                                         spring (goes around it, less and less)
//                                                         or curve .4 0 .2 1 (two handles, each a part of the time and a part of the way, as in CSS)
//   object Arm/Hand                                      the keys after this are for the object Hand in Arm in the object
//   key 0 move 0 0 0 turn 0 0 0 scale 1 1 1 smooth
#include <engine/math.hpp>
#include <array>
#include <string>
namespace engine {
struct Keyframes {
    enum class Way : uint8_t { Smooth, Straight, Hold, In, Out, Over, Bounce, Curve, Spring, Count };
    struct Key {
        float time = 0;
        Vec3 move, turn, scale{1, 1, 1}; // turn in radians, added to the object's rotation. scale is multiplied.
        Way way = Way::Smooth;
        std::array<float, 4> curve{.4f, 0, .2f, 1}; // The handles of Curve: time and part of the way, of the first and the second.
        float along(float t) const; // The part of the way to the next key, for the part of the time.
    };
    float length = 2;
    std::vector<Key> keys; // In order of time.
    struct Part;
    std::vector<Part> parts; // Of objects below it.
    std::vector<Key>& of(const std::string& path); // The keys of a part, which is new when it is missing. Empty: keys.
    void flow(size_t key); // The motion goes through this key and does not stop there. The ways to it and from it become curves.
    Key sample(float time) const; // Before the first key and after the last one it stands still.
    Transform pose(const Transform& home, float time) const;
    // Changes the key at this time, or adds one, so that the object is at `pose` then. Returns its place in the list.
    size_t set(const Transform& home, float time, const Transform& pose);
    std::string text() const;
    static Keyframes parse(const std::string& text, const std::string& file = "animation");
    static Keyframes load(const std::filesystem::path& file);
    void save(const std::filesystem::path& file) const; // Keeps the old file when it fails.
};
struct Keyframes::Part {
    std::string path; // Names from the object down, with / between them.
    Keyframes keys;   // With the same length.
};
} // namespace engine
