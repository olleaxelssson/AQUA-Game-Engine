#pragma once
// Where characters can walk, and the way from one place to another. The components Navigation, Agent, Obstacle and Link use
// it, and scripts get it from Components::navigation().
#include "studio.hpp"
#include <optional>
namespace engine {
struct WalkSettings {
    Vec3 low{}, high{};  // The box to look in.
    float cell = .25f;   // Meters. Smaller is more exact, and takes more time and memory.
    float radius = .35f, height = 1.8f, climb = .4f, slope = 45; // Of who walks. climb: the highest step. slope: degrees.
};
struct Route {
    struct Point {
        Vec3 at;            // On the floor.
        bool link = false;  // The way from the point before goes over a Link.
    };
    std::vector<Point> points; // From the start to the goal. Straight between them.
    bool complete = false;     // false: it ends at the place nearest to the goal that can be reached.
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
    };
    Route route(Vec3 from, Vec3 to, const std::vector<Link>& links) const; // Empty without a floor near the start or the goal.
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
    // On the map that has both ends.
    Route route(Vec3 from, Vec3 to) const;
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
};
// The map for a Navigation component, from the Fixed bodies. Objects with an Obstacle or an Agent are left out.
std::shared_ptr<WalkMap> walkMap(const Physics& physics, const Level& level, Vec3 center, const Component& navigation);
} // namespace engine
