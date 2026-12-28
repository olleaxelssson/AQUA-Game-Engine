#pragma once
// Effects of many parts: fire with smoke and light, an explosion with sparks and a sound. A .effect file, see Docs/Effects.md.
// The component Effect plays it, and so does Components::effect.
#include <engine/studio.hpp>
#include <memory>
#include <optional>
namespace engine {
// A value over the life of a particle: 0 is its birth and 1 its end.
struct Curve {
    struct Point {
        float at, value;
        std::optional<float> slope{}; // From its handle. None: straight to the points beside it.
        bool operator==(const Point&) const = default;
    };
    std::vector<Point> points{{0, 1}, {1, 1}}; // At least one, in the order of time.
    float at(float t) const;
    bool operator==(const Curve&) const = default;
};
struct Effect {
    enum class Kind : uint8_t { Particles, Light, Sound, Count };
    enum class Start : uint8_t { Point, Ball, Box, Ring, Model, Count };
    // Who makes a part: the effect, or each particle of another part when it is born, on its way, when it hits something, at its end.
    enum class Born : uint8_t { Effect, Birth, Way, Hit, End, Count };
    struct Shade {
        float at;
        Color color;
        bool operator==(const Shade&) const = default;
    };
    struct Part {
        std::string name = "Part";
        Kind kind = Kind::Particles;
        Start start = Start::Point;
        Born born = Born::Effect;
        int parent = -1;   // The part whose particles make these. It stands before this one, so parts cannot make each other for ever.
        std::string file;  // The picture, or the sound.
        std::string model; // For Start::Model. Empty: the object that has the effect.
        float delay = 0, seconds = 1, rate = 20, burst = 0, most = 500;
        float life = 1, speed = 1, cone = 15, outward = 0, inherit = 0, vary = .3f;
        float wide = 1, high = 1, deep = 1;
        float gravity = 0, drag = 0, swirl = 0, curl = 0, curlSize = 1, pull = 0, pullReach = 5, pullFade = 0, pullLine = 0, solid = 0, bounce = .3f;
        float size = .3f, stretch = 0, trail = 0, turn = 0, opacity = 1, glow = 0;
        float columns = 1, rows = 1, rounds = 1;
        float bright = 10, reach = 0, volume = 1, pitch = 1;
        Curve sizes, opacities, speeds; // Times size, opacity and speed.
        std::vector<Shade> colors{{0, {1, 1, 1}}}; // In the order of time.
        Color color(float t) const;
        int mixColors(size_t k); // Puts up to 7 colors between color k and the next one, around the color wheel. How many.
        bool operator==(const Part&) const = default;
    };
    struct Field {
        const char* name;
        float Part::*value;
        float low, high;
        bool whole;
        const char* kinds; // Which parts have it: p, l and s.
        const char* help;
    };
    static const std::vector<Field>& fields();
    float seconds = 2; // Of one round.
    bool loop = false;
    std::vector<Part> parts;
    float length() const; // Of one round, or until the last particle of one without loop can be gone.
    void check() const;   // Throws what is wrong.
    void remove(int part); // With all that its particles make.
    std::string text() const;
    static Effect parse(const std::string& text, const std::string& name);
    static Effect load(const std::filesystem::path& file); // Its files are whole paths then.
    void save(const std::filesystem::path& file) const;
    static const std::vector<std::string>& ready(); // The names of those that come with the engine. As a file: "@Boom".
    static Effect of(const std::string& file); // load(), or a ready one.
    std::vector<std::string*> files(); // Of its pictures, sounds and models, without empty and built-in ones.
    bool operator==(const Effect&) const = default;
};
// 4 by 4 pictures of a puff that breaks up. The key "@puffs".
Image puffs();
} // namespace engine
