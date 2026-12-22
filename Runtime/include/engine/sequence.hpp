#pragma once
// In-engine cutscenes. A sequence is a text file with a timeline of cameras, actor marks, spoken lines, fades and events.
// The engine evaluates it; the game draws its actors, subtitles and reacts to its events.
//
//   length 24
//   fade 0 1                      time, black (0 to 1); values in between are eased
//   shot 0 eye 1 2 3 look 0 1 9 fov 40    a cut to a new shot
//   move 6 eye 4 2 3 look 0 1 9 fov 35    the camera arrives here, smoothly, within the same shot
//   mark 0 tove at 0 0 4 face 90 play idle
//   mark 5 tove at 0 0 9 face 0 play walk it walks from the earlier mark and arrives here at 5
//   say 1.5 4 Tove Words until the end of the line
//   event 7 door
#include <engine/math.hpp>
#include <map>
#include <string>
namespace engine {
class Sequence {
  public:
    struct Actor {
        Vec3 position;
        float yaw = 0; // Radians.
        std::string clip;
        float clipTime = 0; // Since this clip started.
        std::string before; // The clip it follows, for a blend at its start. Empty for the first.
        float beforeTime = 0; // Since that one started.
    };
    struct Line {
        float start, length;
        std::string speaker, text;
    };
    struct Frame {
        std::optional<Camera> camera; // None before the first shot.
        std::map<std::string, Actor> actors;
        const Line* line = nullptr;
        float black = 0;
        int shot = -1;
    };
    static Sequence load(const std::filesystem::path& file);
    static Sequence parse(const std::string& text, const std::string& file = "sequence");
    Frame sample(float time) const;
    // Events with from < time <= to. Pass a negative `from` for the first step so that events at 0 count.
    std::vector<std::string> events(float from, float to) const;
    float length() const { return end; }

    // The timeline itself, for editors. Keep each list in order of time (sort does it) and start views with a cut.
    struct View {
        float time;
        bool cut; // shot, not move.
        Vec3 eye, look;
        float fov;
    };
    struct Mark {
        float time;
        Vec3 position;
        float yaw; // Radians.
        std::string clip;
    };
    float end = 0;
    std::vector<View> views;
    std::map<std::string, std::vector<Mark>> marks;
    std::vector<Line> lines;
    std::vector<std::pair<float, float>> fades;
    std::vector<std::pair<float, std::string>> cues;
    std::vector<std::pair<float, std::string>> notes; // Comments, with the time of the row after them. -1: before length.
    void sort();
    std::string text() const; // The file format above, in order of time.
    // Writes text() after checking that it loads again. Throws, and keeps the old file, when it does not.
    void save(const std::filesystem::path& file) const;
};
} // namespace engine
