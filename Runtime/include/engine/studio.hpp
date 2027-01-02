#pragma once
#include "runtime.hpp"
#include "terrain.hpp"
#include <array>
#include <condition_variable>
#include <thread>
#include <mutex>
#include <future>
#include <functional>
#include <map>
#include <set>
#include <memory>
#include <string>
namespace bgfx { struct CallbackI; }
namespace engine {
class Jobs {
    std::mutex lock;
    std::condition_variable signal;
    std::deque<std::function<void()>> queue;
    bool stopping = false;
    std::vector<std::thread> pool;

  public:
    explicit Jobs(unsigned count = 3);
    ~Jobs();
    template <class F> auto run(F fn) {
        auto t = std::make_shared<std::packaged_task<std::invoke_result_t<F>()>>(std::move(fn));
        auto future = t->get_future();
        {
            std::lock_guard guard(lock);
            if (stopping)
                throw std::runtime_error("Worker pool stopped");
            queue.emplace_back([t] { (*t)(); });
        }
        signal.notify_one();
        return future;
    }
};
// Runs fn for all of 0 to count, in parts at the same time when there are many. fn must not throw.
void inParts(size_t count, const std::function<void(size_t from, size_t to)>& fn);
void eachAtOnce(size_t count, const std::function<void(size_t)>& fn); // For a few things that each take long. It must not throw.
struct LitVertex {
    Vec3 pos, normal;
    float u = 0, v = 0;
    float tangent[4]{}; // xyz and handedness. Computed from UVs when the source has none.
    std::array<uint8_t, 4> color{255, 255, 255, 255}; // Multiplies the material: red, green and blue as in a color picture, and how solid it is, for Cut out.
};
// For bgfx::Init::callback. Says in the log why the graphics driver stopped. Without it bgfx ends the program without a reason.
bgfx::CallbackI& graphicsCallback(bool cacheD3D12 = false);
// One thing that takes memory, for a list.
struct MemoryUse {
    std::string kind, name; // kind: Picture, Mesh, Sound and so on.
    size_t bytes;
    bool card; // In the graphics card. Else in the computer.
};
std::vector<MemoryUse> memoryOf(const struct Level& level); // Of its objects and terrains.
struct Image {
    int width, height;
    std::vector<uint8_t> pixels;
};
void savePng(const Image& image, const std::filesystem::path& file, bool round = false); // Keeps the old file when it fails. round: programs show it as a picture of all directions, see roundPicture.
// The shapes that need no file. Each fits in a cube of 1 m, but the bean is 2 m tall. Circle, Square and Sheet stand up and show a picture.
// A Square can be read from both sides. A Sheet is one flat layer, for pictures with holes (Material::cutout).
struct BuiltInShape {
    const char *name, *model;
};
inline constexpr BuiltInShape builtInShapes[]{{"Box", "@box"},   {"Sphere", "@sphere"},   {"Bean", "@bean"}, {"Cylinder", "@cylinder"}, {"Cone", "@cone"},
                                              {"Pyramid", "@pyramid"}, {"Ramp", "@ramp"}, {"Ring", "@ring"}, {"Circle", "@circle"},     {"Square", "@square"},
                                              {"Sheet", "@sheet"}};
inline const BuiltInShape* findShape(const std::string& model) {
    for (auto& s : builtInShapes)
        if (s.model == model)
            return &s;
    return nullptr;
}
// Model keys: one of the shapes above, a PNG up to 128 x 128 (each pixel that is not clear becomes a small block), an OBJ path, or "<file.gltf|file.glb>#mesh<M>.<P>" for one glTF primitive.
// "#pose<N>.<P>" is a primitive of node N that follows bones, in the space of the file's scene. See RigSkin.
// Image keys: a file path, "@normal" (flat normal), or "<file>#image<I>" for an embedded glTF image.
std::vector<LitVertex> readModel(const std::string& path);
float footOf(const struct Object& object); // Meters from its place down to the lowest point of its model, when it stands upright.
Image readImage(const std::string& path);
// The files with an image in other sizes, by size: ".sizes/<name>.<64 to 4096>.png" or ".jpg" in the folder of the image. The
// name is that of its file, or of the picture in a glTF file. Scripts/MakeTextureSizes.py makes them.
std::map<int, std::string> imageSizes(const std::string& key);
// Where pictures are kept with all their sizes, compressed for the graphics card, so that the next start is fast. One can delete it at any
// time. limit: bytes on the disk, then the ones that nobody used for the longest time go. 0: only read, as in an exported game.
void pictureFolder(const std::filesystem::path& folder, uint64_t limit = uint64_t(2) << 30);
std::vector<std::filesystem::path> sizeFiles(const std::filesystem::path& asset); // Of all images in it. They must be copied with it.
// The largest size that is used of an image that has sizes.
struct TextureQuality {
    const char* name;
    int size;
};
inline constexpr TextureQuality textureQualities[]{{"Low", 512}, {"Medium", 1024}, {"High", 2048}, {"Ultra", 4096}};
inline constexpr int normalTextures = 2; // High. Compressed, it takes no more than Medium did before.
// What the computer of the player draws, from 0 (off) to 3 (high). How a level looks is in PostSettings and Material: a level can
// only show less or more of that. The first values give the look that levels had before these settings.
struct GraphicsSettings {
    int noise = 2, normals = 2, roughness = 2, occlusion = 2, shadows = 1, scattering = 2, reflections = 1, caustics = 0, rim = 0, air = 2, bloom = 2, tones = 2, sky = 1, clouds = 2, rays = 2, lamps = 2, size = 0, sharp = 0;
    bool operator==(const GraphicsSettings&) const = default;
};
struct GraphicsOption { // For menus and files with settings.
    const char *key, *label;
    int GraphicsSettings::*value;
    const char* levels[10];
    const char* help;
    int highest() const { int i = 9; while (i && !levels[i]) --i; return i; }
};
inline constexpr GraphicsOption graphicsOptions[]{
    {"noise", "Procedural noise", &GraphicsSettings::noise, {"Off", "Low", "Medium", "High"}, "Uneven color on terrain, and on materials with Uneven. Medium: also how smooth they are. High: also small bumps"},
    {"normals", "Normal maps", &GraphicsSettings::normals, {"Off", "Low", "Medium", "High"}, "Low: a quarter of the detail. High: sharp also far away"},
    {"roughness", "Roughness maps", &GraphicsSettings::roughness, {"Off", "Low", "Medium", "High"}, "Off: the mean of the map. High: small bumps do not sparkle"},
    {"occlusion", "Ambient occlusion", &GraphicsSettings::occlusion, {"Off", "Low", "Medium", "High"}, "Shade in corners: 6 or 12 looks at half the size, or 20 at the full size"},
    {"shadows", "Soft shadows", &GraphicsSettings::shadows, {"Off", "Low", "Medium", "High"}, "Off: hard edges. High: softer where the thing is farther from its shadow"},
    {"scattering", "Subsurface scattering", &GraphicsSettings::scattering, {"Off", "Low", "Medium", "High"}, "Light in materials with Light inside. Medium: also from behind. High: less where they are thick"},
    {"reflections", "Water reflections", &GraphicsSettings::reflections, {"Off", "Low", "Medium", "High"}, "Off: the sky. Low: what the picture shows. Medium: the scene drawn again at half the size, High: at the full size"},
    {"caustics", "Water caustics", &GraphicsSettings::caustics, {"Off", "Low", "Medium", "High"}, "Moving lines of light under water. High: also above it, and in colors"},
    {"rim", "Rim light", &GraphicsSettings::rim, {"Off", "Low", "Medium", "High"}, "Light of the sky on edges that turn away. High: also of the sun behind them"},
    {"air", "Volumetric fog", &GraphicsSettings::air, {"Off", "Low", "Medium", "High"}, "Light in the fog, and the component Mist, with the shadows in them. Higher: finer"},
    {"bloom", "Bloom", &GraphicsSettings::bloom, {"Off", "Low", "Medium", "High"}, "Glow around bright things. Higher: wider"},
    {"tones", "Tone mapping", &GraphicsSettings::tones, {"Off", "Simple", "Film", "Film, rich"}, "How bright light fits the screen. Off: it is cut. Rich: bright colors turn white, as on film"},
    {"sky", "Procedural sky", &GraphicsSettings::sky, {"Off", "Low", "Medium", "High"}, "Off: only its colors. Low: sun, stars and clouds. Medium: the air shines around the sun. High: also redder and hazier at the horizon, and deeper clouds"},
    {"clouds", "Clouds", &GraphicsSettings::clouds, {"Off", "Flat", "With depth", "With depth, fine"}, "The clouds of Weather, and their shadows. Off with Procedural sky off"},
    {"rays", "God rays", &GraphicsSettings::rays, {"Off", "Low", "Medium", "High"}, "Light shafts of the sun between shadows: 8, 32 or 64 steps"},
    {"lamps", "Point lights", &GraphicsSettings::lamps, {"Off", "Low", "Medium", "High"}, "Lamps in 3D levels. Low: the 32 nearest, without shadows. High: shadows with twice the detail"},
    {"sharp", "Sharpness", &GraphicsSettings::sharp, {"Off", "Low", "Medium", "High"}, "Brings back fine detail that steady edges and a smaller drawn size make soft"},
    {"size", "Temporal render scale", &GraphicsSettings::size, {"100%", "77%", "67%", "50%", "Adaptive", "90%", "83%", "60%", "40%", "33%"}, "Reconstruct full resolution from jittered frames. Lower scales lose fine detail in motion. Adaptive targets the selected frame rate."}};
// Chooses the drawn size that holds a frame rate, from the time that the graphics card needs. Steps of 5 %, between half and full.
struct DrawnSize {
    int steps = 20;      // Of 5 %.
    double usual = 0;    // Milliseconds, over some frames.
    int wait = 0, calm = 0;
    float next(double ms, double goal); // Once for each frame. ms 0: not known.
};
// What a player chooses in a game: all of the above at once, with the size of textures. High is how levels are made.
struct GraphicsLevel {
    const char* name;
    bool best;    // False: no smoothing, and distant models have fewer triangles.
    int textures; // Of textureQualities.
    GraphicsSettings graphics;
};
inline constexpr GraphicsLevel graphicsLevels[]{
    {"Low", false, 0, {.noise = 0, .normals = 1, .roughness = 1, .occlusion = 0, .scattering = 0, .reflections = 0, .air = 1, .bloom = 0, .clouds = 1, .rays = 0, .lamps = 1, .size = 2, .sharp = 1}},
    {"Medium", true, 1, {.noise = 1, .occlusion = 1, .scattering = 1, .air = 1, .bloom = 1, .clouds = 1, .rays = 1, .size = 1, .sharp = 1}},
    {"High", true, normalTextures, {}},
    {"Ultra", true, 3, {.noise = 3, .normals = 3, .roughness = 3, .occlusion = 3, .shadows = 3, .scattering = 3, .caustics = 2, .air = 3, .bloom = 3, .sky = 3, .clouds = 3, .rays = 3, .lamps = 3}},
};
// Box-filtered copy whose longer side is at most size pixels. Smaller images are returned unchanged.
Image thumbnail(const Image& image, int size);
// A picture of everything around a place: from its left to its right all the way round, from its top to its bottom from up to down.
// It is made of six pictures, one for each side, that a little more than meet. aspect: of these.
Camera roundCamera(Vec3 eye, float yaw, size_t side, float aspect);
Image roundPicture(const std::array<Image, 6>& sides);
// glTF metallic-roughness material. Texture strings are image keys. Empty means none.
struct Material {
    Color color = 0xffffff;
    float metallic = .1f, roughness = .45f;
    std::string texture;           // Base color, sRGB.
    std::string surface;           // Roughness in green, metallic in blue, linear.
    std::string normal;            // Tangent-space normal map.
    std::string occlusion;         // Ambient occlusion in red.
    std::string emission;          // Emissive color, sRGB.
    Color emissive = 0x000000;     // Linear emissive factor. Values above 1 are allowed.
    float normalScale = 1, occlusionStrength = 1;
    float uneven = 0;  // 0 to 1: spots in the color. They stay in the world, so this is for things that stand still.
    float scatter = 0; // 0 to 1: how much light goes through it, as in leaves, wax and ice.
    float thin = 0;    // 0 to 1: a leaf. Both sides have a front, and light comes through to the side in the shade, but not when something stands before the sun.
    float specular = 1, coat = 0, sheen = 0, grain = 0, film = 0, depth = 0, detail = 0, sides = 0, capture = 0, shades = 0, roots = 0, moss = 0, cutout = 0, fur = 0, soak = 0; // See materialValues.
    std::string graph;                              // A surface of your own, see shading.hpp.
    float dial1 = 0, dial2 = 0, dial3 = 0, dial4 = 0; // Its numbers.
    bool operator==(const Material&) const = default;
};
struct MaterialValue { // For the Inspector, for files and for checks. Files keep the values that differ from usual.
    const char *key, *label;
    float Material::*value;
    float low, high;
    const char* help;
    float usual() const { return Material{}.*value; }
};
inline constexpr MaterialValue materialValues[]{
    {"uneven", "Uneven", &Material::uneven, 0, 1, "Spots in the color, without a picture. They stay in the world: for things that stand still"},
    {"scatter", "Light inside", &Material::scatter, 0, 1, "Light goes through it, as in leaves, wax and ice (subsurface scattering)"},
    {"thin", "Thin leaf", &Material::thin, 0, 1, "A leaf or a blade: both sides have a front, and the sun shines through to the side in the shade. In the shadow of a trunk it is dark. It takes the place of Light inside"},
    {"specular", "Shine", &Material::specular, 0, 2, "How much things that are not metal reflect. 1: as most things do"},
    {"coat", "Lacquer", &Material::coat, 0, 1, "A clear layer over it, as on the paint of a car (clearcoat)"},
    {"sheen", "Velvet", &Material::sheen, 0, 1, "A soft light at the edges, as on cloth and dust (sheen)"},
    {"grain", "Brushed", &Material::grain, -1, 1, "Longer reflections across fine lines, as on brushed metal and hair. Below 0: the other way (anisotropy)"},
    {"film", "Rainbow", &Material::film, 0, 1, "Colors that change with the view, as on soap and oil (thin film)"},
    {"depth", "Depth", &Material::depth, 0, .5f, "Meters. The alpha of the normal map is the height, and holes look deep (parallax occlusion mapping). Not with From three sides, and not on an impostor"},
    {"detail", "Fine detail", &Material::detail, 0, 64, "The pictures once more, this many times smaller, when one comes close. Not on an impostor"},
    {"sides", "From three sides", &Material::sides, 0, 100, "Meters. The pictures come from the world and are this large: no stretching on rocks. 0: the model decides (triplanar). Not on an impostor"},
    {"capture", "Painted light", &Material::capture, 0, 1, "The color picture is a ball with its light painted on, and is seen by where a surface points (MatCap). Not on an impostor"},
    {"shades", "Many shades", &Material::shades, 0, 1, "Each copy leans to yellow or to blue, and so do large patches of a field: for grass and leaves. The place decides, so this is for things that stand still"},
    {"roots", "Dark roots", &Material::roots, 0, 5, "Meters. It is darker up to here from its foot, and plants also darken the terrain under them. Not on an impostor"},
    {"moss", "Moss", &Material::moss, 0, 1, "Moss on what faces up and in corners. It stays in the world: for things that stand still"},
    {"cutout", "Cut out", &Material::cutout, 0, 1, "Nothing is there where the color picture is more see-through than this: for leaves, fences and nets. 0: off, and 0.5 is usual. Use the shape Sheet for one flat picture. Not with From three sides"},
    {"fur", "Fur", &Material::fur, 0, .3f, "Meters. Hairs of this length in the color of the material: for animals, carpets and toys. It costs much where it fills the picture. Not on cloth, on terrain, on an impostor and on a surface of your own"},
    {"soak", "Takes up water", &Material::soak, 0, 1, "In rain. High: it gets dark and stays dull for long, as wood and plaster. Low: it is soon smooth and shines, as asphalt. Water stands in the low parts of its height map. 0: one look for all"},
    {"dial1", "Number 1", &Material::dial1, -10000, 10000, "A number of the surface that you made"},
    {"dial2", "Number 2", &Material::dial2, -10000, 10000, "A number of the surface that you made"},
    {"dial3", "Number 3", &Material::dial3, -10000, 10000, "A number of the surface that you made"},
    {"dial4", "Number 4", &Material::dial4, -10000, 10000, "A number of the surface that you made"}};
// The text of a file that the engine wrote, in UTF-8. Empty when it cannot be read. Earlier editors wrote paths in the
// Windows code page; in a program that uses UTF-8 paths, those letters are changed to UTF-8.
std::string readText(const std::filesystem::path& file);
// The bytes of a file, on disk or in the open pack. text: without the carriage returns of Windows. Throws when it cannot be read.
std::string readFile(const std::filesystem::path& file, bool text = false);
// Replaces a file on disk. The old one stays until the new one is complete. Throws when it cannot be written.
void writeFile(const std::filesystem::path& file, const std::string& bytes);
bool hasFile(const std::filesystem::path& file); // Also in the pack.
uint64_t fileSize(const std::filesystem::path& file); // 0 when it is not there.
// Puts all files below folder into one file, and opens such a file: readFile then finds them as if they were in folder.
// Open it before other threads read.
void writePack(const std::filesystem::path& folder, const std::filesystem::path& file);
void openPack(const std::filesystem::path& file, const std::filesystem::path& folder);
// From now on no file outside the pack and these folders is read. For levels from strangers.
void keepInside(std::vector<std::filesystem::path> allowed);
// Stable asset IDs. Each referenced file gets a sidecar "<file>.meta" holding a random 128-bit ID, created the
// first time a level, prefab or material that uses it is saved. Those files store an ID table, so a reference
// to a missing file is found again by ID when the file was renamed or moved together with its .meta.
std::string assetId(const std::filesystem::path& file);                              // Reads or creates.
std::map<std::string, std::filesystem::path> findAssets(const std::filesystem::path& root); // ID to file.
// Dependency queries. assetDependencies lists the files a .level, .prefab, .material or .gltf refers to (absolute,
// normalized, without glTF "#" suffixes); other files have none. findDependents lists the levels, prefabs,
// materials and .gltf models under root that refer to file directly. Files that fail to load are skipped with a warning.
std::vector<std::filesystem::path> assetDependencies(const std::filesystem::path& file);
std::vector<std::filesystem::path> findDependents(const std::filesystem::path& root, const std::filesystem::path& file);
// Renames or moves an asset together with its .meta sidecar.
void moveAsset(const std::filesystem::path& from, const std::filesystem::path& to);
// Copies files (source to destination) with their .meta IDs. Levels, prefabs and materials among them are
// rewritten so references to other copied files point at the copies. Destination folders are created.
void copyAssets(const std::vector<std::pair<std::filesystem::path, std::filesystem::path>>& copies);
// MATERIAL2 text files, or MATERIAL3 with materialValues (MATERIAL1 still loads). Texture paths are stored relative to the material file. Both throw on failure.
Material loadMaterial(const std::filesystem::path& path);
void saveMaterial(const Material& material, const std::filesystem::path& path);
// How a body slides and bounces, shared by many objects. Two bodies that touch: friction is sqrt(a * b), the higher bounce counts.
struct PhysicsMaterial {
    float friction = .6f, bounce = .2f; // 0 to 2, and 0 to 1.
    bool operator==(const PhysicsMaterial&) const = default;
};
PhysicsMaterial loadPhysicsMaterial(const std::filesystem::path& path); // A PHYSICS1 text file. Both throw on failure.
void savePhysicsMaterial(const PhysicsMaterial& material, const std::filesystem::path& path);
enum class Body { None, Fixed, Dynamic };
// The shape a body collides with. Auto: a sphere for @sphere, a capsule for @bean, a hull for the other built-in shapes, else the model's bounding box. Capsule follows the
// longest side of the bounding box. Hull wraps the model without hollows. Mesh is the exact triangles, for Fixed
// bodies that are not triggers.
// Parts: convex parts that follow the model and those below it, see partsOfModel. For bodies that move, and also for groups.
enum class Collider : uint8_t { Auto, Box, Sphere, Capsule, Hull, Mesh, Parts, Count };
enum class GameRole { None, Player, Pickup, Hazard, Finish, Sweeper, Shield, Boost, Checkpoint };
// Holds a Dynamic object to another body or to the world. The two bodies do not collide with each other.
// One of the six ways that a Configurable joint can move: along x, y and z, then around them.
struct JointAxis {
    enum class Mode : uint8_t { Locked, Limited, Free, Count } mode = Mode::Locked;
    float low = 0, high = 0; // Limited: meters or radians from the start pose, low <= 0 <= high.
    // Position: a spring pulls to `target`, in meters or radians. Speed: a motor keeps `target` each second.
    enum class Drive : uint8_t { None, Position, Speed, Count } drive = Drive::None;
    float target = 0, force = 1000; // The most it can do: newton, or newton meters around an axis.
    float bounces = 2, damping = 1; // Position: how often it swings each second. damping: 1 stops without swinging.
    bool operator==(const JointAxis&) const = default;
};
struct BodyJoint {
    // Weld: no movement. Ball: turns freely around the anchor. Hinge: turns around the axis. Slider: moves along the
    // axis without turning. Rope: the anchor stays within the rope's length of its other end. Configurable: see axes.
    enum class Type : uint8_t { Weld, Ball, Hinge, Slider, Rope, Configurable, Count };
    Type type = Type::Ball;
    int to = -1;              // Object index of the other body, before or after this one. -1: the world.
    Vec3 anchor{};            // In the object's model space, so it follows the object's size.
    Vec3 axis{0, 1, 0};       // Hinge and Slider, in the object's own directions.
    bool limited = false;     // Hinge: radians from the start pose, low in [-pi, 0] and high in [0, pi].
    float low = 0, high = 0;  // Slider: meters from the start pose, low <= 0 <= high.
    Vec3 rope{0, 2, 0};       // From the anchor to the rope's other end at the start, in world directions.
    std::array<JointAxis, 6> axes; // Configurable, in the object's own directions.
    bool operator==(const BodyJoint&) const = default;
};
// Gameplay on an object. component.hpp has the types and runs them. A level keeps types that a program does not know.
struct Component {
    std::string type;
    std::map<std::string, float> values; // A field that is not here has its type's default.
    std::string file;                    // For a type that uses one, such as the level of an Exit.
    std::string text;                    // The same, such as the words of a Button.
    std::map<std::string, std::string> words; // Of the fields that are no numbers, see ComponentType::Field.
    bool operator==(const Component&) const = default;
};
// A sound that an object makes while the scene plays. sound.hpp plays it.
// The channels of the mixer. Each has its own loudness and effects, see the component SoundBus and Sounds::volume.
enum class SoundBus : uint8_t { Effects, Music, Voices, Surroundings, Count };
inline constexpr const char* soundBusNames[]{"Effects", "Music", "Voices", "Surroundings"};
struct SoundSource {
    // Play: from the start. Touch: when something hits or enters the object, louder for a harder hit. Channel: when a
    // component turns the channel on. Script: only Components::play.
    enum class Start : uint8_t { Play, Touch, Channel, Script, Count };
    std::string file; // See loadSound. Empty: no sound.
    Start start = Start::Play;
    bool loop = false; // Until play stops, or until the channel goes off. Not with Touch.
    int channel = 1;   // 1 to 64, for Start::Channel.
    float volume = 1;  // 0 to 1.
    float reach = 20;  // Meters to silence. 0: equally loud everywhere, for music.
    float vary = 0;    // 0 to 0.5: each start has another pitch, up to this part higher or lower.
    int bus = 0;       // 1 more than its SoundBus. 0: as busOf finds.
    bool box = false;  // It comes from all of the object's box: full inside it, and by the distance to its nearest side outside. Only ExtraSound sets it.
    bool operator==(const SoundSource&) const = default;
};
// One step of an object's detail group: how to draw it while it fills less than `below` of the picture's height.
struct DetailStep {
    enum class Show { Mesh, Impostor, Nothing, Count } show = Show::Mesh;
    float below = .25f; // Each step is smaller than the one before.
    int level = 0;      // Mesh: at least this simplified form of it. 0: the one that detail() picks.
    std::string model;  // Mesh: another model. Empty: the object's own.
    bool operator==(const DetailStep&) const = default;
};
// The step for a size on the screen: 0 is the object itself, k is steps[k - 1]. From the part `band` above a limit to the same
// part below it, the object changes softly: `next` is the part of its pixels that already shows the next step.
struct DetailPick {
    int step;
    float next = 0;
    bool operator==(const DetailPick&) const = default;
};
DetailPick pickDetail(const std::vector<DetailStep>& steps, float size, float band);
bool validComponentName(const std::string& name); // 1 to 40 letters, digits and underscores. Also for fields.
// Primitive measurements in metres in the body's frame, independent of visual scale.
// For spheres and capsules size.x is the radius, size.y is total capsule height.
struct ColliderPart {
    Collider kind = Collider::Box;
    Vec3 center{}, rotation{}, size{1, 1, 1};
    bool trigger = false;
    bool operator==(const ColliderPart&) const = default;
};
struct PrefabParts;
struct Object {
    std::string name = "Box", model = "@box"; // An empty model makes a transform-only group.
    // With the model "@terrain", and only then. The object can be Fixed or have no body, with the Auto shape.
    std::shared_ptr<const Terrain> terrain;
    Transform transform;
    Material material;
    // A .material file shared with other objects. Empty: the material belongs to this object alone.
    // material holds the file's values; Level::load reloads them and keeps these if the file is missing.
    std::string materialFile;
    std::string physicsFile; // The same for a .physics file, with friction and bounce.
    // Set on the root of a prefab instance: the .prefab file. The root's descendants are the prefab's parts;
    // Level::load rebuilds them from the file (refreshPrefabs) and keeps what this instance has of its own. See linkPrefab.
    std::string prefab;
    Body body = Body::None;
    Collider collider = Collider::Auto;
    std::optional<ColliderPart> customShape; // Overrides the fitted primary primitive.
    std::vector<ColliderPart> colliders; // Additional solids and independent sensors.
    std::vector<BodyJoint> joints; // At most 8, on Dynamic objects only.
    std::vector<Component> components; // At most 8.
    SoundSource sound;
    float mass = 1, friction = .6f, bounce = .2f;
    bool visible = true, cast = true;
    float open = 0; // Only of a picture, see Components::open: the part that is not drawn. -1: only the hole of the Level. The shadow stays.
    // Far away, Lighting::render draws pictures of the object made from many directions. All such objects with the same
    // mesh and textures are one draw. For trees, rocks and buildings that are seen from a distance.
    bool impostor = false;
    // Its pictures are only from above and from the side, and so closer together. Seen from more than 10 degrees below, it is a mesh.
    bool impostorAbove = false;
    // A detail group, at most 7 steps. With steps, they decide instead of `impostor`.
    std::vector<DetailStep> details;
    float detailBand = .1f; // 0 to 0.5. See pickDetail.
    int parent = -1;
    // Collision layer 0 to 15, and the layers this body collides with (bit n = layer n). Two bodies collide
    // only when each one's mask includes the other's layer. Ray casts filter by layer too.
    uint8_t layer = 0;
    uint16_t collides = 0xffff;
    // A trigger is a Fixed body that others pass through. Physics::contacts() reports who enters and leaves.
    bool trigger = false;
    GameRole role = GameRole::None;
    float driveSpeed = 10, response = 11;
    float travel = 3, period = 3, phase = 0, duration = 4, boost = 1.4f, penalty = 2;
    // In a prefab instance: what the file had, shared by the root and its parts, and which of these objects this one is.
    std::shared_ptr<const PrefabParts> parts;
    int part = -1;
    uint32_t own = 0; // Only when parts->names: the fields that differ from the file.
    uint64_t id = 0; // Stays the same when the object gets another name or place in the list. 0: not given yet, see giveIds.
    void use(const PhysicsMaterial& m) { friction = m.friction, bounce = m.bounce; }
};
struct PrefabParts {
    std::vector<Object> objects;
    bool names = false; // The file was not read yet: the objects have only their names.
};
// Image-based lighting data. Linear radiance, equirectangular (v = 0 is +Y, u = 0.5 looks along +X).
// mips[k] is prefiltered for roughness min(k / 5, 1). sh holds irradiance spherical harmonics with the
// basis constants folded in: E(n) = sh0 + sh1 y + sh2 z + sh3 x + sh4 xy + sh5 yz + sh6 (3z^2 - 1) + sh7 xz
// + sh8 (x^2 - y^2).
struct Environment {
    struct Mip {
        int width, height;
        std::vector<float> rgba;
    };
    std::vector<Mip> mips;
    float sh[9][3]{};
};
// What makes one side of a procedural sky brighter than the other. fs_sky.sc draws the same. The disc of the sun is not in it: that light has its shadows.
struct SkySide {
    Vec3 sun{0, 1, 0};
    float shines = 0;    // 0 to 1: how much the air scatters the sun. 0: all sides are the same.
    bool hazy = false;   // Also with the length of the way through the air.
    float clouds = 0;    // The part of the sky that they cover, 0 to 1. Their mean, not their places.
    Color light{0, 0, 0}; // Of the sun, on the clouds.
};
// file: an image path, or empty for a procedural sky. Takes about 0.1 to 0.3 s. Run it on a job.
Environment buildEnvironment(const std::string& file, Color zenith, Color horizon, Color ground, float turn = 0, const SkySide& side = {}); // turn: see Level::turn.
// A light beside the sun. Point and spot lights fall off with inverse square distance. A positive range
// fades them smoothly to zero at that distance. Cone angles are half-angles in radians.
struct Light {
    enum class Type : uint8_t { Directional, Point, Spot, Area }; // Area: a rectangle that shines to one side. Only from a Lamp.
    Type type = Type::Point;
    Vec3 position{-2, 3, -2}, direction{0, -1, 0}; // Direction the light travels.
    Color color = 0xffac68;
    float intensity = 22, range = 0, inner = .35f, outer = .5f;
    // Point and Spot. A Point light needs 6 of the 16 shadow maps and a Spot 1; the nearest lights in view get them.
    // Lighting::draw has no such shadows.
    bool shadows = false;
    std::vector<float> stops; // In a 2D level: how far it shines in each of 256 directions, from -x and turning left. Empty: nothing is in its way.
    Vec3 wide{}, high{}; // Area: half of its sides.
    std::vector<float> beam; // Point and Spot: how strong it is at beamSteps angles from its direction, beside the strongest. The number before them: the last angle. Empty: the same to all sides. See loadBeam.
    static constexpr int beamSteps = 16;
    int channel = 0; // 1 to 64: while the scene plays, on only while components have this channel on. See Components::light.
};
// Light::beam from an IES file, in which makers of lamps give the light of a real one. Throws when it cannot be read.
std::vector<float> loadBeam(const std::string& file);
// Post-processing and fog for Lighting::render. Level::look stores a scene's own.
struct PostSettings {
    float exposure = 1;    // Multiplies scene light before tone mapping.
    float bloom = .06f;    // Bloom strength. 0 removes the bloom passes from the frame graph.
    float threshold = 1.2f; // Linear brightness where bloom starts.
    bool antialias = true; // FXAA after tone mapping.
    bool ssao = true;      // Screen-space ambient occlusion. Adds an AO pass and a blur.
    float aoRadius = .6f;  // Sample radius in meters.
    float aoStrength = 1.2f;
    // Fog takes the environment's colour in the view direction. Density per meter at fogBase; it thins out upwards
    // by a factor e every fogHeight meters. 0 switches it off.
    float fog = 0, fogBase = 0, fogHeight = 30;
    float fogSun = 0; // Extra glow around the sun.
    float fogStart = 0; // Meters without fog. It is whole at twice as far.
    float fogLight = 0; // How much the sun and the lamps shine into the fog, with their shadows and those of clouds. 1: as in real air. 0: none, and no pass.
    // Meters around the camera with natural light: the ground under trees and roofs gets only the part of the sky that is open there, and
    // the light that things nearby throw on. The sky and what it lights are brighter on the side of the sun. 0: as in old levels.
    float natural = 0;
    // 0 to 1: how much of that shade the fog has too. Without it, fog under trees is as bright as in the open.
    float fogShade = 1;
    // Smaller sizes of colors keep their light, holes do not bleed into leaves, and far bumps turn into roughness. false: as in old levels.
    bool exact = false;
    // Plants bend in one wind over the whole land and get up slowly after somebody walked there, and far leaves stay as dense as near ones. false: as in old levels.
    bool lively = false;
    float contrast = 1, saturation = 1; // Of the finished picture. 1: as it is.
    float vignette = 0;                 // 0 to 1: how dark the corners are.
    Color tint = 0xffffff;              // Multiplies the finished picture.
    float warmth = 0, magenta = 0;      // -1 to 1: white balance. Warmth from blue to orange, magenta from green to magenta.
    Color shade = 0xffffff, shine = 0xffffff; // Multiply the dark and the bright parts of the picture. White: as they are.
    float screen = 0;                   // 0 to 1: an old television: a curved glass and dark lines.
    int rows = 0;                       // Big pixels: so many from the top to the bottom. 0: as fine as the window.
    float shafts = 0;                   // How much of the sunlight the air shows, between shadows. 0: none, and no pass.
    float focus = 0, blur = .5f;        // Meters to what is sharp, and how blurred the rest is. 0: all is sharp.
    float adapt = 0;                    // 0 to 1: how much the exposure follows the brightness of the scene, as an eye does.
    bool steady = false;                // Antialiasing over several pictures, in place of FXAA. Fine things do not flicker.
    float motion = 0;                   // 0 to 1: how much the picture blurs when the view or a thing in it moves.
    float mirrors = 0;                  // 0 to 1: how much smooth things show what else is in the picture. Uses the depth prepass of ssao.
    float grain = 0, fringe = 0, flare = 0; // 0 to 1: grain as of film, colors that part at the edges, and bright light in the lens.
    float ink = 0;                      // 0 to 1: how dark the lines around things are, as in a drawing.
    float contact = 0;                  // 0 to 1: short shadows of the sun where things touch, which the shadow maps are too coarse for. Uses the depth prepass of ssao.
    int tones = 0;                      // Steps between dark and light, as in a drawing. 0: smooth.
    int sight = 0;                      // For a player who does not see red (1), green (2) or blue (3) well: other colors help. Levels do not store it.
    void validate() const; // Throws when a value is out of range.
    bool operator==(const PostSettings&) const = default;
};
// Marks in lying snow and in soft layers of terrain, in a square around the player. Components presses them, and Lighting draws them. The map repeats: a place
// in the world always has the same cell, so nothing moves in it when the player walks.
class Tracks {
  public:
    static constexpr int cells = 1024, tileCells = 64, tiles = cells / tileCells;
    static constexpr float width = 64, cell = width / cells, tile = width / tiles; // Meters.
    Tracks();
    void center(Vec3 at);                        // Forgets what is farther away than half the width.
    void press(Vec3 from, Vec3 to, float radius); // On the ground, along the way.
    void fill(float part);                       // New snow: 1 fills the deepest mark.
    float depth(Vec3 at) const;                  // 0 to 1. 0 also when the mark is on ground that is higher or lower.
    float middleX() const { return float(tileX) * tile; }
    float middleZ() const { return float(tileZ) * tile; }
    // Two bytes for each cell: depth and height, see trackAt in lit.sh. A tile that changed has a new number, never used before.
    std::vector<uint8_t> marks;
    std::array<uint32_t, tiles * tiles> changed;

