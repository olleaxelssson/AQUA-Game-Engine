#pragma once
// Lessons that AQUA shows beside the editor. A lesson is a text file: words, what to click, and how to know that it is done.
//
//   lesson "First scene"
//   about What one makes in it
//   level Levels/Main.level       of the project for lessons
//   needs has "Floor"             a check that must hold before the lesson begins. It comes from an earlier lesson
//   finish add "Box"              a step, with its title
//   text Words of the step. More lines go on with the same words
//   do right:below the rows|3D object|+ Box    the mouse and the keys. AQUA lights the part to click, Show me does them, and so does the test
//   check has "Box"               the step is done when all its checks hold. A step without one has the button Next
//
// Checks look at the result, so it does not matter how the user got there:
//   has "Coin"                    an object of the scene
//   has "Coin" Spin               and it has this component
//   value "Door" Move y > 1       a number of a component, or: position, rotation or scale with x, y or z, or body with is (1: solid, 2: falls)
//   changed "Crate"               it is not where it was when the lesson began. back "Crate": it is there again
//   is playing                    a word that the editor says of itself. not playing
#include <engine/studio.hpp>
#include <map>
#include <set>
namespace engine {
struct LessonCheck {
    std::string what, object, group, field; // what: has, value, changed, back, is or not. For the last two, field is the word.
    bool above = true;                      // For value: more than number, or less.
    float number = 0;
};
struct LessonStep {
    std::string title, text;
    std::vector<std::string> acts;
    std::vector<LessonCheck> checks;
};
struct Lesson {
    std::string name, about, level;
    std::vector<LessonCheck> needs;
    std::vector<LessonStep> steps;
    static Lesson load(const std::filesystem::path& file);
    static Lesson parse(const std::string& text, const std::string& file = "lesson");
};
// The words that hold now, and where the objects were when the lesson began.
struct LessonState {
    const Level* level;
    std::map<std::string, Vec3> begin;
    std::set<std::string> now;
};
bool holds(const LessonCheck& check, const LessonState& state);
std::map<std::string, Vec3> placesIn(const Level& level); // For LessonState::begin.
}
