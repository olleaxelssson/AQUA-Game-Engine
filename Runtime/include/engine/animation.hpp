#pragma once
// Skeletal animation: clips from text files, blending, two-bone reach (inverse kinematics) and CPU skinning.
#include <engine/math.hpp>
#include <engine/studio.hpp>
#include <map>
#include <string>
namespace engine {
struct Joint {
    std::string name;
    int parent; // Earlier in the list. -1 for the root.
    Vec3 offset; // From the parent, with every joint unrotated.
};
struct Skeleton {
    std::vector<Joint> joints;
    int find(const std::string& name) const; // Throws when missing.
};
struct Pose {
    std::vector<Quat> turns; // One for each joint, relative to its parent.
    Vec3 root{};             // Moves the root joint.
    static Pose rest(const Skeleton& s) { return {std::vector<Quat>(s.joints.size()), {}}; }
};
Pose blend(const Pose& a, const Pose& b, float t);
struct WorldPose {
    std::vector<Quat> turns;
    std::vector<Vec3> points;
};
WorldPose solve(const Skeleton& skeleton, const Pose& pose, Vec3 position = {}, Quat turn = {});
// Bends the two joints above `end` so that it reaches target. The middle joint points towards pole, a world
// direction. position and turn place the skeleton, as in solve.
void reach(const Skeleton& skeleton, Pose& pose, Vec3 position, Quat turn, int end, Vec3 target, Vec3 pole, float weight = 1);

// Keyed joint angles. See Clip::load for the file format.
struct Clip {
    struct Key {
        float time;
        Vec3 value;
    };
    std::string name;
    float length = 1;
    bool loop = false;
    std::map<std::string, std::vector<Key>> tracks; // Degrees for each joint; "root" is a movement in meters.
    Pose sample(const Skeleton& skeleton, float time) const;
    // Text file. "clip NAME LENGTH [loop] [mirror]" starts a clip, "key TIME" a set of keys, and "JOINT X Y Z" sets a
    // joint's angles in degrees there. mirror: the keys cover the first half; the second repeats them with the
    // l_ and r_ joints exchanged. Errors name the line.
    static std::map<std::string, Clip> load(const std::filesystem::path& file);
    static std::map<std::string, Clip> parse(const std::string& text, const std::string& file = "clips");
};
struct Skin {
    std::vector<LitVertex> vertices; // Modelled in the bind pose.
    std::vector<std::array<uint8_t, 4>> joints;
    std::vector<std::array<float, 4>> weights; // Each sums to 1.
};
// Moves vertices from the bind pose to the current one. out keeps its memory between calls.
void deform(const Skin& skin, const WorldPose& bind, const WorldPose& now, std::vector<LitVertex>& out);
} // namespace engine