  private:
    int tileX = 0, tileZ = 0;
    float owed = 0;
};
constexpr Vec3 windWay{-1, 0, 0}; // Where the wind goes, for the clouds and all below them.
// Time of day and weather while a scene plays. The components Day, Weather and Climate set it.
struct Air {
    float hour = -1;          // 0 to 24. Negative: the level's own sun and sky stay.
    float moon = 1;           // With hour: times the light of the night.
    float lean = .35f;        // With hour: how far to +Z the sun and the moon pass. Below 0: to -Z.
    float haze = 0;           // With hour: the colors of a real sky, see realSky. 0: those of the level.
    float rain = 0, snow = 0; // 0 to 1.
    float clouds = 0;         // The part of the sky that they cover, 0 to 1.
    float flash = 0;          // Lightning: added to the light of the sun.
    float lastRain = 0, lastSnow = 0; // Of the step before: a component can come before the one that makes the weather.
    float walls = 1;          // The volume of a sound behind a wall, see the component Muffle. 1: walls do nothing.
    float doppler = 0;        // How much sounds that come nearer are higher, see the component Doppler. 1: as in air.
    float wet = 0;            // What lies open, 0 to 1. Rain makes it wet, and it dries after that.
    float soak = 1;           // Times as wet as the rain is strong, when it goes on.
    float white = 0;          // The snow that lies there, 0 to 1. It melts after the snowfall, and faster in rain.
    double seconds = 0;       // Moves the drops and the clouds.
    float wind = .6f;         // Meters that the clouds move in a second.
    double blown = 0;         // Meters that they moved more than with a wind of .6.
    double cloudWay() const { return seconds * .6 + blown; }
    float gloom = 0;          // How much heavy clouds darken the day without rain, 0 to 1.
    float breeze = 0;         // Wind over the ground, in meters per second: it blows rain, plants and cloths. 0: they are as with no weather.
    double carried = 0;       // Meters that it carried the drops, along windWay.
    double swayed = 0;        // Seconds that plants moved more than with no breeze.
    std::shared_ptr<const Tracks> tracks; // Empty: no snow and no soft ground.
    std::vector<std::shared_ptr<const class Ripples>> ripples; // Of the Water components, see surface.hpp.
};
// What one emitter shows, see Emitter in component.hpp.
struct Particles {
    struct One {
        Vec3 position, velocity;
        Color color;
        float opacity, size, angle; // Meters across, radians.
        float cell = 0;             // Which picture of the texture, from the left and then down.
    };
    std::string texture; // Empty: a soft dot.
    int columns = 1, rows = 1; // Pictures in the texture.
    float glow = 0;      // 0: the scene lights it, and it covers what is behind. More: it shines, and adds to what is behind.
    float stretch = 0;   // Seconds of its way that a particle is drawn along.
    bool cord = false;   // Pieces of a cord: they cover what is behind, and stay sharp where they meet a surface.
    std::vector<One> all;
    struct Piece { // Of a trail. The next one begins where this one ends, with the same values.
        struct End {
            Vec3 at, along; // along: the way of the trail there.
            float opacity, size;
        } from, to;
        Color color;
    };
    std::vector<Piece> trails;
    // Particles that the graphics card moves, see Lighting::render: it keeps them by id, and does what happened since the picture before.
    struct Cloud {
        uint64_t id, born = 0;  // born: how many in all.
        double clock = 0;       // Seconds in all.
        size_t most;            // At the same time. At most mostInCloud.
        float gravity, drag, swirl, life, vary, speed, cone, radius, bounce; // swirl: radians per second around the object's up.
        bool solid;             // Stopped by what the picture shows.
        Vec3 wind;
        Matrix pose;
        Color from, to;
        float opacity, endOpacity, size, grow, turn;
    };
    static constexpr size_t mostInCloud = 100000;
    std::optional<Cloud> cloud;
};
// The pictures of one object, see sprites() in flat.hpp. Higher layers cover lower ones, then nearer ones cover farther ones.
struct Sprites {
    struct One {
        Vec3 at, right, up; // The middle, and from edge to edge.
        float rect[4];      // The part of the texture: left, top, width and height, 0 to 1. A width below 0 mirrors it.
    };
    std::string texture; // Empty: white.
    Color color = 0xffffff;
    float opacity = 1;
    int layer = 0;
    bool smooth = false; // Else its pixels stay sharp.
    std::vector<One> all;
};
float sunHeight(float hour); // 1 at noon, 0 at 6 and 18, -1 at midnight.
// White balance, so that what now has this color on the screen becomes grey or white. Gives the color that is left: 0 is none, 1 is all.
float balance(PostSettings& look, Color seen);
void realSky(Level& level, float haze); // Colors of the sun, the zenith and the horizon as in nature, for where the sun is. haze: 2 clear mountain air, 10 thick haze.
// A 2D level lies in the plane z = 0 and is seen along +Z. Dynamic bodies stay in it. Side: they fall down. Above: they do not fall.
enum class Plane : uint8_t { None, Side, Above, Count };
constexpr size_t maxObjects = 32768; // Of a level, and of a world with its loaded regions.
struct Level {
    std::vector<Object> objects;
    // The sun is the shadowed directional light. Its shadows use cascades out to shadowDistance.
    Vec3 sun{.55f, 1, .4f};
    float sunlight = 3.4f, shadowDistance = 60;
    bool shadows = true;
    Color sunColor = 0xffffff;
    std::vector<Light> lights{Light{}}; // Extra lights. At most 16.
    // Image-based lighting. environment is an equirectangular image (Radiance .hdr, or LDR treated as sRGB).
    // Empty: a sky from the zenith, horizon and ground colors. ambient scales the environment's light on
    // objects. The HDR background shows the environment unscaled.
    std::string environment;
    float turn = 0; // Degrees that the image is turned around the level, -180 to 180.
    Color zenith = 0x3d6db5, horizon = 0xb9cde6, ground = 0x4a4540;
    float ambient = .4f;
    Plane plane = Plane::None;
    PostSettings look; // Pass it to Lighting::render. Files store it only when it differs from the defaults.
    struct Hole {
        Vec3 feet{};
        float radius = 0;
    } hole; // Only of a picture, see Components::hole: around somebody who stands behind things.
    void validate() const;
    std::vector<Matrix> matrices() const;
    void matrices(std::vector<Matrix>& out) const; // Reuse storage between frames.
    void save(const std::filesystem::path& path) const;
    // asSaved: keep the copies of shared materials and prefabs that the level holds, and do not read their files. For an
    // autosave, which can hold changes that those files do not have yet.
    static Level load(const std::filesystem::path& path, bool asSaved = false);
};
// Where each object is in the world. An object follows its parent, which comes before it in the list. body gives the pose of
// an object that physics moves. Level::matrices and Physics::matrices both use this, so editing and playing agree.
std::vector<Matrix> placeObjects(const std::vector<Object>& objects, const std::function<std::optional<Matrix>(size_t)>& body = {});
void placeObjects(const std::vector<Object>& objects, std::vector<Matrix>& out, const std::function<std::optional<Matrix>(size_t)>& body = {});
// Changes the object indexes that an object refers to: its parent, its joints and its plants. See mapPlants.
void mapReferences(Object& object, const std::function<int(int)>& fn);
// Adds objects whose references count from the start of their own list. Returns the index of the first.
int appendObjects(Level& level, std::vector<Object> objects);
// Gives an id to each object without one, and to all but the first of those with the same one, such as copies. Level::load
// gives objects of older files the ids that follow from their names, so that two versions of a file agree. Call this before
// saving a level that a person changed.
void giveIds(Level& level);
// After the object got its name: what names it in the components of the level names it so too. Nothing changes when another
// object still has the old name. Returns how many components changed. Files such as a .brain are not changed, see filesNaming.
size_t followName(Level& level, size_t object, const std::string& old);
std::vector<std::string> linkedNames(const Component& component); // The names of objects that it looks for.
std::vector<std::filesystem::path> filesNaming(const Level& level, const std::string& name); // Of its components, with this name in quotes.
// Gives objects another parent, or none with -1. They stay where they are in the world, but a turned object under an
// unevenly scaled parent can change shape. An object whose own parent is listed too stays with it. Throws for a physics body,
// and for a parent inside the object. Parents must come first, so the order can change: returns the new index of each object.
std::vector<int> topmost(const Level& level, const std::vector<int>& objects); // Without those that move along with another one of them.
std::vector<int> reparentObjects(Level& level, const std::vector<int>& objects, int parent);
std::vector<int> orderObjects(Level& level); // Only the last: puts parents first.
// Sets the sun, sky and fog of the level to those of base in this air. The sun rises at +X and goes down at -X. With an hour,
// the sky comes from the colors, not from an environment image.
void setAir(Level& level, const Level& base, const Air& air);
// Editing operations on several objects. Indices must be valid; duplicates and order do not matter.
// The nearest scale that Level::validate accepts for the object. Balls with a body stay round.
Vec3 allowedScale(const Object& object, Vec3 scale);
// Applies a world-space change (row vectors: world' = world * delta). An object whose ancestor is also
// listed moves with that ancestor and is skipped.
void transformObjects(Level& level, const std::vector<int>& objects, const Matrix& delta);
// Removes objects. Children of a removed object move to its nearest kept ancestor and keep their world pose.
void removeObjects(Level& level, const std::vector<int>& objects);
// Changes the object indexes that a terrain's kinds of plants refer to. See Terrain::remap. For code that moves objects.
void mapPlants(Object& object, const std::function<int(int)>& fn);
// Removes joints that an edited body can no longer have: from an object that is not Dynamic, or to one without a
// solid body. Returns how many. Call it after a change of body or trigger.
int removeInvalidJoints(Level& level);
// Replaces each file path in the level by what fn returns for it: models, textures, materials, prefabs, sounds and the
// environment. Keeps built-in names and glTF suffixes.
void mapFiles(Level& level, const std::function<std::string(const std::filesystem::path&)>& fn);
// Appends copies. A copied child of a copied parent links to the parent's copy. Returns the copies' indices.
std::vector<int> duplicateObjects(Level& level, const std::vector<int>& objects);
void nameCopies(Level& level, const std::vector<int>& copies); // The new ones of duplicateObjects: "Box copy", then "Box copy (1)", so that each has a name of its own.
std::vector<int> familyOf(const Level& level, int root); // The object and all below it, in rising order.
// Prefabs are level files with one root (index 0) and its descendants. savePrefab writes objects[root] and
// its descendants, with the root at the origin and no prefab link of its own. A prefab inside it stays linked in the file: a change of that file
// also comes here. loadPrefab returns all of them like importGltf, without links.
void savePrefab(const Level& level, int root, const std::filesystem::path& path);
// Makes objects[root] and its descendants an instance of the file that they were just loaded from or saved to. From then on,
// what differs from the file belongs to this instance: changed fields, new objects and removed parts.
void linkPrefab(Level& level, int root, const std::filesystem::path& path);
std::vector<std::string> prefabChanges(const Level& level, int root); // These differences, one line for each object.
const Object* prefabPart(const Level& level, int object); // The object as its prefab has it. Null when it is in none, or when the file was not read.
std::vector<Object> loadPrefab(const std::filesystem::path& path);
// Thumbnail scenes for editors. previewLevel shows one file: a model (OBJ, glTF, GLB), a prefab, or a
// material on a sphere; it throws for other files. previewCamera frames the visible objects from above and
// to the side, using their mesh bounds. Both decode files: call them on a worker thread.
Level previewLevel(const std::filesystem::path& file);
Camera previewCamera(const Level& level, float fov = 30);
// The sample scene: a floor, a plinth, spheres, the crystal and the glTF beacon. The engine's samples share
// one folder; a project keeps models and textures apart.
Level starterLevel(const std::filesystem::path& models, const std::filesystem::path& textures);
inline Level starterLevel(const std::filesystem::path& assets) { return starterLevel(assets, assets); }
// The project subfolder for a file type: "Models", "Textures", "Materials", "Prefabs", "Audio" or "Levels"; "" for others.
std::string assetFolder(const std::filesystem::path& file);
// A project is a folder with "<name>.aqua-proj": its name and the start level, relative to the folder. load takes the
// folder or the file. It also reads "project.engine", the earlier name, and save replaces that file.
struct Project {
    std::string name;
    std::string level = "Levels/Main.level";
    bool mods = false;                  // Players can add mods to the game, see addon.hpp.
    std::string version;                // Of the game, for its menu. Can be empty.
    std::map<std::string, float> first; // Settings that a new player begins with, by their names in the Settings.txt of the game.
    std::filesystem::path folder, file; // Absolute.
    static Project load(const std::filesystem::path& path);
    void save();
};
// The project file in a folder, or an empty path.
std::filesystem::path projectFile(const std::filesystem::path& folder);
// An .aqua file: what the editor does when it opens the file. AQUA1, then lines of: game "Name" (a program in the
// engine's build folder), or project "folder or file", open "level", commands "file" and play. Paths are relative to the
// file and become absolute.
struct Launch {
    std::string game;
    std::filesystem::path project, open, commands;
    bool play = false;
    static Launch load(const std::filesystem::path& file);
};
// Makes Assets/{Models,Textures,Materials,Prefabs,Audio} and Levels, a start level and the project file in an empty
// or new folder. starter sorts engineAssets into those folders (copyAssets) and saves the sample scene;
// otherwise the level is empty. start: a level to begin with instead, which is copied with the files beside it.
Project createProject(const std::filesystem::path& folder, const std::string& name, bool starter,
                      const std::filesystem::path& engineAssets, const std::filesystem::path& start = {});
// A copy of a project under a new name, in an empty or new folder: a template, or a project made from one. It leaves out Exports,
// hidden folders such as .git, and unsaved work.
Project copyProject(const Project& from, const std::filesystem::path& folder, const std::string& name);
// A game that runs without Studio: the Player program under the game's name, beside a "data" folder with one level, its
// files and the shaders.
// The objects named "Player start", "Player start 2" and so on mark where players begin and the way they look.
struct PlayerStart {
    Vec3 position;
    float yaw = 0;
};
// Hides all the marks of the level and gives one of them. number: 0 or 1 is the one without a number.
std::optional<PlayerStart> playerStart(Level& level, int number = 0);
struct Game {
    std::string name;
    Vec3 start{};  // Where the player's feet begin, and the way they look.
    float yaw = 0;
    std::filesystem::path file; // For exportGame: the level's own file, so that exits of other levels can lead back.
    std::filesystem::path icon; // For exportGame: a picture. Empty: the standard icon.
    bool mods = false;          // As in Project.
    std::string version;
    std::map<std::string, float> first; // For exportGame.
    std::string stamp;          // From load. Changes when an export has other levels.
    static Game load(const std::filesystem::path& data);
};
// Puts all that the game needs into folder, with its files in one data.pack and with every level that its exits lead to. engine is the engine's own folder, with a built Player. The level needs no
// file on disk. An earlier export there is replaced, but another folder with files in it is refused. The old data
// stays when the export fails.
void exportGame(Level level, const Game& game, const std::filesystem::path& engine, const std::filesystem::path& folder);
// Copies every file the level uses into folder/assets and writes the level to folder/game.level without links to
// prefabs and material files. Throws when a file is missing. Returns the number of files.
size_t packLevel(Level level, const std::filesystem::path& folder);
// The same for more levels, each with its file name. They share the assets. Paths to levels stay as they are.
size_t packLevels(std::vector<std::pair<std::string, Level>> levels, const std::filesystem::path& folder, const std::string& assets = "assets");
// Recently opened projects, newest first (RECENT1 text file). A missing file reads as an empty list.
struct RecentProject {
    std::filesystem::path folder;
    std::string name;
    int64_t opened = 0; // Seconds since 1970.
};
std::vector<RecentProject> readRecent(const std::filesystem::path& file);
void writeRecent(const std::filesystem::path& file, const std::vector<RecentProject>& list);
// Moves project to the front with the current time.
std::vector<RecentProject> touchRecent(std::vector<RecentProject> list, const Project& project);
// Brings every prefab instance up to date with its file, and keeps the instance's own changes. A part is found again by its name
// in the file, or else by its place. Parts keep their index, and new ones come at the end.
// With keepMissing, an instance whose file cannot be read keeps its parts and a warning is logged;
// otherwise the error is thrown. What is in a prefab inside the prefab is a part of the outer one in a level.
void refreshPrefabs(Level& level, bool keepMissing);
// Reads a .gltf or .glb file into objects with parent indices relative to the returned list.
// Parents come before children. Append to Level::objects and offset parent indices.
std::vector<Object> importGltf(const std::string& path); // A camera of the file is an object without a model that looks along its +Z, and a light is one with a Lamp.
// Frees parsed glTF files kept for the current load batch. Lighting::prepare and Physics call it.
void releaseImports();
// The outline of the shape Physics makes for the object's body: pairs of points, scaled, but not yet turned or
// moved by the object's transform. Reads the model file. Throws when the shape cannot be made.
std::vector<Vec3> colliderEdges(const Object& object);
std::vector<Vec3> colliderEdges(const Level& level, size_t object); // Also for Parts with other objects below it.
struct ConvexParts {
    static constexpr int normal = 16, highest = 64;
    int most = normal;
    std::vector<std::vector<Vec3>> parts; // The corners of each.
};
// Cuts triangles into at most this many convex parts that are close to the shape. Open meshes work too: as a thin skin.
std::vector<std::vector<Vec3>> convexParts(const std::vector<LitVertex>& mesh, int most);
// Of a model, from the file beside it: ".parts/<name>.parts". Made when there is none, or the model changed. most 0: as many as
// the file says, or the normal number. For all threads.
std::shared_ptr<const ConvexParts> partsOfModel(const std::string& model, int most = 0);
std::filesystem::path partsFile(const std::string& model); // Empty for the shapes of the engine.
// The solid part of a plant of a terrain: an upright cylinder. at: its foot on the ground, before the scale of the terrain.
struct Trunk {
    Vec3 at;
    float middle, half, radius; // Meters. middle: above the foot.
};
std::vector<Trunk> solidTrunks(const Object& terrain, const Level& level);
class Physics {
    friend class Components;
    friend class Ragdoll;
    friend class SoftBody;
    friend class Vehicle;
    // The play session owns one mutable level. Scripts access it only through Components.
    Level& liveLevel();
    void detachBodies(const std::vector<size_t>& objects);
    struct Data;
    std::unique_ptr<Data> data;

