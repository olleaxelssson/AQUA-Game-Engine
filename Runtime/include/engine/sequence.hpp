#pragma once
// In-engine cutscenes. A sequence is a text file with a timeline of cameras, actor marks, spoken lines, fades and events.
// The engine evaluates it; the game draws its actors, subtitles and reacts to its events.
//
//   length 24
//   fade 0 1                      time, black (0 to 1); values in between are eased
//   fade 2 0 circle               the black gets to this as a circle that opens or closes. sweep: from the left to the right.
//                                 blinds: in twelve strips
//   shot 0 eye 1 2 3 look 0 1 9 fov 40    a cut to a new shot
//   move 6 eye 4 2 3 look 0 1 9 fov 35    the camera arrives here, smoothly, within the same shot
//   mark 0 tove at 0 0 4 face 90 play idle
//   mark 5 tove at 0 0 9 face 0 play walk it walks from the earlier mark and arrives here at 5
//   say 1.5 4 Tove Words until the end of the line
//   event 7 door
//
// A camera can hold on to an object, or to Player: watch keeps the eye still and looks at it, follow goes along with it, and ride also
// turns with it. Then look, and for the last two eye, count from the object. blur is for what is nearer or farther than the look point.
//   shot 9 eye 0 2 -5 look 0 1 0 fov 50 blur 0.6 follow "Red car"
//
// A film of recorded play (playtest.hpp) begins with the file and the second of it. It has cameras, words and fades, but no marks or events:
//   play 3.5 "Playtests/Jump.play"
//   figure "Man"                  this object of the scene shows where the player is
//   speed 2 0.25                  from 2 s on the play goes at a quarter of its speed. 0: it stands still
#include <engine/math.hpp>
#include <functional>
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
    enum Shape : uint8_t { Even, Circle, Sweep, Blinds, Shapes }; // How the black comes and goes.
    enum Side : uint8_t { Left, Right, Top, Bottom, Sides }; // Where a sweep or the strips come from.
    struct Stop {
        float at, black;
    };
    struct Frame {
        std::optional<Camera> camera; // None before the first shot.
        std::map<std::string, Actor> actors;
        const Line* line = nullptr;
        float black = 0;
        Shape shape = Even;
        bool leaves = false; // The black gets less.
        Side side = Left;
        std::optional<Vec3> around; // The middle of a circle in the world. None: that of the picture.
        std::array<float, 2> middle(float w, float h) const; // Of a circle, in pixels. At the edge when it is out of view.
        // Where the black of a shape begins and ends in a picture of w x h, with straight ways between: pixels from the middle
        // for Circle, else from its side. Black must be more than 0 and less than 1.
        std::vector<Stop> stops(float w, float h) const;
        int shot = -1;
        float blur = 0; // Of what is not at Camera::target. See PostSettings::blur.
    };
    static Sequence load(const std::filesystem::path& file);
    static Sequence parse(const std::string& text, const std::string& file = "sequence");
    using Place = std::function<std::optional<Matrix>(const std::string&)>; // Where an object is now. Nothing: there is none.
    Frame sample(float time, const Place& place = {}) const;
    // Events with from < time <= to. Pass a negative `from` for the first step so that events at 0 count.
    std::vector<std::string> events(float from, float to) const;
    float length() const { return end; }

    // The timeline itself, for editors. Keep each list in order of time (sort does it) and start views with a cut.
    struct View {
        float time;
        bool cut; // shot, not move.
        Vec3 eye, look;
        float fov;
        float blur = 0;
        enum Hold : uint8_t { Free, Watch, Follow, Ride } hold = Free;
        std::string on{}; // The object.
        // The two points in the world while the object is there, and back.
        void place(const Matrix& object), unplace(const Matrix& object);
    };
    struct Mark {
        float time;
        Vec3 position;
        float yaw; // Radians.
        std::string clip;
    };
    float end = 0;
    std::string play, figure; // Not empty: a film of this recording, from the folder of the project.
    float from = 0;           // The second of the recording at the start.
    std::vector<std::pair<float, float>> speeds;
    static constexpr float fastest = 8;
    double played(float time) const; // The second of the recording at this time.
    std::vector<View> views;
    std::map<std::string, std::vector<Mark>> marks;
    std::vector<Line> lines;
    struct Fade {
        float time, black;
        Shape shape = Even; // From the one before to this one.
        Side side = Left;
        std::string on{};   // The object in the middle of a circle.
    };
    std::vector<Fade> fades;
    std::vector<std::pair<float, std::string>> cues;
    std::vector<std::pair<float, std::string>> notes; // Comments, with the time of the row after them. -1: before length.
    void sort();
    std::string text() const; // The file format above, in order of time.
    // Writes text() after checking that it loads again. Throws, and keeps the old file, when it does not.
    void save(const std::filesystem::path& file) const;
};
} // namespace engine
