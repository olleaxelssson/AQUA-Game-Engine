#pragma once
// Which clip a character plays: a graph of states with ways between them, in a .states file. The component StateGraph runs
// one, and AQUA edits it in Tools > State graph. The rules follow AnimationNodeStateMachine of the Godot Engine (MIT License,
// Copyright (c) 2014-present Godot Engine contributors, github.com/godotengine/godot): several ways in one step until one
// that fades, never through the same state twice, and a way at the end begins its fade before the end.
//
//   states 1
//   any 0 200                       the place of Any state in the editor
//   state 1 0 0 "Stand" "idle" 1 1 0    number, place, name, clip, speed, loop, and the meters per second that fit the clip (0: none)
//   state 2 280 0 "Swim" "Swim.states" 1 1 0    a graph inside this state: a file, from the folder of this one
//   mix 1.5 "walk"                  another clip of that state, for this many meters per second. Between two speeds, both play
//   go 0 1.5 "right"               the same with a direction: meters per second ahead (below 0: back) and to the right (below 0: left)
//   way 1 2 0.2 0                   from (0: any state), to, seconds to blend, only at the end of the clip
//   when faster 0.5 ""              a condition of that way: kind, value, name
#include <algorithm>
#include <array>
#include <filesystem>
#include <functional>
#include <string>
#include <vector>
namespace engine {
struct StateGraph {
    enum class When : uint8_t {
        Faster, // Than value, in meters per second along the ground.
        Slower,
        Air, // Longer than a step down takes. For the player, as the next three.
        Ground,
        Rises,
        Falls,
        On, // The channel value.
        Off,
        Least, // The kept number name is at least value.
        Less,
        Count
    };
    struct Condition {
        When when = When::Faster;
        float value = 1;
        std::string name;
    };
    struct State {
        int id = 0;
        float x = 0, y = 0;
        std::string name, clip;
        float speed = 1;
        bool loop = true;
        float pace = 0; // Not 0: the clip goes as fast as the object moves, and this speed fits it.
        struct Mix {
            float pace; // Ahead. Below 0: back.
            std::string clip;
            float side = 0; // To the right. Below 0: left.
        };
        int top = 0; // After flat(): the state of the outer graph that it was in.
        bool graph() const { return clip.ends_with(".states"); } // Another graph runs in it.
        std::vector<Mix> mixes; // Then pace 0 is for standing.
        bool sideways() const { return std::ranges::any_of(mixes, [](auto& m) { return m.side != 0 || m.pace < 0; }); } // The direction counts too.
    };
    struct Way {
        int from = 0, to = 0; // from 0: any state but to.
        float fade = .2f;
        bool end = false;
        std::vector<Condition> conditions; // All of them must hold.
    };
    std::vector<State> states; // The first is the start.
    std::vector<Way> ways;     // The first that can go wins, and those of any state before the others.
    float x = 0, y = 200;      // Of Any state.
    State* find(int id);
    const State* find(int id) const { return const_cast<StateGraph*>(this)->find(id); }
    State& add(const std::string& clip, float x, float y);
    void remove(int id); // Also its ways.
    // The way to take. left: seconds until the clip ends, for a loop the end of this round.
    const Way* next(int state, float left, const std::function<bool(const Condition&)>& holds) const;
    static bool channel(When when) { return when == When::On || when == When::Off; }
    static bool number(When when) { return when == When::Least || when == When::Less; }
    static bool speed(When when) { return when == When::Faster || when == When::Slower; }
    std::string text() const;
    static StateGraph parse(const std::string& text, const std::string& file = "states");
    static StateGraph load(const std::filesystem::path& file);
    // The same with the states of all inner graphs in place of the state that has them. A way to that state goes to their first
    // one, and a way from it goes from each of them, before their own ways. file: where this graph is.
    StateGraph flat(const std::filesystem::path& file, int deep = 0) const;
    void save(const std::filesystem::path& file) const; // Keeps the old file when it fails.
};
// How much of each point counts at a place between them: the three around it, and at the rim or outside it the two of the nearest edge.
// Adapted from Blend2DNode of the Lumix Engine (animation/nodes.cpp, animation/editor/editor_nodes.cpp), MIT License, Copyright (c)
// 2013-9001 Mikulas Florek, see ThirdParty/Lumix/LICENSE. Changed: places outside the points, and points in one line.
class Around {
    std::vector<std::array<float, 2>> points;
    std::vector<std::array<int, 3>> triangles;

  public:
    explicit Around(std::vector<std::array<float, 2>> points = {}); // Of two at the same place, the first counts.
    std::vector<float> at(float x, float y) const;                  // For each point. The sum is 1.
};
} // namespace engine