  public:
    size_t memory() const; // Bytes of its bodies and their shapes.
    explicit Physics(const Level& level);
    ~Physics();
    // Parts of a level that come and go, see Regions. add: the objects with these indexes, in rising order, are new or
    // were empty groups. Their joints lead only to each other. shapes: made earlier, by a job, in the order of the indexes.
    struct Shapes {
        std::vector<std::shared_ptr<const void>> list;
    };
    static Shapes shapes(const Level& level);
    Shapes shapes(const std::vector<size_t>& objects) const; // Of bodies that are here, for copies of them.
    void add(const std::vector<size_t>& objects, const Level& level, const Shapes* shapes = nullptr);
    // For physics alone. When scripts are running use Components::remove, which also saves their state.
    void remove(const std::vector<size_t>& objects);
    struct Pose {
        Vec3 position;
        std::array<float, 4> rotation; // A quaternion.
        Vec3 velocity, spin;
    };
    Pose pose(size_t object) const; // Of its body. Without a body: all zero.
    void pose(size_t object, const Pose& pose); // At once. Joints keep the ends that they had at the start.
    // The lowest and the highest corner around the Fixed bodies that are not triggers. Low is above high when there are none.
    std::pair<Vec3, Vec3> ground(const std::vector<size_t>& objects) const;
    void step(float seconds);
    void impulse(size_t object, Vec3 impulse);
    void impulse(size_t object, Vec3 impulse, Vec3 at); // At a place in the world, so it also turns the body.
    void spin(size_t object, Vec3 radians);             // How a dynamic body turns, each second. pose() has it.
    Vec3 velocity(size_t object) const;
    Vec3 position(size_t object) const;
    void moveSensor(size_t object, Vec3 target, float dt);
    std::vector<Matrix> matrices() const;
    void matrices(std::vector<Matrix>& out) const; // Reuse storage between frames.
    struct Hit {
        size_t object;      // Index in the level.
        Vec3 point, normal; // World space. The normal faces the ray.
        float distance;
    };
    // The nearest body along the ray, from `from` for `length` meters in `direction` (any length, not zero).
    // Only bodies on a layer in `layers` count. Triggers are skipped.
    // `without` is an object that the ray goes through.
    std::optional<Hit> raycast(Vec3 from, Vec3 direction, float length, uint16_t layers = 0xffff, size_t without = SIZE_MAX) const;
    // The bodies in a box as triangles, for WalkMap. Each part of a body is one Surface.
    struct Surface {
        std::vector<Vec3> triangles; // Three corners each.
        bool solid;                  // Closed and convex.
    };
    std::vector<Surface> surfaces(Vec3 low, Vec3 high, const std::function<bool(size_t object)>& use) const;
    struct Box {
        Vec3 center;
        std::array<Vec3, 3> axes; // From the center to the middle of three sides.
    };
    std::optional<Box> box(size_t object) const; // Around its body now. Nothing without one, or when it is disabled.
    bool filled(Vec3 center, Vec3 size, size_t without = SIZE_MAX, bool still = false, const std::function<bool(size_t object)>& use = {}) const; // Something solid is in this upright box. still: dynamic bodies do not count.
    Vec3 standing(Vec3 at) const; // Just above the first body below the point. The point itself when there is none.
    struct Contact {
        size_t a, b;  // Object indices, a < b.
        bool begin;   // false: the bodies separated (or left the trigger).
        bool trigger; // One of the two is a trigger.
        float speed = 0; // How fast the bodies came together at begin, in meters per second.
        size_t sensorOwner = size_t(-1), sensorSlot = 0;
    };
    // Extra sensors report independent events. The slot is one-based, zero for ordinary contacts.
    // Contacts that began or ended since the last call, step by step. One event per body pair and sensor slot. A pair that
    // comes to rest keeps touching.
    std::vector<Contact> contacts();
    // The current ends of every joint in world space, for drawing ropes.
    struct JointEnds {
        size_t object, joint; // The joint is objects[object].joints[joint].
        Vec3 on, other;       // The end on the object, and the end on the other body or the world.
        std::vector<Vec3> bends; // Of a rope, see bend().
    };
    std::vector<JointEnds> joints() const;
    // A rope goes through these places in the world, from the object on. So it pulls around a corner. None: straight.
    void bend(size_t object, size_t joint, std::vector<Vec3> places);
    // These act on all joints that the object itself has.
    // Hinges turn with `turn` radians and sliders move with `slide` meters each second, along the axis, and hold still at 0.
    // force: the most that the motor can do, in newton meters for a hinge and newton for a slider.
    void motor(size_t object, float turn, float slide, float force);
    // Hinges and sliders go back to their start, and ropes stretch. bounces: how often each second. damping: 1 stops without
    // swinging. An object has a motor or a spring: the last call counts.
    void spring(size_t object, float bounces, float damping);
    // Changes one axis, 0 to 5 as in BodyJoint::axes, of its Configurable joints. target: meters or radians, or those each second.
    bool jointDrive(size_t object, int axis, JointAxis::Drive how, float target, float force); // False when none can move that way.
    float strain(size_t object) const; // The strongest pull on one joint in the last step, in newton.
    void unjoin(size_t object);        // Removes them. The bodies still pass through each other.
    // Moves a Fixed body, for doors and lifts. A disabled body takes no part in collisions or ray casts.
    void place(size_t object, Vec3 position);
    // Moves a Fixed object with components, or one without a body, to a pose (local to its parent) in the next step
    // of `dt` seconds. It carries bodies that stand on it, except with an exact mesh shape. Call it before each step.
    void drive(size_t object, Vec3 position, Vec3 rotation, float dt);
    bool canMove(size_t object) const; // A fixed one: it has a component, or the part "move" of a .brain file has its name.
    void enable(size_t object, bool on);
    // The ground of a Voxels changed in these chunks. What lies on it wakes up.
    void reshape(size_t object, const class Voxels& ground, const std::vector<size_t>& chunks);
    void resize(size_t object, Vec3 scale); // Its body gets the shape that it had at the scale in liveLevel(), but this large.

