#pragma once
// Branching stories. A .story file is a graph of steps: spoken lines, answers, goals on the map, conditions and changes in the
// level. The component Story runs one, and AQUA edits it in Tools > Story. Objects, people and places are names of objects.
//
//   story 1
//   node 2 say 240 40 0 0 "Guard" "Stop! Who are you?"     number, kind, place in the editor, mode, value, object, text
//   voice "Guard voice"                                  for say and choose: the object whose sound plays with the words
//   size 480 260                                          for group: how wide and high it is
//   way 3 ""                                               the next step, 0 for the end; an answer has its words
//   if 0 2 "trust Guard" "He does not trust you"           after a way of choose: mode and value as in check, the number, the reason
#include "studio.hpp"
#include <set>
namespace engine {
struct Story {
    // object, text, mode and value mean, for each kind:
    enum class Kind : uint8_t {
        Start,
        Say,    // The speaker and the words.
        Choose, // The same, then one way for each answer.
        Goal,   // The place, and what the screen says until the player is there. value: the radius. mode 1: also a checkpoint.
        Wait,   // mode 0: value seconds. 1, 2: until the channel is on, off.
        Check,  // Two ways, yes and no. mode 0, 1: the kept number named text is at least, less than value. 2: the channel is on.
        Change, // mode 0, 1: set, add to the kept number. 2, 3: the channel on, off again.
        Object, // mode 0, 1: show, hide. 2: play its sound. 3: play its clip named text. 4: go to the level of its Exit.
        Note,   // Words for the makers of the game. No way goes to it, and the game does not use it.
        Group,  // A frame with a name around steps, for the makers as well.
        Count
    };
    struct Way {
        std::string text;
        int to = 0;
        int need = -1; // An answer that is only there when this is so: the mode of a Check. -1: always there.
        float value = 1;
        std::string number, reason; // With a reason, the answer shows in gray with it when it cannot be chosen. Else it is hidden.
        bool operator==(const Way&) const = default;
    };
    struct Node {
        int id = 0;
        Kind kind = Kind::Say;
        float x = 0, y = 0;
        int mode = 0;
        float value = 0;
        float wide = 0, high = 0; // Of a Group.
        std::string object, text, voice;
        std::vector<Way> ways;
    };
    static constexpr size_t answers = 6; // The most of one Choose.
    std::vector<Node> nodes;
    Node* find(int id);
    const Node* find(int id) const { return const_cast<Story*>(this)->find(id); }
    Node& add(Kind kind, float x, float y); // With its ways and useful values.
    void remove(int id);                    // Also the ways to it.
    static const char* modes(Kind kind);    // Names for 0, 1 and so on, each with a \0 behind it. Null: it has no modes.
    static bool silent(Kind kind) { return kind == Kind::Note || kind == Kind::Group; } // Not a part of the game.
    static bool channel(const Node& node);  // Its value is a channel.
    std::string text() const;
    static Story parse(const std::string& text, const std::string& file = "story");
    static Story load(const std::filesystem::path& file);
    void save(const std::filesystem::path& file) const; // Keeps the old file when it fails.
};
// Why a step cannot do its work in this level. Empty when it can.
std::string storyProblem(const Story& story, const Story::Node& node, const Level& level);
// Goes through all ways of a story, again and again as with a person who talks each time, and tells which steps and answers nobody can
// reach. elsewhere: numbers that something else changes also; those, the channels, and numbers that the story only reads can be anything.
std::vector<std::string> unreachable(const Story& story, const std::set<std::string>& elsewhere = {});
} // namespace engine
