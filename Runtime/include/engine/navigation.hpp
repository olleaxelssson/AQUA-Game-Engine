#pragma once
// Where characters can walk, and the way from one place to another. The components Navigation, Agent, Obstacle and Link use
// it, and scripts get it from Components::navigation().
#include "studio.hpp"
#include <functional>
#include <optional>
namespace engine {
struct WalkSettings {
    Vec3 low{}, high{};  // The box to look in.
    float cell = .25f;   // Meters. Smaller is more exact, and takes more time and memory.
    float radius = .35f, height = 1.8f, climb = .4f, slope = 45; // Of who walks. climb: the highest step. slope: degrees.
};
struct Route {
    enum class Way : uint8_t { Floor, Link, Jump, Climb }; // Link: of the component. Jump: over a gap or down.
    struct Point {
        Vec3 at;              // On the floor.
        Way way = Way::Floor; // From the point before.
        bool leaps() const { return way == Way::Jump || way == Way::Climb; }
    };
    std::vector<Point> points; // From the start to the goal. Straight between them.
    bool complete = false;     // false: it ends at the place nearest to the goal that can be reached.
};
// What a character can do besides walking, in meters. See the component Leaps.
struct Leap {
    float gap = 0;          // From edge to edge.
    float up = 0, down = 0; // The highest ledge that it climbs, and the deepest place that it jumps down to.
    explicit operator bool() const { return gap > 0 || up > 0 || down > 0; }
    auto operator<=>(const Leap&) const = default;
};
Leap leapOf(const Object& object);
// The way through the air from one place to another.
struct Flight {
    Vec3 from{}, to{};
    Route::Way way = Route::Way::Jump;
    float seconds = 0, rise = 0, time = 0; // rise: meters per second at the start of a jump.
    Flight() = default;
    Flight(Vec3 from, Vec3 to, Route::Way way, float speed = 4); // speed: over a Link.
    Vec3 at(float time) const;
};
// The floors of a part of the scene, in square cells. The method follows Recast (github.com/recastnavigation, zlib license):
// columns of solid spans, enough room above, and a distance to edges and walls. The code is our own, and searches the cells
// themselves, without polygons.
class WalkMap {
  public:
    WalkMap(const std::vector<Physics::Surface>& surfaces, const WalkSettings& settings);
    int nearest(Vec3 at, float reach = 2) const; // A free cell, or -1.
    Vec3 center(int cell) const;
    size_t size() const { return cells.size(); }
    bool blocked(int cell) const { return blocks[size_t(cell)] > 0; }
    void block(const Physics::Box& box, int by); // by: 1 or -1.
    using Zones = std::map<size_t, std::pair<Physics::Box, float>>; // By object. The number: how many times longer the way is in it.
    void cost(const Zones& zones); // In place of those before. Where two are, the higher one counts.
    struct Link {
        int from, to;
        Route::Way way = Route::Way::Link;
        float cost = 0; // As meters. Not less than the distance. 0: the distance.
    };
    // leaps: those of leaps(). Empty without a floor near the start or the goal.
    Route route(Vec3 from, Vec3 to, const std::vector<Link>& links, const std::vector<Link>& leaps = {}) const;
    std::vector<bool> reached(Vec3 from, const std::vector<Link>& links) const; // Of each cell: a route from here gets there. One search for all.
    // From edges of the floor to another floor, by from. clear: nothing solid is in this upright box.
    std::vector<Link> leaps(const Leap& can, const std::function<bool(Vec3 center, Vec3 size)>& clear) const;
    std::vector<std::array<Vec3, 4>> areas() const; // For drawing.
    const WalkSettings settings;

  private:
    struct Cell {
        float floor, ceiling;
        int x, z;
        std::array<int, 4> next; // -x, +x, -z, +z. -1: no way.
    };
    std::vector<Cell> cells;
    std::vector<int> first; // Of each column, in cells. One more at the end.
    std::vector<uint16_t> blocks;
    std::vector<float> costs; // Empty: 1 everywhere.
    float costOf(int cell) const { return costs.empty() ? 1 : costs[size_t(cell)]; }
    template <class F> void inside(const Physics::Box& box, float margin, F each); // Calls each(cell).
    int width = 0, depth = 0;
    int step(int cell, int side) const; // To a free cell, or -1.
    bool straight(int from, int to, float most = 1e9f) const; // most: the highest cost on the way.
    friend class Navigation;
};
// All maps of a scene that plays, with what is in the way now.
class Navigation {
  public:
    void add(size_t object, std::shared_ptr<WalkMap> map);
    void obstacle(size_t object, const std::optional<Physics::Box>& box);
    void link(size_t object, const std::optional<std::pair<Vec3, Vec3>>& ends, bool back = true);
    void zone(size_t object, const std::optional<std::pair<Physics::Box, float>>& zone);
    void remove(size_t object); // All of the object.
    // On the map that has both ends. can: the first time that somebody asks with these numbers, it looks for all such places.
    Route route(Vec3 from, Vec3 to, const Leap& can = {}) const;
    std::vector<bool> reached(const WalkMap& map, Vec3 from) const; // Without leaps.
    std::function<bool(Vec3 center, Vec3 size)> clear; // For leaps. Without it there are none.
    std::map<size_t, Flight> flights;                   // Of the characters in the air. Components::step moves them.
    std::optional<float> floor(Vec3 at) const; // The height of the nearest one.
    bool straight(Vec3 from, Vec3 to) const; // There is floor all the way, and nothing between.
    int version() const { return changes; }    // Another number when a way opened or closed.
    const std::map<size_t, std::shared_ptr<WalkMap>>& maps() const { return all; }
    const WalkMap::Zones& costly() const { return zones; }
    std::map<size_t, Route> routes; // Of the agents, for drawing.

  private:
    struct Way {
        Vec3 from, to;
        bool back;
    };
    std::map<size_t, std::shared_ptr<WalkMap>> all;
    std::map<size_t, Physics::Box> boxes;
    std::map<size_t, Way> ways;
    WalkMap::Zones zones;
    int changes = 0;
    struct Leaps {
        std::vector<WalkMap::Link> all, open; // open: without those that go through an Obstacle.
        int version = -1;
    };
    mutable std::map<std::pair<size_t, Leap>, Leaps> found; // By map.
    std::vector<WalkMap::Link> linksOn(const WalkMap& map) const;
};
// The map for a Navigation component, from the Fixed bodies. Objects with an Obstacle or an Agent are left out.
std::shared_ptr<WalkMap> walkMap(const Physics& physics, const Level& level, Vec3 center, const Component& navigation);
} // namespace engine