  private:
    friend class Character;
};
// Bodies for the bones of a character, joined at their ends. component.hpp has the Ragdoll component, which makes one from
// a model. The Physics must outlive it.
class Ragdoll {
    struct Data;
    std::unique_ptr<Data> data;

  public:
    struct Bone {
        int parent;               // Earlier in the list. -1: it hangs on nothing. The first one always.
        Vec3 at;                  // Its joint, in the world, with the character at rest.
        std::vector<Vec3> points; // Its skin, in the same pose.
        Matrix now;               // Moves and turns it from there to where it is when it begins to fall.
        float bend = -1, twist = -1; // Radians from rest. Below 0: those of Settings.
        Vec3 push{};                // Meters per second, more than Settings::velocity.
        Vec3 spin{};                // Radians per second.
    };
    struct Settings {
        float mass = 70, bend = .9f, twist = .35f, stiffness = 0; // Kilogram for all, radians from rest, newton meters.
        Vec3 velocity{};
    };
    Ragdoll(Physics& physics, size_t object, const std::vector<Bone>& bones, const Settings& settings); // Contacts and rays report the object.
    ~Ragdoll();
    std::vector<Matrix> now() const; // As Bone::now, for each.
    std::vector<std::pair<Vec3, Vec3>> motion() const; // Meters and radians per second, for each.
};
// Points with threads between them: a cloth or a rope. Bodies push it, and it does not push them. Rays and the player go through
// it. The Physics must outlive it.
class SoftBody {
    struct Data;
    std::unique_ptr<Data> data;

