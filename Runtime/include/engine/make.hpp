#pragma once
// Makes files: sounds and textures from numbers, and models from objects. For tools.
#include <engine/studio.hpp>
#include <array>
#include <optional>
#include <span>
namespace engine {
struct MakerField {
    const char *name, *help;
    float value, low, high;
    const char* format;
};
// A short sound, such as a jump, a coin, a shot or thunder.
namespace sounds {
enum class Wave { Square, Saw, Sine, Triangle, Noise };
enum Field { Rise, Hold, Punch, Fade, Pitch, Slide, Wobble, WobbleSpeed, Jump, JumpAt, Width, Low, LowSlide, High, Crush, Loud, Count };
extern const std::array<MakerField, Count> fields;
struct Recipe {
    Recipe();
    Wave wave = Wave::Square;
    std::array<float, Count> values;
    bool operator==(const Recipe&) const = default;
};
extern const std::array<const char*, 9> kinds;
Recipe some(size_t kind, unsigned seed); // One of a kind, by chance. The same seed gives the same one.
Recipe like(Recipe recipe, unsigned seed); // A little different.
std::vector<short> make(const Recipe& recipe); // Mono, 44100 each second.
// Sounds that are ready: steps on seven grounds, tools, animals, wind, waves, a fire, calm music. The same variant is always the same.
struct Natural {
    std::string name;
    int variants;
    bool loop; // Its end goes on in its start.
};
const std::vector<Natural>& nature();
std::vector<short> natural(size_t kind, int variant); // As make.
std::string wav(std::span<const short> samples); // The bytes of a file.
std::string text(const Recipe& recipe); // For keepRecipe.
std::optional<Recipe> recipe(const std::string& text); // None when it is of something else, or broken.
} // namespace sounds
// A texture that goes on without a seam at its sides.
namespace textures {
enum class Pattern { Bricks, Tiles, Planks, Cobbles, Plaster };
enum Field { Across, Down, Gap, Round, Deep, Uneven, Grain, Rough, Metal, Bend, Count };
extern const std::array<MakerField, Count> fields;
struct Recipe {
    Recipe();
    Pattern pattern = Pattern::Bricks;
    std::array<float, Count> values;
    Color color = 0x5a2214, gap = 0x6a645a;
    int seed = 1;
    bool operator==(const Recipe&) const = default;
};
struct Maps {
    Image color, normal, surface; // As Material wants them.
};
Maps make(const Recipe& recipe, int size); // size: pixels on each side, 8 to 4096.
std::string text(const Recipe& recipe);
std::optional<Recipe> recipe(const std::string& text);
} // namespace textures
// What a file was made from stands in its .meta file, so it goes along when the file moves.
void keepRecipe(const std::filesystem::path& file, const std::string& recipe);
std::string keptRecipe(const std::filesystem::path& file); // Empty: none.
// The bytes of a GLB file with these objects and all below them: their shapes, materials and pictures. Hidden objects, lights and
// other components are not in it, and characters stand in their rest pose. importGltf reads it. Throws when there is no shape.
std::string writeGlb(const Level& level, const std::vector<int>& objects);
// The bytes of an STL file for a 3D printer: the same shapes in one, without materials, in millimeters, on the ground. Characters are not in it.
struct Print {
    std::string bytes;
    Vec3 size;                       // Meters.
    size_t triangles = 0, holes = 0; // holes: edges without a triangle at the other side. A printer needs 0.
};
Print writeStl(const Level& level, const std::vector<int>& objects);
} // namespace engine
