// Writes the materials and the levels of Projects/Vegetation. scenes <Projects/Vegetation> <folder for the comparison levels>
// Each scene is written three times with the same land, trees and light: new; before: with the plants of the older samples; and art: the new
// plants in a list and without the new drawing, for a comparison in the older engine. Only the first is part of the project.
#include <engine/cover.hpp>
#include <engine/world.hpp>
#include <iostream>
#include <random>
using namespace engine;
namespace fs = std::filesystem;
enum class Set { Now, Before, Art };
static fs::path home, other;
static Set set;
static std::string file(const std::string& name) { return (home / name).lexically_normal().string(); }
static std::string map(const std::string& name) { return file("Assets/Textures/" + name); }
static std::string mesh(const std::string& name, int part = 0) { return file("Assets/Models/" + name + ".glb") + "#mesh" + std::to_string(part) + ".0"; }
static float smooth(float a, float b, float x) { return x = std::clamp((x - a) / (b - a), 0.f, 1.f), x * x * (3 - 2 * x); }
static float lumps(float x, float z) { return std::sin(x * .43f + 1.3f * std::sin(z * .31f)) * .5f + std::sin(z * .37f + x * .21f) * .3f + std::sin(x * 1.7f + z * 1.3f) * .12f + std::sin(z * 2.3f - x * 1.1f) * .08f; }
static Material flat(Color c, float rough) {
    Material m;
    m.color = c, m.roughness = rough, m.metallic = 0;
    return m;
}
struct Kit {
    Material leaves, needles, fern, blades, palm, bark, pine, rock, litter, wood, oldTree, oldGrass;
};
static Kit kit() {
    Kit k;
    auto of = [&](const char* name, const char* maps, const char* kind, float thin, float cutout, float soak) {
        auto m = flat(0xffffff, 1);
        m.texture = map(std::string(maps) + "-color." + kind), m.normal = map(std::string(maps) + "-normal.png");
        if (std::string(maps) != "blade")
            m.surface = map(std::string(maps) + "-surface.jpg");
        else
            m.roughness = .62f;
        m.cutout = cutout, m.soak = set == Set::Now ? soak : 0, m.shades = .35f;
        m.thin = set == Set::Now ? thin : 0;
        if (thin > 0 && set == Set::Art)
            m.scatter = .35f;
        if (set == Set::Now)
            saveMaterial(m, home / "Assets/Materials" / (std::string(name) + ".material"));
        return m;
    };
    fs::create_directories(home / "Assets/Materials");
    k.leaves = of("Leaves", "leaves", "png", .6f, .5f, .15f), k.needles = of("Needles", "needles", "png", .4f, .5f, .15f), k.fern = of("Fern", "fern", "png", .6f, .5f, .15f);
    k.blades = of("Grass", "blade", "png", .65f, 0, .15f), k.palm = of("Palm leaf", "blade", "png", .4f, 0, .1f), k.palm.roughness = .45f;
    k.bark = of("Smooth bark", "beech-bark", "jpg", 0, 0, .7f), k.pine = of("Rough bark", "pine-bark", "jpg", 0, 0, .7f), k.wood = of("Dead wood", "beech-bark", "jpg", 0, 0, .8f), k.rock = of("Rock", "rock_face", "png", 0, 0, .3f);
    k.litter = of("Fallen leaves", "blade", "png", .1f, 0, .5f), k.litter.roughness = .85f;
    k.rock.sides = 2.38f, k.rock.moss = .4f, k.rock.shades = 0;
    if (set == Set::Now) {
        saveMaterial(k.palm, home / "Assets/Materials/Palm leaf.material"), saveMaterial(k.rock, home / "Assets/Materials/Rock.material"), saveMaterial(k.litter, home / "Assets/Materials/Fallen leaves.material");
    }
    for (auto [m, name] : {std::pair{&k.oldTree, "tree"}, {&k.oldGrass, "grass"}})
        *m = flat(0xffffff, .88f), m->texture = file(std::string("Assets/Models/") + name + ".glb") + "#image0", m->shades = .7f, m->scatter = .4f;
    k.oldTree.roots = 1.2f, k.oldGrass.roots = .2f;
    return k;
}
struct Stage {
    Level l;
    Terrain t;
    Kit k = kit();
    std::mt19937 dice{7};
    Stage(int cells, float size) : t(cells, size) {
        l.lights.clear();
        Object land;
        land.name = "Ground", land.model = "@terrain", land.material = flat(0xffffff, .95f), land.body = Body::Fixed;
        land.material.soak = set == Set::Now ? .45f : 0;
        l.objects.push_back(land);
    }
    int add(Object o, int parent = -1) { return o.parent = parent, l.objects.push_back(std::move(o)), int(l.objects.size()) - 1; }
    static Object thing(const char* name, std::string model, const Material& m) {
        Object o;
        o.name = name, o.model = std::move(model), o.material = m, o.body = Body::None;
        return o;
    }
    // One plant that is copied. Its parts: wood and leaves, or only one.
    int plant(const char* name, const Material* wood, const Material* leaves, bool far, bool cast = true) {
        auto o = thing(name, mesh(name), wood ? *wood : *leaves);
        o.visible = false, o.impostor = far, o.cast = cast;
        if (far) // Later than by itself: thin leaves need more pixels than a picture of them has.
            o.details = {{.show = DetailStep::Show::Impostor, .below = .11f}};
        const int root = add(o);
        if (wood && leaves) {
            auto crown = thing("Leaves", mesh(name, 1), *leaves);
            crown.impostor = far, crown.cast = cast, crown.details = o.details, add(crown, root);
        }
        return root;
    }
    int grass(const char* name, bool middle = true) {
        const int i = plant(name, nullptr, &k.blades, false, false);
        auto& o = l.objects[size_t(i)];
        const std::string n = name;
        if (middle)
            o.details = {{.show = DetailStep::Show::Mesh, .below = n == "verge grass" ? .028f : .11f, .model = mesh(n + " middle")}, {.show = DetailStep::Show::Mesh, .below = n == "verge grass" ? .012f : .045f, .model = mesh(n + " far")}};
        else
            o.details = {{.show = DetailStep::Show::Mesh, .below = .16f, .model = mesh(n + " far")}};
        o.detailBand = .3f;
        return i;
    }
    int old(bool tree) {
        auto o = thing(tree ? "Tree" : "Grass", mesh(tree ? "tree" : "grass"), tree ? k.oldTree : k.oldGrass);
        const float s = tree ? 1.35f : .5f;
        o.transform.scale = {s, s, s}, o.visible = false, o.impostor = tree, o.cast = tree;
        return add(o);
    }
    void rocks(const std::vector<Vec3>& at) { // y: the size.
        for (int i = 0; auto& r : at) {
            auto o = thing("Rock", mesh("rock-" + std::to_string(1 + i % 3)), k.rock);
            o.transform.position = {r.x, t.height(r.x, r.z) + .14f * r.y, r.z}, o.transform.scale = {r.y, r.y, r.y}, o.transform.rotation = {0, 1.24f * float(i++), 0}, o.body = Body::Fixed;
            add(o);
        }
    }
    void finish(const std::string& name, Vec3 start, const std::vector<int>& standsFor) {
        if (set == Set::Before) { // The same trees, with the one that there was. One kind of grass, as close as it was in the older sample.
            const int tree = old(true), grass_ = old(false);
            std::vector<Terrain::Plant> trees;
            for (auto& p : t.plants)
                if (standsFor[size_t(p.kind)])
                    trees.push_back({p.x, p.z, p.turn, p.size * (standsFor[size_t(p.kind)] == 2 ? .3f : 1.05f), 0});
            const auto kinds = t.kinds;
            t.kinds = {{.object = tree, .spacing = 3, .distance = 400, .trunk = .16f, .sway = .02f}, {.object = grass_, .spacing = 1.1f, .smallest = .5f, .largest = 1.1f, .distance = 45, .sway = .1f}};
            t.plants = {};
            t.plant(1, 0, 0, t.size * .7f, 3, 9);
            const size_t row = size_t(t.cells + 1);
            std::erase_if(t.plants, [&](auto& p) {
                const auto at = size_t(std::clamp(int((p.z + t.size / 2) / t.size * float(t.cells)), 0, t.cells)) * row + size_t(std::clamp(int((p.x + t.size / 2) / t.size * float(t.cells)), 0, t.cells));
                return t.weights[at][0] < 90 || t.height(p.x, p.z) < .05f;
            });
            t.plants.insert(t.plants.end(), trees.begin(), trees.end());
            for (auto& layer : t.layers)
                if (layer.texture.find("forest_floor") != std::string::npos)
                    layer.normal.clear(), layer.surface.clear();
        }
        if (set == Set::Art) { // What the rules give near the walk, as a list.
            const auto rules = Cover(std::make_shared<Terrain>(t));
            std::vector<CoverPlant> all;
            for (size_t i = 0; i < t.kinds.size(); i++) {
                const float r = std::min(t.kinds[i].distance + 4, t.size / 2);
                rules.grow(int(i), start.x - r, start.z - r, start.x + r, start.z + r, {}, all);
            }
            std::ranges::stable_sort(all, {}, [&](auto& p) { return std::hypot(p.x - start.x, p.z - start.z); });
            for (auto& i : t.kinds)
                i.density = i.canopy = 0;
            for (auto& p : all)
                if (t.plants.size() < Terrain::mostPlants)
                    t.plants.push_back({p.x, p.z, p.turn, p.size, p.kind});
            t.cover = {};
        }
        l.look.exact = set == Set::Now, l.look.lively = set == Set::Now, l.look.fogShade = set == Set::Now;
        l.objects[0].terrain = std::make_shared<Terrain>(t);
        Object s;
        s.name = "Player start", s.model.clear(), s.transform.position = {start.x, t.height(start.x, start.z) + .1f, start.z};
        add(s);
        l.save((set == Set::Now ? home / "Levels" : other) / (name + (set == Set::Now ? ".level" : set == Set::Before ? " - before.level" : " - art.level")));
        std::cout << name << " " << int(set) << ": " << l.objects.size() << " objects, " << t.plants.size() << " plants\n";
    }
    void paint(size_t at, std::array<float, 4> w) {
        const float sum = w[0] + w[1] + w[2] + w[3];
        std::array<uint8_t, 4> b{};
        int rest = 255;
        for (size_t c = 1; c < 4; c++)
            b[c] = uint8_t(std::min(rest, int(w[c] / sum * 255 + .5f))), rest -= b[c];
        b[0] = uint8_t(rest), t.weights[at] = b;
    }
    void layer(size_t i, const char* name, float tile, Color color) {
        t.layers[i] = {.color = color, .texture = map(std::string(name) + "-color.png"), .tile = tile, .vary = true, .normal = map(std::string(name) + "-normal.png"), .surface = map(std::string(name) + "-surface.jpg")};
    }
    // Throws trees on the land: near(x, z, kind) is how likely one is, and they keep apart by their widths.
    template <class F> void scatter(int tries, const std::vector<float>& wide, F likely) {
        std::uniform_real_distribution<float> one(0, 1);
        for (int i = 0; i < tries; i++) {
            const int kind = int(one(dice) * float(wide.size()));
            const float x = (one(dice) - .5f) * (t.size - 4), z = (one(dice) - .5f) * (t.size - 4), turn = one(dice) * 6.283f, pick = one(dice);
            auto& k_ = t.kinds[size_t(kind)];
            const float size = std::lerp(k_.smallest, k_.largest, one(dice));
            if (pick > likely(x, z, kind) || std::ranges::any_of(t.plants, [&](auto& p) { return std::hypot(p.x - x, p.z - z) < (wide[size_t(kind)] * size + wide[size_t(p.kind)] * p.size) * .5f; }))
                continue;
            t.plants.push_back({x, z, turn, size, kind});
        }
    }
};
static float trail(float z) { return 1.7f * std::sin(z * .105f) + .5f * std::sin(z * .23f + 1); }
static void woodland() {
    Stage s(256, 128);
    auto& l = s.l;
    auto& t = s.t;
    l.sun = {.52f, .50f, .70f}, l.sunColor = {1, .87f, .68f}, l.sunlight = 5.2f, l.ambient = 1.1f, l.shadowDistance = 70;
    l.zenith = {.16f, .30f, .62f}, l.horizon = {.62f, .70f, .78f}, l.ground = {.12f, .11f, .06f};
    l.look.natural = 32, l.look.fog = .006f, l.look.fogHeight = 16, l.look.fogLight = .55f, l.look.contact = .5f, l.look.steady = true, l.look.adapt = .35f, l.look.bloom = .04f;
    // Trees keep to z < 6 and to a ring around the meadow.
    auto wood = [](float x, float z) { return std::max(1 - smooth(1, 9, z + 2.5f * lumps(x, z * .7f)), smooth(40, 50, std::hypot(x, z - 24) + 3 * lumps(x, z))); };
    for (int j = 0; j <= t.cells; j++)
        for (int i = 0; i <= t.cells; i++) {
            const float x = (float(i) / float(t.cells) - .5f) * t.size, z = (float(j) / float(t.cells) - .5f) * t.size, off = std::abs(x - trail(z)), n = lumps(x, z), w = wood(x, z);
            const float bank = std::exp(-((x - 7) * (x - 7) / 9 + (z - 16) * (z - 16) / 60)); // A bank to the right of the trail in the meadow.
            const size_t at = size_t(j) * size_t(t.cells + 1) + size_t(i);
            t.heights[at] = smooth(1, 9, off) * (.55f + .5f * n * (.35f + .65f * w) + .9f * w * smooth(4, 14, off)) + .05f * n + 1.1f * bank - .08f * (1 - smooth(.35f, 1.0f, off)) + smooth(26, 62, std::hypot(x, z - 24)) * 3;
            const float path = 1 - smooth(.42f, .85f, off + .22f * n), edge = (1 - smooth(1.0f, 2.2f, off + .5f * n)) * (1 - path), leaves = w * smooth(.2f, .55f, w);
            s.paint(at, {(1 - leaves) * (1 - path) * (1 - edge) + 1e-3f, leaves * (1 - path) * (1 - edge * .8f), edge * (.9f - .55f * leaves), path});
        }
    t.layers[0] = {.color = {.40f, .46f, .27f}, .texture = map("grass-ground.png"), .tile = 4, .vary = true};
    s.layer(1, "forest_floor", 2.14f, {.50f, .47f, .37f}), s.layer(2, "forest_floor", 2.14f, {.46f, .46f, .28f}), s.layer(3, "forest_floor", 2.14f, {.52f, .43f, .33f});
    t.layers[3].soft = true, t.blend = .55f;
    auto& k = s.k;
    std::vector<float> wide{4.4f, 2.9f, 5.4f, 3.1f, 1.5f, 1.5f, 1.6f};
    t.kinds = {{.object = s.plant("beech", &k.bark, &k.leaves, true), .spacing = 5, .smallest = .85f, .largest = 1.25f, .distance = 400, .trunk = .22f, .sway = .02f, .canopy = 3.7f},
               {.object = s.plant("birch", &k.bark, &k.leaves, true), .spacing = 3.4f, .smallest = .75f, .largest = 1.15f, .distance = 400, .trunk = .13f, .sway = .03f, .canopy = 2.3f},
               {.object = s.plant("oak", &k.pine, &k.leaves, true), .spacing = 6, .smallest = .9f, .largest = 1.3f, .distance = 400, .trunk = .28f, .sway = .015f, .canopy = 4.4f},
               {.object = s.plant("spruce", &k.pine, &k.needles, true), .spacing = 4, .smallest = .7f, .largest = 1.15f, .distance = 400, .trunk = .18f, .sway = .015f, .canopy = 2.4f},
               {.object = s.plant("sapling", &k.bark, &k.leaves, true), .spacing = 2, .smallest = .6f, .largest = 1.3f, .distance = 120, .sway = .05f, .canopy = .7f},
               {.object = s.plant("young spruce", &k.pine, &k.needles, true), .spacing = 2, .smallest = .5f, .largest = 1.2f, .distance = 160, .sway = .03f, .canopy = .9f},
               {.object = s.plant("shrub", &k.bark, &k.leaves, true), .spacing = 2, .smallest = .7f, .largest = 1.25f, .distance = 120, .sway = .06f, .canopy = .7f}};
    // Trees beside the trail that frame the view, then the rest.
    for (auto [kind, x, z, size] : {std::tuple{0, -2.9f, -13.5f, 1.1f}, {1, 2.4f, -11, 1.f}, {1, 3.1f, -9.6f, .8f}, {2, -3.6f, -4.5f, 1.05f}, {0, 3.7f, -3, 1.15f}, {1, -2.9f, 3.2f, .95f}, {4, -2.3f, -9.4f, 1.1f}, {6, 2.6f, -6.4f, 1.f}, {6, -2.8f, .4f, .9f}, {4, 2.7f, .6f, .9f}, {5, 3.6f, -15, 1.f}, {2, 13, 25, 1.25f}, {1, -11, 19, 1.1f}, {1, -12.8f, 20.3f, .9f}})
        t.plants.push_back({trail(z) + x, z, x * 7 + z, size, kind});
    s.scatter(60000, wide, [&](float x, float z, int kind) {
        const float off = std::abs(x - trail(z)), w = wood(x, z), edge = w * (1 - w) * 4; // Shrubs and birches like the edge.
        if (off < (kind == 4 || kind == 6 ? 1.9f : kind == 5 ? 2.3f : 2.7f))
            return 0.f;
        const float all[]{w * .9f, w * .5f + edge * .9f, w * .5f + .002f, w * .8f * smooth(4, 9, off), w * .5f + edge * .6f, w * .4f, w * .3f + edge * .9f + .003f};
        return all[kind];
    });
    if (set != Set::Before) {
        auto cover = [&](int object, float density, float low, float high, float far, float sway, std::array<float, 4> layers, float shade, float clump, float gather) {
            const float cap = 1.f;
            t.kinds.push_back({.object = object, .smallest = low, .largest = high, .steep = 1.1f, .distance = far * cap, .sway = sway, .density = density, .clump = clump, .gather = gather, .layers = layers, .shade = shade, .seed = uint32_t(t.kinds.size() * 13 + 1)});
        };
        cover(s.grass("meadow grass"), 8, .65f, 1.25f, 75, .16f, {1, 0, .1f, 0}, -.85f, 5, .55f);
        cover(s.grass("arching grass"), 5, .6f, 1.25f, 60, .14f, {1, .16f, .25f, 0}, -.5f, 3, .5f);
        cover(s.grass("clover grass"), 5, .6f, 1.2f, 55, .12f, {1, .05f, .7f, 0}, -.7f, 4, .45f);
        cover(s.grass("verge grass"), 11, .7f, 1.5f, 30, .1f, {.35f, .05f, 1, .02f}, -.55f, 1.6f, .4f);
        cover(s.plant("fern", nullptr, &k.fern, false), .75f, .6f, 1.3f, 60, .06f, {.03f, 1, .15f, 0}, .85f, 4.5f, .85f);
        cover(s.plant("small fern", nullptr, &k.fern, false, false), .9f, .6f, 1.3f, 30, .05f, {.02f, 1, .4f, 0}, .7f, 2.5f, .7f);
        cover(s.plant("litter", nullptr, &k.litter, false, false), 3.6f, .8f, 1.25f, 24, 0, {.03f, 1, .55f, .3f}, .8f, 1.4f, .35f);
        cover(s.plant("sticks", &k.wood, nullptr, false, false), .45f, .7f, 1.6f, 24, 0, {.02f, 1, .3f, .1f}, .75f, 2.5f, .4f);
        cover(s.plant("low shrub", &k.bark, &k.leaves, false), .13f, .6f, 1.3f, 60, .06f, {.12f, .9f, .1f, 0}, .2f, 5, .8f);
        t.cover.assign(t.heights.size(), 128);
        t.apply({.kind = Terrain::Brush::Kind::Grow, .x = -7, .z = 13, .radius = 1.8f, .amount = -4}); // A patch that somebody took away.
    }
    s.rocks({{trail(-7.5f) - 1.7f, .8f, -7.5f}, {trail(5) + 1.9f, 1.05f, 5}, {trail(5.8f) + 2.6f, .6f, 5.8f}, {trail(-16) - 2, .7f, -16}, {8, 1.2f, 15}, {-9, .9f, 27}});
    if (set != Set::Before)
        for (auto [x, z, turn] : {std::tuple{trail(-5) + 3.1f, -5.6f, .5f}, {trail(-15) - 4.5f, -17.f, 1.2f}}) {
            auto o = Stage::thing("Fallen log", mesh("log"), k.wood);
            o.transform.position = {x, t.height(x, z) - .04f, z}, o.transform.rotation = {0, turn, 0}, o.body = Body::Fixed, s.add(o);
        }
    s.finish("Woodland trail", {trail(-14), 0, -14}, {1, 1, 1, 1, 2, 2, 2});
}
static void wetland() {
    Stage s(256, 96);
    auto& l = s.l;
    auto& t = s.t;
    l.sun = {-.55f, .62f, .55f}, l.sunColor = {1, .95f, .86f}, l.sunlight = 6, l.ambient = 1.15f, l.shadowDistance = 70;
    l.zenith = {.10f, .27f, .62f}, l.horizon = {.60f, .72f, .82f}, l.ground = {.13f, .12f, .07f};
    l.look.natural = 32, l.look.fog = .0035f, l.look.fogHeight = 14, l.look.fogLight = .35f, l.look.contact = .5f, l.look.steady = true, l.look.adapt = .35f, l.look.bloom = .05f, l.look.mirrors = 1;
    auto shore = [](float x, float z) { return x - 1.4f + 2.3f * std::sin(z * .13f) + 1.1f * std::sin(z * .31f + 1) + .5f * lumps(x, z); }; // Above 0: the lake.
    for (int j = 0; j <= t.cells; j++)
        for (int i = 0; i <= t.cells; i++) {
            const float x = (float(i) / float(t.cells) - .5f) * t.size, z = (float(j) / float(t.cells) - .5f) * t.size, n = lumps(x, z), in = shore(x, z), road = std::abs(x + 8.5f);
            const float isle = std::exp(-((x - 19) * (x - 19) / 26 + (z - 17) * (z - 17) / 40));
            const size_t at = size_t(j) * size_t(t.cells + 1) + size_t(i);
            float h = in > 0 ? -.11f * in - .04f * in * in * (in < 6 ? 1 : 36 / (in * in)) : .11f * -in * (1 - .35f * smooth(3, 8, -in)) + .06f * n * smooth(0, 3, -in);
            h = std::max(h, -2.2f) + 2.9f * isle + smooth(30, 46, x) * 3.6f + smooth(20, 40, -x) * 2.2f;
            h = std::lerp(.82f + .02f * n, h, smooth(2.6f, 4.6f, road)); // The road lies on a low bank.
            t.heights[at] = h;
            const float asphalt = 1 - smooth(2.2f, 2.5f, road + .12f * n), edge = (1 - smooth(2.9f, 4.4f, road + .4f * n)) * (1 - asphalt), mud = (1 - smooth(.10f, .42f, h + .08f * n)) * (1 - asphalt);
            s.paint(at, {(1 - asphalt) * (1 - edge) * (1 - mud) + 1e-3f, mud, edge * (1 - mud), asphalt});
        }
    t.layers[0] = {.color = {.40f, .43f, .24f}, .texture = map("grass-ground.png"), .tile = 4, .vary = true};
    s.layer(1, "forest_floor", 2.14f, {.34f, .29f, .22f}), s.layer(2, "forest_floor", 2.14f, {.66f, .60f, .44f}), s.layer(3, "asphalt_02", 3, {.9f, .9f, .9f});
    t.blend = .5f;
    auto& k = s.k;
    std::vector<float> wide{3.6f, 3.6f, 1.8f, 1.6f};
    t.kinds = {{.object = s.plant("palm", &k.pine, &k.palm, true), .spacing = 4, .smallest = .8f, .largest = 1.25f, .distance = 300, .trunk = .14f, .sway = .03f, .canopy = 2.2f},
               {.object = s.plant("leaning palm", &k.pine, &k.palm, true), .spacing = 4, .smallest = .8f, .largest = 1.2f, .distance = 300, .trunk = .14f, .sway = .03f, .canopy = 2.f},
               {.object = s.plant("young palm", &k.pine, &k.palm, true), .spacing = 2, .smallest = .6f, .largest = 1.2f, .distance = 140, .sway = .05f, .canopy = 1.2f},
               {.object = s.plant("shrub", &k.bark, &k.leaves, true), .spacing = 2, .smallest = .7f, .largest = 1.4f, .distance = 140, .sway = .06f, .canopy = .7f}};
    for (auto [kind, x, z, size] : {std::tuple{0, -3.6f, -4.f, 1.05f}, {1, -2.2f, 3.f, 1.f}, {0, -4.2f, 9.f, 1.2f}, {0, -3.4f, 10.8f, .95f}, {2, -3, -1.2f, 1.f}, {2, -3.6f, 6.4f, .8f}, {0, -12.6f, 2, 1.1f}, {1, -13.4f, 9, 1.15f}, {0, -12.4f, 16, 1.f}, {3, -2.7f, -6.6f, 1.f}, {0, 19, 17, 1.2f}, {1, 20.5f, 14.6f, 1.f}, {2, 17.4f, 18.6f, 1.f}})
        t.plants.push_back({x, z, x * 3 + z, size, kind});
    s.scatter(6000, wide, [&](float x, float z, int kind) {
        const float y = t.height(x, z), road = std::abs(x + 8.5f);
        if (y < .38f || road < (kind == 2 ? 4.1f : 3.5f) || std::hypot(x + 1.5f, z + 9) < 5)
            return 0.f;
        const float far = std::max(smooth(15, 24, std::abs(x + 6)), smooth(24, 36, std::abs(z)));
        const float all[]{.05f + .3f * far, .04f + .18f * far, .10f + .3f * far, .10f + .5f * far};
        return all[kind];
    });
    if (set != Set::Before) {
        auto cover = [&](int object, float density, float low, float high, float far, float sway, std::array<float, 4> layers, float from, float to, float shade, float clump, float gather) {
            t.kinds.push_back({.object = object, .smallest = low, .largest = high, .steep = 1.2f, .distance = far, .sway = sway, .density = density, .clump = clump, .gather = gather, .layers = layers, .lowest = from, .highest = to, .shade = shade, .seed = uint32_t(t.kinds.size() * 17 + 3)});
        };
        cover(s.grass("reed", false), 3, .6f, 1.15f, 90, .12f, {.3f, 1, 0, 0}, -.42f, .10f, -.3f, 5, .95f);
        cover(s.grass("wet grass"), 6, .55f, 1.2f, 65, .15f, {1, .8f, .1f, 0}, -.06f, .55f, -.4f, 3.5f, .6f);
        cover(s.grass("arching grass"), 4.5f, .6f, 1.3f, 60, .14f, {1, .25f, .35f, 0}, .12f, 100, -.35f, 3, .5f);
        cover(s.grass("clover grass"), 3.5f, .6f, 1.2f, 50, .12f, {1, 0, .6f, 0}, .25f, 100, -.4f, 4, .5f);
        cover(s.grass("verge grass"), 9, .7f, 1.6f, 30, .1f, {.5f, .1f, 1, .01f}, .08f, 100, -.3f, 1.6f, .5f);
        cover(s.plant("sticks", &k.wood, nullptr, false, false), .3f, .7f, 1.5f, 24, 0, {.3f, .8f, .4f, .02f}, .0f, 100, 0, 2.5f, .5f);
        cover(s.plant("low shrub", &k.bark, &k.leaves, false), .16f, .6f, 1.3f, 60, .06f, {1, .1f, .3f, 0}, .3f, 100, 0, 5, .8f);
    }
    Object water = Stage::thing("Water", "@box", flat({.05f, .10f, .085f}, .04f));
    water.transform.position = {4, -2, 0}, water.transform.scale = {90, 4, 95}, water.cast = false, water.components = {{"Water", {{"height", .02f}, {"length", 2.6f}, {"clear", 1.4f}, {"foam", .05f}}}};
    s.add(water);
    s.rocks({{-.8f, .9f, -2.4f}, {.3f, .6f, -1.2f}, {.6f, 1.2f, 6}, {-5.3f, .7f, 1}});
    s.finish("Wetland road", {-1.9f, 0, -10}, {1, 1, 2, 2});
}
static void library() { // Every plant alone, before a plain wall.
    Stage s(32, 64);
    s.l.sun = {-.6f, .75f, -.6f}, s.l.sunlight = 4, s.l.ambient = .9f;
    s.l.look.steady = true, s.l.look.natural = 32;
    for (size_t i = 0; i < 4; i++)
        s.t.layers[i] = {.color = {.32f, .32f, .32f}};
    auto& k = s.k;
    float x = -26;
    auto show = [&](const char* name, const Material* wood, const Material* leaves, float wide, float z) {
        const int i = s.plant(name, wood, leaves, false);
        for (size_t o = size_t(i); o < s.l.objects.size(); o++)
            s.l.objects[o].visible = true;
        x += wide / 2, s.l.objects[size_t(i)].transform.position = {x, 0, z}, x += wide / 2;
    };
    show("beech", &k.bark, &k.leaves, 8, 0), show("birch", &k.bark, &k.leaves, 6, 0), show("oak", &k.pine, &k.leaves, 10, 0), show("spruce", &k.pine, &k.needles, 6.5f, 0), show("palm", &k.pine, &k.palm, 6, 0), show("leaning palm", &k.pine, &k.palm, 6, 0), show("young spruce", &k.pine, &k.needles, 3, 0), show("sapling", &k.bark, &k.leaves, 2.4f, 0);
    x = -8;
    show("young palm", &k.pine, &k.palm, 3, -12), show("shrub", &k.bark, &k.leaves, 2, -12), show("low shrub", &k.bark, &k.leaves, 1.3f, -12), show("fern", nullptr, &k.fern, 1.7f, -12), show("small fern", nullptr, &k.fern, 1.2f, -12), show("log", &k.wood, nullptr, 3.8f, -12), show("sticks", &k.wood, nullptr, 1.4f, -12), show("litter", nullptr, &k.litter, 1.6f, -12);
    x = -3;
    for (auto name : {"meadow grass", "arching grass", "clover grass", "verge grass", "wet grass", "reed"})
        show(name, nullptr, &k.blades, 1.05f, -18);
    s.finish("Plant library", {0, 0, -24}, {});
}
int main(int argc, char** argv) {
    if (argc != 3)
        return std::cerr << "scenes <Projects/Vegetation> <folder for the comparison levels>\n", 1;
    try {
        home = fs::absolute(argv[1]), other = fs::absolute(argv[2]);
        fs::create_directories(home / "Levels"), fs::create_directories(other);
        for (auto which : {Set::Before, Set::Art, Set::Now})
            set = which, woodland(), wetland();
        library();
    } catch (const std::exception& e) {
        return std::cerr << e.what() << "\n", 1;
    }
}