  public:
    struct Shape {
        std::vector<Vec3> points; // In the world.
        std::vector<uint32_t> held; // Points that only velocity() moves.
        std::vector<std::array<uint32_t, 3>> faces;
        struct Thread {
            uint32_t from, to;
            float soft; // 0: it keeps its length.
        };
        std::vector<Thread> edges;
        struct Tether { // At most this far from a held point.
            uint32_t held, to;
            float most;
        };
        std::vector<Tether> tethers;
        std::vector<size_t> through; // Objects that it does not touch, such as those that it hangs from.
        float mass = 1, radius = .02f, damping = .3f; // Kilogram for all, meters around each point.
    };
    SoftBody(Physics& physics, size_t object, const Shape& shape); // Collides as this object.
    ~SoftBody();
    struct Point {
        Vec3 at, velocity;
    };
    std::vector<Point> points() const;
    void velocity(size_t point, Vec3 meters); // In a second.
};
// Wheels with springs, a motor and gears under a dynamic body. Its front is its z axis. The Physics must outlive it.
class Vehicle {
    struct Data;
    std::unique_ptr<Data> data;

  public:
    struct Wheel { // Two that are side by side come after each other.
        Vec3 at; // Of its middle at rest, from the body, in meters.
        float radius = .35f, width = .2f, travel = .25f; // travel: of its spring.
        bool steers = false, drives = true;
    };
    struct Settings {
        float speed = 40, torque = 500, brake = 1500, steer = .6f, grip = 1, spring = 1.5f; // m/s, newton meters of the motor and of each brake, radians, times, swings in a second.
    };
    Vehicle(Physics& physics, size_t object, const std::vector<Wheel>& wheels, const Settings& settings);
    ~Vehicle();
    void drive(float ahead, float right, float brake, float hand); // -1 to 1, and 0 to 1. Until the next call.
    float speed() const; // Ahead, in m/s.
    float turns() const; // Of the motor, in a minute.
    int gear() const;
    std::vector<Matrix> wheels() const; // From the body, without its scale. Their axle is the x axis.
};
// A capsule that walks: it slides along walls, climbs steps up to 0.35 m, stays on slopes up to 50 degrees and is
// blocked by the bodies of a Physics scene. The scene must outlive it. The game owns gravity and jumping.
class Character {
    struct Data;
    std::unique_ptr<Data> data;

