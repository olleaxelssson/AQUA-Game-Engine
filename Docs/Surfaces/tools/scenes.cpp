// Writes the materials and the levels of Projects/Surfaces. scenes <Projects/Surfaces>
// Each scene is there twice, with the same shapes, lights and weather: with the new materials and drawing, and as it was possible before.
#include <engine/terrain.hpp>
#include <engine/world.hpp>
#include <iostream>
using namespace engine;
namespace fs = std::filesystem;
static fs::path home;
static std::string file(const std::string& name) { return (home / name).lexically_normal().string(); }
static std::string map(const std::string& name) { return file("Assets/Textures/" + name); }
static Object thing(const char* name, Vec3 at, Vec3 size, const Material& m, const char* model = "@box", Body body = Body::Fixed) {
    Object o;
    o.name = name, o.transform.position = at, o.transform.scale = size, o.material = m, o.body = body;
    o.model = model[0] == '@' ? model : file(std::string("Assets/Models/") + model + ".glb") + "#mesh0.0";
    return o;
}
static Material flat(Color c, float rough) {
    Material m;
    m.color = c, m.roughness = rough, m.metallic = 0;
    return m;
}
struct Kit { // The materials of a scene, by where they are used.
    Material bark, rock, wood, plaster, tree, blades;
    bool now;
};
static Material mapped(const std::string& name, const char* kind, float soak, float depth = 0, float sides = 0, Color tint = 0xffffff) {
    auto m = flat(tint, 1);
    m.texture = map(name + "-color." + kind), m.normal = map(name + "-normal.png"), m.surface = m.occlusion = map(name + "-surface.jpg");
    m.soak = soak, m.depth = depth, m.sides = sides;
    return m;
}
static Material pictureOf(const char* model, float rough = .88f) {
    auto m = flat(0xffffff, rough);
    m.texture = file(std::string("Assets/Models/") + model + ".glb") + "#image0";
    return m;
}
static Kit kit(bool now) {
    Kit k{.now = now};
    k.tree = pictureOf("tree"), k.tree.shades = .7f, k.tree.roots = 1.2f, k.tree.scatter = .35f;
    k.blades = pictureOf("grass"), k.blades.shades = .7f, k.blades.roots = .2f, k.blades.scatter = .5f;
    if (now) {
        const std::pair<Material*, const char*> made[]{{&k.bark, "Bark"}, {&k.rock, "Rock"}, {&k.wood, "Weathered boards"}, {&k.plaster, "Damaged plaster"}};
        k.bark = mapped("tree_bark_03", "jpg", .7f, 0, 0, {.62f, .6f, .56f});
        k.rock = mapped("rock_face", "png", .3f, 0, 2.38f), k.rock.moss = .4f;
        k.wood = mapped("weathered_planks", "jpg", .8f);
        k.plaster = mapped("damaged_plaster", "jpg", .65f, 0, 1.85f);
        fs::create_directories(home / "Assets/Materials");
        for (auto [m, name] : made)
            saveMaterial(*m, home / "Assets/Materials" / (std::string(name) + ".material"));
    } else {
        k.bark = flat({.2f, .155f, .115f}, .9f), k.rock = pictureOf("stone"), k.rock.sides = 2, k.rock.moss = .45f;
        k.wood = flat({.2f, .14f, .1f}, .7f), k.plaster = flat({.5f, .42f, .36f}, .85f);
    }
    return k;
}
static Object with(Object o, const Kit& k, const Material Kit::*which) {
    o.material = k.*which;
    if (k.now)
        for (auto [part, name] : {std::pair{&Kit::bark, "Bark"}, {&Kit::rock, "Rock"}, {&Kit::wood, "Weathered boards"}, {&Kit::plaster, "Damaged plaster"}})
            if (part == which)
                o.materialFile = file(std::string("Assets/Materials/") + name + ".material");
    return o;
}
static Object press(const char* name, int key, int channel) {
    Object o;
    o.name = name, o.model.clear(), o.components = {{"Press", {{"key", float(key)}, {"channel", float(channel)}, {"near", 0.f}, {"stay", 1.f}}}};
    return o;
}
static Object weather(float rain, float clouds, float fade) {
    Object o;
    o.name = "Rain", o.model.clear(), o.components = {{"Weather", {{"rain", rain}, {"clouds", clouds}, {"channel", 1.f}, {"fade", fade}}}};
    return o;
}
static Object start(Vec3 at) {
    Object o;
    o.name = "Player start", o.model.clear(), o.transform.position = at;
    return o;
}
static void layer(Terrain& t, size_t i, const char* name, float tile, bool vary, Color color, bool now) {
    auto& l = t.layers[i];
    l = {.color = color, .texture = map(std::string(name) + "-color.png"), .tile = tile, .vary = vary};
    if (now)
        l.normal = map(std::string(name) + "-normal.png"), l.surface = map(std::string(name) + "-surface.jpg");
}
static float smooth(float a, float b, float x) { return x = std::clamp((x - a) / (b - a), 0.f, 1.f), x * x * (3 - 2 * x); }
static float lumps(float x, float z) { return std::sin(x * .43f + 1.3f * std::sin(z * .31f)) * .5f + std::sin(z * .37f + x * .21f) * .3f + std::sin(x * 1.7f + z * 1.3f) * .12f + std::sin(z * 2.3f - x * 1.1f) * .08f; }
static float way(float z) { return 1.3f * std::sin(z * .16f); } // Where the path is.
static Level forest(bool now) {
    const auto k = kit(now);
    Level l;
    l.lights.clear(), l.sun = {-.7f, .72f, -.38f}, l.sunColor = {1, .84f, .62f}, l.sunlight = 6, l.ambient = 1.15f, l.shadowDistance = 60;
    l.zenith = {.18f, .32f, .62f}, l.horizon = {.62f, .7f, .76f}, l.ground = {.12f, .1f, .07f};
    l.look.natural = 32, l.look.fog = .012f, l.look.fogHeight = 14, l.look.fogLight = .8f, l.look.contact = .6f, l.look.mirrors = 1, l.look.steady = true, l.look.adapt = .35f, l.look.bloom = .04f;
    l.look.exact = now, l.look.fogShade = now;
    Terrain t(256, 64);
    const Vec3 rocks[]{{2.5f, 0, .6f}, {-2.7f, 0, 5.4f}, {3.6f, 0, 9.5f}, {3.3f, 0, 2.6f}, {-3.1f, 0, -4.6f}, {-4.6f, 0, 12}};
    for (int j = 0; j <= 256; j++)
        for (int i = 0; i <= 256; i++) {
            const float x = i * .25f - 32, z = j * .25f - 32, off = std::abs(x - way(z)), n = lumps(x, z);
            const float dip = std::exp(-(z - 9) * (z - 9) / 14); // Low and damp, where the boards are.
            const size_t at = size_t(j) * 257 + size_t(i);
            t.heights[at] = smooth(1.1f, 8, off) * (1.1f + .7f * n) + .07f * n * smooth(.2f, 1.6f, off) - .1f * (1 - smooth(.6f, 1.6f, off)) - .22f * dip * (1 - smooth(1.5f, 5, off));
            float soil = 1 - smooth(.65f, 1.35f, off + .35f * n), stone = 0;
            for (auto& r : rocks)
                stone = std::max(stone, 1 - smooth(.7f, 1.75f, std::hypot(x - r.x - way(r.z) * 0, z - r.z) + .3f * n));
            const float leaves = 1 - smooth(3.5f, 9, off + 2.5f * n);
            std::array<float, 4> w{std::max(0.f, 1 - leaves) * (1 - soil) * (1 - stone), leaves * (1 - soil) * (1 - stone), stone * .9f, soil * (1 - stone * .9f)};
            const float sum = w[0] + w[1] + w[2] + w[3];
            std::array<uint8_t, 4> b{};
            int rest = 255;
            for (int c = 1; c < 4; c++)
                b[size_t(c)] = uint8_t(std::min(rest, int(w[size_t(c)] / sum * 255 + .5f))), rest -= b[size_t(c)];
            b[0] = uint8_t(rest), t.weights[at] = b;
        }
    t.layers[0] = {.color = {.75f, .78f, .6f}, .texture = map("grass-ground.png"), .tile = 4, .vary = true};
    if (now) {
        layer(t, 1, "forest_floor", 2.14f, true, {.72f, .66f, .56f}, true), layer(t, 2, "rock_face", 2.38f, true, {.85f, .85f, .85f}, true);
        layer(t, 3, "forest_floor", 2.14f, true, {.5f, .41f, .32f}, true);
        t.blend = .55f;
    } else {
        t.layers[1] = {.color = {.62f, .45f, .26f}, .texture = map("grass-ground.png"), .tile = 3, .vary = true}, t.layers[2] = {.color = {.3f, .29f, .27f}}, t.layers[3] = {.color = {.24f, .17f, .11f}};
        t.blend = .3f;
    }
    t.layers[3].soft = true;
    Object land;
    land.name = "Ground", land.model = "@terrain", land.material = flat(0xffffff, .95f), land.material.soak = now ? .45f : 0, land.body = Body::Fixed;
    l.objects.push_back(land);
    auto add = [&](Object o, int parent = -1) { o.parent = parent, l.objects.push_back(std::move(o)); return int(l.objects.size()) - 1; };
    auto high = [&](float x, float z) { return t.height(x, z); };
    // Large trees with their roots over the ground, near the path.
    int count = 0;
    for (Vec3 at : {Vec3{-2.15f, 0, 1.3f}, Vec3{2.6f, 0, 6.6f}, Vec3{-3.3f, 0, 9.4f}, Vec3{3.3f, 0, -5}, Vec3{-3.7f, 0, -9.5f}, Vec3{3.1f, 0, 14.5f}}) {
        const float turn = 1.f * float(count++);
        auto base = thing("Large tree", {at.x, high(at.x, at.z), at.z}, {1, 1, 1}, {}, "trunk");
        base.transform.rotation = {0, turn, 0};
        const int root = add(with(base, k, &Kit::bark));
        add(with(thing("Roots", {}, {1, 1, 1}, {}, "roots", Body::None), k, &Kit::bark), root);
        for (int b = 0; b < 9; b++) {
            auto limb = thing("Crown", {0, 3.2f + .42f * b, 0}, {1.5f - .06f * b, 1.4f, 1.5f - .06f * b}, k.tree, "branch", Body::None);
            limb.transform.rotation = {0, 2.4f * float(b), 0}, limb.material.roots = 0;
            add(limb, root);
        }
        for (int b = 0; b < 2; b++) {
            auto top = thing("Crown", {0, 3.5f + 1.3f * b, 0}, {1.15f, 1, 1.15f}, k.tree, "tree", Body::None);
            top.transform.rotation = {0, 1.4f * float(b), 0}, top.material.roots = 0;
            add(top, root);
        }
    }
    const char* shapes[]{"rock-1", "rock-2", "rock-3"};
    for (int i = 0; auto& r : rocks) {
        const float s = i == 0 ? 1.05f : .7f + .13f * float(i % 4);
        auto o = thing("Rock", {r.x, high(r.x, r.z) + .16f * s, r.z}, {s, s, s}, {}, shapes[i % 3]);
        o.transform.rotation = {0, 1.24f * float(i++), 0};
        add(with(o, k, &Kit::rock));
    }
    auto walkway = thing("Boards", {way(9) + .02f, high(way(9), 9) + .2f, 9}, {1, 1, 1}, {}, "boards");
    walkway.transform.rotation = {0, std::atan((way(13) - way(5)) / 8), 0}, walkway.collider = Collider::Box;
    const int boards = add(with(walkway, k, &Kit::wood));
    for (float x : {-.5f, .5f})
        add(with(thing("Beam", {x, -.13f, 0}, {.1f, .16f, 8}, {}, "@box", Body::None), k, &Kit::wood), boards);
    // A small open shelter, dry when it rains.
    const float sx = way(-13) - 3, sz = -13, sy = high(sx, sz);
    for (float x : {-1.3f, 1.3f})
        for (float z : {-1.1f, 1.1f})
            add(with(thing("Post", {sx + x, sy + 1.2f, sz + z}, {.13f, 2.6f, .13f}, {}), k, &Kit::wood));
    auto roof = thing("Shelter roof", {sx, sy + 2.55f, sz}, {2.2f, 1.6f, .42f}, {}, "boards");
    roof.transform.rotation = {0, 1.5708f, 0}, roof.collider = Collider::Box, add(with(roof, k, &Kit::wood));
    // The forest around it.
    const int tree = add(thing("Tree", {0, 0, 0}, {1.35f, 1.35f, 1.35f}, k.tree, "tree", Body::None));
    l.objects.back().impostor = true, l.objects.back().visible = false;
    const int grass = add(thing("Grass", {0, 0, 0}, {.5f, .5f, .5f}, k.blades, "grass", Body::None));
    l.objects.back().visible = l.objects.back().cast = false;
    t.kinds = {{.object = tree, .spacing = 3.1f, .smallest = .85f, .largest = 1.5f, .distance = 300, .trunk = .16f, .sway = .02f}, {.object = grass, .spacing = 1.1f, .smallest = .5f, .largest = 1.1f, .distance = 45, .sway = .1f}};
    t.plant(0, 0, 0, 31, 3, 5), t.plant(1, 0, 0, 31, 3, 9);
    for (float z = -32; z <= 32; z += .5f)
        t.clear(0, way(z), z, 4.2f), t.clear(0, way(z) - 4.2f, z, 2.6f), t.clear(1, way(z), z, 1.9f);
    for (auto& r : rocks)
        t.clear(1, r.x, r.z, 1.3f);
    t.clear(-1, sx, sz, 2.6f);
    l.objects[0].terrain = std::make_shared<Terrain>(t);
    add(start({.1f, .1f, -4})), add(press("E: rain", 0, 1)), add(weather(.75f, .95f, 12));
    return l;
}
static Level street(bool now) {
    const auto k = kit(now);
    Level l;
    l.lights.clear(), l.sun = {-.6f, .12f, .8f}, l.sunColor = {1, .55f, .32f}, l.sunlight = .25f, l.ambient = 1;
    l.zenith = {.018f, .032f, .085f}, l.horizon = {.13f, .1f, .12f}, l.ground = {.012f, .011f, .011f};
    l.look.natural = 32, l.look.mirrors = 1, l.look.fog = .012f, l.look.fogHeight = 12, l.look.fogLight = 1, l.look.steady = true, l.look.adapt = .35f, l.look.bloom = .05f, l.look.contact = .4f;
    l.look.exact = now, l.look.fogShade = now;
    Terrain t(128, 32);
    for (int j = 0; j <= 128; j++)
        for (int i = 0; i <= 128; i++) {
            const float x = i * .25f - 16, z = j * .25f - 16, n = lumps(x * 1.3f, z * 1.1f);
            const size_t at = size_t(j) * 129 + size_t(i);
            t.heights[at] = .018f * n + .03f * smooth(0, 2.2f, 2.2f - std::abs(x)); // Higher in the middle, so water goes to the sides.
            const float dirt = (1 - smooth(.05f, .5f, 2.55f - std::abs(x) + .18f * n)) * .8f;
            t.weights[at] = {uint8_t(255 - int(dirt * 255)), uint8_t(int(dirt * 255)), 0, 0};
        }
    if (now)
        layer(t, 0, "asphalt_02", 3, false, 0xffffff, true), layer(t, 1, "forest_floor", 2.14f, true, {.55f, .5f, .45f}, true), t.blend = .5f;
    else
        t.layers[0] = {.color = {.11f, .11f, .112f}}, t.layers[1] = {.color = {.14f, .11f, .08f}};
    Object land;
    land.name = "Road", land.model = "@terrain", land.material = flat(0xffffff, .95f), land.material.soak = now ? .12f : 0, land.body = Body::Fixed, land.terrain = std::make_shared<Terrain>(t);
    l.objects.push_back(land);
    auto wall = [&](const char* name, Vec3 at, Vec3 size) { l.objects.push_back(with(thing(name, at, size, {}), k, &Kit::plaster)); };
    auto wood = [&](const char* name, Vec3 at, Vec3 size) { l.objects.push_back(with(thing(name, at, size, {}), k, &Kit::wood)); };
    const Material steel = flat({.05f, .055f, .06f}, .45f), room = flat({.5f, .4f, .3f}, .9f), stone = flat({.17f, .165f, .16f}, .8f);
    auto plain = [&](const char* name, Vec3 at, Vec3 size, Material m) { m.soak = now ? .3f : 0, l.objects.push_back(thing(name, at, size, m)); };
    // Left: a long wall with the sign. Right: a wall with a covered doorway.
    wall("Left wall", {-3.1f, 2.7f, 1}, {1, 5.6f, 22}), wall("Right wall, near", {3.1f, 2.7f, -5.35f}, {1, 5.6f, 9.3f}), wall("Right wall, far", {3.1f, 2.7f, 6.6f}, {1, 5.6f, 11.2f});
    wall("Over the door", {3.1f, 3.95f, .15f}, {1, 3.1f, 1.7f}), wall("End", {0, 2.7f, 12.5f}, {8, 5.6f, 1});
    plain("Room", {4.9f, 1.3f, .15f}, {.2f, 2.8f, 3}, room), plain("Room side", {4.2f, 1.3f, -1.4f}, {1.4f, 2.8f, .2f}, room), plain("Room side", {4.2f, 1.3f, 1.7f}, {1.4f, 2.8f, .2f}, room);
    plain("Room floor", {3.7f, .05f, .15f}, {2.4f, .1f, 3}, stone), plain("Room ceiling", {4.2f, 2.75f, .15f}, {1.4f, .1f, 3}, room);
    for (float x : {-2.45f, 2.45f})
        plain("Curb", {x, .06f, 1}, {.3f, .14f, 22}, stone);
    // The awning, with two posts.
    auto awning = thing("Awning", {1.85f, 2.62f, .15f}, {.48f, 1.4f, 1.05f}, {}, "boards");
    awning.transform.scale = {1.75f, 1.6f, .24f}, awning.transform.rotation = {0, 0, -.14f}, awning.collider = Collider::Box, l.objects.push_back(with(awning, k, &Kit::wood));
    for (float z : {-.85f, 1.15f})
        plain("Awning post", {.75f, 1.25f, z}, {.06f, 2.5f, .06f}, steel);
    wood("Door", {3.55f, 1.12f, .92f}, {.9f, 2.1f, .06f});
    wood("Shutter", {-2.56f, 1.7f, -4.5f}, {.08f, 1.5f, 1.1f}), wood("Shutter", {2.56f, 1.7f, 5}, {.08f, 1.5f, 1.1f}), wood("Bench", {-2.05f, .5f, 6.5f}, {.42f, .06f, 1.8f});
    for (float z : {5.8f, 7.2f})
        plain("Bench leg", {-2.05f, .24f, z}, {.36f, .48f, .07f}, steel);
    // The sign: a dark box, and letters that shine. Each is a part of the word BAR.
    plain("Sign box", {-2.52f, 2.75f, 2.2f}, {.1f, .85f, 1.95f}, steel);
    auto glow = flat({.05f, .05f, .05f}, .4f);
    glow.emissive = {4.5f, .62f, .3f};
    auto stroke = [&](float y, float z, float h, float w) {
        auto o = thing("Sign", {-2.45f, 2.75f + y, 2.2f + z}, {.05f, h, w}, glow, "@box", Body::None);
        l.objects.push_back(o);
    };
    const float bar = .07f;
    for (float z : {-.6f, 0.f, .6f}) // Read from the street, +z is to the right.
        stroke(0, z - .2f, .56f, bar), stroke(.25f, z, bar, .4f), stroke(0, z, bar, .4f);
    stroke(-.25f, -.6f, bar, .4f), stroke(.12f, -.4f, .26f, bar), stroke(-.13f, -.4f, .24f, bar);
    stroke(0, .2f, .56f, bar), stroke(.12f, .8f, .26f, bar), stroke(-.14f, .75f, .26f, bar);
    auto lamp = [&](const char* name, Vec3 at, Vec3 color, float strong, float range, int channel, bool shadows) {
        Object o;
        o.name = name, o.model.clear(), o.transform.position = at;
        o.components = {{"Lamp", {{"red", color.x}, {"green", color.y}, {"blue", color.z}, {"intensity", strong}, {"range", range}, {"shadows", float(shadows)}, {"channel", float(channel)}}}};
        l.objects.push_back(o);
    };
    lamp("Light of the sign", {-2.4f, 2.75f, 2.2f}, {1, .2f, .11f}, 4, 9, 0, false); // A rectangle as large as the sign: the road shows its shape.
    l.objects.back().transform.rotation = {0, 1.5708f, 0};
    for (auto [key, value] : {std::pair{"kind", 3.f}, {"wide", 1.7f}, {"high", .6f}})
        l.objects.back().components[0].values[key] = value;
    lamp("Light of the room", {4.1f, 2.3f, .15f}, {1, .68f, .38f}, 15, 12, 0, true);
    lamp("Street lamp", {-1.9f, 4.2f, -5.5f}, {1, .8f, .58f}, 24, 16, 0, true), lamp("Far lamp", {1.8f, 4.2f, 9.5f}, {.75f, .85f, 1}, 13, 13, 0, false);
    l.objects.push_back(start({-.4f, .1f, -7})), l.objects.push_back(press("E: rain", 0, 1)), l.objects.push_back(weather(.7f, 1, 12));
    return l;
}
int main(int argc, char** argv) {
    if (argc != 2)
        return 1;
    try {
        home = fs::absolute(argv[1]);
        for (bool now : {true, false}) {
            const std::string end = now ? ".level" : " - before.level";
            forest(now).save(home / "Levels" / ("Forest path" + end)), street(now).save(home / "Levels" / ("Wet street" + end));
        }
        std::cout << "saved\n";
    } catch (const std::exception& e) {
        return std::cerr << e.what() << "\n", 1;
    }
}
