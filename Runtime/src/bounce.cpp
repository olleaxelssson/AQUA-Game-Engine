// After "Dynamic Diffuse Global Illumination with Ray-Traced Irradiance Fields" (Majercik and others, 2019), on the CPU and with
// two bands of spherical harmonics for each point in place of small pictures.
#include "internal.hpp"
#include "leaves.hpp"
#include "pictures.hpp"
#include <engine/bounce.hpp>
#include <engine/flat.hpp>
#include <engine/log.hpp>
#include <engine/math.hpp>
#include <engine/surface.hpp>
#include <array>
#include <bit>
#include <bx/math.h>
namespace engine {
namespace {
constexpr int rays = 160;
constexpr float nearby = 10; // Meters around a room where a change counts.
constexpr float leafy = 40;  // The same for plants. What is behind so many leaves gives hardly any light.
Vec3 through(Vec3 p, const Matrix& m) {
    return {p.x * m.m[0] + p.y * m.m[4] + p.z * m.m[8] + m.m[12], p.x * m.m[1] + p.y * m.m[5] + p.z * m.m[9] + m.m[13], p.x * m.m[2] + p.y * m.m[6] + p.z * m.m[10] + m.m[14]};
}
Color operator*(Color a, Color b) { return {a.r * b.r, a.g * b.g, a.b * b.b}; }
Color& operator+=(Color& a, Color b) { return a = {a.r + b.r, a.g + b.g, a.b + b.b}; }
bool stands(const Object& o) { // A thing that moves by physics or bones does not light the room.
    return o.cast && o.body != Body::Dynamic && (o.terrain || followsPath(o) || (!o.model.empty() && o.model.find("#pose") == o.model.npos)) && !findComponent(o, "Water") && !findComponent(o, "River") && !findComponent(o, "Decal") && !findComponent(o, "Cloth") && !onlyPlace(o);
}
struct Triangle {
    Vec3 a, ab, ac, normal;
    uint32_t look;
    bool receiver;
};
using Pixel=std::array<float,4>;
static Pixel mixPixel(Pixel a,const Pixel& b,float t) {
    for(size_t k=0;k<4;++k) a[k]+=(b[k]-a[k])*t;
    return a;
}
static float fraction(float v) {return v-std::floor(v);}
static float cubic(float x) {return x*x*(3-2*x);}
// Same patch offsets as layer() in lit.sh. Hash from clouds.sh, Dave Hoskins,
// "Hash without Sine", MIT, see ThirdParty/ShaderParts/LICENSE.
static float patchNoise(float x,float y) {
    auto hash=[](float x,float y) {
        float a=fraction(x*.1031f),b=fraction(y*.1031f);
        float d=a*(b+33.33f)+b*(a+33.33f)+a*(a+33.33f);
        return fraction(((a+d)+(b+d))*(a+d));
    };
    float u=std::floor(x),v=std::floor(y),t=cubic(x-u);
    return std::lerp(std::lerp(hash(u,v),hash(u+1,v),t),
                     std::lerp(hash(u,v+1),hash(u+1,v+1),t),cubic(y-v));
}
static Pixel terrainPixel(const RoomFiles::LayerImage& texture,float u,float v,bool vary,float lod) {
    auto bilinear=[&](size_t level,float x,float y){
        const auto& image=texture.levels[level];
        x=fraction(x)*image.width-.5f;
        y=fraction(y)*image.height-.5f;
        int i=int(std::floor(x)),j=int(std::floor(y));
        auto get=[&](int a,int b) {
            a=a<0?image.width-1:a==image.width?0:a;
            b=b<0?image.height-1:b==image.height?0:b;
            auto p=texture.image.pixels.data()+image.offset+4*(size_t(b)*image.width+a);
            return Pixel{p[0]/255.f,p[1]/255.f,p[2]/255.f,p[3]/255.f};
        };
        return mixPixel(mixPixel(get(i,j),get(i+1,j),x-i),
                        mixPixel(get(i,j+1),get(i+1,j+1),x-i),y-j);
    };
    lod=std::clamp(lod,0.f,float(texture.levels.size()-1));
    auto sample=[&](float x,float y) {
        const size_t k=size_t(lod);
        auto a=bilinear(k,x,y);
        const float f=lod-float(k);
        return f>0 ? mixPixel(a,bilinear(k+1,x,y),f) : a;
    };
    if(!vary) return sample(u,v);
    float place=patchNoise(u*.35f,v*.35f)*8,at=std::floor(place);
    auto patch=[&](float k){return sample(u+std::sin(3*k),v+std::sin(7*k));};
    return mixPixel(patch(at),patch(at+1),cubic(std::clamp((place-at-.3f)/.4f,0.f,1.f)));
}
static float gray(const Pixel& c) {return .299f*c[0]+.587f*c[1]+.114f*c[2];}
// Keep the full-resolution paint field even when the height mesh is reduced.
struct GroundPaint {
    const Terrain* tile;
    Matrix inverse;
    std::array<Color,4> albedo{0u,0u,0u,0u};
    std::array<const RoomFiles::LayerImage*,4> textures{};
    Vec3 eye{};
    float slope=0,width=0;
    std::array<float,4> density{};
    Color sample(Vec3 at,Vec3 normal) const {
        float footprint=width;
        if(slope>0) {
            const Vec3 delta=eye-at;
            const float distance=length(delta);
            const float cosine=std::abs(dot(delta,normal))/std::max(distance,.001f);
            footprint=slope*distance/std::max(.25f,cosine);
        }
        const auto local=through(at,inverse);
        const int n=tile->cells;
        auto coord=[&](float v){return std::clamp((v/tile->size+.5f)*n,0.f,float(n));};
        const float u=coord(local.x),v=coord(local.z);
        const int x=std::min(int(u),n-1),z=std::min(int(v),n-1);
        const size_t first=size_t(z)*(n+1)+x;
        const auto& weights=tile->weights;
        Color result{0,0,0};
        float sum=0;
        for(int layer=0;layer<4;++layer) {
            auto row=[&](size_t k){return std::lerp(float(weights[k][layer]),float(weights[k+1][layer]),u-x);};
            float w=std::lerp(row(first),row(first+n+1),v-z)/255.f;
            if(w<=0) continue;
            Color c=albedo[layer];
            if(auto* tex=textures[layer]) {
                const auto& l=tile->layers[layer];
                const float copies=tile->size/l.tile;
                const float lod=std::log2(std::max(1.f,footprint*density[layer]));
                auto pixel=terrainPixel(*tex,u/n*copies,v/n*copies,l.vary,lod);
                if(tile->blend>0) {
                    const float rise=tex->mean[3]<.99f ? pixel[3] :
                        std::min(1.f,.5f*gray(pixel)/std::max(.02f,gray(tex->mean)));
                    w*=std::exp2(12.f*tile->blend*rise);
                }
                c=c*Color{std::pow(pixel[0],2.2f),std::pow(pixel[1],2.2f),std::pow(pixel[2],2.2f)};
            }
            result+=c*w;
            sum+=w;
        }
        return result*(1.f/std::max(.001f,sum));
    }
};
struct Look {
    Color base{0, 0, 0}, glow{0, 0, 0};
    int paint=-1;
};
struct Hit {
    float distance = INFINITY;
    const Triangle* of = nullptr;
};
struct GroundWindow {
    std::array<float,2> low, high;
    int x0,x1,z0,z1;
};
static GroundWindow groundWindow(const Room& room,const Terrain& t,const Matrix& pose) {
    float low[2]{-INFINITY, -INFINITY}, high[2]{INFINITY, INFINITY}; // The land around the room, in local meters.
    if (const float a = pose.m[0], b = pose.m[8], c = pose.m[2], d = pose.m[10], det = a * d - b * c; std::abs(det) > 1e-6f && std::abs(pose.m[4]) + std::abs(pose.m[6]) < 1e-4f) {
        low[0] = low[1] = INFINITY, high[0] = high[1] = -INFINITY;
        for (int k = 0; k < 4; k++) {
            const float x = (k & 1 ? room.high.x + 100 : room.low.x - 100) - pose.m[12], z = (k & 2 ? room.high.z + 100 : room.low.z - 100) - pose.m[14];
            const float at[]{(d * x - b * z) / det, (a * z - c * x) / det};
            for (int n = 0; n < 2; n++)
                low[n] = std::min(low[n], at[n]), high[n] = std::max(high[n], at[n]);
        }
    }
    auto cell = [&](float v, float edge) { return int(std::clamp((v / t.size + .5f) * float(t.cells) + edge, 0.f, float(t.cells))); };
    const int x0 = cell(low[0], -1), x1 = cell(high[0], 1), z0 = cell(low[1], -1), z1 = cell(high[1], 1);
    return {{low[0],low[1]},{high[0],high[1]},x0,x1,z0,z1};
}
struct Scenery {
    struct Node {
        Vec3 low, high;
        uint32_t first, count; // count 0: the first of two children.
        int axis = 0;          // Of the children: the first one is before the second one on it.
    };
    std::vector<Triangle> triangles;
    std::vector<Look> looks;
    std::vector<GroundPaint> paints;
    std::vector<Node> nodes;
    Leaves leaves;
    struct Loose {
        Vec3 at;
        float area;
        Color color;
    };
    struct Shining {
        Vec3 a, b, c, normal;
        Color glow;
    };
    std::vector<Shining> shining; // Signs and the like. So few rays meet them that each point looks at them on its own.
    std::vector<Loose> loose; // Of things that are too small for the points of a room.
    Scenery(const Level& level, std::span<const Matrix> poses, RoomFiles& files, const Room& room, size_t plantLimit) {
        const float reach = room.outdoors ? 100 : INFINITY; // What is farther away shades and lights hardly anything there.
        auto& meshes = files.meshes;
        auto& means = files.means;
        auto mean = [&](const std::string& texture) {
            auto [it, fresh] = means.try_emplace(texture, Color{1, 1, 1});
            if (fresh)
                it->second = meanColor(texture);
            return it->second;
        };
        std::vector<bool> visible;
        for (size_t i = 0; i < level.objects.size(); i++) {
            auto& o = level.objects[i];
            visible.push_back(o.visible && (o.parent < 0 || visible[size_t(o.parent)]));
            if (!visible[i] || !stands(o) || isHole(level, i))
                continue;
            std::vector<LitVertex> ground;
            const std::vector<LitVertex>* mesh = &ground;
            static const Matrix still;
            const bool path = followsPath(o);
            const auto& pose = path ? still : poses[i];
            int paint=-1;
            Color base = o.material.color * (1 - o.material.metallic);
            try {
                if (o.terrain) {
                    if (room.bake && i >= room.object) {
                        // Only the cells around the receiver can block local rays.
                        auto window = groundWindow(room,*o.terrain,pose);
                        if (window.x1<=window.x0 || window.z1<=window.z0) continue;
                        const Terrain* land=o.terrain.get();
                        std::optional<Terrain> reduced;
                        if ((window.x1-window.x0)*(window.z1-window.z0)>65536) {
                            reduced=land->coarse(256);
                            land=&*reduced;
                            window=groundWindow(room,*land,pose);
                        }
                        ground=land->mesh(window.x0,window.z0,window.x1-window.x0,window.z1-window.z0);
                    } else ground = o.terrain->coarse(256).mesh();
                    GroundPaint field{o.terrain.get()};
                    bx::mtxInverse(field.inverse.m,pose.m);
                    field.eye=room.eye;
                    field.slope=room.bake?0:room.pixelSlope;
                    field.width=room.bake?0:room.pixelWidth;
                    auto scale=[&](int axis) {
                        auto* m=field.inverse.m+axis;
                        return length(Vec3{m[0],m[4],m[8]});
                    };
                    for(size_t k=0;k<field.albedo.size();++k) {
                        auto& layer=o.terrain->layers[k];
                        auto it=files.layers.find(layer.texture);
                        if(it==files.layers.end()) {
                            auto sizes=imageSizes(layer.texture);
                            auto image=readImage(sizes.empty()?layer.texture:sizes.rbegin()->second);
                            std::array<uint64_t,4> totals{};
                            for(size_t j=0;j<image.pixels.size();++j) totals[j%4]+=image.pixels[j];
                            Pixel average{};
                            for(size_t j=0;j<4;++j)
                                average[j]=float(double(totals[j])/(255.*image.width*image.height));
                            RoomFiles::LayerImage data{std::move(image),average};
                            size_t offset=0;
                            for(int w=data.image.width,h=data.image.height;;w=std::max(w/2,1),h=std::max(h/2,1)) {
                                data.levels.push_back({w,h,offset});
                                if(room.bake || (w==1 && h==1)) break;
                                offset+=size_t(w)*h*4;
                            }
                            if(!room.bake) data.image=mipmaps(std::move(data.image),Role::Color);
                            it=files.layers.emplace(layer.texture,std::move(data)).first;
                        }
                        field.albedo[k]=layer.color;
                        field.textures[k]=&it->second;
                        const auto& img=it->second.image;
                        field.density[k]=std::max(img.width*scale(0),img.height*scale(2))/layer.tile;
                    }
                    paint=int(paints.size());
                    paints.push_back(field);
                    base=field.albedo[0];
                } else if (path)
                    ground = pathMesh(level, poses, i), base = base * mean(o.material.texture);
                else {
                    auto [it, fresh] = meshes.try_emplace(o.model);
                    if (fresh)
                        it->second = readModel(o.model);
                    mesh = &it->second, base = base * mean(o.material.texture);
                }
            } catch (const std::exception&) { // Lighting tells about a missing file.
                continue;
            }
            // The points outdoors lie so far apart that a crate or a post would be a wall between two of them, with a hard edge in the light. So
            // it holds back a part of the light, as leaves do. A wall is wide in two directions, and stays one.
            Color shine = o.material.emissive * mean(o.material.emission);
            if (room.object == naturalRoom && !o.terrain && !path && mesh->size() > 2) {
                const auto box = boundsOf(*mesh);
                std::array<float, 3> wide{};
                for (size_t k = 0; k < 3; k++)
                    wide[k] = 2 * box.extent[k] * length(Vec3{pose.m[k * 4], pose.m[k * 4 + 1], pose.m[k * 4 + 2]});
                std::ranges::sort(wide);
                const bool seldom = shine.r + shine.g + shine.b > 0 && mesh->size() <= 3 * 64 && shining.size() < 1024;
                for (size_t k = 0; seldom && k + 2 < mesh->size(); k += 3) {
                    auto* v = &(*mesh)[k];
                    const Vec3 a = through(v[0].pos, pose), b = through(v[1].pos, pose), c = through(v[2].pos, pose), n = cross(b - a, c - a);
                    if (!(dot(n, n) > 1e-16f))
                        continue;
                    const bool turned = dot(through(v[0].normal + v[1].normal + v[2].normal, pose) - through({}, pose), n) < 0;
                    shining.push_back({a, b, c, unit(n) * (turned ? -1.f : 1.f), shine});
                }
                if (seldom)
                    shine = {0, 0, 0};
                if (wide[1] < room.spacing * .75f && shine.r + shine.g + shine.b <= 0) {
                    const Vec3 at{pose.m[12], pose.m[13], pose.m[14]};
                    if (at.x < room.low.x - leafy || at.x > room.high.x + leafy || at.y < room.low.y - leafy || at.y > room.high.y + leafy || at.z < room.low.z - leafy || at.z > room.high.z + leafy)
                        continue;
                    ground = *mesh;
                    for (auto& v : ground)
                        v.pos = through(v.pos, pose);
                    for (auto& c : plantShape(ground, o.material.texture, o.material.texture.empty() ? 0 : o.material.cutout).clumps)
                        loose.push_back({c.at, c.area, base});
                    continue;
                }
            }
            looks.push_back({base, shine, paint});
            for (size_t k = 0; k + 2 < mesh->size(); k += 3) {
                auto* v = &(*mesh)[k];
                const Vec3 a = through(v[0].pos, pose), b = through(v[1].pos, pose), c = through(v[2].pos, pose);
                bool near = true;
                for (int axis = 0; axis < 3 && near; axis++) {
                    const float x = (&a.x)[axis], y = (&b.x)[axis], z = (&c.x)[axis];
                    near = std::max({x, y, z}) > (&room.low.x)[axis] - reach && std::min({x, y, z}) < (&room.high.x)[axis] + reach;
                }
                if (!near)
                    continue;
                Vec3 normal = cross(b - a, c - a);
                if (!(dot(normal, normal) > 1e-16f))
                    continue;
                normal = unit(normal);
                const Vec3 own = v[0].normal + v[1].normal + v[2].normal;
                if (dot(through(own, pose) - through({}, pose), normal) < 0)
                    normal = -normal;
                triangles.push_back({a, b - a, c - a, normal, uint32_t(looks.size() - 1), i < room.object});
            }
        }
        if (!triangles.empty())
            nodes.push_back({}), split(0, 0, uint32_t(triangles.size()));
        plant(level, poses, files, room, plantLimit, visible, mean);
    }
    // The plants near the room, with the places, sizes and parts that Lighting::Data::gatherPlants draws. The object that is copied
    // can be hidden, and a part that throws no shadow lets all light through.
    void plant(const Level& level, std::span<const Matrix> poses, RoomFiles& files, const Room& room, size_t limit, const std::vector<bool>& visible, auto& mean) {
        struct Part {
            const PlantShape* shape;
            Matrix pose; // From the model to the place where the plant stands.
            float area;
            Color color;
        };
        struct Kind {
            std::vector<Part> parts;
            float reach = 0; // Meters from its place, for a plant of size 1.
        };
        struct Standing {
            Vec3 at;
            float turn, size;
            const Kind* kind;
        };
        std::map<size_t, Kind> kinds;
        std::vector<Standing> all;
        float least = INFINITY, most = -INFINITY;
        for (size_t g = 0; g < level.objects.size(); g++) {
            auto* t = level.objects[g].terrain.get();
            if (!t || !visible[g] || t->plants.empty())
                continue;
            for (auto& k : t->kinds) {
                if (k.object < 0 || size_t(k.object) >= poses.size())
                    continue;
                const auto root = size_t(k.object);
                auto [it, fresh] = kinds.try_emplace(root);
                std::vector<bool> inside(fresh ? poses.size() : 0);
                for (size_t i = root; i < inside.size(); i++) {
                    auto& o = level.objects[i];
                    inside[i] = i == root || (o.parent >= int(root) && inside[size_t(o.parent)]);
                    if (!inside[i] || o.terrain || o.model.empty() || !o.cast)
                        continue;
                    try {
                        const float cut = o.material.texture.empty() ? 0 : o.material.cutout;
                        auto [shape, first] = files.plants.try_emplace(o.model + (cut > 0 ? "|" + o.material.texture + "|" + std::to_string(cut) : ""));
                        if (first) {
                            auto [mesh, unread] = files.meshes.try_emplace(o.model);
                            if (unread)
                                mesh->second = readModel(o.model);
                            shape->second = plantShape(mesh->second, o.material.texture, cut);
                        }
                        Part p{&shape->second, poses[i], 0, o.material.color * ((1 - o.material.metallic) * (1 + o.material.scatter)) * mean(o.material.texture)}; // Light inside: as much goes through a leaf as comes back.
                        for (int c = 0; c < 3; c++)
                            p.pose.m[12 + c] -= poses[root].m[12 + c];
                        auto& m = p.pose.m;
                        p.area = std::pow(std::abs(dot({m[0], m[1], m[2]}, cross({m[4], m[5], m[6]}, {m[8], m[9], m[10]}))), 2 / 3.f); // For sides that face all ways.
                        for (auto& c : p.shape->clumps)
                            it->second.reach = std::max(it->second.reach, length(through(c.at, p.pose)));
                        it->second.parts.push_back(std::move(p));
                    } catch (const std::exception&) { // Lighting tells about a missing file.
                    }
                }
            }
            for (size_t i = 0; i < std::min(limit, t->plants.size()); i++) {
                auto& p = t->plants[i];
                const auto kind = kinds.find(size_t(t->kinds[size_t(p.kind)].object));
                if (kind == kinds.end() || kind->second.parts.empty())
                    continue;
                const float reach = kind->second.reach * p.size;
                const Vec3 flat_ = through({p.x, 0, p.z}, poses[g]); // Its height is found only for those that are near.
                const float tilt = std::abs(poses[g].m[4]) + std::abs(poses[g].m[6]) > 1e-4f ? INFINITY : leafy + reach;
                if (flat_.x < room.low.x - tilt || flat_.x > room.high.x + tilt || flat_.z < room.low.z - tilt || flat_.z > room.high.z + tilt)
                    continue;
                const Vec3 at = through({p.x, t->height(p.x, p.z), p.z}, poses[g]);
                if (at.y + reach < room.low.y - leafy || at.y - reach > room.high.y + leafy || std::abs(at.x) > 1e6f || std::abs(at.z) > 1e6f)
                    continue;
                all.push_back({at, p.turn, p.size, &kind->second});
                least = std::min(least, at.y - reach), most = std::max(most, at.y + reach);
            }
        }
        for (auto& c : loose)
            least = std::min(least, c.at.y - 1), most = std::max(most, c.at.y + 1);
        if (all.empty() && loose.empty())
            return;
        auto& l = leaves;
        l.cell = std::clamp(room.spacing / 2, .5f, 1.f);
        const float from[]{room.low.x - leafy, std::max(least, room.low.y - leafy), room.low.z - leafy}, to[]{room.high.x + leafy, std::min(most, room.high.y + leafy), room.high.z + leafy};
        while ((to[0] - from[0]) / l.cell * ((to[1] - from[1]) / l.cell) * ((to[2] - from[2]) / l.cell) > 4e6f)
            l.cell *= 2;
        for (int k = 0; k < 3; k++)
            l.low[k] = int(std::floor(from[k] / l.cell)), l.size[k] = std::max(1, int(std::ceil(to[k] / l.cell)) - l.low[k]);
        l.dense.assign(size_t(l.size[0]) * size_t(l.size[1]) * size_t(l.size[2]), 0), l.glow.assign(l.dense.size(), Color{0, 0, 0});
        auto add = [&](Vec3 at, float area, Color color) {
            const int x = int(std::floor(at.x / l.cell)) - l.low[0], y = int(std::floor(at.y / l.cell)) - l.low[1], z = int(std::floor(at.z / l.cell)) - l.low[2];
            if (x < 0 || y < 0 || z < 0 || x >= l.size[0] || y >= l.size[1] || z >= l.size[2])
                return;
            l.dense[l.index(x, y, z)] += area, l.glow[l.index(x, y, z)] += color * area;
        };
        for (auto& c : loose)
            add(c.at, c.area, c.color);
        for (auto& s : all) {
            const float c = std::cos(s.turn) * s.size, n = std::sin(s.turn) * s.size;
            for (auto& part : s.kind->parts)
                for (auto& clump : part.shape->clumps) {
                    const Vec3 p = through(clump.at, part.pose);
                    add(s.at + Vec3{p.x * c - p.z * n, p.y * s.size, p.z * c + p.x * n}, clump.area * part.area * s.size * s.size, part.color); // As gatherPlants turns them.
                }
        }
        const float cube = l.cell * l.cell * l.cell;
        for (size_t i = 0; i < l.dense.size(); i++)
            if (l.dense[i] > 0)
                l.glow[i] = l.glow[i] * (1 / l.dense[i]), l.dense[i] *= .5f / cube; // A side that faces any way hides half of its area.
    }
    // From pbrt-v4, BVHAggregate::buildRecursive (SplitMethod::SAH) and the order of BVHAggregate::Intersect, Apache License 2.0,
    // Copyright(c) 1998-2020 Matt Pharr, Wenzel Jakob, and Greg Humphreys. Changed: on the triangles in place, with one thread, and
    // half of them on each side when all lie in one part. See Docs/Borrowed-code.md.
    void split(size_t at, uint32_t from, uint32_t to, int depth = 0) {
        struct Box {
            Vec3 low{INFINITY, INFINITY, INFINITY}, high = -low;
            void grow(Vec3 a, Vec3 b) { low = {std::min(low.x, a.x), std::min(low.y, a.y), std::min(low.z, a.z)}, high = {std::max(high.x, b.x), std::max(high.y, b.y), std::max(high.z, b.z)}; }
            float area() const {
                const Vec3 d = high - low;
                return d.x < 0 ? 0 : 2 * (d.x * d.y + d.x * d.z + d.y * d.z);
            }
        };
        auto around = [&](const Triangle& t) {
            Box b;
            b.grow(t.a, t.a), b.grow(t.a + t.ab, t.a + t.ab), b.grow(t.a + t.ac, t.a + t.ac);
            return b;
        };
        auto middle = [&](const Triangle& t, int k) { return (&t.a.x)[k] + ((&t.ab.x)[k] + (&t.ac.x)[k]) / 3; };
        Box bounds, centroidBounds;
        for (uint32_t i = from; i < to; i++) {
            const auto b = around(triangles[i]);
            const Vec3 c{middle(triangles[i], 0), middle(triangles[i], 1), middle(triangles[i], 2)};
            bounds.grow(b.low, b.high), centroidBounds.grow(c, c);
        }
        const Vec3 size = centroidBounds.high - centroidBounds.low;
        const int axis = size.x >= size.y && size.x >= size.z ? 0 : size.y >= size.z ? 1 : 2;
        const float start = (&centroidBounds.low.x)[axis], whole = (&size.x)[axis];
        nodes[at] = {bounds.low, bounds.high, from, to - from, axis};
        if (to - from <= 2 || (whole <= 0 && to - from <= 4))
            return;
        // Initialize buckets for SAH partition
        constexpr int nBuckets = 12;
        struct {
            int count = 0;
            Box bounds;
        } buckets[nBuckets];
        auto bucketOf = [&](const Triangle& t) { return whole > 0 ? std::min(int(nBuckets * ((middle(t, axis) - start) / whole)), nBuckets - 1) : 0; };
        for (uint32_t i = from; i < to; i++) {
            auto& b = buckets[bucketOf(triangles[i])];
            const auto own = around(triangles[i]);
            b.count++, b.bounds.grow(own.low, own.high);
        }
        // Compute costs for splitting after each bucket: a forward scan over splits, and a backward scan
        constexpr int nSplits = nBuckets - 1;
        float costs[nSplits] = {};
        int countBelow = 0, countAbove = 0;
        Box boundBelow, boundAbove;
        for (int i = 0; i < nSplits; ++i) {
            boundBelow.grow(buckets[i].bounds.low, buckets[i].bounds.high);
            countBelow += buckets[i].count;
            costs[i] += float(countBelow) * boundBelow.area();
        }
        for (int i = nSplits; i >= 1; --i) {
            boundAbove.grow(buckets[i].bounds.low, buckets[i].bounds.high);
            countAbove += buckets[i].count;
            costs[i - 1] += float(countAbove) * boundAbove.area();
        }
        // Find bucket to split at that minimizes SAH metric
        const int minCostSplitBucket = int(std::ranges::min_element(costs) - costs);
        const float minCost = .5f + costs[minCostSplitBucket] / std::max(bounds.area(), 1e-20f);
        if (to - from <= 4 && minCost >= float(to - from))
            return;
        uint32_t mid = uint32_t(std::partition(triangles.begin() + from, triangles.begin() + to, [&](auto& t) { return bucketOf(t) <= minCostSplitBucket; }) - triangles.begin());
        if (mid == from || mid == to || depth > 32) // The stack of cast has room for 64.
            mid = (from + to) / 2;
        const auto below = uint32_t(nodes.size());
        nodes[at].first = below, nodes[at].count = 0;
        nodes.resize(nodes.size() + 2);
        split(below, from, mid, depth + 1), split(below + 1, mid, to, depth + 1);
    }
    Hit cast(Vec3 from, Vec3 way, float most = INFINITY, bool any = false) const {
        Hit hit{most};
        if (nodes.empty())
            return hit;
        const Vec3 per{1 / way.x, 1 / way.y, 1 / way.z};
        uint32_t stack[64], left = 0;
        stack[left++] = 0;
        while (left) {
            auto& n = nodes[stack[--left]];
            float enter = 0, leave = hit.distance;
            for (int k = 0; k < 3; k++) {
                const float a = ((&n.low.x)[k] - (&from.x)[k]) * (&per.x)[k], b = ((&n.high.x)[k] - (&from.x)[k]) * (&per.x)[k];
                enter = std::max(enter, std::min(a, b)), leave = std::min(leave, std::max(a, b)); // A NaN, from 0 * inf, changes nothing.
            }
            if (enter > leave)
                continue;
            if (!n.count) {
                // Put far BVH node on the stack, advance to near node
                const uint32_t near = (&way.x)[n.axis] < 0;
                stack[left++] = n.first + 1 - near, stack[left++] = n.first + near;
                continue;
            }
            for (uint32_t i = n.first; i < n.first + n.count; i++) {
                auto& t = triangles[i];
                const Vec3 p = cross(way, t.ac);
                const float det = dot(t.ab, p);
                if (std::abs(det) < 1e-12f)
                    continue;
                const Vec3 s = from - t.a, q = cross(s, t.ab);
                const float u = dot(s, p) / det, v = dot(way, q) / det, d = dot(t.ac, q) / det;
                if (u < 0 || v < 0 || u + v > 1 || d <= 1e-4f || d >= hit.distance)
                    continue;
                hit = {d, &t};
                if (any)
                    return hit;
            }
        }
        return hit;
    }
};
int cellsOf(float size, float spacing, int axis) { return std::clamp(int(std::ceil(size / std::max(spacing, .1f))), 1, axis == 1 ? 12 : 24); }
Vec3 directionOf(float u, float v) { // As equirect() in lit.sh.
    const float turn = (u - .5f) * 2 * pi, down = v * pi;
    return {std::sin(down) * std::cos(turn), std::cos(down), std::sin(down) * std::sin(turn)};
}
} // namespace
std::vector<Room> roomsOf(const Level& level, std::span<const Matrix> poses, Vec3 eye, std::optional<Vec3> follow) {
    std::vector<Room> rooms;
    if (level.plane != Plane::None)
        return rooms;
    auto along = [&](Vec3 half, float spacing) { // In steps, so that the light is made again only now and then.
        Vec3 at = follow.value_or(eye);
        for (int k = 0; k < 3; k++) {
            const int cells = cellsOf(2 * (&half.x)[k], spacing, k);
            const float step = 2 * (&half.x)[k] / float(cells) * float(std::max(1, cells / 8)); // The points stay in place.
            (&at.x)[k] = std::round((&at.x)[k] / step) * step;
        }
        return at;
    };
    bool any = false;
    for (size_t i = 0; i < level.objects.size(); i++)
        if (auto* c = findComponent(level.objects[i], "RoomLight")) {
            auto& m = poses[i].m;
            const Vec3 half{(std::abs(m[0]) + std::abs(m[4]) + std::abs(m[8])) / 2, (std::abs(m[1]) + std::abs(m[5]) + std::abs(m[9])) / 2, (std::abs(m[2]) + std::abs(m[6]) + std::abs(m[10])) / 2}, middle{m[12], m[13], m[14]};
            if (std::min({half.x, half.y, half.z}) <= .01f)
                continue;
            const bool outdoors = valueOf(*c, "outdoors", 0) > 0;
            any |= outdoors;
            const Vec3 at = outdoors ? along(half, valueOf(*c, "spacing", 1)) : middle;
            rooms.push_back({i, at - half, at + half, valueOf(*c, "spacing", 1), !outdoors && valueOf(*c, "reflections", 1) > 0, valueOf(*c, "strength", 1), outdoors});
        }
    auto away = [&](const Room& r) {
        const Vec3 d{std::max({r.low.x - eye.x, eye.x - r.high.x, 0.f}), std::max({r.low.y - eye.y, eye.y - r.high.y, 0.f}), std::max({r.low.z - eye.z, eye.z - r.high.z, 0.f})};
        return dot(d, d);
    };
    std::ranges::stable_sort(rooms, {}, away);
    if (rooms.size() > mostRooms)
        rooms.resize(mostRooms);
    if (level.look.natural > 0 && !any) { // One that somebody made wins.
        const float spacing = std::max(2.f, level.look.natural / 12); // As cellsOf allows.
        const Vec3 half{level.look.natural, 12, level.look.natural}, at = along(half, spacing) + Vec3{.37f, .37f, .37f}; // Walls and floors often lie at whole meters, and a point in one is on both sides.
        rooms.push_back({naturalRoom, at - half, at + half, spacing, false, 1, true});
    }
    // The smallest first: it wins inside a larger one.
    std::ranges::stable_sort(rooms, {}, [](auto& r) { const auto s = r.high - r.low; return s.x * s.y * s.z; });
    return rooms;
}
// The ground and the plants of a terrain, as far as they count for the light in a room.
static uint64_t groundState(const Room& room, const Terrain& t, const Matrix& pose, size_t limit) {
    uint64_t state = 14695981039346656037u;
    auto add = [&](auto... values) { ((state = (state ^ std::bit_cast<uint32_t>(values)) * 1099511628211u), ...); };
    add(t.size,t.cells,t.blend);
    for(const auto& layer:t.layers) {
        add(layer.color.r,layer.color.g,layer.color.b,layer.tile,int(layer.vary));
        for(char c:layer.texture) add(int(c));
    }
    auto [low, high, x0, x1, z0, z1] = groundWindow(room,t,pose);
    for (int z = z0; z <= z1; z++)
        for (int x = x0; x <= x1; x++) {
            const size_t i = size_t(z) * size_t(t.cells + 1) + size_t(x);
            add(t.heights[i],std::bit_cast<uint32_t>(t.weights[i]));
            if (!t.holes.empty())
                add(int(t.holes[i]));
        }
    for (size_t i = 0; i < std::min(limit, t.plants.size()); i++)
        if (auto& p = t.plants[i]; p.x > low[0] && p.x < high[0] && p.z > low[1] && p.z < high[1])
            add(p.x, p.z, p.turn, p.size, t.kinds[size_t(p.kind)].object);
    return state;
}
uint64_t roomState(const Room& room, const Level& level, std::span<const Matrix> poses, std::span<const Light> lights, size_t plantLimit, std::map<size_t, GroundState>* known) {
    uint64_t state = 14695981039346656037u;
    auto add = [&](const void* data, size_t bytes) {
        for (auto* p = static_cast<const uint8_t*>(data); bytes--; p++)
            state = (state ^ *p) * 1099511628211u;
    };
    auto number = [&](auto... values) { (add(&values, sizeof(values)), ...); };
    auto color = [&](Color c) { number(c.r, c.g, c.b); };
    auto touches = [&](Vec3 at, float reach) {
        return at.x > room.low.x - reach && at.x < room.high.x + reach && at.y > room.low.y - reach && at.y < room.high.y + reach && at.z > room.low.z - reach && at.z < room.high.z + reach;
    };
    number(room.eye.x,room.eye.y,room.eye.z,room.pixelSlope,room.pixelWidth);
    number(room.low.x, room.low.y, room.low.z, room.high.x, room.high.y, room.high.z, room.spacing, room.mirror, room.strength);
    number(level.sun.x, level.sun.y, level.sun.z, level.sunlight, level.ambient, level.turn);
    color(level.sunColor), color(level.zenith), color(level.horizon), color(level.ground);
    add(level.environment.data(), level.environment.size());
    for (auto& l : lights)
        if (l.type == Light::Type::Directional || touches(l.position, l.range > 0 ? l.range : 50)) {
            number(int(l.type), l.position.x, l.position.y, l.position.z, l.direction.x, l.direction.y, l.direction.z, l.intensity, l.range, l.inner, l.outer);
            color(l.color);
        }
    std::vector<uint8_t> copied(level.objects.size()); // What plants show, which can be far away and hidden.
    for (auto& o : level.objects)
        if (o.terrain && !o.terrain->plants.empty())
            for (auto& k : o.terrain->kinds)
                if (k.object >= 0 && size_t(k.object) < copied.size())
                    copied[size_t(k.object)] = 1;
    for (size_t i = 0; i < level.objects.size(); i++) {
        auto& o = level.objects[i];
        auto& m = poses[i].m;
        if (copied[i] || (o.parent >= 0 && size_t(o.parent) < i && copied[size_t(o.parent)])) {
            copied[i] = 1;
            add(m, sizeof(m)), add(o.model.data(), o.model.size()), add(o.material.texture.data(), o.material.texture.size());
            number(o.cast, o.material.cutout, o.material.metallic, o.material.scatter), color(o.material.color);
        }
        if (!stands(o) || !(o.terrain || touches({m[12], m[13], m[14]}, nearby + length(Vec3{m[0], m[1], m[2]}) + length(Vec3{m[4], m[5], m[6]}) + length(Vec3{m[8], m[9], m[10]}))))
            continue;
        add(m, sizeof(m)), add(o.model.data(), o.model.size()), add(o.material.texture.data(), o.material.texture.size());
        number(o.visible, o.material.metallic), color(o.material.color), color(o.material.emissive);
        if (o.terrain) {
            GroundState fresh, &g = known ? (*known)[i] : fresh;
            if (g.of != o.terrain || g.limit != plantLimit || std::memcmp(g.pose.m, m, sizeof(m)))
                g = {o.terrain, poses[i], plantLimit, groundState(room, *o.terrain, poses[i], plantLimit)};
            number(g.state);
        }
    }
    return state;
}
RoomLight lightRoom(const Room& room, const Level& level, std::span<const Matrix> poses, std::span<const Light> lights, const Environment& sky, RoomFiles& files, size_t plantLimit) {
    ENGINE_PROFILE("Light in a room");
    Scenery scene(level, poses, files, room, plantLimit);
    RoomLight out;
    const Vec3 size = room.high - room.low;
    size_t count = 1;
    for (int k = 0; k < 3; k++)
        out.size[k] = cellsOf((&size.x)[k], room.spacing, k), count *= size_t(out.size[k]);
    const Vec3 cell{size.x / float(out.size[0]), size.y / float(out.size[1]), size.z / float(out.size[2])};
    auto place = [&](size_t i) { // The middles of the cells, so none is in a wall.
        const int x = int(i) % out.size[0], y = int(i) / out.size[0] % out.size[1], z = int(i) / out.size[0] / out.size[1];
        return room.low + Vec3{(float(x) + .5f) * cell.x, (float(y) + .5f) * cell.y, (float(z) + .5f) * cell.z};
    };
    out.points.assign(count * 12, 0);
    const Vec3 sun = unit(level.sun);
    auto open = [&](Vec3 from, Vec3 way, float most = INFINITY) { return !scene.cast(from, way, most, true).of; };
    auto direct = [&](Vec3 p, Vec3 n) { // As the loop over the lights in lit.sh, for something without gloss.
        Color sum{0, 0, 0};
        p += n * .005f;
        if (const float c = dot(n, sun); c > 0 && level.sunlight > 0 && open(p, sun))
            sum += level.sunColor * (level.sunlight * c * scene.leaves.through(p, sun, INFINITY));
        for (auto& l : lights) {
            Vec3 way = -unit(l.direction);
            float part = l.intensity, away = INFINITY;
            if (l.type != Light::Type::Directional) {
                const Vec3 to = l.position - p;
                away = std::max(length(to), 1e-4f), way = to * (1 / away), part /= std::max(away * away, .25f);
                if (l.range > 0) {
                    const float f = std::clamp(1 - std::pow(away / l.range, 4.f), 0.f, 1.f);
                    part *= f * f;
                }
                if (l.type == Light::Type::Spot || l.type == Light::Type::Area)
                    part *= std::clamp((-dot(way, unit(l.direction)) - std::cos(l.outer)) / std::max(std::cos(l.inner) - std::cos(l.outer), 1e-4f), 0.f, 1.f);
                if (l.beam.size() == Light::beamSteps + 1 && l.type != Light::Type::Area) {
                    const float at = std::acos(std::clamp(-dot(way, unit(l.direction)), -1.f, 1.f)) / l.beam[0] * (Light::beamSteps - 1);
                    const auto low = std::min(size_t(at), size_t(Light::beamSteps - 2));
                    part *= at > Light::beamSteps - 1 ? 0 : std::lerp(l.beam[low + 1], l.beam[low + 2], at - float(low));
                }
            }
            if (const float c = dot(n, way); c > 0 && part * c > 1e-4f && open(p, way, away - .02f)) // The lamp's own shade can be there.
                sum += l.color * (part * c * scene.leaves.through(p, way, away));
        }
        return sum;
    };
    auto outdoors = [&](Vec3 n) {
        Color c{0, 0, 0};
        for (int k = 0; k < 3; k++) {
            auto s = [&](int i) { return sky.sh[i][k]; };
            (&c.r)[k] = std::max(0.f, s(0) + s(1) * n.y + s(2) * n.z + s(3) * n.x + s(4) * n.x * n.y + s(5) * n.y * n.z + s(6) * (3 * n.z * n.z - 1) + s(7) * n.x * n.z + s(8) * (n.x * n.x - n.y * n.y)) * level.ambient;
        }
        return c;
    };
    auto above = [&](Vec3 way) { // The sky, a little blurred.
        auto& m = sky.mips[std::min<size_t>(2, sky.mips.size() - 1)];
        const int x = std::clamp(int((std::atan2(way.z, way.x) / (2 * pi) + .5f) * float(m.width)), 0, m.width - 1), y = std::clamp(int(std::acos(std::clamp(way.y, -1.f, 1.f)) / pi * float(m.height)), 0, m.height - 1);
        auto* p = &m.rgba[(size_t(y) * size_t(m.width) + size_t(x)) * 4];
        return Color{p[0], p[1], p[2]} * level.ambient;
    };
    auto around = [&](const std::vector<float>& points, Vec3 p, Vec3 n, float open) { // The bounced light on a surface. open: what the leaves over it let through.
        const Vec3 q = p + n * .1f - room.low;
        if (q.x < 0 || q.y < 0 || q.z < 0 || q.x > size.x || q.y > size.y || q.z > size.z)
            return outdoors(n) * open;
        int low[3];
        float part[3];
        for (int k = 0; k < 3; k++) {
            const float at = std::clamp((&q.x)[k] / (&cell.x)[k] - .5f, 0.f, float(out.size[k] - 1));
            low[k] = std::min(int(at), std::max(0, out.size[k] - 2)), part[k] = at - float(low[k]);
        }
        const std::array<float, 3> whole{part[0], part[1], part[2]};
        // As inRoom in lit.sh: nothing from behind a wall.
        const int close[]{low[0] + (part[0] > .5f), low[1] + (part[1] > .5f), low[2] + (part[2] > .5f)};
        const float* walls = &out.walls[((size_t(close[2]) * size_t(out.size[1]) + size_t(close[1])) * size_t(out.size[0]) + size_t(close[0])) * 6];
        for (int k = 0; k < 3; k++) {
            const bool above = close[k] > low[k];
            if (const float wall = walls[above ? k : k + 3]; wall < 1)
                part[k] = ((above ? 1 - part[k] : part[k]) > wall) == above ? 0.f : 1.f;
        }
        if (room.object == naturalRoom && out.sees[(size_t(close[2]) * size_t(out.size[1]) + size_t(close[1])) * size_t(out.size[0]) + size_t(close[0])] > 0) {
            int most = 0;
            const std::array<float, 3> in = whole;
            for (int c = 0; c < 8; c++) {
                int seen = 0;
                bool here = true;
                std::array<float, 3> to = in;
                size_t at[3];
                for (int k = 0; k < 3; k++)
                    at[k] = size_t(std::min(low[k] + (c >> k & 1), out.size[k] - 1));
                const float* near_ = &out.walls[((at[2] * size_t(out.size[1]) + at[1]) * size_t(out.size[0]) + at[0]) * 6];
                for (int k = 0; k < 3; k++) {
                    const bool above = c >> k & 1;
                    if (const float wall = near_[above ? k : k + 3]; wall < 1)
                        seen++, here &= (above ? 1 - in[size_t(k)] : in[size_t(k)]) < wall, to[size_t(k)] = above ? 1.f : 0.f;
                }
                if (here && seen > most)
                    most = seen, std::copy(to.begin(), to.end(), part);
            }
        }
        float sum[12]{};
        for (int c = 0; c < 8; c++) {
            const int x = std::min(low[0] + (c & 1), out.size[0] - 1), y = std::min(low[1] + (c >> 1 & 1), out.size[1] - 1), z = std::min(low[2] + (c >> 2), out.size[2] - 1);
            const float w = (c & 1 ? part[0] : 1 - part[0]) * (c >> 1 & 1 ? part[1] : 1 - part[1]) * (c >> 2 ? part[2] : 1 - part[2]);
            for (int k = 0; k < 12; k++)
                sum[k] += w * points[(size_t(z) * size_t(out.size[1]) + size_t(y)) * size_t(out.size[0]) * 12 + size_t(x) * 12 + size_t(k)];
        }
        Color light{0, 0, 0};
        for (int k = 0; k < 3; k++)
            (&light.r)[k] = std::max(0.f, sum[k * 4] + sum[k * 4 + 1] * n.x + sum[k * 4 + 2] * n.y + sum[k * 4 + 3] * n.z);
        return light;
    };
    // Leaves throw on the light of the sun and the sky that reaches them. A side that faces any way gets half of the sun.
    std::vector<size_t> leafy_;
    for (size_t i = 0; i < scene.leaves.dense.size(); i++)
        if (scene.leaves.dense[i] > 0)
            leafy_.push_back(i);
    std::vector<Color> thrown(leafy_.size(), Color{0, 0, 0});
    const Color dome = Color{sky.sh[0][0], sky.sh[0][1], sky.sh[0][2]} * level.ambient;
    inParts(leafy_.size(), [&](size_t from, size_t to) {
        for (size_t i = from; i < to; i++) {
            const Vec3 at = scene.leaves.middle(leafy_[i]);
            Color light = dome * scene.leaves.through(at, {0, 1, 0}, INFINITY);
            if (level.sunlight > 0 && open(at, sun))
                light += level.sunColor * (level.sunlight * .5f * scene.leaves.through(at, sun, INFINITY));
            thrown[i] = scene.leaves.glow[leafy_[i]] * light * (1 / pi);
        }
    });
    for (size_t i = 0; i < leafy_.size(); i++)
        scene.leaves.glow[leafy_[i]] = thrown[i];
    out.walls.assign(count * 6, 1);
    const Vec3 middle = (room.low + room.high) * .5f;
    for (size_t i = 0; i < count; i++) {
        out.sees.push_back(open(place(i), middle - place(i), 1) ? 1.f : 0.f);
        for (int k = 0; k < 6; k++) {
            Vec3 way{};
            (&way.x)[k % 3] = (&cell.x)[k % 3] * (k < 3 ? -1.f : 1.f);
            out.walls[i * 6 + size_t(k)] = std::min(1.f, scene.cast(place(i), way, 1).distance);
        }
    }
    if (room.object == naturalRoom) // It has no mirror, so sees tells if walls make a corner in one of the eight cells around the point. The ground alone makes none.
        for (size_t i = 0; i < count; i++) {
            const int at[]{int(i) % out.size[0], int(i) / out.size[0] % out.size[1], int(i) / out.size[0] / out.size[1]};
            bool walls[3]{};
            for (int c = 0; c < 27; c++) {
                const int x = at[0] + c % 3 - 1, y = at[1] + c / 3 % 3 - 1, z = at[2] + c / 9 - 1;
                if (x < 0 || y < 0 || z < 0 || x >= out.size[0] || y >= out.size[1] || z >= out.size[2])
                    continue;
                const float* w = &out.walls[((size_t(z) * size_t(out.size[1]) + size_t(y)) * size_t(out.size[0]) + size_t(x)) * 6];
                for (int k = 0; k < 6; k++)
                    walls[k % 3] |= w[k] < 1;
            }
            out.sees[i] = walls[0] + walls[1] + walls[2] > 1 ? 1.f : 0.f;
        }
    // The same ways for each point, so that the light has no noise.
    std::array<Vec3, rays> ways;
    for (int i = 0; i < rays; i++) {
        const float y = 1 - (float(i) + .5f) * 2 / rays, r = std::sqrt(1 - y * y), turn = float(i) * 2.39996323f;
        ways[size_t(i)] = {r * std::cos(turn), y, r * std::sin(turn)};
    }
    struct Seen {
        Vec3 at, normal;
        Color first{0, 0, 0}, base{0, 0, 0}; // first: what it sends without bounces.
        float open = 1;
    };
    std::vector<Seen> seen(count * rays);
    std::vector<uint8_t> stuck(count);
    auto look = [&](Vec3 from, Vec3 way, bool* back = nullptr) {
        const auto hit = scene.cast(from, way);
        Color green{0, 0, 0};
        const float left = scene.leaves.through(from, way, hit.distance, &green);
        if (!hit.of)
            return Seen{{}, {}, above(way) * left + green, {0, 0, 0}};
        auto& of = scene.looks[hit.of->look];
        const bool behind = dot(hit.of->normal, way) > 0;
        if (back)
            *back = behind;
        Seen s{from + way * hit.distance, behind ? -hit.of->normal : hit.of->normal, of.glow, of.base * (1 / pi)};
        if(of.paint>=0) s.base=scene.paints[of.paint].sample(s.at,s.normal)*(1/pi);
        s.first += direct(s.at, s.normal) * s.base;
        s.first = s.first * left + green, s.base = s.base * left;
        s.open = scene.leaves.through(s.at + s.normal * .1f, unit(s.normal + Vec3{0, 1.01f, 0}), INFINITY);
        return s;
    };
    // Split whole probes between workers. A byte per probe avoids shared bit writes.
    inParts(count * rays, [&](size_t begin, size_t end) {
        for (size_t i = begin / rays; i < end / rays; ++i) {
            int backs = 0;
            for (size_t k = 0; k < rays; ++k) {
                bool back = false;
                seen[i * rays + k] = look(place(i), ways[k], &back);
                backs += back;
            }
            stuck[i] = backs > rays * 3 / 5; // Inside of something.
        }
    });
    std::vector<float> signs(scene.shining.empty() ? 0 : count * 12);
    for (size_t i = 0; i < count && !signs.empty(); i++)
        for (auto& s : scene.shining) {
            const Vec3 p = place(i), a = s.a - p, b = s.b - p, c = s.c - p, to = (a + b + c) * (1 / 3.f);
            const float far_ = length(to), la = length(a), lb = length(b), lc = length(c);
            if (dot(to, s.normal) >= 0 || far_ < .01f)
                continue;
            // Van Oosterom and Strackee, "The Solid Angle of a Plane Triangle", 1983.
            const float wide = 2 * std::abs(std::atan2(dot(a, cross(b, c)), la * lb * lc + dot(a, b) * lc + dot(a, c) * lb + dot(b, c) * la));
            const Vec3 way = to * (1 / far_);
            if (wide * std::max({s.glow.r, s.glow.g, s.glow.b}) < 1e-4f || !open(p, way, far_ - .03f))
                continue;
            const float left = wide / 4 * scene.leaves.through(p, way, far_ - 1.5f * scene.leaves.cell); // Not what the sign itself holds back.
            for (size_t k = 0; k < 3; k++) {
                const float v = (&s.glow.r)[k] * left;
                float* q = &signs[i * 12 + k * 4];
                q[0] += v, q[1] += 2 * v * way.x, q[2] += 2 * v * way.y, q[3] += 2 * v * way.z;
            }
        }
    if (std::ranges::all_of(stuck, [](bool s) { return s; }))
        std::fill(stuck.begin(), stuck.end(), false);
    for (int bounce = 0; bounce < 12; bounce++) { // White walls all around would never end.
        std::vector<float> next = signs;
        next.resize(out.points.size());
        for (size_t i = 0; i < count; i++)
            for (size_t k = 0; k < rays; k++) {
                auto& s = seen[i * rays + k];
                Color light = s.first;
                if (bounce && s.base.r + s.base.g + s.base.b > 0)
                    light += around(out.points, s.at, s.normal, s.open) * s.base;
                for (size_t c = 0; c < 3; c++) {
                    const float v = (&light.r)[c] * pi / rays;
                    float* p = &next[i * 12 + c * 4];
                    p[0] += v, p[1] += 2 * v * ways[k].x, p[2] += 2 * v * ways[k].y, p[3] += 2 * v * ways[k].z;
                }
            }
        // A point inside of something has the light of those beside it.
        auto lost = stuck;
        for (bool any = true; any;) {
            any = false;
            const auto known = lost;
            for (size_t i = 0; i < count; i++) {
                if (!known[i])
                    continue;
                const size_t step[]{1, size_t(out.size[0]), size_t(out.size[0]) * size_t(out.size[1])};
                const size_t at[]{i % step[1], i / step[1] % size_t(out.size[1]), i / step[2]};
                float sum[12]{};
                int n = 0;
                for (int k = 0; k < 3; k++)
                    for (int side : {-1, 1}) {
                        if (side < 0 ? at[k] == 0 : at[k] + 1 == size_t(out.size[k]))
                            continue;
                        const size_t j = i + size_t(side) * step[k];
                        if (known[j])
                            continue;
                        n++;
                        for (size_t c = 0; c < 12; c++)
                            sum[c] += next[j * 12 + c];
                    }
                if (n) {
                    for (size_t c = 0; c < 12; c++)
                        next[i * 12 + c] = sum[c] / float(n);
                    lost[i] = false, any = true;
                }
            }
        }
        // From LuxCoreRender, FilmConvTest::Test, Apache License 2.0, the LuxCoreRender authors. Changed: on points in place of pixels,
        // and the threshold is a part of the brightest one. See Docs/Borrowed-code.md.
        float maxError = 0, brightest = 0;
        for (size_t i = 0; i < next.size(); i++)
            maxError = std::max(maxError, std::abs(next[i] - out.points[i])), brightest = std::max(brightest, next[i]);
        out.points = std::move(next);
        if (maxError <= brightest / 256)
            break;
    }
    // One planar UV island per material surface and quantized plane. The
    // affine unwrap is shared by the CPU rasterizer and the pixel shader.
    // The base mesh and its repeating texture coordinates stay untouched.
    if (room.bake && std::max({size.x,size.y,size.z}) <= 2048) {
        struct Chart {
            Vec3 n{}, low{1e20f,1e20f,1e20f}, high{-1e20f,-1e20f,-1e20f};
            int axis{};
            float area{};
            std::vector<const Triangle*> faces;
        };
        std::map<std::array<int,5>,Chart> groups;
        for (auto& tri : scene.triangles) {
            if (!tri.receiver) continue;
            const auto n = tri.normal;
            const float area = .5f*length(cross(tri.ab,tri.ac));
            if (area < .005f) continue;
            auto& g = groups[{int(tri.look),int(std::round(n.x*100)),int(std::round(n.y*100)),
                              int(std::round(n.z*100)),int(std::round(dot(n,tri.a-middle)*50))}];
            g.n=n;
            g.area+=area;
            g.faces.push_back(&tri);
            for (auto p : {tri.a,tri.a+tri.ab,tri.a+tri.ac})
                for (int k=0;k<3;k++) {
                    (&g.low.x)[k]=std::min((&g.low.x)[k],(&p.x)[k]);
                    (&g.high.x)[k]=std::max((&g.high.x)[k],(&p.x)[k]);
                }
        }
        std::vector<Chart*> sorted;
        float area=0;
        for (auto& [key,g] : groups) {
            if (g.area < .06f) continue;
            sorted.push_back(&g);
            for (int k=1;k<3;k++)
                if (std::abs((&g.n.x)[k])>std::abs((&g.n.x)[g.axis])) g.axis=k;
        }
        std::stable_sort(sorted.begin(),sorted.end(),[](auto* a,auto* b){return a->area>b->area;});
        if (sorted.size()>512) sorted.resize(512);
        for (auto* g : sorted) area+=g->area;
        constexpr int width=256, page=128*64;
        constexpr size_t pixels=width*width;
        out.atlas.assign((page+pixels)*4,0.f);
        struct Texel { Vec3 point,normal; };
        std::vector<Texel> receivers(pixels);
        const float density=std::sqrt(32000.f/std::max(area,1.f));
        // Skyline pack with a one-texel guard. Chart IDs reject adjacent islands.
        std::array<int,width> skyline{};
        int id=0;
        for (auto* g : sorted) {
            const int axis=g->axis,u=(axis+1)%3,v=(axis+2)%3;
            const Vec3 delta=g->high-g->low;
            const float du=(&delta.x)[u],dv=(&delta.x)[v];
            if (du<.01f || dv<.01f) continue;
            const int w=std::clamp(int(std::ceil(du*density)),2,120);
            const int h=std::clamp(int(std::ceil(dv*density)),2,120);
            int x=0,y=width;
            for (int left=0;left+w+2<=width;left++) {
                int top=*std::max_element(skyline.begin()+left,skyline.begin()+left+w+2);
                if (top<y) x=left,y=top;
                if (!y) break;
            }
            if (y+h+2>width) continue;
            std::fill_n(skyline.begin()+x,w+2,y+h+2);
            ++x; ++y; ++id;
            float* record=&out.atlas[4*(6144+4*(id-1))];
            const Vec3 origin=g->low-middle;
            const float data[]{g->n.x,g->n.y,g->n.z,dot(g->n,g->faces.front()->a-middle),
                (&origin.x)[u],(&origin.x)[v],du,dv,float(x),float(y),float(w),float(h)};
            std::copy_n(data,12,record);
            // 16 x 8 x 16 cells for each major axis. The first four
            // overlapping charts are the largest receivers in that cell.
            auto cell=[&](Vec3 p,int k,int count) {
                return std::clamp(int(((&p.x)[k]-(&room.low.x)[k])*count/(&size.x)[k]),0,count-1);
            };
            Vec3 pad{.12f,.12f,.12f},lo=g->low-pad,hi=g->high+pad;
            for (int z=cell(lo,2,16);z<=cell(hi,2,16);++z)
                for (int b=cell(lo,1,8);b<=cell(hi,1,8);++b)
                    for (int a=cell(lo,0,16);a<=cell(hi,0,16);++a) {
                        auto* ids=&out.atlas[4*(axis*2048+z*128+b*16+a)];
                        for (int k=0;k<4;k++) if (!ids[k]) {ids[k]=float(id);break;}
                    }
            for (auto* tri : g->faces) {
                const Vec3 start=tri->a-g->low;
                const float ax=(&start.x)[u],ay=(&start.x)[v],bx=(&tri->ab.x)[u],by=(&tri->ab.x)[v],
                            cx=(&tri->ac.x)[u],cy=(&tri->ac.x)[v],det=bx*cy-cx*by;
                if (std::abs(det)<1e-8f) continue;
                for (int j=0;j<h;++j) for (int i=0;i<w;++i) {
                    const float px=(i+.5f)*du/w-ax,py=(j+.5f)*dv/h-ay;
                    const float b=(px*cy-py*cx)/det,c=(py*bx-px*by)/det;
                    if (b<0 || c<0 || b+c>1) continue;
                    size_t t=size_t(y+j)*width+x+i;
                    receivers[t]={tri->a+tri->ab*b+tri->ac*c,tri->normal};
                    out.atlas[(page+t)*4+3]=float(id);
                }
            }
        }
        inParts(pixels, [&](size_t begin, size_t end) {
            for (size_t t = begin; t < end; ++t) {
                if (!out.atlas[(page+t)*4+3]) continue;
                auto [p,n]=receivers[t];
                const Vec3 tangent = unit(cross(n,std::abs(n.y)<.9f ? Vec3{0,1,0}:Vec3{1,0,0}));
                const Vec3 bitangent = cross(n,tangent);
                Color incident{0,0,0};
                constexpr int samples = 16;
                for (int k = 0; k < samples; ++k) {
                    const float r2 = (float(k)+.5f)/samples, angle = float(k)*2.39996323f;
                    Vec3 d = n*std::sqrt(1-r2) + (tangent*std::cos(angle)+bitangent*std::sin(angle))*std::sqrt(r2);
                    auto sample = look(p+n*.012f, d);
                    incident += sample.first;
                    if (sample.base.r+sample.base.g+sample.base.b>0)
                        incident += around(out.points,sample.at,sample.normal,sample.open)*sample.base;
                }
                // Cosine-weighted gather of sky, emissive and multi-bounce radiance.
                auto irradiance = incident*(pi/samples*.8f) + around(out.points,p,n,1.f)*.2f;
                for (int c=0;c<3;c++)
                    out.atlas[(page+t)*4+c] = std::clamp((&irradiance.r)[c],0.f,60000.f);

            }
        });
    }
    if (room.mirror) {
        constexpr int w = RoomLight::wide, h = RoomLight::tall, sw = w / 2, sh = h / 2;
        out.mirror.resize(size_t(w) * h * RoomLight::blurs * 3);
        std::vector<Color> small(size_t(sw) * sh, Color{0, 0, 0});
        for (int y = 0; y < h; y++)
            for (int x = 0; x < w; x++) {
                const auto s = look(middle, directionOf((float(x) + .5f) / w, (float(y) + .5f) / h));
                Color c = s.first;
                if (s.base.r + s.base.g + s.base.b > 0)
                    c += around(out.points, s.at, s.normal, s.open) * s.base;
                std::copy(&c.r, &c.r + 3, &out.mirror[(size_t(y) * w + size_t(x)) * 3]);
                small[size_t(y / 2) * sw + size_t(x / 2)] += c * .25f;
            }
        std::vector<Vec3> to(small.size());
        for (int y = 0; y < sh; y++)
            for (int x = 0; x < sw; x++)
                to[size_t(y) * sw + size_t(x)] = directionOf((float(x) + .5f) / sw, (float(y) + .5f) / sh);
        for (int k = 1; k < RoomLight::blurs; k++) {
            const float alpha = float(k * k) / 25, power = std::max(0.f, 2 / (alpha * alpha) - 2); // As in environment.cpp.
            auto soft = small;
            for (size_t i = 0; i < soft.size(); i++) {
                Color sum{0, 0, 0};
                float all = 0;
                for (size_t j = 0; j < small.size(); j++)
                    if (const float c = dot(to[i], to[j]); c > .01f && (power < 30 || c > .7f)) {
                        const float weight = std::pow(c, power) * std::sqrt(std::max(0.f, 1 - to[j].y * to[j].y));
                        sum += small[j] * weight, all += weight;
                    }
                soft[i] = all > 0 ? sum * (1 / all) : small[i];
            }
            for (int y = 0; y < h; y++)
                for (int x = 0; x < w; x++) {
                    const float fx = (float(x) + .5f) / 2 - .5f, fy = std::clamp((float(y) + .5f) / 2 - .5f, 0.f, float(sh - 1));
                    const int x0 = int(std::floor(fx)), y0 = std::min(int(fy), sh - 2);
                    const float px = fx - float(x0), py = fy - float(y0);
                    auto at = [&](int sx, int sy) { return soft[size_t(sy) * sw + size_t((sx + sw) % sw)]; };
                    Color c = at(x0, y0) * ((1 - px) * (1 - py));
                    c += at(x0 + 1, y0) * (px * (1 - py)), c += at(x0, y0 + 1) * ((1 - px) * py), c += at(x0 + 1, y0 + 1) * (px * py);
                    std::copy(&c.r, &c.r + 3, &out.mirror[((size_t(k) * h + size_t(y)) * w + size_t(x)) * 3]);
                }
        }
    }
    for (auto* all : {&out.points, &out.mirror})
        for (float& v : *all)
            v = std::isfinite(v) ? std::clamp(v * room.strength, -60000.f, 60000.f) : 0;
    return out;
}
struct BorderGeometry {
    Object object;
    Matrix pose;
    Vec3 low, high;
    size_t sector;
    std::vector<LitVertex> generated;
};
struct BorderLand {
    Object ground;
    Matrix pose;
    size_t sector;
    // Keep only the plant prototypes. Their flattened poses retain the authored
    // rotations and offsets. Hidden templates never become separate casters.
    std::vector<std::pair<Object,Matrix>> parts;
    std::vector<int> roots;
    void append(Level& level,std::vector<Matrix>& poses,const Room& room,Vec3 offset) const {
        Matrix local=pose;
        for(int k=0;k<3;++k) local.m[12+k]-=(&offset.x)[k];
        const auto w=groundWindow(room,*ground.terrain,local);
        if(w.x1<=w.x0 || w.z1<=w.z0) return;
        Object tile=ground;
        if(!roots.empty()) {
            auto land=std::make_shared<Terrain>(*ground.terrain);
            const int start=int(level.objects.size());
            for(size_t k=0;k<roots.size();++k)
                land->kinds[k].object=roots[k]<0 ? -1 : start+roots[k];
            for(auto& [part,transform]:parts) {
                Object copy=part;
                if(copy.parent>=0) copy.parent+=start;
                level.objects.push_back(std::move(copy));
                poses.push_back(transform);
            }
            tile.terrain=std::move(land);
        }
        level.objects.push_back(std::move(tile));
        poses.push_back(local);
    }
};
struct Borders {
    std::map<std::string,RoomFiles::LayerImage> layers;
    std::vector<BorderLand> lands;
    std::vector<BorderGeometry> objects;
    std::vector<std::pair<size_t,Light>> lamps;
    std::map<std::string,Bounds> boxes;
    void collect(const Level& part, Vec3 offset, size_t index) {
        auto poses=part.matrices();
        std::vector<bool> visible;
        for (size_t i=0;i<part.objects.size();++i) {
            const auto& o=part.objects[i];
            visible.push_back(o.visible && (o.parent<0 || visible[size_t(o.parent)]));
            if (!visible.back()) continue;
            if (o.terrain) {
                BorderLand land{};
                land.ground=o;
                land.ground.parent=-1;
                land.pose=poses[i];
                land.sector=index;
                for(int k=0;k<3;++k) land.pose.m[12+k]+=(&offset.x)[k];
                if (!o.terrain->plants.empty()) for(auto& kind:o.terrain->kinds) {
                    const int root=kind.object;
                    if(root<0 || size_t(root)>=poses.size()) {land.roots.push_back(-1);continue;}
                    const int base=int(land.parts.size());
                    land.roots.push_back(base);
                    std::vector<bool> inside(poses.size());
                    for(size_t j=size_t(root);j<poses.size();++j) {
                        const auto& src=part.objects[j];
                        inside[j]=int(j)==root || (src.parent>=root && inside[size_t(src.parent)]);
                        if(!inside[j]) continue;
                        Object model;
                        model.visible=false;
                        model.parent=int(j)==root ? -1 : base;
                        if(!src.terrain) model.model=src.model;
                        model.material=src.material;
                        model.cast=src.cast;
                        land.parts.emplace_back(std::move(model),poses[j]);
                    }
                }
                lands.push_back(std::move(land));
                continue;
            }
            if (!stands(o) || isHole(part,i)) continue;
            if (followsPath(o)) {
                // Generate with the source control points and terrain. Path vertices
                // already include the object transform. Only translate the region.
                auto mesh=pathMesh(part,poses,i);
                if(mesh.empty()) continue;
                auto box=boundsOf(mesh);
                Vec3 at=offset+Vec3{box.center[0],box.center[1],box.center[2]};
                Vec3 extent{box.extent[0],box.extent[1],box.extent[2]};
                Matrix pose;
                pose.m[12]=offset.x; pose.m[13]=offset.y; pose.m[14]=offset.z;
                Object proxy;
                proxy.model="@bake-path/"+std::to_string(objects.size());
                proxy.material=o.material;
                objects.push_back({std::move(proxy),pose,at-extent,at+extent,index,std::move(mesh)});
                continue;
            }
            if (index==SIZE_MAX) continue;
            auto [it,fresh]=boxes.try_emplace(o.model);
            if (fresh) {
                auto mesh=readModel(o.model);
                if (mesh.empty()) {boxes.erase(it);continue;}
                it->second=boundsOf(mesh);
            }
            auto pose=poses[i];
            for (int k=0;k<3;++k) pose.m[12+k]+=(&offset.x)[k];
            const auto& box=it->second;
            auto at=through({box.center[0],box.center[1],box.center[2]},pose);
            Vec3 extent{};
            for (int k=0;k<3;++k) for (int j=0;j<3;++j)
                (&extent.x)[k]+=std::abs(pose.m[4*j+k])*box.extent[j];
            Object proxy;
            proxy.model=o.model;
            proxy.material=o.material;
            objects.push_back({std::move(proxy),pose,at-extent,at+extent,index});
        }
        if(index==SIZE_MAX) return;
        for (auto lamp:part.lights) if (lamp.type!=Light::Type::Directional && lamp.intensity>0) {
            lamp.position+=offset;
            lamps.emplace_back(index,lamp);
        }
    }
};
static Object bakeVolume(const Level& level,const std::string& path,Borders* edges=nullptr,
                         size_t sector=SIZE_MAX,Vec3 offset={}) {

    if (level.plane != Plane::None) throw std::runtime_error("Bake Lighting needs a 3D scene");
    const auto poses = level.matrices();
    RoomFiles files;
    if(edges) files.layers.swap(edges->layers);
    Vec3 lo{1e30f,1e30f,1e30f}, hi{-1e30f,-1e30f,-1e30f};
    std::vector<bool> visible;
    for (size_t i = 0; i < level.objects.size(); ++i) {
        const auto& o = level.objects[i];
        visible.push_back(o.visible && (o.parent < 0 || visible[size_t(o.parent)]));
        if (!visible.back() || !stands(o) || isHole(level, i)) continue;
        auto include = [&](Vec3 p) {
            lo = {std::min(lo.x,p.x),std::min(lo.y,p.y),std::min(lo.z,p.z)};
            hi = {std::max(hi.x,p.x),std::max(hi.y,p.y),std::max(hi.z,p.z)};
        };
        if (followsPath(o)) {
            for (auto& v : pathMesh(level, poses, i)) include(v.pos);
        } else if (o.terrain) {
            for (auto& v : o.terrain->coarse(256).mesh()) include(through(v.pos, poses[i]));
        } else {
            auto [it, fresh] = files.meshes.try_emplace(o.model);
            if (fresh) it->second = readModel(o.model);
            for (auto& v : it->second) include(through(v.pos, poses[i]));
        }
    }
    if (lo.x > hi.x) throw std::runtime_error("No visible static shadow casters to bake");
    Object volume;
    volume.name = "Baked scene lighting";
    volume.cast = false;
    volume.transform.position = (lo + hi) * .5f;
    volume.transform.scale = hi - lo + Vec3{2,2,2};
    // More receivers per square metre warrant closer probes. Small rooms
    // retain metre spacing. Budget sparse, sprawling sectors separately.
    const float span = std::max(volume.transform.scale.x,volume.transform.scale.z);
    const auto receivers = std::ranges::count_if(level.objects, [](auto& o){return o.visible && stands(o);});
    const float cells = std::clamp(5.f + std::sqrt(float(receivers))*.8f,8.f,24.f);
    const float spacing = std::clamp(span/cells,1.f,1000.f);
    volume.components = {{"RoomLight", {{"spacing",std::min(spacing,10.f)},{"reflections",0.f}}, path}};
    const Vec3 half = volume.transform.scale * .5f;
    Room room{level.objects.size(),volume.transform.position-half,volume.transform.position+half,spacing,false,1,false,true};
    auto sky = buildEnvironment(level.environment,level.zenith,level.horizon,level.ground,level.turn);
    Level joined;
    std::vector<Matrix> transforms;
    if (edges) {
        joined=level;
        transforms=poses;
        Vec3 low=room.low+offset,high=room.high+offset;
        auto touches=[&](Vec3 a,Vec3 b,float reach) {
            return a.x<=high.x+reach && a.y<=high.y+reach && a.z<=high.z+reach &&
                   b.x>=low.x-reach && b.y>=low.y-reach && b.z>=low.z-reach;
        };
        // Include transport geometry without enlarging this sector's UV bounds.
        for(const auto& land:edges->lands)
            if(sector!=SIZE_MAX && land.sector!=sector) land.append(joined,transforms,room,offset);
        for (const auto& neighbor:edges->objects)
            if (neighbor.sector!=sector && (sector!=SIZE_MAX || !neighbor.generated.empty()) && touches(neighbor.low,neighbor.high,16.f)) {
                auto pose=neighbor.pose;
                for (int k=0;k<3;++k) pose.m[12+k]-=(&offset.x)[k];
                transforms.push_back(pose);
                if(!neighbor.generated.empty())
                    files.meshes.try_emplace(neighbor.object.model,neighbor.generated);
                joined.objects.push_back(neighbor.object);
            }
        for (auto [from,light]:edges->lamps)
            if (sector!=SIZE_MAX && from!=sector && touches(light.position,light.position,light.range>0?light.range:50.f)) {
                light.position=light.position-offset;
                joined.lights.push_back(light);
            }
    }
    const auto& source=edges?joined:level;
    auto grid = lightRoom(room,source,edges?transforms:poses,source.lights,sky,files);
    if(edges) files.layers.swap(edges->layers);

    ToBytes out;
    out.bytes = grid.atlas.empty() ? "AQUAGI01" : "AQUAGI03";
    out(grid.size);
    for (auto* values : {&grid.points,&grid.walls,&grid.sees})
        out.bytes.append(reinterpret_cast<const char*>(values->data()), values->size()*sizeof(float));
    if (!grid.atlas.empty())
        out.bytes.append(reinterpret_cast<const char*>(grid.atlas.data()),grid.atlas.size()*sizeof(float));
    writeFile(path,out.bytes);
    return volume;
}

RoomLight readSceneLight(const std::string& path) {
    auto bytes = readFile(path);
    if (!bytes.starts_with("AQUAGI01") && !bytes.starts_with("AQUAGI02") && !bytes.starts_with("AQUAGI03")) throw std::runtime_error("Invalid lighting file");
    FromBytes in{std::string_view(bytes).substr(8)};
    RoomLight grid;
    in(grid.size);
    size_t count = 1;
    for (int i=0;i<3;++i) {
        if (grid.size[i]<1 || grid.size[i]>(i==1?12:24)) throw std::runtime_error("Invalid lighting dimensions");
        count *= size_t(grid.size[i]);
    }
    auto read = [&](std::vector<float>& values,size_t stride) {
        values.resize(count*stride);
        in.take(values.data(),values.size()*sizeof(float));
        for (float v : values)
            if (!std::isfinite(v)) throw std::runtime_error("Invalid probe value");
    };
    read(grid.points,12);
    read(grid.walls,6);
    read(grid.sees,1);
    if (bytes.starts_with("AQUAGI02")) {
        count = size_t(RoomLight::side)*RoomLight::side*RoomLight::charts;
        read(grid.atlas,4);
    }
    if (bytes.starts_with("AQUAGI03")) {
        count=9*128*64;
        read(grid.atlas,4);
        for (size_t k=0;k<6144*4;++k)
            if (grid.atlas[k]<0 || grid.atlas[k]>512 || grid.atlas[k]!=std::floor(grid.atlas[k]))
                throw std::runtime_error("Invalid lighting chart index");
    }
    if (!in.bytes.empty()) throw std::runtime_error("Unexpected lighting data");
    return grid;
}
Object bakeSceneLight(const Level& level, const std::string& path) {
    return bakeVolume(level,path);
}
std::vector<Object> bakeWorldLighting(const Level& level, const std::string& path) {
    std::vector<Object> volumes;
    auto poses = level.matrices();
    auto base = std::filesystem::path(path);
    base.replace_extension();
    Borders edges;
    edges.collect(level,{},SIZE_MAX);
    for (size_t i=0;i<level.objects.size();++i) {
        auto* region=findComponent(level.objects[i],"Region");
        if (!region || region->file.empty()) continue;
        auto& m=poses[i].m;
        edges.collect(Level::load(region->file),{m[12],m[13],m[14]},i);
    }
    // Generated objects belong to the parent scene. Do not edit authored
    // region files or change the indices used by streamed objects.
    for (size_t i=0;i<level.objects.size();++i) {
        auto* region = findComponent(level.objects[i],"Region");
        if (!region || region->file.empty()) continue;
        auto sector = Level::load(region->file);
        if (!std::ranges::any_of(sector.objects, [](auto& o){return o.visible && stands(o);})) continue;
        auto& at=poses[i].m;
        auto volume = bakeVolume(sector,base.string()+"-sector-"+std::to_string(i)+".aqualight",&edges,i,{at[12],at[13],at[14]});
        volume.name = "Baked sector " + std::to_string(i);
        auto& m = poses[i].m;
        volume.transform.position += Vec3{m[12],m[13],m[14]};
        volumes.push_back(std::move(volume));
    }
    if (volumes.empty() || std::ranges::any_of(level.objects, [](auto& o){return o.visible && stands(o);}))
        volumes.push_back(bakeVolume(level,path,&edges));
    return volumes;
}

void applyWorldLighting(Level& level, std::vector<Object> volumes) {
    for (auto& o : level.objects) {
        auto* c = findComponent(o,"RoomLight");
        if (!c || !c->file.ends_with(".aqualight") ||
            !(o.name == "Baked scene lighting" || o.name.starts_with("Baked sector "))) continue;
        auto found = std::ranges::find(volumes,o.name,&Object::name);
        if (found != volumes.end()) {
            o = std::move(*found);
            volumes.erase(found);
        } else {
            // Keep indices stable when an authored sector was removed.
            o.components.clear();
            o.model.clear();
        }
    }
    for (auto& volume : volumes) level.objects.push_back(std::move(volume));
}
} // namespace engine