  public:
    Character(Physics& physics, Vec3 feet, float radius = .3f, float height = 1.75f, bool box = false); // box: with flat feet, for 2D.
    ~Character();
    void move(Vec3 velocity, float seconds, bool stickToFloor = true); // seconds up to 0.05.
    Vec3 feet() const;
    void place(Vec3 feet); // Without collision checks on the way.
    void through(std::optional<size_t> object); // It passes through this one.
    bool drop(); // The next moves go down through the floor, if it has the component OneWay. Else false.
    float height() const;
    bool height(float meters); // Its feet stay. False, and no change, when there is no room.
    bool grounded() const;
    Vec3 floorNormal() const; // Straight up when it is in the air.
    std::optional<size_t> floor() const; // The object it stands on.
    Vec3 floorVelocity() const;          // Of a driven platform, not a Dynamic body. Add it to the velocity for move() to ride along.
    std::vector<std::pair<size_t, size_t>> contactSlots() const; // Object and extra sensor slot, zero for floor or primary.
    std::vector<size_t> touching() const; // The triggers it is in and the object it stands on.
};
struct Stride { // How the player of a 3D level moves.
    float speed = 3.2f, run = 6.5f, jump = 1, gravity = 18; // Meters per second, the height of a jump in meters, and m/s².
    float rise(float height) const { return std::sqrt(2 * gravity * height); } // The speed that gets there.
};
// One step of walking: eases towards wish (m/s, level), falls, and jumps from the ground. Moves the body and returns the
// velocity for the next step.
Vec3 walk(Character& body, Vec3 velocity, Vec3 wish, bool jump, float seconds, const Stride& stride = {});
// A mesh followed by versions with fewer triangles, all in one list. A small mesh has only the full version.
struct DetailedMesh {
    std::vector<LitVertex> vertices;
    struct Level {
        uint32_t first, count; // Vertices.
        float error;           // The largest distance from the full mesh, in the mesh's own units.
    };
    std::vector<Level> levels;
    std::vector<uint32_t> from; // For each vertex after the full mesh: the vertex of the full mesh that it copies.
    struct Box {
        Vec3 center, extent;
    };
    std::vector<Box> solid; // Fully inside a closed mesh with many triangles, for what it hides.
};
// follow: for each vertex, a point that it moves with, such as its bone. Vertices with distant ones stay apart.
DetailedMesh withDetail(std::vector<LitVertex> mesh, std::span<const Vec3> follow = {});
// For leaves that hang loose: each level has half as many of them, the same ones at each start, and they are larger. So a crown keeps its shape and its gaps.
DetailedMesh withFewerLeaves(std::vector<LitVertex> mesh);
struct RigSkin; // animation.hpp
struct GrassSettings {
    int density = 100; // Percent of authored blades.
    float height = 1, width = 1;
};
class Lighting {
    struct Data;
    std::unique_ptr<Data> data;
    uint32_t drawShadows(const Level& level, std::span<const Matrix> poses, uint16_t view);
    void drawPanes(const Level& level, std::span<const Matrix> poses, uint16_t first, size_t map); // map: as drawCasters.
    uint32_t drawLamps(const Level& level, std::span<const Matrix> poses, uint16_t view);
    // sign: draws nothing, and gives a number that changes when the picture would.
    uint32_t drawCasters(const Level& level, std::span<const Matrix> poses, uint16_t view, size_t map, uint64_t* sign = nullptr);
    uint16_t drawInto(const std::string& name, const Level& level, std::span<const Matrix> poses, const Camera& camera, uint16_t width, uint16_t height, const PostSettings& post, uint16_t firstView);
    std::optional<uint16_t> mirrorWater(const Level& level, std::span<const Matrix> poses, const Camera& camera, uint16_t width, uint16_t height, const PostSettings& shown, uint16_t firstView); // The next free view.
    void drawFalling(const Level& level, const Camera& camera, uint16_t view, const std::function<void()>& lights);
    enum class Mode : uint8_t { Color, Depth, AfterDepth, Decals, Over, Mist, Glass, Air }; // AfterDepth: color over a prepass's depth. Over, Mist and Glass: over the finished scene. Air: only computes, see fillAir.
    Stats drawColor(const Level& level, std::span<const Matrix> poses, const Camera& camera, uint16_t width,
                    uint16_t height, uint16_t view, bool clear, bool linear, uint16_t framebuffer,
                    Mode mode = Mode::Color, uint16_t ao = UINT16_MAX, uint16_t nearest = UINT16_MAX, uint16_t behind = UINT16_MAX); // behind: the depth, for particles.

