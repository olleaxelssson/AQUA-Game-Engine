#pragma once
// What characters know and decide. A Brain is a tree of choices in a .brain file: the component Brain runs one, and AQUA edits
// it in Tools > Brain. The component Senses fills a Mind, and scripts get all of it from Components::minds().
//
//   brain 1
//   first "Guard"                       the first child that works. A child is two spaces further to the right
//     if "" what 0                      a condition, with what to do while it holds
//       attack "Punch" reach 2          a task, with its text and its numbers. Those that are not there have their default
//     patrol "Post 1, Post 2" speed 1.5
//
// One that begins with rules is for the component Rules: what happens in a level, without a character.
#include "component.hpp"
#include <filesystem>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <vector>
namespace engine {
struct Brain {
    struct Kind {
        const char *name, *title, *help;
        const char* text; // What its text is. Null: only a name for people.
        size_t most;      // Children: 0 for a task, 1, or many.
        std::vector<ComponentType::Field> fields;
    };
    static const std::vector<Kind>& kinds();
    static const Kind& kind(const std::string& name); // Throws when there is none.
    struct Node {
        std::string kind, text;
        std::vector<float> values; // As the fields of its kind.
        int depth = 0;
        float get(const char* field) const;
    };
    std::vector<Node> nodes; // Each one, then all below it. The first has all others.
    size_t end(size_t node) const; // After the last one below it.
    int parent(size_t node) const; // -1 for the first.
    std::vector<size_t> children(size_t node) const;
    bool takes(size_t node) const; // It can have one more child.
    size_t add(size_t parent, const std::string& kind); // As the last child. Gives its place.
    void remove(size_t node); // With all below it. Not the first.
    size_t shift(size_t node, int by); // Before or after its neighbour. Gives its new place.
    size_t move(size_t node, size_t to); // To be the last child of another. Gives its new place, or the old one when it cannot.
    std::string text() const;
    static Brain parse(const std::string& text, const std::string& file = "brain");
    static Brain load(const std::filesystem::path& file);
    void save(const std::filesystem::path& file) const; // Keeps the old file when it fails.
    // The same with the brains of all "brain" parts in their place. file: where this one is, and those beside it. places: of each
    // part here, the place that it has there. Throws for one that is inside itself.
    Brain flat(const std::filesystem::path& file, std::vector<size_t>* places = nullptr, int deep = 0) const;
    bool rules() const { return !nodes.empty() && nodes[0].kind == "rules"; } // For the component Rules.
    struct Ready {
        const char *name, *help, *text;
    };
    static const std::vector<Ready>& ready(); // To begin with.
};
std::set<std::string> movedNames(const Level& level); // By the "move" parts of its Brain and Rules components.
// What the characters of a level know, by object. A foe can also be player.
struct Minds {
    struct Known {
        Vec3 at{}, way{};  // Where it was seen last, and how fast it went.
        float ago = 0;     // Seconds since then.
        float sure = 0;    // At 1 it knows this foe.
        bool sight = false; // It sees it now.
    };
    struct Mind {
        std::map<size_t, Known> known;
        std::optional<size_t> foe; // The one that it goes for.
        std::optional<Vec3> odd;   // A noise, or something that it half saw.
        float oddAgo = 0, hurtAgo = 1e9f;
        float sees = 0, angle = 0; // Of its Senses, for drawing. angle: half of it, in radians.
        std::map<std::string, float> notes; // Also for scripts. The Brain saves those that it uses.
        enum Result : char { No, Works, Fails, Goes };
        std::vector<Result> nodes; // Of its Brain in the last step, for AQUA.
        const Known* about() const { // Its foe.
            auto it = foe ? known.find(*foe) : known.end();
            return it == known.end() ? nullptr : &it->second;
        }
    };
    struct Spot { // A place to use.
        float low, high;
        int channel;
        std::string clip;
        size_t by = 0;
        double until = 0; // by has it until then.
    };
    std::map<size_t, int> teams; // Of the objects that can be a foe. The player has 1 when it is not here.
    std::map<size_t, Mind> minds;
    std::map<size_t, Spot> spots;
    std::map<size_t, std::map<size_t, double>> attackers, circling; // Of a foe: who, and until when.
    struct Place {
        Vec3 at;
        double until;
    };
    std::map<size_t, Place> covers; // Where each one hides.
    double now = 0; // Seconds of play.
    int team(size_t who) const;
    bool foes(size_t a, size_t b) const { return team(a) && team(b) && team(a) != team(b); } // Team 0 has no foes.
};
} // namespace engine
