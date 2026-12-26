#pragma once
// A surface that you make yourself: a graph of boxes in a .surface file, Material::graph. AQUA edits it in Tools > Surface, and
// makes shader code of it that goes into the lit shader, so light, shadows, fog and reflections stay right.
//
//   surface 1
//   box 1 640 0 surface 0 "" 7 ...      number, place, kind, choice, name, how many inputs, and for each one: box, output, three numbers
//
// An input without a line (box 0) takes its own numbers. Those of the box "surface" then leave what the material says.
#include <array>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <map>
#include <string>
#include <vector>
namespace engine {
struct SurfaceGraph {
    struct Socket {
        const char* name;
        char type;       // n: a number, c: a color or a place (three numbers), a: takes any, and gives what comes in.
        float usual = 0; // Of an input without a line.
        const char* open = nullptr; // What an input uses without a line, in place of numbers.
    };
    struct Kind {
        const char *key, *name, *help;
        std::vector<Socket> in, out;
        std::vector<const char*> choices;
        bool own = false; // Its inputs are only numbers, never lines.
    };
    static const std::vector<Kind>& kinds();
    static const Kind* kindOf(const std::string& key);
    struct Input {
        int box = 0, out = 0; // Where its line comes from. box 0: none.
        std::array<float, 3> value{};
        bool operator==(const Input&) const = default;
    };
    struct Box {
        int id = 0;
        float x = 0, y = 0;
        const Kind* kind = nullptr;
        int choice = 0;
        std::string name; // Of a number that components change.
        std::vector<Input> in;
    };
    enum Output { Color, Metal, Roughness, Glow, Bumps, Hole, Move };
    std::vector<Box> boxes; // The first is the surface.
    Box* find(int id);
    const Box* find(int id) const { return const_cast<SurfaceGraph*>(this)->find(id); }
    Box& add(const std::string& kind, float x, float y);
    void remove(int id); // Also its lines. The surface stays.
    bool below(int box, int of) const; // Does of need box, or is it the same? Then a line from of to box makes a ring.
    void check() const; // Throws with what is wrong: a ring, or a box that cannot be used there.
    bool uses(Output o) const { return boxes[0].in[o].box != 0; }
    std::string code() const; // For the shaders, see lit.sh. Throws as check.
    static constexpr int dials = 4; // Numbers that a component can change: Material::dial1 to dial4.
    std::array<const Box*, dials> dial() const; // Null where there is none.
    std::string text() const;
    static SurfaceGraph parse(const std::string& text, const std::string& file = "surface");
    static SurfaceGraph load(const std::filesystem::path& file);
    void save(const std::filesystem::path& file) const;
    static SurfaceGraph fresh(); // Something to begin with.
};
struct Material;
void useSurface(Material& material, const std::filesystem::path& file); // With the first values of its numbers. An empty file takes it away.
// The shaders of a .surface file are in the folder .surfaces beside it, for each graphics API. An exported game has only them.
std::filesystem::path madeSurface(const std::filesystem::path& file);
struct MadeSurface {
    bool holes = false, moves = false; // It leaves out pixels, or moves the corners.
    bool now = false;                  // Of the graph as it is.
    std::map<std::string, std::string> shaders; // fs, fs_depth, and with moves also vs_lit, vs_many and vs_skin.
    // api: dxbc, glsl or spirv, a folder in shaders. Without shaders when they are not there, or are for another engine.
    static MadeSurface load(const std::filesystem::path& file, const std::filesystem::path& shaders, const std::string& api);
};
bool surfaceReady(const std::filesystem::path& file, const std::filesystem::path& shaders); // For all APIs.
// Makes them. engine: the folder with the build of the engine, for its shaderc.exe. Takes about two seconds. Throws with what is wrong.
void makeSurface(const std::filesystem::path& file, const std::filesystem::path& shaders, const std::filesystem::path& engine);
} // namespace engine