  public:
    // What render() shows. The views after Shaded show one input of the lighting, for finding faults. Clay lights
    // every surface as the same grey. Wireframe draws triangle edges.
    enum class View : uint8_t {
        Shaded, BaseColor, Normals, Roughness, Metallic, Occlusion, Clay, Cascades, Depth, Wireframe, Count
    };
    void show(View view);
    // The error on the screen that far objects may have, in pixels. Default 1. 0 draws every mesh in full. It also moves
    // the distance where Object::impostor takes over: at 1, where the object is 144 pixels wide.
    // The limits of detail groups grow with it, and 0 turns the groups off.
    void detail(float pixels);
    // What the last render picked for an object with a detail group: its part of the picture's height, and the step.
    struct Detail {
        float size = 0;
        int step = 0;
    };
    Detail detailOf(size_t object) const;
    void mark(std::vector<size_t> objects); // An orange line around these, also through others, until the next call. For editors.
    void forceDetail(std::optional<std::pair<size_t, int>> step); // Draws one object with this step at any distance.
    // Plants bend away from these places: xyz the feet, and how many meters around. The first 8 count. See Components::pushing.
    void push(std::vector<std::array<float, 4>> places);
    // Use the depth prepass to skip hidden impostor pixels. On by default. The picture is the same when off.
    void impostorOcclusion(bool enabled);
    // Leave out objects and plants that are behind large solid ones. On by default. The picture is the same when off.
    void horizon(bool enabled);
    void occlusion(bool enabled);
    // Keep material and terrain maps at mip zero within this radius. Zero restores automatic filtering.
    void fullTextureDistance(float meters);
    // Limits images that have sizes, see imageSizes. Under the limit, poll loads the size that the nearest object needs.
    void textureQuality(int size);
    // Pictures of materials together stay below this. The ones that the camera sees least of get smaller first. 0: half of the graphics card.
    void textureMemory(size_t bytes);
    void hold(float framesPerSecond); // For GraphicsSettings::size 4. 60 if not called.
    float drawnSize() const;          // Of the last picture: 1 is full.
    void graphics(const GraphicsSettings& levels); // Throws when a level is not 0 to 3.
    int textureSize(const std::string& key) const; // The size in use of such an image, or 0.
    // Draw only the first N plants of each terrain, in saved order, including their shadows.
    void plantLimit(size_t count);
    // Opt in for a single camera. Call cut() after a renderer reset or a camera cut.
    void reusePlants(bool enabled);
    void reuseSun(bool enabled);
    // For a game that runs: the far shadows of the sun are drawn in every second picture, when the view does not turn fast
    // and nothing moves there. Leaves in the wind can be one picture late. Call cut() when another level comes.
    void reuseFarSun(bool enabled);
    // The graphics card chooses what to draw of fields with this many plants or more, where it can. SIZE_MAX: never.
    void plantsOnCard(size_t from = 2000);
    void grass(GrassSettings settings, float seconds, bool wind);
    // What grows by rules around the camera, see cover.hpp.
    struct CoverStats {
        size_t plants = 0, tiles = 0, made = 0; // Now, and the tiles that were made since the start.
        double growMs = 0, joinMs = 0;          // The last time that tiles were made in a picture, and that they were put together.
        size_t bytes = 0;
    };
    CoverStats coverStats() const;
    // For render: the sun or moon and the stars in the sky, and falling rain and snow. Objects that cast shadows keep it out.
    void air(const Air& air);
    static constexpr size_t mostParticles = 16384; // In a picture. The nearest stay; Stats::dropped has the others.
    void particles(std::vector<Particles> emitters); // Until the next call.
    void sprites(std::vector<Sprites> pictures);      // The same.
    void voxels(std::map<size_t, std::shared_ptr<const class Voxels>> objects); // The same: how the ground of a Voxels is now. Others are as the level has them.
    void meshes(std::map<size_t, std::vector<LitVertex>> objects); // The same: what an object shows in place of its model, in the world. From Components.
    void lamps(std::vector<Light> lights); // For the next picture, with those of the level. The nearest stay: 128 in all, and the 16 strongest for each thing.
    uint16_t pictureOf(const std::string& file) const; // The texture of a component's picture. UINT16_MAX: not there.
    // The environment part of request, for a sky that changes while the scene plays. Cheap when nothing changed. One sky is
    // built at a time, and poll starts the next, so jobs must live as long as poll is called.
    void sky(const Level& level, Jobs& jobs);
    bool hasGrass() const;
    explicit Lighting(const std::filesystem::path& shaders);
    ~Lighting();
    // Starts background loads for assets the level uses and is missing, and frees assets it no longer
    // uses. Returns at once. Validates the level. Call on the render thread.
    void request(const Level& level, Jobs& jobs);
    // Adds or replaces a mesh made in code. Use a key that starts with '@' as an Object::model. Call before the
    // request for the level that uses it: request frees meshes the level does not use.
    // detail also makes the versions with fewer triangles that meshes from files get. That takes time, so load first.
    void setMesh(const std::string& key, std::vector<LitVertex> triangles, bool detail = false);
    // Replaces the vertices of a mesh each frame, for skinned characters. The first call for a key sets its largest size.
    void updateMesh(const std::string& key, std::span<const LitVertex> triangles);
    // The same for a mesh that only follows bones: the GPU moves the vertices of a skin that setSkin uploaded once. bones: as
    // skinBones gives them.
    static constexpr size_t mostBones = 128, mostShapes = 128;
    void setSkin(const std::string& model, const RigSkin& skin);
    bool hasSkin(const std::string& model) const; // request frees the skins that the level does not use.
    void poseMesh(const std::string& key, const std::string& model, std::span<const Matrix> bones, std::span<const float> shapes = {}); // shapes: as deform takes them. Far away with fewer triangles.
    // Adds or replaces a texture made in code, with mipmaps. Keys work as in setMesh.
    void setImage(const std::string& key, const Image& image);
    // Uploads finished loads. Call once per frame on the render thread. Returns the loads still running.
    // A failed asset is logged and listed by failures(). Its object is not drawn until a later request.
    size_t poll();
    // Hot reload: drops assets whose source file changed since its load started and requests them again,
    // including earlier failures. Returns the number of assets reloaded. Call about once per second.
    size_t reload(const Level& level, Jobs& jobs);
    // Surfaces (Material::graph) whose shaders are not there or are of an older graph: call makeSurface for them, in a job. Then forgetSurface,
    // so that the next picture has the new ones. A material with such a surface shows without it.
    std::set<std::string> oldSurfaces() const;
    void forgetSurface(const std::string& file);
    size_t pending() const;
    bool skyWaits() const; // Another sky of colors is being built, and the one before still shows. pending does not count it.
    std::map<std::string, std::string> failures() const; // Key to error message.
    // request, wait for every load, poll. Throws the first failure. For tools and tests.
    void prepare(const Level& level, Jobs& jobs);
    std::optional<size_t> pick(const Level& level, std::span<const Matrix> poses, Vec3 eye, Vec3 ray,
                               float* distance = nullptr, Vec3* normal = nullptr, const std::function<bool(size_t)>& of = {}) const; // distance: in lengths of ray. normal: to the eye. of: only these objects.
    // The corner of a mesh nearest to the ray, that nothing hides. reach: how far beside the ray it can be, in meters for each meter
    // of the way, or in meters when flat (all rays have one direction). Only the objects `of` count, also as what hides.
    // Not for terrain, roads and voxels.
    std::optional<Vec3> corner(const Level& level, std::span<const Matrix> poses, Vec3 eye, Vec3 ray, float reach, bool flat, const std::function<bool(size_t)>& of) const;
    // A loaded mesh. No value while it loads, and none for terrain.
    struct MeshInfo {
        Vec3 center, extent; // Local bounding box. extent is half its size.
        size_t triangles;
        struct Level {
            uint32_t triangles;
            float error; // The largest distance from the full mesh, in the mesh's own units.
        };
        std::vector<Level> levels; // The full mesh first. Empty for a mesh from updateMesh.
    };
    std::optional<MeshInfo> mesh(const std::string& key) const;
    std::vector<MemoryUse> memory() const; // Meshes, pictures and the surroundings. Without its targets, see bgfx::getStats.
    // Uses four consecutive views: three sun shadow cascades, then color into the view's own framebuffer.
    // Tone mapping happens in the material shader. Use render for the HDR path.
    Stats draw(const Level& level, std::span<const Matrix> poses, const Camera& camera, uint16_t width,
               uint16_t height, uint16_t view = 0, bool clear = true);
    // HDR frame through a FrameGraph: shadow and scene, bloom, ACES tone mapping and FXAA. Uses consecutive
    // views from firstView (Stats::views reports how many). framebuffer is a bgfx framebuffer index for the
    // final image. UINT16_MAX means the backbuffer. x and y place the final image inside it, for an editor
    // viewport. Scene targets are width x height either way.
    Stats render(const Level& level, std::span<const Matrix> poses, const Camera& camera, uint16_t width,
                 uint16_t height, const PostSettings& post, uint16_t firstView = 0, uint16_t framebuffer = UINT16_MAX,
                 uint16_t x = 0, uint16_t y = 0, GeometrySample* sample = nullptr);
    // Which picture the next render is: 0 is that of the player. Another number for each other one in the same frame, because
    // smooth edges and motion blur need the same picture of the frame before.
    void choose(size_t which);
    void cut(); // The next picture is of another camera: nothing of the one before shows in it, such as motion blur.
    // Draws the scene into the image that an object with a Monitor shows: monitorImage and its number, see Components::screens. Before
    // the picture that shows it, in the same frame. Returns the next free view.
    static constexpr const char* monitorImage = "@monitor";
    uint16_t monitor(const std::string& image, const Level& level, std::span<const Matrix> poses, const Camera& camera, uint16_t width,
                     uint16_t height, PostSettings post, uint16_t firstView);
};
} // namespace engine
