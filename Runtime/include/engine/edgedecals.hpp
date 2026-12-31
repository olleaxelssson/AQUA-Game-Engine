#pragma once
#include <engine/math.hpp>
#include <engine/studio.hpp>
#include <map>
#include <numbers>

namespace engine {
struct EdgeDecalSettings {
    float width = .035f; // Reach on each face in meters at creation time.
    float angle = 45, shortest = .1f;
    float opacity = .8f, breakup = .65f;
    Color color = 0xc3ac84;
};

// Bake projectors into ordinary child objects. Shared positions reconnect mesh
// corners split at UV and normal seams. Ignore boundaries and nonmanifold edges.
inline std::vector<Object> edgeDecals(std::span<const LitVertex> mesh, const Matrix& pose,
                                      int parent, const EdgeDecalSettings& settings) {
    if (!(settings.width >= .001f && settings.width <= 10 && settings.angle >= 1 && settings.angle <= 179 &&
          settings.shortest >= 0 && settings.opacity >= 0 && settings.opacity <= 1 &&
          settings.breakup >= 0 && settings.breakup <= 1) || mesh.size() % 3)
        throw std::invalid_argument("Invalid edge decal settings or triangle list");
    auto world = [&](Vec3 p) {
        auto row = [&](int j) { return pose.m[j]*p.x + pose.m[4+j]*p.y + pose.m[8+j]*p.z; };
        return Vec3{row(0), row(1), row(2)};
    };
    using Point = std::array<float, 3>;
    struct Pair {
        int count = 0;
        Vec3 normal[2]{}, local[2]{};
    };
    std::map<std::pair<Point, Point>, Pair> edges;
    for (size_t i = 0; i < mesh.size(); i += 3) {
        auto a = mesh[i].pos, b = mesh[i+1].pos, c = mesh[i+2].pos;
        auto normal = cross(world(b-a), world(c-a)), local = cross(b-a, c-a);
        // Some sources use the same winding on opposite sides. Orient the
        // face plane by its authored normals without using their smooth angle.
        if (dot(local,mesh[i].normal+mesh[i+1].normal+mesh[i+2].normal) < 0)
            local = -local, normal = -normal;
        if (length(normal) < 1e-8f || length(local) < 1e-10f)
            continue;
        for (int j = 0; j < 3; j++) {
            Vec3 p = mesh[i+j].pos, q = mesh[i+(j+1)%3].pos;
            if (length(world(q-p)) < settings.shortest)
                continue;
            Point from{p.x,p.y,p.z}, to{q.x,q.y,q.z};
            if (to < from)
                std::swap(from, to);
            if (edges.size() >= 500000)
                throw std::runtime_error("Too many candidate edges. Raise the minimum length or split the mesh.");
            auto& e = edges[{from,to}];
            if (e.count < 2) {
                e.normal[e.count] = normal*(1/length(normal));
                e.local[e.count] = local*(1/length(local));
            }
            e.count++;
        }
    }
    const float limit = std::cos(settings.angle*std::numbers::pi_v<float>/180);
    std::vector<Object> decals;
    for (const auto& [key, faces] : edges) {
        if (faces.count != 2 || dot(faces.normal[0],faces.normal[1]) > limit ||
            length(faces.local[0]+faces.local[1]) < 1e-5f)
            continue;
        if (decals.size() >= 256)
            throw std::runtime_error("Over 256 edge decals. Increase the minimum length or crease angle.");
        auto [a,b] = key;
        Vec3 p{a[0],a[1],a[2]}, q{b[0],b[1],b[2]};
        Vec3 x = unit(q-p), y = unit(cross(faces.local[0]+faces.local[1],x)), z = cross(x,y);
        // Distances to the box sides depend on the inverse rows when a
        // nonuniformly scaled parent shears the child's frame.
        Vec3 X = world(x), Y = world(y), Z = world(z);
        float det = std::abs(dot(X,cross(Y,Z)));
        if (det < 1e-12f)
            throw std::runtime_error("Cannot project onto a collapsed transform");
        Matrix basis{{x.x,x.y,x.z,0, y.x,y.y,y.z,0, z.x,z.y,z.z,0, 0,0,0,1}};
        auto& o = decals.emplace_back();
        o.parent = parent;
        o.name = "Edge wear " + std::to_string(decals.size());
        o.cast = false;
        o.transform = decompose(basis);
        if (std::abs(z.x) > .9999999f)
            o.transform.rotation = {0, -std::copysign(std::numbers::pi_v<float>/2,z.x), std::atan2(-x.y,y.y)};
        o.transform.position = (p+q)*.5f;
        const float span = 2*settings.width/det;
        o.transform.scale = {length(q-p),span*length(cross(Z,X)),span*length(cross(X,Y))};
        o.material.color = settings.color;
        o.material.roughness = .78f;
        o.material.metallic = 0;
        o.components.push_back({"Decal", {{"edge",1.f}, {"breakup",settings.breakup},
                                           {"opacity",settings.opacity}, {"seed",float(decals.size())}}});
    }
    return decals;
}
} // namespace engine
