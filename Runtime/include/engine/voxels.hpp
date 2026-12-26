#pragma once
// Ground of small cells, for the component Voxels: with caves and overhangs, and it changes while the game plays.
#include "studio.hpp"
#include <functional>
namespace engine {
class Voxels {
  public:
    static constexpr int chunk = 16, kinds = 4, most = 1 << 24;
    using Mesh = std::shared_ptr<const std::vector<LitVertex>>; // Null: nothing.
    int x = 0, y = 0, z = 0; // Cells in the box of the object.
    float size = 1, tile = 2; // Meters of a cell, and of the picture.
    bool blocks = false;     // Else smooth.
    std::vector<int8_t> solid; // Of the middle of each cell: over 0 is ground, 64 for each cell of depth.
    std::vector<uint8_t> kind; // Which material.
    std::vector<std::array<Mesh, kinds>> pieces; // Of each chunk and kind, from the middle of the box, in meters.
    size_t version = 0; // Rises with each change.

    // The ground of an object with a Voxels: from its values, with the changes in the text of the component. Kept for the next call.
    static std::shared_ptr<const Voxels> of(const Object& object);
    static void keep(const Object& object, std::shared_ptr<const Voxels> now); // This is what of() would make.
    // The part of the object: 0 for the one with the box, which has the first kind.
    static int part(const Object& object);
    static Matrix place(Matrix pose); // Of its pieces: that of the object, without its size.

    enum class How : uint8_t { Dig, Fill, Smooth, Paint };
    // Changes a ball around a place in the box. radius 0: only the cell there. free: these places stay without ground. Returns the
    // cubic meters that came or went, of each kind.
    std::array<float, kinds> change(Vec3 at, float radius, How how, int kind = 0, const std::function<bool(Vec3)>& free = nullptr);
    std::vector<size_t> refresh(); // Makes the pieces that changed new. Returns their chunks.
    bool ground(Vec3 at) const;
    std::optional<float> raycast(Vec3 from, Vec3 way) const; // As a part of way, to the first ground. Both are in the box.
    std::optional<size_t> cell(Vec3 at) const; // Its index.
    Vec3 middle(size_t cell) const;
    std::vector<float> changes(const Voxels& from) const; // Never empty.
    void changes(const Voxels& from, const std::vector<float>& values); // Throws for a ground of another size.
    static std::string text(const std::vector<float>& changes);
    std::vector<LitVertex> mesh(int kind) const; // All chunks. Below 0: all kinds.

  private:
    std::vector<char> old; // Chunks that wait for refresh().
    int across = 0, up = 0, deep = 0; // Chunks.
    void touched(int i, int j, int k);
    std::array<Mesh, kinds> piece(size_t chunk) const;
    size_t index(int i, int j, int k) const { return (size_t(k) * size_t(y) + size_t(j)) * size_t(x) + size_t(i); }
};
} // namespace engine
