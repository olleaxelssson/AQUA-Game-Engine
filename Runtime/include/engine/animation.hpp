#pragma once
// Skeletal animation: clips from text files, blending, two-bone reach (inverse kinematics) and CPU skinning. Also the
// characters of glTF files, which have their own bones and clips.
#include <engine/component.hpp>
#include <engine/math.hpp>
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

// The nodes and clips of a glTF file, in glTF's own space, except for what solve and travel give. Nodes can also move and change size, so this is not a Skeleton.
struct Rig {
    struct Node {
        Vec3 move;
        Quat turn;
        Vec3 scale{1, 1, 1};
        std::vector<float> shapes; // How much of each shape of its mesh. 0: nothing, 1: all.
    };
    enum class Part : uint8_t { Move, Turn, Scale, Shape };
    struct Track {
        size_t node;
        Part part;
        bool step, cubic;
        std::vector<float> times;
        std::vector<Quat> values; // One for each time. cubic: three, the value between its tangents. w is unused for Move and Scale. Shape: only x.
        size_t shape = 0;         // For Part::Shape.
    };
    struct Clip {
        std::string name; // Without spaces, so that a cutscene can name it.
        float length = 0;
        std::vector<Track> tracks;
        bool byHand = false; // A PoseClip can change it.
    };
    std::vector<Node> rest;
    std::vector<std::string> names; // Of the nodes. Empty: it has none.
    std::vector<int> parents;
    std::vector<size_t> order; // Parents first.
    std::vector<Clip> clips;
    std::vector<std::vector<std::string>> shapes; // Their names, by node.
    bool has(const std::string& shape) const;
    static std::shared_ptr<const Rig> load(const std::string& file); // Also takes a model key of the file.
    const Clip* find(const std::string& name) const;                 // Null when missing.
    // How far the bone goes in the next seconds, seen from the mesh. A clip that begins again goes on from where it was.
    Vec3 travel(const Motion& motion, size_t node, float seconds) const;
    // Each node, in the space of the skin: Z ahead of the file is behind here. Skips clips it does not have. blended gets the nodes with their shapes.
    std::vector<Matrix> solve(const Motion& motion = {}, std::vector<Node>* blended = nullptr) const;
    std::vector<Matrix> place(const std::vector<Node>& nodes) const; // As solve gives them.
    std::vector<Node> back(const std::vector<Matrix>& places, std::vector<Node> nodes) const; // And the other way. nodes: for their shapes.
    // The bone of the other side, by its name or its place. Itself for one in the middle.
    std::vector<size_t> pairs() const;
    std::vector<Node> mirrored(const std::vector<Node>& nodes) const; // Left and right change places.
    // Bends two bones, so that a point that goes with the second one is at the goal, or as near as they reach. A straight limb bends
    // to the hint. Returns how the second one turned.
    Quat bend(std::vector<Matrix>& places, size_t upper, size_t lower, Vec3 end, Vec3 goal, Vec3 hint) const;
    // The clips of another character for this one, by the names of the bones. Bones that this one does not have are left out.
    // Throws when fewer than three are the same.
    std::vector<Clip> borrow(const Rig& from) const;
    // They are in a file beside the character, which load reads too: "hero.glb.clips".
    static std::string borrowedFile(const std::string& character) { return character + ".clips"; }
};
// Gives a character the clips of another one. Returns how many. A clip that it took before under the same name changes.
size_t borrowClips(const std::string& character, const std::string& from);
struct RigSkin;
// A clip made by hand: whole poses at some times, and a smooth way between them that never goes past them. When the last pose is as
// the first, it goes on without a stop. The faces of characters are not in it.
struct PoseClip {
    struct Key {
        float time;
        std::vector<Rig::Node> nodes;
    };
    std::string name;
    float length = 1;
    std::vector<Key> keys; // In order of time. Never empty.
    std::vector<Rig::Node> at(const Rig& rig, float time) const;
    size_t set(float time, std::vector<Rig::Node> nodes); // Changes the key there, or adds one. Returns its place in the list.
    Rig::Clip clip(const Rig& rig) const;
    // The same keys when it was made by hand. Else as few as keep each bone within about 5 mm, for a grown person.
    static PoseClip of(const Rig& rig, const Rig::Clip& clip);
};
// In the file beside the character. A clip of the model itself keeps its name for itself: this throws. was: its name before.
void keepClip(const std::string& character, const PoseClip& clip, const std::string& was = {});
void dropClip(const std::string& character, const std::string& name);
// For bones without others below them: where they end, seen from the bone.
std::map<size_t, Vec3> boneEnds(const Rig& rig, const std::vector<RigSkin>& skins);
// What a pull at a bone does: nothing, turns the one above, bends the two above, or moves all of it.
enum class Pull : uint8_t { None, Turn, Bend, Move };
Pull pullOf(const Rig& rig, const std::vector<size_t>& pairs, size_t bone);
// Pulls a bone, or its end, to a place. It keeps its direction. feet: those stay where they are when all of it moves.
void pullBone(const Rig& rig, const std::vector<size_t>& pairs, std::vector<Matrix>& places, size_t bone, Vec3 to, const Vec3* end = nullptr, bool feet = true);
Quat turnOf(const Matrix& m);
// Turns a node and those below it around its place, and moves them.
void swing(const Rig& rig, std::vector<Matrix>& nodes, size_t node, Quat by, Vec3 move = {});
// The model "<file>#pose<N>.<P>": a primitive that follows bones or has shapes (morph targets). importGltf makes objects with it.
struct RigSkin {
    std::vector<LitVertex> vertices;
    std::vector<std::array<uint16_t, 4>> joints; // In nodes and binds.
    std::vector<std::array<float, 4>> weights;   // Each sums to 1.
    std::vector<size_t> nodes;
    std::vector<Matrix> binds;
    struct Move {
        uint32_t vertex;
        Vec3 pos, normal;
    };
    std::vector<std::vector<Move>> shapes; // For each shape, the vertices that it moves.
    size_t node = 0;                       // Has the mesh, and how much of each shape.
    static RigSkin load(const std::string& key);
};
std::vector<Vec3> boneCenters(const RigSkin& skin); // For each vertex: the middle of its bones, by weight. For withDetail.
inline bool isRigModel(const std::string& model) { return model.find("#pose") != model.npos; }
std::vector<Matrix> skinBones(const RigSkin& skin, const std::vector<Matrix>& nodes); // From a vertex of the skin to its place, for each joint.
void deform(const RigSkin& skin, const std::vector<Matrix>& nodes, std::vector<LitVertex>& out, const std::vector<float>& shapes = {});
// Draws the characters of a level in their poses.
class Animations {
    struct Data;
    std::unique_ptr<Data> data;

  public:
    Animations();
    ~Animations();
    // Once each frame. The level to draw instead of this one: an object with a motion, and those below it, have their
    // mesh in that pose, and hidden objects are invisible. Nothing when there is no difference.
    // The GPU moves the vertices, and the CPU those of a mesh with more than Lighting::mostBones or mostShapes.
    struct Worn { // What dress changed in the level.
        std::vector<std::pair<size_t, Object>> was;
        Level::Hole hole{};
        void undress(Level& level);
    };
    // The same in the level itself, without a copy of all its objects. Undress it when the picture is made.
    [[nodiscard]] Worn dress(Lighting& gpu, Level& level, const std::map<size_t, Motion>& motions, const std::set<size_t>& hidden = {}, const std::map<size_t, Components::Tint>& tints = {});
    std::optional<Level> shown(Lighting& gpu, const Level& level, const std::map<size_t, Motion>& motions, const std::set<size_t>& hidden = {}, const std::map<size_t, Components::Tint>& tints = {});
};
} // namespace engine
