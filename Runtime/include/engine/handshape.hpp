#pragma once
// A shape that somebody makes by hand: corners, and faces with any number of them. The component HandShape keeps it as text.
// Each tool leaves a shape that is whole, or throws and changes nothing. Closed shapes stay closed, but for remove().
#include "studio.hpp"
#include <set>
namespace engine {
class HandShape {
  public:
    static constexpr size_t most = 20'000; // Corners, and faces.
    using Edge = std::pair<int, int>;      // Two corners, the lower one first.
    struct Face {
        std::vector<int> corners; // Counterclockwise for (b - a) x (c - a) that points out.
        int part = 0;             // 0: the object itself. Others: an object in it with this part, which has its own material.
        bool smooth = false;
        bool operator==(const Face&) const = default;
    };
    std::vector<Vec3> points;
    std::vector<Face> faces;
    static HandShape from(const std::vector<LitVertex>& mesh); // Triangles in one plane become one face. Throws when it is too large, or not a surface.
    static HandShape read(const std::string& text);            // Throws when it is damaged.
    // Of an object with the component, in the object's own space. Without text it is the model of the object. The last ones are kept.
    static std::shared_ptr<const HandShape> of(const Object& object);
    static int part(const Object& object); // Of its HandShape. 0 also for the whole.
    std::string text() const;
    std::string problem() const; // Empty: it is whole.
    bool closed() const;
    float volume() const;
    static Edge edge(int a, int b) { return {std::min(a, b), std::max(a, b)}; }
    std::set<Edge> edges() const;
    Vec3 normal(size_t face) const;
    std::set<int> cornersOf(const std::set<int>& faces) const;
    std::vector<std::array<int, 3>> triangles(size_t face) const; // Corners, turned as the face.
    std::vector<LitVertex> mesh(int part, const Matrix& pose, float tile) const; // In the world. part -1: all. tile: meters of the picture.
    // The tools. Meters are those of the points, so one with a scale must be scaled() before and after.
    HandShape scaled(Vec3 by) const;
    void move(const std::set<int>& points, const Matrix& by);
    void pullOut(const std::set<int>& faces, float far_); // They keep their numbers. New faces come around them.
    void inset(const std::set<int>& faces, float width);
    void bevel(const std::set<Edge>& edges, float width);
    std::set<Edge> cutRing(Edge start, float part = .5f); // Across faces with four corners, as far as they go. Returns the new edges.
    void subdivide(float sharp = 180);    // Rounds the whole shape: each face becomes as many as it has corners. Edges with a bend of more degrees stay.
    void bridge(int a, int b);            // Two faces with as many corners go, and new ones lead from one to the other.
    void bridge(Edge a, Edge b);          // Two edges at holes get a face between them.
    void fill(const std::set<Edge>& holes); // All holes with one of these edges.
    void join(const std::set<int>& points); // To one, in their middle.
    void remove(const std::set<int>& faces); // This leaves a hole.
    void removeEdges(const std::set<Edge>& edges); // The faces beside each become one.
    void removePoints(const std::set<int>& points);

  private:
    struct Fan { // The faces around a corner that go from edge to edge.
        std::vector<std::pair<int, int>> at; // Face, and place in it. Each next one is across the edge that comes into this one.
        bool closed = false;
    };
    std::map<Edge, std::pair<int, int>> sides() const; // Directed: from the first to the second. Its face, and the place of the first.
    std::vector<Fan> fans(int point) const;
    std::map<std::pair<int, int>, int> detach(const std::set<int>& faces); // New corners by the old one and the face. Faces come where they were apart.
    template <typename Change> void change(Change tool); // On a copy, which must be whole.
    void clean();
    void dropStraight(const std::set<int>& points);
};
} // namespace engine
