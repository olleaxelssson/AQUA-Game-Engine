#pragma once
// Private to Engine::Runtime. Finds the objects that others hide from a camera, on the CPU and for the same picture.
#include <engine/studio.hpp>
#include <span>
namespace engine {
// Solid meshes are drawn into cells of 8 x 8 pixels that have a bit for each pixel and one depth, the farthest. This is the
// idea of "Masked Software Occlusion Culling" (Hasselgren, Andersson, Akenine-Moller, 2016), written for few large meshes.
class Occlusion {
    struct Part { // Of a cell that is not full.
        uint64_t mask[2]{}; // The pixels of a near and a far layer.
        float depth[2]{};   // 1 / distance: the smallest of a layer.
    };
    std::vector<Part> parts;
    std::vector<uint8_t> touched; // Whether this frame has used the partial layers of each cell.
    std::vector<float> full; // Of each cell: all its pixels are at least this near, as 1 / distance. 0: not all have something.
    int width = 0, height = 0, across = 0, down = 0; // Pixels and cells.
    float nearPlane = 0;
    Matrix vp;
    bool any = false;
    struct Point {
        double x, y, z; // Pixels, and 1 / distance.
    };
    void triangle(const Point& a, Point b, Point c);
    void cover(size_t cell, uint64_t mask, float depth);
    bool covered(double left, double top, double right, double bottom, double nearest) const; // Pixels and a distance.

  public:
    void begin(int width, int height, const Matrix& viewProjection, float nearPlane); // Of a camera with perspective.
    void add(std::span<const LitVertex> triangles, const Matrix& pose);               // The nearest meshes first hide the most.
    bool hides(Vec3 center, Vec3 extent, const Matrix& pose) const;                   // A box. Never one that shows a pixel.
    bool hides(std::span<const Vec3> points) const;                                   // All that is between these places in the world.
    bool empty() const { return !any; }
};
// Boxes that are fully inside a mesh, the largest first. Only parts that are closed count, so nothing can be seen through one.
std::vector<DetailedMesh::Box> solidBoxes(std::span<const LitVertex> triangles);
void addBox(Occlusion& to, const DetailedMesh::Box& box, float smaller, const Matrix& pose);
// A simple mesh of a field for Occlusion: 32 x 32 squares, nowhere above the field. So for an eye above the field, it hides
// nothing that the field shows.
std::vector<LitVertex> underTerrain(const Terrain& terrain);
} // namespace engine
