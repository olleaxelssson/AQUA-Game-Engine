// Draws small stages with each part of the renderer, and compares the pictures.
// RenderTests d3d12 <shaders of the first renderer> <Runtime folder>
#include "window.hpp"
#include <engine/surface.hpp>
#include <engine/bounce.hpp>
#include "../src/internal.hpp"
#include <bx/math.h>
#include <engine/animation.hpp>
#include <engine/flat.hpp>
#include <engine/log.hpp>
#include <engine/shading.hpp>
#include <engine/voxels.hpp>
constexpr uint16_t sizePx = 128;
constexpr int half = sizePx / 2, area = sizePx * sizePx;
template <class Error> bool throws(auto action) {
    try {
        action();
    } catch (const Error&) {
        return true;
    }
    return false;
}
// The number of pixels for which fits is true. It gets the colors of one pixel in each of the pictures, which have the same size.
int count(auto fits, const Picture& first, const auto&... others) {
    int n = 0;
    for (size_t i = 0; i < first.size(); i += 4)
        n += fits(&first[i], &others[i]...);
    return n;
}
Object ground(const Terrain& t);
int changed(const Picture& a, const Picture& b, int by = 4) { // In red.
    return count([&](auto* x, auto* y) { return std::abs(x[0] - y[0]) > by; }, a, b);
}
int changedBoth(const Picture& a, const Picture& b, int by) { // Red and green together.
    return count([&](auto* x, auto* y) { return std::abs(x[0] - y[0]) + std::abs(x[1] - y[1]) > by; }, a, b);
}
int differ(const Picture& a, const Picture& b, int by) { // Colors, so up to three for each pixel.
    return count([&](auto* x, auto* y) { return (std::abs(x[0] - y[0]) > by) + (std::abs(x[1] - y[1]) > by) + (std::abs(x[2] - y[2]) > by); }, a, b);
}
int worst(const Picture& a, const Picture& b) { // The largest difference.
    int most = 0;
    for (size_t i = 0; i < a.size(); i++)
        most = std::max(most, std::abs(a[i] - b[i]));
    return most;
}
int brightest(const Picture& p, auto value) { // The largest value of a pixel.
    int most = 0;
    for (size_t i = 0; i < p.size(); i += 4)
        most = std::max(most, int(value(&p[i])));
    return most;
}
int green(const unsigned char* pixel) { return pixel[1]; }
int at(const Picture& p, float x, float y, int color = 0) { return p[(size_t(y * sizePx) * sizePx + size_t(x * sizePx)) * 4 + size_t(color)]; } // 0 to 1, from the first corner.
// Another number of steps changes little, but the same picture is exactly the same.
int other(const Picture& a, const Picture& b) {
    return count([](auto* x, auto* y) { return std::memcmp(x, y, 3) != 0; }, a, b);
}
int pixel(const Picture& p, float x, int color = 0) { return at(p, .5f + x / 2, .5f, color); } // In the middle row, from -1 to 1.
Picture columns(const Picture& p, int from, int to) {
    Picture part;
    for (auto row = p.begin(); row != p.end(); row += sizePx * 4)
        part.insert(part.end(), row + from * 4, row + to * 4);
    return part;
}
std::vector<LitVertex> fineBall() { // 5,000 triangles.
    std::vector<LitVertex> v;
    auto at = [](int i, int k) {
        const float a = i * 6.2831853f / 50, b = k * 3.1415927f / 50;
        Vec3 n{std::sin(b) * std::cos(a), std::cos(b), std::sin(b) * std::sin(a)};
        return LitVertex{n * .5f, n, i / 50.f, k / 50.f, {1, 0, 0, 1}};
    };
    for (int i = 0; i < 50; i++)
        for (int k = 0; k < 50; k++)
            for (auto [x, y] : {std::pair{0, 0}, {1, 0}, {1, 1}, {0, 0}, {1, 1}, {0, 1}})
                v.push_back(at(i + x, k + y));
    return v;
}
struct Tests { // The parts share one renderer, because starting it is slow.
    fs::path runtime;
    Renderer renderer; // The first one, for boxes without light.
    Lighting light{runtime / "shaders"};
    Jobs jobs;
    Target target{sizePx, sizePx};
    fs::path folder = freshFolder(std::string("render-") + bgfx::getRendererName(bgfx::getRendererType())); // The tests of all graphics APIs run at the same time.
    Level stage, beacon;
    Camera look;
    PostSettings post;
    Stats stats; // Of the last picture.
    Tests(const char* shaders, const char* folder) : runtime(folder), renderer(shaders) { beacon.objects = importGltf(asset("beacon.glb")), beacon.shadows = false; }
    ~Tests() { fs::remove_all(folder); }
    std::string asset(const char* name) const { return (runtime / "assets" / name).string(); }
    std::string file(const char* name, const Image& image) const { // Saves a picture.
        savePng(image, folder / name);
        return (folder / name).string();
    }
    // An empty stage without lamps, seen from 6 m. Nothing is done to the picture afterwards.
    void begin(float sunlight, float ambient, bool shadows = true) {
        stage = {}, stage.lights.clear(), stage.sunlight = sunlight, stage.ambient = ambient, stage.shadows = shadows;
        look = {.eye = {0, 0, -6}}, post = {.bloom = 0, .antialias = false, .ssao = false};
    }
    void beginDark() { begin(0, .4f), stage.zenith = stage.horizon = stage.ground = 0x000000; } // Without a sky.
    void beginBeacon() { begin(0, 0), stage = beacon, look = {.eye = {1.4f, 1.5f, -2}, .target = {0, .6f, 0}}; }
    Object& put(Vec3 at, Vec3 size, Color color) { // A box.
        auto& o = stage.objects.emplace_back(thing("Box", at, size));
        o.material.color = color;
        return o;
    }
    // Draws the stage this many times, and gives the last picture.
    Picture shot(int turns = 1) {
        while (turns--) {
            light.poll(), stats = light.render(stage, stage.matrices(), look, sizePx, sizePx, post, 10, target.buffer.idx);
            if (turns)
                bgfx::frame();
        }
        return target.read();
    }
    Picture newShot(int turns = 1) { // After a change of what the stage needs.
        light.prepare(stage, jobs);
        return shot(turns);
    }
    Picture drawn(Lighting& with) { // Without the frame graph.
        stats = with.draw(stage, stage.matrices(), look, sizePx, sizePx);
        return target.read();
    }
    Picture drawn() { return drawn(light); }
    Picture showing(std::vector<Particles> particles) {
        light.particles(std::move(particles));
        auto p = newShot();
        light.particles({});
        return p;
    }
    Picture under(const Air& air) {
        light.air(air);
        auto p = newShot();
        light.air({});
        return p;
    }
    void firstRenderer(), dressed(), shadowCasters(), crystal(), beaconMaps(), lampShadows(), beams(), plantShadows(), grading(), water(), flatLamp();
    void weather(), clouds(), deepClouds(), cloudsInMirror(), particles(), frameGraph(), culling(), wall(), hills(), character(), faces(), shadowEnd(), shadowEdges(), towerShadow(), corners(), mirror();
    void voxels(), showroom(), graphics(), materials(), manyParts(), farSun(), surfaces(), bounces(), manyLamps(), rebuilt(), cardParticles(), steady(), cleanBlur();
    void contactShadows(), twoFaces(), shinyFloor(), mist(), sight(), glass(), shadedSmoke(), redLight(), drawing(), fringes(), whites(), splitColors(), fogStart(), fogLight(), fogLightMirrored(), oldScreens(), underwater(), plants(), naturalLight(), cutOut(), fur();
    void loading(), terrain(), largeLand(), layers(), layerBumps(), trueDistance(), soaking(), fogShade(), exposureCut(), sharpness(), outline();
};
void Tests::firstRenderer() {
    Vertex triangles[] = {{-1, -1, 0, ~0u}, {1, -1, 0, ~0u}, {0, 1, 0, ~0u}};
    CHECK(throws<std::invalid_argument>([&] { renderer.upload(std::span(triangles, 2)); }));
    auto custom = renderer.upload(triangles);
    CHECK(!renderer.release(Box));
    Scene scene;
    auto group = scene.create();
    scene.get(group).local.position.x = .5f;
    auto item = scene.create();
    scene.get(item).surface = Surface{custom, 0x24ee46};
    scene.get(item).local.position.x = -.5f;
    CHECK(scene.reparent(item, group));
    for (float x : {-1.6f, 1.6f, 500.f}) {
        auto cube = scene.create();
        scene.get(cube).surface = Surface{Box, 0xf31419};
        scene.get(cube).local.position.x = x;
    }
    auto hidden = scene.create();
    scene.get(hidden).visible = false;
    auto child = scene.create();
    scene.get(child).surface = Surface{};
    CHECK(scene.reparent(child, hidden));
    auto behind = scene.create();
    scene.get(behind).surface = Surface{};
    scene.get(behind).local.position.z = -10;
    for (uint16_t view = 0; view < 4; view++)
        bgfx::setViewFrameBuffer(view, target.buffer);
    scene.enqueue(renderer);
    CHECK(!renderer.release(custom));
    Camera camera;
    camera.clear = 0x101010ff;
    CHECK(throws<std::invalid_argument>([&] { renderer.submit(0, sizePx, camera); }));
    stats = renderer.submit(sizePx, sizePx, camera);
    CHECK(stats.queued == 5 && stats.culled == 2 && stats.draws == 2 && stats.objects == 3 && !stats.dropped);
    const auto p = target.read();
    CHECK(renderer.release(custom) && !renderer.release(custom));
    CHECK(renderer.submit(sizePx, sizePx, camera).queued == 0);
    bgfx::frame();
    const int green = count([](auto* c) { return c[1] > 200 && c[0] < 80; }, p), red = count([](auto* c) { return c[0] > 110 && c[1] < 50; }, p);
    print(bgfx::getRendererName(bgfx::getRendererType()), "green", green, "red", red);
    CHECK(green > 300 && red > 300);
}
void Tests::dressed() { // Animations::dress changes the level for one picture only.
    begin(1, 1);
    for (float x : {-1.f, 0.f, 1.f})
        put({x, 0, 0}, {1, 1, 1}, 0x808080u);
    stage.objects[2].parent = 1; // The tint reaches it.
    const Color was = stage.objects[1].material.color, red{1, 0, 0};
    Animations animations;
    auto worn = animations.dress(light, stage, {}, {0, 1}, {{1, {.color = red, .part = 1, .hole = {{}, 2}}}});
    CHECK(worn.was.size() == 3 && !stage.objects[0].visible && !stage.objects[1].visible && stage.objects[2].visible && stage.hole.radius == 2);
    CHECK(stage.objects[1].material.color.r == 1 && stage.objects[2].material.color.g == 0);
    worn.undress(stage);
    CHECK(stage.objects[0].visible && stage.objects[1].visible && stage.hole.radius == 0 && stage.objects[2].open == 0);
    CHECK(stage.objects[1].material.color.r == was.r && stage.objects[2].material.color.g == was.g);
}
// A box above the camera can still shadow the floor ahead. Behind the camera it remains inside the atlas, but its shadow
// misses every slice.
void Tests::shadowCasters() {
    stage = {}, stage.sun = {0, 1, 0}, stage.objects = {Object{}}, look = {};
    light.prepare(stage, jobs);
    auto cast = [&](float z) {
        stage.objects[0].transform.position = {0, 10, z};
        drawn();
        CHECK(stats.objects == 0);
        return stats.draws;
    };
    CHECK(cast(0) > 0);
    CHECK(cast(-10) == 0);

    begin(1, .2f);
    stage.sun = {1, 2, -1};
    put({0, -1, 0}, {8, .2f, 8}, 0xffffff);
    put({0, 0, 0}, {1, 1, 1}, 0xffffff);
    light.prepare(stage, jobs);
    GeometrySample sample;
    auto capture = [&] {
        light.render(stage, stage.matrices(), look, sizePx, sizePx, post, 10, target.buffer.idx, 0, 0, &sample);
        return target.read();
    };
    capture();
    const auto fresh = capture();
    const auto cached = capture();
    CHECK(sample.reusedSun && fresh == cached);
    look.eye.x += .03f;
    look.target.x += .03f;
    auto translated = capture();
    CHECK(sample.reusedSun);
    light.cut();
    CHECK(changed(translated, capture()) < sizePx * sizePx / 100);
    look.eye.x = look.target.x = 0;
    light.cut();
    stage.objects[1].transform.position.x = 1;
    const auto moved = capture();
    CHECK(!sample.reusedSun && moved != cached);
    light.cut();
    CHECK(capture() == moved && !sample.reusedSun);
    stage.objects[1].body = Body::Dynamic;
    capture();
    capture();
    stage.objects[1].transform.position.x = -1;
    auto moving = capture();
    auto sunDraws = [&] { return sample.sun[0].draws + sample.sun[1].draws + sample.sun[2].draws; };
    auto mixed = sunDraws();
    CHECK(sample.sun[0].triangles == 12); // Only the moving box, without the floor.
    light.cut();
    CHECK(capture() == moving);
    CHECK(mixed > 0 && mixed < sunDraws());
}
void Tests::crystal() {
    stage = {}, look = {.eye = {1, 3, -5}, .target = {0, 1, 0}};
    stage.objects = {thing("Floor", {0, -.2f, 0}, {10, .4f, 10}, Body::Fixed), thing("Crystal", {0, 3, 0}, {1, 1, 1}, Body::Dynamic)};
    stage.objects[0].material.texture = asset("grid.ppm"), stage.objects[1].model = asset("crystal.obj");
    light.prepare(stage, jobs);
    Physics sim(stage);
    auto capture = [&] {
        stats = light.draw(stage, sim.matrices(), look, sizePx, sizePx);
        // Only the floor reaches a clipped cascade. Verify shadow coverage below.
        print("crystal distance/objects/draws", stage.shadowDistance, stats.objects, stats.draws);
        CHECK(stats.objects == 2 && (stage.shadows ? stats.draws >= (stage.shadowDistance == 2 ? 3 : 4) : stats.draws == 2));
        return target.read();
    };
    float reach = 0;
    CHECK(light.pick(stage, sim.matrices(), {0, 3, -4}, {0, 0, 1}, &reach) == 1 && reach > 0 && reach < 4);
    auto box = light.mesh("@box");
    CHECK(box && box->triangles == 12 && box->extent.x == .5f && !light.mesh("absent"));
    CHECK(!light.pick(stage, sim.matrices(), {0, 5, -4}, {0, 0, 1}));
    auto falling = capture();
    steps(sim, 300);
    auto settled = capture();
    stage.shadows = false;
    auto unshadowed = capture();
    stage.lights[0].intensity = 0;
    auto unlit = capture();
    stage.objects[1].material.metallic = 1;
    stage.objects[1].material.roughness = .15f;
    auto metal = capture();
    stage.objects[0].material.texture.clear();
    light.prepare(stage, jobs);
    auto plain = capture();
    print("changed pixels physics/shadow/light/metal/texture", changed(falling, settled), changed(settled, unshadowed), changed(unshadowed, unlit), changed(unlit, metal), changed(metal, plain));
    CHECK(changed(falling, settled) > 50 && changed(settled, unshadowed) > 10 &&
          changed(unshadowed, unlit) > 100 && changed(unlit, metal) > 30 && changed(metal, plain) > 100);
    // Each light type adds light, a short range removes it, and the spot cone limits it.
    const auto saved = stage;
    stage.sunlight = 0;
    auto lit = [&](std::vector<Light> lights) {
        stage.lights = std::move(lights);
        return capture();
    };
    const Light bulb{.position = {0, 2.5f, 0}, .intensity = 20};
    auto small = bulb;
    small.range = .5f; // Ends above the crystal and floor.
    Light spot{.type = Light::Type::Spot, .position = {0, 4, 0}, .intensity = 20, .inner = .1f, .outer = .2f};
    const auto narrow = lit({spot});
    spot.inner = .9f, spot.outer = 1.2f;
    const auto wide = lit({spot}), point = lit({bulb}), shortRange = lit({small});
    const auto directional = lit({{.type = Light::Type::Directional, .direction = {.3f, -1, .2f}, .intensity = 2}}), dark = lit({});
    // Lamps of objects: the same light, for one picture. The nearest of many stay.
    std::vector<Light> street(20, bulb);
    for (int i = 0; i < 19; i++)
        street[i].position.x = 500.f + i;
    light.lamps(street);
    auto lamplit = capture(), after = capture();
    print("lamp not as the light/still on", changed(point, lamplit), changed(dark, after));
    CHECK(changed(point, lamplit) == 0 && changed(dark, after) == 0);
    // A shadow distance shorter than the camera's distance to the crystal removes its shadow.
    stage = saved, stage.shadows = true;
    const auto shadowed = capture();
    stage.shadowDistance = 2;
    const auto clipped = capture();
    CHECK(changed(shadowed, plain) > 10); // Shadows are present inside the distance.
    print("changed pixels directional/point/range/cone/distance", changed(dark, directional), changed(dark, point), changed(dark, shortRange), changed(narrow, wide), changed(shadowed, clipped));
    CHECK(changed(dark, directional) > 1000 && changed(dark, point) > 300 && changed(dark, shortRange) < 20 &&
          changed(narrow, wide) > 300 && changed(shadowed, clipped) > 10);
    // Render both APIs to the same target, retaining the first pass color and depth.
    stage = saved;
    for (uint16_t view = 0; view < 4; ++view)
        bgfx::setViewFrameBuffer(view, target.buffer);
    renderer.enqueue({Box, 0xff0000}, Transform{{0, 2, 0}}.matrix());
    CHECK(renderer.submit(sizePx, sizePx, look).objects == 1);
    bgfx::setViewFrameBuffer(7, target.buffer); // Views 4 to 6 are the shadow cascades. View 7 is color.
    CHECK(light.draw(stage, sim.matrices(), look, sizePx, sizePx, 4, false).objects == 2);
    const auto composite = target.read();
    CHECK(count([](auto* c) { return c[0] > 100 && c[1] < 8 && c[2] < 8; }, composite) > 50 && changed(composite, plain) > 50);
}
// glTF materials: emission and normal maps must each change the image. The other parts have the beacon without them.
void Tests::beaconMaps() {
    beginBeacon();
    light.prepare(stage, jobs);
    auto picture = [&] {
        auto p = drawn();
        CHECK(stats.objects == 3);
        return p;
    };
    const auto glowing = picture();
    for (auto& o : stage.objects)
        o.material.emissive = 0x000000;
    const auto dark = picture();
    stage.objects[1].material.normalScale = 0;
    const auto flat = picture();
    print("changed pixels emission/normal map", changed(glowing, dark), changed(dark, flat));
    CHECK(changed(glowing, dark) > 100 && changed(dark, flat) > 30);
    beacon = stage;
}
// In each direction from the light, a block darkens the middle of the wall behind it and not the corner.
void Tests::lampShadows() {
    beginDark();
    const Vec3 at{5, 3, -7};
    for (bool spot : {false, true})
        for (Vec3 way : {Vec3{1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1}, {.6f, -.8f, 0}, {.7071f, 0, .7071f}}) {
            const float grown = std::max({std::abs(way.x), std::abs(way.y), std::abs(way.z)}) < .9f ? 3.f : 1.f; // A corner of the box points at the lamp.
            stage.objects.clear();
            put(at + way * 2, {.6f, .6f, .6f}, 0xffffff);
            put(at + way * (4 + 2 * grown * 1.4142f * (grown > 1 ? 1 : .7071f)), Vec3{4, 4, 4} * grown, 0xffffff);
            Light lamp{.type = spot ? Light::Type::Spot : Light::Type::Point, .position = at, .direction = way, .color = 0xffffff, .intensity = 60, .range = 30, .inner = 1.1f, .outer = 1.2f, .shadows = true};
            Light first{.position = at + way * 2.8f, .color = 0xffffff, .intensity = .001f, .range = 1, .shadows = true}; // Nearer: it takes the first maps.
            stage.lights = {lamp, first};
            look = {.eye = at + way * 2.8f, .target = at + way * 4, .up = std::abs(way.y) > .7f ? Vec3{0, 0, 1} : Vec3{0, 1, 0}, .fov = 100};
            const auto on = newShot();
            CHECK(stats.passes == 5 && stats.views == 6 + (spot ? 7 : 12));
            stage.lights[0].shadows = false;
            const auto off = newShot();
            const int middle = pixel(on, 0), before = pixel(off, 0), edge = ::at(on, .04f, .04f), edgeBefore = ::at(off, .04f, .04f);
            print("lamp", spot, "toward", way.x, way.y, way.z, ": middle", before, "to", middle, "corner", edgeBefore, "to", edge);
            CHECK(before > 60 && middle < 8 && std::abs(edge - edgeBefore) < 6 && (grown > 1 || edge > 30));
        }
}
// A lamp with the light of an IES file: a dark middle and a bright ring. Also with more lamps than the uniforms hold.
void Tests::beams() {
    const auto path = fs::temp_directory_path() / ("aqua-ring-" + std::to_string(int(bgfx::getRendererType())) + ".ies");
    auto write = [&](const char* text) { std::ofstream(path) << text; };
    write("IESNA:LM-63-1995\r\nTILT=NONE\r\n1 1000 1 5 1 1 2 0 0 0\r\n1 1 10\r\n0 20 30 40 60\r\n0\r\n50,50 1000 50 0\r\n");
    Light lamp{.position = {0, 0, -3}, .direction = {0, 0, 1}, .intensity = 12, .range = 40};
    lamp.beam = loadBeam(path.string());
    CHECK(lamp.beam.size() == Light::beamSteps + 1 && std::abs(lamp.beam[0] - pi / 3) < .001f && std::abs(lamp.beam[1] - .05f) < .001f && lamp.beam.back() == 0);
    begin(0, 0), look = {.eye = {0, 0, -9}, .fov = 58};
    put({0, 0, .5f}, {30, 30, 1}, 0xffffffu);
    auto show = [&](const Light& one, size_t others) {
        std::vector<Light> all{one};
        for (size_t i = 0; i < others; i++)
            all.push_back({.position = {float(i) * 3 - 30, 0, -40}, .intensity = .001f, .range = 1});
        light.lamps(all);
        return newShot();
    };
    auto plain = lamp;
    plain.beam.clear();
    const float ring = 3 * std::tan(pi / 6) / (9 * std::tan(look.fov * pi / 360)), out = ring * 2.6f;
    for (auto type : {Light::Type::Point, Light::Type::Spot})
        for (size_t others : {0, 20}) {
            lamp.type = plain.type = type, lamp.inner = plain.inner = 1.3f, lamp.outer = plain.outer = 1.4f;
            const auto a = show(plain, others), b = show(lamp, others);
            print("middle/ring/outside of a lamp", pixel(a, 0), pixel(a, ring), pixel(a, out), "with a file", pixel(b, 0), pixel(b, ring), pixel(b, out));
            CHECK(pixel(a, 0) > pixel(a, ring) && pixel(b, ring) > pixel(b, 0) + 40 && std::abs(pixel(b, ring) - pixel(b, -ring)) < 8);
            CHECK(pixel(a, out) > 25 && pixel(b, out) < 6);
        }
    for (const char* bad : {"no", "IESNA TILT=NONE 1 1 1 99999999 1 1 2 0 0 0 1 1 1", "IESNA TILT=NONE 1 1 1 2 1 1 2 0 0 0 1 1 1 0 90 0 5", "IESNA TILT=NONE 1 1 1 2 1 1 2 0 0 0 1 1 1 0 90 0 0 0"}) {
        write(bad);
        bool refused = false;
        try {
            loadBeam(path.string());
        } catch (const std::exception&) {
            refused = true;
        }
        CHECK(refused);
    }
    fs::remove(path);
}
// Plants cast the shadow of a lamp as objects do, and bend in the wind with their shadow.
void Tests::plantShadows() {
    beginDark();
    stage.objects.resize(2);
    stage.objects[0].model = "@terrain";
    stage.objects[1].transform.scale = {.6f, 3, .6f}, stage.objects[1].visible = false;
    stage.lights = {{.type = Light::Type::Point, .position = {-3, 3, 0}, .color = 0xffffff, .intensity = 60, .range = 30, .shadows = true}};
    look = {.eye = {3.2f, 9, 0}, .target = {3.2f, 0, 0}, .up = {0, 0, 1}, .fov = 24}; // Only the ground beside the plant, on the side away from the lamp.
    Terrain field(32, 64.f);
    for (auto& layer : field.layers)
        layer.color = 0xffffff;
    field.kinds = {{1, 3}}, field.plants = {{0, 0, 0, 1, 0}};
    auto show = [&](bool plants, float sway, double seconds) {
        auto t = field;
        t.kinds[0].sway = sway;
        if (!plants)
            t.plants.clear();
        stage.objects[0].terrain = std::make_shared<Terrain>(t);
        return under({.seconds = seconds});
    };
    const auto bare = show(false, 0, 0), planted = show(true, 0, 0), still = show(true, 0, 1), bent = show(true, .4f, 0), later = show(true, .4f, 1);
    const auto one = changed(bare, planted), rest = changed(planted, still), wind = changed(bent, later);
    print("shadow of a plant from a lamp/without wind/in the wind", one, rest, wind);
    CHECK(one > 300 && one < area / 2 && rest == 0 && wind > 50);
}
void Tests::grading() { // Of a lit wall.
    beginDark();
    put({0, 0, 5}, {40, 40, 1}, 0x406020);
    stage.lights = {{.type = Light::Type::Directional, .direction = {0, 0, 1}, .color = 0xffffff, .intensity = .6f}};
    look = {.eye = {}, .target = {0, 0, 1}};
    const auto plain = newShot();
    post.saturation = 0;
    const auto gray = shot();
    print("graded wall", pixel(plain, 0), pixel(plain, 0, 1), "gray", pixel(gray, 0), pixel(gray, 0, 1));
    CHECK(std::abs(pixel(plain, 0) - pixel(plain, 0, 1)) > 15 && std::abs(pixel(gray, 0) - pixel(gray, 0, 1)) < 2);
    post.saturation = 1, post.contrast = 2;
    const int strong = pixel(shot(), 0, 1);
    CHECK(std::abs((strong - 127.5f) - 2 * (pixel(plain, 0, 1) - 127.5f)) < 3 || strong == 255);
    post.contrast = 1, post.vignette = .8f;
    const auto corners = shot();
    CHECK(pixel(corners, 0, 1) == pixel(plain, 0, 1) && at(corners, .01f, .5f, 1) < at(plain, .01f, .5f, 1) * .8f);
    post.vignette = 0, post.tint = {0, 1, 1};
    const auto tinted = shot();
    CHECK(pixel(tinted, 0) == 0 && pixel(tinted, 0, 1) == pixel(plain, 0, 1));
}
// Water, a decal, a road, and the passes that only run when they are used.
void Tests::water() {
    beginDark();
    put({0, -3, 6}, {30, 1, 30}, 0xc0c0c0).material.roughness = .9f;
    put({1.5f, 0, 6}, {.5f, 8, .5f}, 0xff8040); // A pole.
    stage.lights = {{.type = Light::Type::Directional, .direction = unit(Vec3{.3f, -1, .4f}), .color = 0xffffff, .intensity = 1}};
    stage.horizon = stage.zenith = 0x304060;
    look = {.eye = {0, 2, 0}, .target = {0, -1.5f, 6}};
    const auto dry = newShot();
    const auto passes = stats.passes;
    auto& lake = put({0, -1.5f, 6}, {20, 2, 20}, 0x103840);
    lake.material.roughness = .05f, lake.cast = false, lake.components = {{"Water", {{"height", .3f}, {"length", 4}}}};
    const auto wet = newShot();
    CHECK(stats.passes > passes);
    const Air later{.seconds = 1.5};
    const auto moving = under(later);
    const auto covers = changed(dry, wet), waves = changed(wet, moving);
    print("water covers/moves", covers, waves);
    CHECK(covers > area / 4 && waves > 1000);
    // Rings show around their middle, and not on other water.
    auto ringed = [&](size_t object, Vec3 at) {
        auto rings = std::make_shared<Ripples>(object, at);
        rings->push(at, .5f, {0, -8, 0}, .4f);
        for (int i = 0; i < 20; i++)
            rings->step(1 / 60.f);
        return under({.seconds = 1.5, .ripples = {rings}});
    };
    const auto ring = ringed(2, {-3, 0, 6}), other = ringed(1, {-3, 0, 6});
    const auto shown = changedBoth(ring, moving, 6), beside = changedBoth(columns(ring, half, sizePx), columns(moving, half, sizePx), 6);
    print("rings on the water/in the other half", shown, beside);
    CHECK(shown > 150 && beside < shown / 5 && changedBoth(other, moving, 6) == 0);
    // A current moves the water, by a picture only where that one says it: here the left half stands still.
    auto& flow = lake.components[0];
    flow.file = file("way.png", paint([](int x, int) { return std::array{.503f, x < 32 ? .503f : 1, 1.f, 1.f}; }));
    const auto still = under(later);
    flow.values["flow"] = 3;
    const auto flows = under(later);
    flow.file.clear();
    const int left = changedBoth(columns(flows, 0, half), columns(moving, 0, half), 6), right = changedBoth(flows, moving, 6) - left, whole = changedBoth(under(later), moving, 6);
    print("water with a current: changed left/right by the picture", left, right, "all", whole);
    CHECK(changedBoth(still, moving, 6) == 0 && right > 500 && left < right / 5 && whole > right * 3 / 2);
    stage.objects.pop_back();
    auto& mark = put({-1, -2.5f, 5}, {2, 2, 1}, 0x20ff20);
    mark.transform.rotation.x = -pi / 2, mark.components = {{"Decal", {}}};
    const auto marked = newShot();
    const int green = count([](auto* a, auto* b) { return std::abs(a[0] - b[0]) + std::abs(a[1] - b[1]) > 12 && a[1] > a[0] + 20; }, marked, dry), others = changedBoth(marked, dry, 12) - green;
    print("decal green/other pixels", green, others);
    CHECK(green > 200 && green < area / 4 && others < green / 5);
    stage.objects.pop_back();
    auto& road = put({}, {1, 1, 1}, 0x202020);
    road.model.clear(), road.components = {{"Road", {{"width", 2}}}};
    for (float x : {-8.f, 0.f, 8.f}) {
        auto& point = put({x, -2.45f, 5}, {1, 1, 1}, 0xffffff);
        point.model.clear(), point.parent = 2;
    }
    const auto paved = changed(dry, newShot());
    print("road", paved);
    CHECK(paved > 500 && paved < area / 2);
    stage.objects.resize(2);
    CHECK(changed(dry, newShot()) == 0);
    post.focus = 2, post.blur = 1;
    const auto soft = changed(dry, shot());
    post.focus = 0;
    stage.sunlight = 3, stage.sun = unit(Vec3{.2f, .5f, 1});
    const auto clear = newShot();
    post.shafts = 4, post.fog = .02f;
    const auto rays = changed(clear, shot());
    post.shafts = post.fog = 0;
    auto mean = [&](float adapt) {
        post.adapt = 0, newShot(); // The eye begins anew, so that the test does not wait.
        post.adapt = adapt;
        return count([](auto* c) { return c[1]; }, shot()) / double(area);
    };
    const double day = mean(1);
    stage.sunlight = .05f, stage.lights.clear(), stage.zenith = stage.horizon = 0x040608;
    const double adapted = mean(1), night = mean(0);
    // A small bright lamp does not make the room dark.
    stage.objects.clear(), stage.zenith = stage.horizon = stage.ground = 0x000000, look = {.eye = {0, 0, -6}};
    put({0, 0, 6}, {60, 60, 1}, 0x000000u).material.emissive = {.1f, .1f, .1f};
    auto& lamp = put({1.5f, 1.5f, 0}, {.9f, .9f, .9f}, 0x000000u);
    lamp.material.emissive = {900, 900, 900}, lamp.visible = false;
    auto room = [&] { post.adapt = 0, newShot(), post.adapt = 1; return pixel(shot(), -.6f, 1); };
    const int unlit = room();
    stage.objects[1].visible = true;
    const int withLamp = room();
    print("a room with the eye adapted, without/with a small bright lamp", unlit, withLamp);
    CHECK(unlit > 60 && std::abs(unlit - withLamp) < 6);
    print("blurred", soft, "shafts", rays, "brightness by day/adapted at night/not adapted", day, adapted, night);
    CHECK(soft > 300 && rays > 500 && adapted > night * 1.3 && adapted < day);
}
// A lamp in a 2D level: dark behind what stops it, and not beside that.
void Tests::flatLamp() {
    begin(0, 0), stage = flatLevel(Plane::Side);
    look = {.eye = {0, 0, -200}, .farPlane = 400, .ortho = 10, .light = .05f};
    auto show = [&](bool stopped) {
        Sprites wall{.layer = 0};
        wall.all.push_back({.at = {}, .right = {10, 0, 0}, .up = {0, 10, 0}, .rect = {0, 0, 1, 1}});
        light.sprites({wall});
        Light lamp{.position = {}, .color = 0xffffff, .intensity = 40};
        if (stopped)
            lamp.stops.assign(256, 1e9f), std::fill(lamp.stops.begin() + 112, lamp.stops.begin() + 144, 1.f); // To the right.
        light.lamps({lamp});
        return newShot();
    };
    const auto open = show(false), stopped = show(true);
    const int right = pixel(stopped, .8f), left = pixel(stopped, -.8f), close = pixel(stopped, .1f);
    print("2D lamp right/left/near", pixel(open, .8f), "to", right, left, close);
    CHECK(right < pixel(open, .8f) * .7f && std::abs(left - pixel(open, -.8f)) < 2 && std::abs(close - pixel(open, .1f)) < 2);
    light.sprites({}), light.lamps({});
}
// Rain falls in the open and not under a roof. At night the sky has stars.
void Tests::weather() {
    beginDark(), stage.zenith = stage.horizon = 0x8090a0;
    put({}, {60, .2f, 60}, 0xffffff), put({}, {60, .2f, 60}, 0xffffff);
    look = {.eye = {0, 1.7f, 0}, .target = {0, 1.8f, 5}, .fov = 70};
    auto change = [&](float roof, const Air& air) {
        stage.objects[1].transform.position.y = roof;
        return changed(under({}), under(air));
    };
    const Air rain{.rain = 1, .seconds = 3}, snow{.snow = 1, .seconds = 3};
    const auto open = change(-9, rain), covered = change(6, rain), flakes = change(-9, snow), dryFlakes = change(6, snow);
    look.target = {0, 5, 5};
    const auto stars = change(-9, {.hour = 0});
    print("rain/under a roof/snow/under a roof/stars", open, covered, flakes, dryFlakes, stars);
    CHECK(open > 50 && covered == 0 && flakes > 20 && dryFlakes == 0 && stars > 5);
    // The ground gets wet in the open and stays the same under a roof.
    look.target = {0, -1, 3}; // Only what the map from above has.
    stage.objects[0].material.roughness = .8f;
    const auto soaked = change(-9, {.wet = 1}), damp = change(-9, {.wet = .3f}), indoors = change(6, {.wet = 1});
    print("wet/damp/under a roof", soaked, damp, indoors);
    CHECK(soaked > 5000 && damp > 500 && indoors == 0);
    stage.objects[0].material.color = 0x303030;
    const auto patches = change(-9, {.white = .4f}), blanket = change(-9, {.white = 1}), bare = change(6, {.white = 1});
    print("snow lies .4/1/under a roof", patches, blanket, bare);
    CHECK(patches > 500 && blanket > patches * 1.2f && bare == 0);
    // Marks in the snow show on the ground, and not on snow that is higher.
    auto tracks = std::make_shared<Tracks>();
    tracks->press({-1, .1f, 1.5f}, {1, .1f, 1.5f}, .3f);
    stage.objects[1].transform.position.y = -9;
    auto trodden = [&] { return changed(under({.white = 1}), under({.white = 1, .tracks = tracks})); };
    const auto marks = trodden();
    tracks->press({0, 3, 0}, {0, 3, 0}, 20);
    const auto above = trodden();
    print("marks in the snow/of another height", marks, above);
    CHECK(marks > 500 && marks < area / 2 && above == 0);
    // Marks in a soft layer of terrain show without snow. A layer that is not soft has none.
    Terrain field(32, 64);
    field.layers[0].color = 0xffffff;
    auto pressed = [&](bool soft, const Air& air) {
        field.layers[0].soft = soft, stage.objects[1] = ground(field), stage.objects[0].transform.position.y = -9;
        light.prepare(stage, jobs);
        auto with = air;
        with.tracks = std::make_shared<Tracks>();
        const auto before = under(with);
        auto feet = std::make_shared<Tracks>();
        feet->press({-1, 0, 1.5f}, {1, 0, 1.5f}, .3f), with.tracks = feet;
        return changed(before, under(with));
    };
    const auto mud = pressed(true, {}), puddles = pressed(true, {.wet = 1}), hard = pressed(false, {});
    print("marks in mud/in the rain/on hard ground", mud, puddles, hard);
    CHECK(mud > 300 && mud < area / 2 && puddles > 300 && hard == 0);
    stage.objects[0].transform.position.y = 0, stage.objects[1] = stage.objects[0], stage.objects[1].transform.position.y = 6;
    light.prepare(stage, jobs);
    // Clouds: more of them cover more of the sky, the wind moves them, and nothing changes below the horizon.
    look.target = {0, 5, 5};
    const auto few = change(-9, {.clouds = .3f}), many = change(-9, {.clouds = .7f}), full = change(-9, {.clouds = 1});
    const auto moved = changed(under({.clouds = .5f}), under({.clouds = .5f, .seconds = 20}));
    look.target = {0, 1, 1}; // Only the ground and the roof.
    print("clouds .3/.7/1/moved", few, many, full, moved);
    CHECK(few > 20 && many > few * 1.3f && full >= many && moved > 100 && change(6, {.clouds = .3f}) == 0);
}
// The shadows of clouds: some of a wide ground with a few clouds, all of it with many, and the wind moves them.
void Tests::clouds() {
    beginDark(), stage.zenith = stage.horizon = 0x8090a0, stage.sunlight = 3, stage.shadows = false;
    put({}, {600, .2f, 600}, 0x303030).material.roughness = .8f;
    look = {.eye = {0, 120, 0}, .target = {0, 0, 1}, .fov = 70};
    const auto sunny = under({}), shaded = under({.clouds = .45f}), blown = under({.clouds = .45f, .blown = 36}), grey = under({.clouds = 1});
    const auto some = changed(sunny, shaded), all = changed(sunny, grey), drift = changed(shaded, blown);
    print("shadows of clouds .45/1/moved", some, all, drift);
    CHECK(some > 1000 && all > area * 9 / 10 && some < all * 9 / 10 && drift > 500);
    // Where the ground is dark, a cloud covers the sun in the sky.
    stage.sun = {.3f, .6f, .6f};
    for (int kind : {1, 2}) { // Flat, and with depth. The shadows of those leave out their smallest puffs.
        light.graphics({.clouds = kind});
        int darkSpots = 0, sunnySpots = 0, wrong = 0;
        for (int i = 0; i < 24; i++) {
            look = {.eye = {float(i % 6) * 70 - 175, 20, float(i / 6) * 70 - 105}};
            auto differs = [&](Vec3 way) {
                look.target = look.eye + way;
                return std::abs(pixel(under({}), 0) - pixel(under({.clouds = .25f}), 0));
            };
            stage.sunlight = kind > 1 ? 0.f : 3.f; // Before the sun, the thinnest veil of those with depth shines.
            const int sky = differs(stage.sun);
            stage.sunlight = 3;
            const int soil = differs({0, -1, .01f});
            darkSpots += soil > 30, sunnySpots += soil < 3;
            wrong += (soil > 30 && sky < 10) || (soil < 3 && sky > 15);
        }
        print("in the shadow of a cloud/in the sun/not as in the sky", darkSpots, sunnySpots, wrong);
        CHECK(darkSpots > 2 && sunnySpots > 2 && wrong < kind);
    }
    light.graphics({});
}
// Clouds with depth: bright edges at the sun, dark below, they move and hide the sun, and an empty sky stays as it was.
void Tests::deepClouds() {
    begin(3, .4f, false), stage.zenith = stage.horizon = 0x305080, stage.sun = {0, .5f, 1};
    auto toward = [&](Vec3 way, const Air& air) {
        look = {.eye = {0, 2, 0}, .target = Vec3{0, 2, 0} + way, .fov = 60};
        return under(air);
    };
    auto cloudy = [&](Vec3 way, float part) { // The mean brightness of what is cloud.
        const auto none = toward(way, {}), some = toward(way, {.clouds = part});
        double sum = 0;
        int n = 0;
        for (size_t i = 0; i < none.size(); i += 4)
            if (std::abs(some[i] - none[i]) > 25)
                sum += some[i], n++;
        return n ? sum / n : 0;
    };
    const Vec3 sunward{0, .5f, 1}, away{0, .5f, -1}, above{0, 1, .01f};
    const double front = cloudy(sunward, .4f), back = cloudy(away, .4f), thin = cloudy(above, .4f), thick = cloudy(above, 1);
    const auto now = toward(away, {.clouds = .5f}), later = toward(away, {.clouds = .5f, .seconds = 20});
    light.graphics({.sky = 2}); // The sun shows without a Day.
    const int seen = pixel(toward(sunward, {}), 0), hidden = pixel(toward(sunward, {.clouds = 1}), 0);
    light.graphics({});
    print("deep clouds toward the sun/away", front, back, "few/many from below", thin, thick, "moved", changed(now, later), "sun", seen, hidden);
    CHECK(front > back * 1.05 && thick < thin * .9 && changed(now, later) > 500 && hidden < seen - 20);
    CHECK(other(now, toward(away, {.clouds = .5f})) == 0);
    const auto clear = toward(away, {});
    light.graphics({.clouds = 1});
    CHECK(other(clear, toward(away, {})) == 0 && changed(now, toward(away, {.clouds = .5f})) > 500);
    light.graphics({.clouds = 0});
    CHECK(other(clear, toward(away, {.clouds = .5f})) == 0);
    light.graphics({});
}
// The sky in a mirror is the sky that one sees in that direction, only turned around. Also its clouds.
void Tests::cloudsInMirror() {
    begin(3, .4f, false), stage.zenith = stage.horizon = 0x305080, stage.sun = {0, .5f, 1};
    const Air air{.clouds = .6f};
    put({0, 2, 4}, {40, 40, .1f}, 0u).transform.rotation.y = pi;
    stage.objects.back().components = {{.type = "Monitor", .values = {{"kind", 1}, {"pixels", 2048}}}};
    look = {.eye = {0, 2, 0}, .target = {0, 4, 4}, .fov = 60};
    Physics physics(stage);
    Components parts(physics);
    light.prepare(stage, jobs), light.air(air), light.meshes(parts.meshes());
    uint16_t view = 10;
    const auto poses = stage.matrices();
    for (auto& s : parts.screens(look, 1))
        view = light.monitor(s.image, stage, poses, s.camera, s.width, s.height, post, view);
    light.render(stage, poses, look, sizePx, sizePx, post, view, target.buffer.idx);
    const auto mirrored = target.read();
    light.meshes({}), stage.objects.clear();
    look = {.eye = {0, 2, 7.9f}, .target = {0, 4, 3.9f}, .fov = 60}; // From behind the mirror, whose front is at 3.95.
    const auto direct = under(air), clear = under({});
    int clouds = 0, off = 0;
    for (int y = 0; y < sizePx; y++)
        for (int x = 0; x < sizePx; x++) {
            const size_t here = size_t(y * sizePx + x) * 4, there = size_t(y * sizePx + sizePx - 1 - x) * 4;
            if (std::abs(direct[there] - clear[there]) > 25)
                clouds++, off += std::abs(direct[there] - mirrored[here]) > 25;
        }
    print("clouds in a mirror: pixels/different", clouds, off);
    CHECK(clouds > 2000 && off < clouds / 20);
}
void Tests::particles() {
    beginDark(), stage.zenith = stage.horizon = 0x8090a0;
    put({}, {60, .2f, 60}, 0xffffff);
    // Black smoke and a light: far away, the fog takes them as it takes everything.
    look = {.eye = {0, 1.7f, 0}, .target = {0, 2.7f, 5}, .fov = 70};
    auto effect = [&](const Particles& p) { return std::abs(pixel(showing({p}), 0) - pixel(newShot(), 0)); };
    auto smoke = [&](float glow, float away, float fog) {
        post.fog = fog;
        Particles p{.glow = glow};
        p.all.push_back({.position = {0, 1.7f + away * .2f, away}, .velocity = {}, .color = glow > 0 ? 0xffffffu : 0u, .opacity = 1, .size = away / 2, .angle = 0});
        return effect(p);
    };
    for (float glow : {0.f, 1.f}) {
        const int far0 = smoke(glow, 60, 0), near1 = smoke(glow, 2, .08f), far1 = smoke(glow, 60, .08f);
        print("particle", glow, "far without fog/near/far in fog", far0, near1, far1);
        CHECK(far0 > 30 && near1 > far0 * .7f && far1 < far0 * .3f);
    }
    post.fog = 0;
    // Smoke that touches the ground has a soft edge there. A cord stays sharp.
    look.target = {0, .1f, 3};
    auto touching = [&](bool cord, float before) {
        Particles p{.glow = 1, .cord = cord};
        p.all.push_back({.position = look.target - unit(look.target - look.eye) * before, .velocity = {}, .color = 0xffffffu, .opacity = 1, .size = 3, .angle = 0});
        return effect(p);
    };
    const int hard = touching(false, .2f);
    post.ssao = true;
    const int soft = touching(false, .2f), clearOf = touching(false, 1.2f), sharp = touching(true, .2f);
    post.ssao = false;
    print("at the ground: hard/soft/before it/a cord", hard, soft, clearOf, sharp);
    CHECK(hard > 80 && soft < hard * .85f && soft > 0 && clearOf > hard * .8f && sharp > hard * .8f);
    // Emitters with another glow go together in one draw: black smoke still covers, and light still adds.
    look.eye = {0, 9, 0}, look.target = {0, 9, 5};
    const auto clear = newShot();
    const auto draws = stats.draws;
    Particles shine{.glow = 1}, soot;
    for (int i = 0; i < 5; i++) {
        shine.all.push_back({{-1, 9, 5 + i * .2f}, {}, 0xffffffu, .3f, 1, 0});
        soot.all.push_back({{1, 9, 5.1f + i * .2f}, {}, 0u, .5f, 1, 0});
    }
    const auto with = showing({shine, soot});
    const auto more = stats.draws - draws;
    const float wide = 5 * std::tan(look.fov * pi / 360), x = 1.1f / wide; // Half of the view at 5 m, and where they are in it.
    print("light and smoke in", more, "draws:", pixel(clear, -x), "to", pixel(with, -x), pixel(clear, x), "to", pixel(with, x));
    CHECK(more == 1 && pixel(with, -x) > pixel(clear, -x) + 20 && pixel(with, x) < pixel(clear, x) / 2);
    // Pictures beside and below each other: an older puff is thinner, along each row and from row to row.
    std::vector<int> thin;
    for (int cell : {0, 3, 7, 15}) {
        Particles puff{.texture = "@puffs", .columns = 4, .rows = 4, .glow = 1};
        puff.all.push_back({{0, 9, 5}, {}, 0xffffffu, 1, 4, 0, float(cell)});
        const auto p = showing({puff});
        thin.push_back(int(changed(clear, p)));
    }
    print("puffs of four ages cover", thin[0], thin[1], thin[2], thin[3]);
    CHECK(thin[0] > thin[1] && thin[1] > thin[2] && thin[2] > thin[3] && thin[3] > 50);
    // A trail of two pieces around a corner has no gap and no seam where they meet, and fades to its end.
    Particles trail{.glow = 1};
    const Particles::Piece::End a{{-1, 9, 5}, {1, 0, 0}, 1, .8f}, b{{0, 9, 5}, {1, -1, 0}, .5f, .8f}, c{{0, 8, 5}, {0, -1, 0}, 0, .8f};
    trail.trails = {{a, b, 0xffffffu}, {b, c, 0xffffffu}};
    const auto lit = showing({trail});
    auto added = [&](float right, float up) {
        const float u = .5f + right / wide / 2, v = .5f - up / wide / 2;
        return at(lit, u, v) - at(clear, u, v);
    };
    const int start = added(-.9f, 0), near1 = added(-.1f, 0), corner = added(0, 0), after = added(0, -.1f), end = added(0, -.95f), beside = added(-.7f, -.7f);
    print("trail: start/before/at/after the corner/end/beside", start, near1, corner, after, end, beside);
    CHECK(start > near1 && corner > 20 && std::abs(near1 - corner) < 25 && std::abs(after - corner) < 25 && end < corner / 2 && beside == 0);
}
// HDR frame graph: bloom, exposure and FXAA each change the image. The sky keeps the clear color.
void Tests::frameGraph() {
    beginBeacon();
    post.threshold = .5f, post.bloom = .6f, post.antialias = true;
    const auto bloomed = newShot();
    CHECK(stats.objects == 3 && stats.passes == 12 && stats.views == 14 && stats.targets >= 5);
    post.bloom = 0;
    const auto noBloom = shot();
    CHECK(stats.passes == 5 && stats.views == 7 && stats.targets == 3);
    post.exposure = 2;
    const auto brighter = shot();
    post.exposure = 1, post.antialias = false;
    const auto aliased = shot();
    CHECK(stats.passes == 4);
    print("changed pixels bloom/exposure/fxaa", changed(bloomed, noBloom), changed(noBloom, brighter), changed(noBloom, aliased));
    CHECK(changed(bloomed, noBloom) > 200 && changed(noBloom, brighter) > 1000 && changed(noBloom, aliased) > 20);
    // SSAO only darkens: it adds two passes, and no pixel gets brighter.
    post.ssao = true;
    const auto withAo = shot();
    auto brighterBy = [](auto* a, auto* b) { return a[0] + a[1] + a[2] - b[0] - b[1] - b[2] > 6; };
    const int darker = count(brighterBy, aliased, withAo), lighter = count(brighterBy, withAo, aliased);
    print("SSAO darker/brighter pixels", darker, lighter);
    CHECK(stats.passes == 6 && stats.views == 8 && stats.objects == 3 && darker > 200 && lighter < 20);
    // Editor viewport: the final image lands at an offset. The left half keeps the black clear.
    bgfx::setViewFrameBuffer(9, target.buffer);
    bgfx::setViewRect(9, 0, 0, sizePx, sizePx);
    bgfx::setViewClear(9, BGFX_CLEAR_COLOR, 0x000000ff);
    bgfx::touch(9);
    light.render(stage, stage.matrices(), look, half, sizePx, post, 10, target.buffer.idx, half, 0);
    const auto offset = target.read();
    auto lit = [&](int from) { return count([](auto* c) { return c[0] + c[1] + c[2] > 0; }, columns(offset, from, from + half)); };
    print("offset viewport lit pixels left/right", lit(0), lit(half));
    CHECK(lit(0) == 0 && lit(half) > area / 2 * 9 / 10);
    // Debug views: each differs from the shaded frame and from the others, and leaves the next frame alone.
    using V = Lighting::View;
    std::vector<Picture> seen{withAo};
    for (int v = 1; v < int(V::Count); v++) {
        light.show(V(v));
        seen.push_back(shot());
        CHECK(stats.objects == 3);
    }
    light.show(V::Shaded);
    for (size_t a = 0; a < seen.size(); a++)
        for (size_t b = 0; b < a; b++) {
            auto n = changed(seen[a], seen[b]);
            if (n < 200)
                print("views", b, "and", a, "differ in", n, "pixels");
            CHECK(n >= 200);
        }
    CHECK(changed(withAo, shot()) == 0);
    post = {}; // Studio's settings: SSAO, bloom and FXAA together.
    shot();
    CHECK(stats.passes == 14 && stats.objects == 3);
    // The top-left corner shows the environment's blue sky. OpenGL reads rows bottom-up.
    auto sky = &aliased[bgfx::getCaps()->originBottomLeft ? aliased.size() - sizePx * 4 : 0];
    CHECK(sky[2] > sky[0] + 20);
    // Image-based lighting: the ambient scale and the environment image each change the lit objects.
    post = {.bloom = 0, .threshold = .5f, .antialias = false, .ssao = false};
    stage.ambient = 0;
    const auto noAmbient = newShot();
    stage.ambient = .4f, stage.environment = asset("grid.ppm");
    const auto grid = newShot();
    print("changed pixels ambient/environment", changed(aliased, noAmbient), changed(aliased, grid));
    CHECK(changed(aliased, noAmbient) > 500 && changed(aliased, grid) > 2000 && light.failures().empty());
}
// Frustum culling: a box behind the camera is skipped in the color pass.
void Tests::culling() {
    beginBeacon();
    put({0, 0, -60}, {1, 1, 1}, 0xffffff);
    light.prepare(stage, jobs), drawn();
    CHECK(stats.queued == 4 && stats.objects == 3 && stats.culled == 1 && stats.draws == 3);
    // A turned box in a stretched group is skewed. Only its tip is in view.
    stage = {}, look = {.eye = {0, 0, -10}, .fov = 10};
    put({26, 0, 0}, {40, 1, 1}, 0xffffff).model.clear();
    auto& box = put({}, {1, 1, 1}, 0xffffff);
    box.parent = 0, box.transform.rotation = {0, 0, .7853982f};
    light.prepare(stage, jobs), drawn();
    CHECK(stats.objects == 1 && !stats.culled);
}
// A wall hides what is behind it: fewer objects, and not one other pixel.
void Tests::wall() {
    stage = {}, look = {.eye = {0, 1, -9}};
    put({}, {8, 5, .4f}, 0xffffff).transform.rotation = {0, .3f, 0};
    for (int i = 0; i < 180; i++)
        put({float(i % 12) * 1.2f - 6.6f, float(i / 12) * .4f - 2, 3 + float(i % 5)}, {1, 1, 1}, 0xffffff).model = i % 2 ? "@box" : "@fine";
    light.setMesh("@fine", fineBall());
    light.prepare(stage, jobs);
    light.occlusion(false);
    const auto reference = drawn();
    const auto all = stats;
    light.occlusion(true);
    const auto picture = drawn();
    print("objects behind a wall/all", stats.hidden, all.objects);
    CHECK(picture == reference && !all.hidden && stats.hidden > 10 && stats.objects + stats.hidden == all.objects);
    // The same wall with 19,200 triangles. Its middle hides them, and most of their shadows would fall behind it too.
    std::vector<LitVertex> fine, whole = readModel("@box");
    for (size_t i = 0; i < whole.size(); i += 3)
        for (int y = 0; y < 40; y++)
            for (int x = 0; x < 2 * y + 1; x++) {
                auto at = [&](int row, int along) { // A point of the triangle that is cut into 40 rows.
                    LitVertex v = whole[i];
                    v.pos = whole[i].pos + (whole[i + 1].pos - whole[i].pos) * (float(row - along) / 40) + (whole[i + 2].pos - whole[i].pos) * (float(along) / 40);
                    return v;
                };
                const int a = x / 2;
                if (x % 2)
                    fine.insert(fine.end(), {at(y, a), at(y + 1, a + 1), at(y, a + 1)});
                else
                    fine.insert(fine.end(), {at(y, a), at(y + 1, a), at(y + 1, a + 1)});
            }
    light.setMesh("@wall", fine, true);
    stage.objects[0].model = "@wall", stage.sun = unit(Vec3{.2f, 1, -.1f});
    put({0, -2.6f, 0}, {40, .1f, 40}, 0xffffff);
    light.occlusion(false);
    const auto bare = drawn();
    const auto shadows = stats.shadows;
    light.occlusion(true);
    const auto hiding = drawn();
    print("behind a wall of", fine.size() / 3, "triangles", stats.hidden, "shadows less", stats.shadows, "pixels that changed", changed(bare, hiding));
    CHECK(hiding == bare && !shadows && stats.hidden > 10 && stats.shadows > 10);

    // Enough medium meshes for several query ranges. Some peek around the moving edge.
    stage = {}, stage.lights.clear(), stage.shadows = false;
    look = {.eye = {0, 1, -9}, .target = {0, 0, 3}, .farPlane = 90};
    put({}, {15, 9, .4f}, 0xffffff).transform.rotation.y = .23f;
    for (int i = 0; i < 2880; i++)
        put({float(i % 30) * .78f - 11.31f, float((i / 30) % 24) * .56f - 5.8f, 5 + float(i % 7) + float(i / 720) * 4},
            {.74f, .74f, .74f}, 0xe68943).model = "@sphere";
    light.detail(0);
    light.prepare(stage, jobs);
    for (float x : {0.f, 3.5f, -3.5f}) {
        look.eye.x = x;
        light.occlusion(false);
        const auto visible = drawn();
        light.occlusion(true);
        const auto culled = drawn();
        CHECK(culled == visible && stats.hidden > 2048);
    }
    light.detail(1);
}
// Hills hide objects, plants, characters and their own far parts, and not one other pixel changes. Also with the eye close to
// the ground, under it, or next to the field.
void Tests::hills() {
    stage = {};
    auto field = std::make_shared<Terrain>(128, 200.f);
    field->hills(5, 45, 60);
    field->kinds = {{1, 3}};
    field->plant(0, 0, 0, 90, 2, 7);
    auto& ground = put({3, 2, -4}, {1, 1.2f, 1}, 0xffffff);
    ground.model = "@terrain", ground.terrain = field, ground.transform.rotation = {0, .4f, .03f};
    for (int i = -1; i < 200; i++) { // The first one is only for the plants.
        const float x = float(i % 20) * 9 - 86, z = float(i / 20) * 18 - 81;
        auto& ball = put({x, field->height(x, z) * 1.2f + 3, z}, {1, 1, 1}, 0xffffff);
        ball.model = "@fine", ball.visible = i >= 0;
    }
    stage.objects[1].transform.position = {};
    light.setMesh("@fine", fineBall());
    light.prepare(stage, jobs);
    light.updateMesh("@moving", fineBall());
    for (size_t i = 2; i < stage.objects.size(); i += 8)
        stage.objects[i].model = "@moving";
    const auto place = stage.matrices()[0];
    uint32_t most = 0, beside = 0, shadows = 0;
    for (int n = 0; n < 40; n++) {
        stage.shadows = n % 2;
        const float a = n * 2.4f, r = n >= 24 ? 125.f + float(n % 5) * 12 : n % 6 == 5 ? 130.f : float(n * 4), x = std::cos(a) * r, z = std::sin(a) * r;
        auto on = bx::mul(bx::Vec3{x, field->height(x, z) + (n % 6 == 4 ? -1.f : n % 2 ? .5f : 6.f), z}, place.m);
        look = {.eye = {on.x, on.y, on.z}}, look.target = look.eye + Vec3{std::cos(a * 3), n % 3 * -.1f, std::sin(a * 3)};
        if (n >= 24) // From beside the field, over its edge, at the hills.
            look.eye.y += float(n % 4) * 14, look.target = {0, 10, 0};
        light.occlusion(false);
        const auto all = drawn();
        CHECK(!stats.hidden);
        light.occlusion(true);
        CHECK(drawn() == all);
        (n < 24 ? most : beside) = std::max(n < 24 ? most : beside, stats.hidden), shadows = std::max(shadows, stats.shadows);
    }
    print("behind hills", most, "from beside the field", beside, "shadows less", shadows);
    CHECK(most > 30 && beside > 30 && shadows > 0);
}
// A character that the GPU bends looks like one that the CPU bends, also its shadow.
void Tests::character() {
    const auto file = asset("walker.glb");
    stage = {}, stage.sun = {.5f, .7f, -.6f}, look = {.eye = {2.2f, 1.6f, -2.6f}, .target = {0, .9f, 0}};
    put({0, -.5f, 0}, {12, 1, 12}, 0xffffff);
    appendObjects(stage, importGltf(file));
    light.prepare(stage, jobs);
    auto rig = Rig::load(file);
    auto nodes = rig->solve({{{"walk", 1, 0, true, .3f, 1}}});
    light.detail(0);
    const auto rest = drawn();
    std::vector<std::pair<std::string, std::string>> parts; // Model and key.
    for (auto& o : stage.objects)
        if (isRigModel(o.model))
            parts.push_back({o.model, "@pose " + o.model}), o.model = parts.back().second;
    CHECK(parts.size() == 2);
    std::vector<LitVertex> moved;
    std::vector<Lighting::MeshInfo> boxes;
    for (auto& [model, key] : parts)
        deform(RigSkin::load(model), nodes, moved), light.updateMesh(key, moved), boxes.push_back(*light.mesh(key));
    const auto bent = drawn();
    for (size_t i = 0; i < parts.size(); i++) {
        auto& [model, key] = parts[i];
        auto skin = RigSkin::load(model);
        light.setSkin(model, skin);
        light.poseMesh(key, model, skinBones(skin, nodes));
        auto box = *light.mesh(key);
        for (auto axis : {&Vec3::x, &Vec3::y, &Vec3::z}) // It may be larger, never smaller.
            CHECK(box.center.*axis + box.extent.*axis > boxes[i].center.*axis + boxes[i].extent.*axis - 1e-4f && box.center.*axis - box.extent.*axis < boxes[i].center.*axis - boxes[i].extent.*axis + 1e-4f);
        CHECK(box.triangles == boxes[i].triangles && length(box.extent) < 2 * length(boxes[i].extent));
    }
    const auto posed = drawn();
    stage.shadows = false;
    const auto bare = drawn();
    print("character in rest/CPU to GPU/shadow", changed(rest, bent), changed(bent, posed), changed(posed, bare));
    CHECK(changed(rest, bent) > 100 && changed(bent, posed) <= 3 && changed(posed, bare) > 50);
    look.eye = look.eye * 6.f; // Far away: fewer triangles, nearly the same picture.
    light.detail(1);
    for (int i = 0; i < 2000 && stats.triangles > 400; i++) { // A job makes them.
        for (auto& [model, key] : parts)
            light.poseMesh(key, model, skinBones(RigSkin::load(model), nodes));
        drawn();
        Sleep(1);
    }
    const auto away = drawn();
    const auto fewer = stats.triangles;
    light.detail(0);
    const auto whole = drawn();
    light.detail(1);
    print("far character changed/triangles/of", changed(away, whole), fewer, stats.triangles);
    CHECK(fewer * 2 < stats.triangles && changed(away, whole) < 8);
    begin(0, 0), light.prepare(stage, jobs);
    CHECK(!light.hasSkin(parts[0].first));
    releaseImports();
}
// The shapes of a face look the same from the graphics card, cost it less time, and are gone when their amount is 0.
void Tests::faces() {
    const auto file = asset("face.glb");
    stage = {}, stage.sun = {.3f, .5f, -.8f}, look = {.target = {}};
    appendObjects(stage, importGltf(file));
    light.prepare(stage, jobs);
    auto rig = Rig::load(file);
    const auto nodes = rig->solve();
    light.detail(0);
    std::vector<std::pair<std::string, std::string>> parts; // Model and key.
    Vec3 low{9, 9, 9}, high = low * -1.f;
    std::vector<LitVertex> moved;
    for (auto& o : stage.objects)
        if (isRigModel(o.model)) {
            parts.push_back({o.model, "@face " + o.model}), o.model = parts.back().second;
            deform(RigSkin::load(parts.back().first), nodes, moved), light.updateMesh(o.model, moved);
            for (auto& v : moved)
                low = {std::min(low.x, v.pos.x), std::min(low.y, v.pos.y), std::min(low.z, v.pos.z)}, high = {std::max(high.x, v.pos.x), std::max(high.y, v.pos.y), std::max(high.z, v.pos.z)};
        }
    CHECK(parts.size() == 3);
    look.target = (low + high) * .5f, look.eye = look.target + Vec3{.2f, .1f, -1} * (1.1f * length(high - low));
    const auto rest = drawn();
    const std::vector<float> none{0, 0, 0}, talks{.7f, 1, .5f};
    std::vector<Lighting::MeshInfo> boxes;
    for (auto& [model, key] : parts)
        deform(RigSkin::load(model), nodes, moved, talks), light.updateMesh(key, moved), boxes.push_back(*light.mesh(key));
    const auto bent = drawn();
    for (auto& [model, key] : parts)
        light.setSkin(model, RigSkin::load(model)), light.poseMesh(key, model, skinBones(RigSkin::load(model), nodes), talks);
    for (size_t i = 0; i < parts.size(); i++)
        for (auto axis : {&Vec3::x, &Vec3::y, &Vec3::z}) {
            auto now = *light.mesh(parts[i].second);
            CHECK(now.center.*axis + now.extent.*axis > boxes[i].center.*axis + boxes[i].extent.*axis - 1e-4f && now.center.*axis - now.extent.*axis < boxes[i].center.*axis - boxes[i].extent.*axis + 1e-4f);
        }
    const auto posed = drawn();
    // The same work on both sides, 200 times.
    std::vector<std::pair<RigSkin, std::vector<Matrix>>> skins;
    for (auto& [model, key] : parts)
        skins.push_back({RigSkin::load(model), {}}), skins.back().second = skinBones(skins.back().first, nodes);
    auto time = [](auto work) {
        const auto from = std::chrono::steady_clock::now();
        for (int i = 0; i < 200; i++)
            work();
        return std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - from).count() / 200;
    };
    const double card = time([&] { for (size_t i = 0; i < parts.size(); i++) light.poseMesh(parts[i].second, parts[i].first, skins[i].second, talks); });
    const double cpu = time([&] { for (auto& s : skins) deform(s.first, nodes, moved, talks); });
    for (size_t i = 0; i < parts.size(); i++)
        light.poseMesh(parts[i].second, parts[i].first, skins[i].second, none);
    const auto calm = drawn();
    print("face in rest/CPU to GPU/calm again", changed(rest, bent), changed(bent, posed), changed(rest, calm), "microseconds CPU/GPU", cpu, card);
    CHECK(changed(rest, bent) > 100 && changed(bent, posed) <= 3 && changed(rest, calm) <= 3 && card < cpu);
    light.detail(1);
    begin(0, 0), light.prepare(stage, jobs);
    releaseImports();
}
// The roof shades all of the ground up to 14 m. There the light comes back over some rows, not in one.
void Tests::shadowEnd() {
    begin(3.4f, .1f), stage.lights = {Light{}}, stage.sun = {0, 1, 0}, stage.shadowDistance = 14;
    put({0, -.5f, 0}, {200, 1, 200}, 0xffffffu), put({0, 20, 0}, {200, 1, 200}, 0xffffffu);
    look = {.eye = {0, 10, 0}, .target = {0, 0, 10}};
    const auto rows = newShot();
    int jump = 0, least = 255, most = 0;
    for (int y = 0; y < sizePx; y++) {
        const int now = rows[size_t(y * sizePx + sizePx / 2) * 4], before = rows[size_t(std::max(0, y - 1) * sizePx + sizePx / 2) * 4];
        jump = std::max(jump, std::abs(now - before)), least = std::min(least, now), most = std::max(most, now);
    }
    print("end of the shadows dark/light/largest step", least, most, jump);
    CHECK(most - least > 60 && jump < (most - least) / 2);
}
// How sharp the shadows of the sun are: the pixels between dark and light at a long edge, with a camera that sees little and one that sees much.
void Tests::shadowEdges() {
    light.graphics({.shadows = 1}), begin(3.4f, .1f), stage.lights = {Light{}}, stage.sun = {0, 1, 0}, stage.shadowDistance = 2000;
    put({0, 0, 0}, {900, 1, 900}, 0xffffffu), put({-100, 40, 0}, {200, 1, 900}, 0xffffffu);
    std::vector<int> soft;
    for (float fov : {30.f, 60.f}) {
        look = {.eye = {0, 4, -4}, .target = {0, .5f, 4}, .fov = fov, .farPlane = 2000};
        const auto p = newShot();
        int& all = soft.emplace_back();
        for (int y = 0; y < sizePx; y++)
            for (int x = 0; x < sizePx; x++) {
                auto red = [&](int at) { return p[size_t(y * sizePx + at) * 4]; };
                all += red(sizePx - 4) > red(4) + 60 && red(x) > red(4) + 8 && red(x) < red(sizePx - 4) - 8;
            }
    }
    light.graphics({});
    print("pixels at the edge of a shadow, with 30 and with 60 degrees", soft[0], soft[1]);
    CHECK(soft[0] > 0 && soft[0] < 1290); // 1222 now. Without the smallest ball around each part of the view, about 1340.
}
// With a low sun, the top of a tower throws its shadow far. It arrives there, and what is near keeps its light.
void Tests::towerShadow() {
    begin(3.4f, .2f), stage.lights = {Light{}}, stage.sun = unit(Vec3{0, .5f, 1}), stage.shadowDistance = 30;
    put({0, -.5f, 0}, {400, 1, 400}, 0xffffffu);
    look = {.eye = {0, 3, -4}, .target = {0, 0, 0}};
    const auto open = newShot();
    put({0, 60, 100}, {40, 120, 4}, 0xffffffu); // Its shadow goes to 140 m on this side of it.
    const auto shaded = newShot();
    const int dark = changed(open, shaded, 30);
    print("pixels in the shadow of a far tower", dark);
    CHECK(dark > area / 2);
    stage.objects.pop_back();
    put({0, 300, 0}, {2, 1, 2}, 0xffffffu), put({0, .5f, 0}, {.5f, 1, .5f}, 0xffffffu); // The first one is far up, beside the picture.
    const auto deep = newShot();
    stage.objects[1].visible = false;
    print("pixels that change when the maps reach 300 m up", changed(deep, newShot(), 8));
    CHECK(changed(deep, shot(), 8) < 40);
}
// A dark corner that ends before a far red wall: the dark stays on the near things.
void Tests::corners() {
    begin(0, 1), look = {.eye = {}, .target = {0, 0, 1}};
    put({0, 0, 40}, {200, 200, 1}, 0xff0000u), put({-2, -1.5f, 5}, {4, 1, 4}, 0x0000ffu), put({-2, 0, 5.5f}, {4, 2, 1}, 0x0000ffu);
    const auto open = newShot();
    post.ssao = true, post.aoStrength = 2;
    const auto dark = shot();
    const int corner = count([](auto* a, auto* b) { return a[0] <= a[2] && a[2] - b[2] > 6; }, open, dark);
    const int behind = count([](auto* a, auto* b) { return a[0] > a[2] && a[0] - b[0] > 6; }, open, dark);
    print("darker by the corner/on the wall behind", corner, behind);
    CHECK(corner > 100 && behind < corner / 20);
}
// A mirror shows the same as a hole with everything on its other side. And two pictures in one frame.
void Tests::mirror() {
    begin(0, 0), look = {.eye = {.3f, .2f, 0}, .target = {.1f, 0, 4}, .fov = 50};
    put({-1.5f, .5f, -3}, {1, 1, 1}, 0u).material.emissive = {.5f, 0, 0};
    put({1.2f, -.6f, -4}, {.6f, 2, .6f}, 0u).material.emissive = {0, .5f, 0};
    put({0, 0, 4}, {4, 3, .1f}, 0u).transform.rotation.y = pi;
    stage.objects[2].components = {{.type = "Monitor", .values = {{"kind", 1}, {"pixels", 1024}}}};
    auto picture = [&](bool two) {
        Physics physics(stage);
        Components parts(physics);
        light.prepare(stage, jobs), light.meshes(parts.meshes());
        uint16_t view = 10;
        const auto poses = stage.matrices();
        for (auto& s : parts.screens(look, 1))
            view = light.monitor(s.image, stage, poses, s.camera, s.width, s.height, post, view);
        if (two) {
            view = uint16_t(view + light.render(stage, poses, look, half, sizePx, post, view, target.buffer.idx).views);
            light.choose(1), light.render(stage, poses, look, half, sizePx, post, view, target.buffer.idx, half, 0), light.choose(0);
        } else
            light.render(stage, poses, look, sizePx, sizePx, post, view, target.buffer.idx);
        auto p = target.read();
        light.meshes({});
        return p;
    };
    const auto mirror = picture(false), both = picture(true);
    stage.objects[2].components.clear(), stage.objects[2].transform.position = {0, 0, 30};
    for (size_t i : {0, 1}) // As if behind the mirror, whose front is at 3.947.
        stage.objects[i].transform.position.z = 2 * 3.947f - stage.objects[i].transform.position.z;
    const auto real = picture(false);
    const int lit = count([](auto* c) { return c[0] + c[1] > 60; }, real), off = changedBoth(real, mirror, 40), halves = changed(columns(both, 0, half), columns(both, half, sizePx), 10);
    print("mirror: lit/other pixels, and between two pictures", lit, off, halves);
    CHECK(lit > 300 && off < lit / 10 && halves == 0);
}
// Ground of cells in both looks: each kind has the color of its object, and a hole shows what is behind it, with its shadow.
void Tests::voxels() {
    for (float looks : {0.f, 1.f}) {
        begin(2, .5f), look = {.eye = {0, 11, 9}, .fov = 60};
        auto& ground = put({}, {24, 12, 24}, Color{0, 1, 0});
        ground.body = Body::Fixed, ground.components = {{"Voxels", {{"look", looks}, {"cell", .5f}, {"ground", .5f}, {"hills", 0}}}};
        auto& below = put({}, {1, 1, 1}, Color{1, 0, 0});
        below.parent = 0, below.components = {{"Voxels", {{"part", 1}}}};
        Physics physics(stage);
        Components parts(physics);
        light.prepare(stage, jobs);
        auto colors = [&] { // Red and green pixels.
            const auto p = shot();
            return std::pair{count([](auto* c) { return c[0] > c[1] + 20; }, p), count([](auto* c) { return c[1] > c[0] + 20; }, p)};
        };
        const auto still = colors();
        light.voxels(parts.voxels());
        const auto before = colors();
        parts.dig({0, 0, 0}, 3), light.voxels(parts.voxels());
        const auto after = colors();
        parts.fill({0, 0, 0}, 3.2f, 0), light.voxels(parts.voxels());
        const auto full = colors();
        print("voxels: red/green at first, dug and filled", before.first, before.second, after.first, after.second, full.first, full.second);
        CHECK(still == before && before.first == 0 && before.second > area / 3);
        CHECK(after.first > 300 && after.second + 300 < before.second && full.first == 0);
        light.voxels({});
    }
}
// A water, a wall with pictures, a leaf, lights, mist and clouds: something for each graphics setting.
void Tests::showroom() {
    stage = {}, look = {.eye = {0, 1.6f, -2}, .target = {0, .2f, 6}, .fov = 50}, post = {.bloom = .3f, .antialias = false, .shafts = 2};
    light.setImage("@test bumps", paint([](int x, int y) {
        const float a = std::sin(x * .785f) * .5f, b = std::cos(y * .785f) * .5f;
        return std::array{a * .5f + .5f, b * .5f + .5f, std::sqrt(1 - a * a - b * b) * .5f + .5f, .5f + 2 * a * b};
    }));
    light.setImage("@test smooth", paint([](int x, int y) { return std::array{1.f, (x / 4 + y / 4) % 2 ? .158f : 1, 1.f, 1.f}; }));
    auto add = [&](Vec3 at, Vec3 size, Color color) -> Object& {
        auto& o = put(at, size, color);
        o.material.metallic = 0;
        return o;
    };
    add({0, -2.5f, 6}, {40, 1, 40}, Color{.8f, .7f, .5f}).material.uneven = 1;
    auto& wall = add({-3, 1, 7}, {3, 6, 1}, Color{.6f, .6f, .6f}).material;
    wall.normal = "@test bumps", wall.surface = "@test smooth", wall.roughness = .5f, wall.uneven = .5f;
    add({2.5f, .5f, 6}, {1.5f, 4, .3f}, Color{.3f, .8f, .2f}).material.scatter = 1;
    add({0, .5f, 9}, {.5f, .5f, .5f}, 0u).material.emissive = {6, 4, 2};
    auto& above = add({1, 7.5f, 12}, {5, 2, 1}, 0u); // Above the view: only a real mirror shows it.
    above.material.emissive = {20, 0, 0}, above.cast = false;
    add({0, -.5f, 6}, {30, 1, 30}, Color{.1f, .4f, .5f}).components = {{"Water", {{"height", .05f}, {"length", 9}, {"speed", 1}, {"clear", 8}, {"foam", 0}}}};
    auto& mist = add({0, 2, 6}, {12, 5, 6}, 0xffffff);
    mist.model.clear(), mist.components = {{"Mist", {{"thick", .015f}, {"uneven", 1}}}};
    stage.sun = {.5f, .7f, -.4f}, stage.sunlight = 3;
    stage.lights = {{.position = {1, 1.5f, 4.5f}, .color = {1, .5f, .2f}, .intensity = 40, .range = 14, .shadows = true}};
    light.prepare(stage, jobs);
    light.air({.clouds = .4f, .seconds = 5});
}
// Each level of each graphics setting changes the picture, and the first levels change nothing.
void Tests::graphics() {
    showroom();
    size_t bytes = 0; // Of a picture in the list of memory: with all smaller ones.
    for (int side = 64; side; side /= 2)
        bytes += size_t(side) * side * 4;
    const auto all = light.memory();
    const auto it = std::ranges::find(all, "@test bumps", &MemoryUse::name);
    CHECK(it != all.end() && it->bytes == bytes && it->card && it->kind == "Picture");
    auto with = [&](const GraphicsSettings& levels) {
        light.graphics(levels);
        auto p = shot();
        CHECK(stats.views < 100);
        return p;
    };
    const auto usual = with({});
    CHECK(other(usual, with({})) == 0);
    for (auto [index, scale] : {std::pair{5,.9f}, {6,.83f}, {7,.6f}, {8,.4f}, {9,1.f/3}}) {
        auto image = with(GraphicsSettings{.size = index});
        CHECK(image.size() == usual.size() && std::abs(light.drawnSize() - scale) < .001f);
    }
    light.graphics({});
    int mirrors[4]{}, weak = 0;
    for (auto& o : graphicsOptions) {
        std::vector<Picture> seen;
        GraphicsSettings levels;
        for (int k = 0; k < 4; k++) {
            levels.*o.value = k;
            seen.push_back(with(levels));
            if (std::string(o.key) == "reflections") {
                stage.objects[4].visible = false; // What is above the view.
                mirrors[k] = changed(seen.back(), with(levels));
                stage.objects[4].visible = true;
            }
        }
        const int change[] = {other(seen[0], seen[1]), other(seen[1], seen[2]), other(seen[2], seen[3])};
        print(o.key, "changes", change[0], change[1], change[2]);
        weak += int(std::ranges::count_if(change, [](int n) { return n <= 15; })); // In 128 x 128, sharper shadows change only an edge. The same picture gives 0.
    }
    print("what is over the view, in the water", mirrors[0], mirrors[1], mirrors[2], mirrors[3]);
    CHECK(!weak);
    CHECK(!mirrors[0] && !mirrors[1] && mirrors[2] > 200 && mirrors[3] > 200);
    CHECK(other(usual, with({})) == 0);
    CHECK(throws<std::invalid_argument>([&] { light.graphics({.noise = 4}); }));
    light.graphics({}), light.air({});
}
// Each value of a material shows, and its usual value changes nothing.
void Tests::materials() {
    showroom();
    stage.lights[0].shadows = false;
    auto& m = stage.objects[1].material; // The wall.
    const auto before = m;
    const auto plain = shot();
    for (auto& v : materialValues) {
        if (v.value == &Material::cutout || std::string_view(v.key).starts_with("dial")) // It needs a picture with holes, or a surface, see cutOut and surfaces.
            continue;
        const bool rain = v.value == &Material::soak; // It shows only what is wet.
        auto air = Air{.clouds = .4f, .seconds = 5};
        if (rain)
            air.wet = 1;
        light.air(air);
        m.*v.value = v.usual();
        const auto without = shot();
        m.*v.value = v.key == std::string("depth") ? .3f : v.key == std::string("detail") ? 5.f : v.high > 1 ? std::min(v.high, 2.f) : v.high;
        const auto n = other(without, shot());
        print("material", v.key, "changes", n);
        CHECK(n > 200);
        m = before, air.wet = 0, light.air(air);
    }
    // Black and without shine: there is nothing that roughness could change, also not at the edges.
    m = {.color = 0u, .metallic = 0, .roughness = .2f, .specular = 0};
    const auto smooth = shot();
    m.roughness = .9f;
    CHECK(other(smooth, shot()) == 0);
    m = before;
    CHECK(other(plain, shot()) == 0);
    light.air({});
}
// Several threads look through a large level. The picture is the same as with only the objects in view.
void Tests::manyParts() {
    showroom();
    put({0, 2, 5}, {.6f, .6f, .6f}, 0xff0000).visible = false;
    const int hidden = int(stage.objects.size()) - 1;
    put({0, 0, 0}, {1, 1, 1}, 0xff0000).parent = hidden;
    for (Color c : {0xff0000u, 0x00ff00u, 0x0000ffu}) // In the same place: the last one shows.
        put({-1, 2.5f, 5}, {.5f, .5f, .5f}, c);
    const auto few = stage.objects;
    const auto plain = newShot();
    const auto once = stats;
    stage.objects.pop_back(), stage.objects.pop_back();
    CHECK(other(plain, newShot()) > 50); // The order counts.
    stage.objects.clear();
    std::vector<int> moved;
    for (auto o : few) {
        if (o.parent >= 0)
            o.parent = moved.at(size_t(o.parent));
        moved.push_back(int(stage.objects.size())), stage.objects.push_back(std::move(o));
        for (int k = 0; k < 1500; k++) // Behind the camera, and a part of them not there at all.
            put({float(k % 50) - 25, 1, -300 - float(k / 50)}, {.5f, .5f, .5f}, 0xffffff).cast = false, stage.objects.back().visible = k % 3 > 0;
    }
    for (int turn = 0; turn < 3; turn++) { // The next pictures use the memory of the first.
        const auto many = other(plain, newShot());
        print("objects", few.size(), "among", stage.objects.size(), "values that differ", many, "drawn", once.objects, stats.objects);
        CHECK(many == 0 && stats.objects == once.objects);
        CHECK(stats.queued == once.queued + few.size() * 1000 && stats.culled == once.culled + few.size() * 1000);
    }
    light.air({});
}
// A game draws the far shadows in every second picture, but in each one when the view or a thing there changes.
void Tests::farSun() {
    begin(3, .2f);
    stage.sun = {.4f, .5f, -.3f}, look = {.eye = {0, 12, -10}, .target = {0, 0, 50}, .farPlane = 300};
    put({0, -.5f, 0}, {400, 1, 400}, 0xffffff);
    for (int k = 0; k < 60; k++)
        put({float(k % 10) * 12 - 54, 2, float(k / 10) * 14 - 20}, {2, 4, 2}, 0xffffff);
    const size_t moving = stage.objects.size() - 5; // 50 m away.
    put({6, 5, -7}, {.5f, .5f, .5f}, 0xffffff);
    auto right = [&] { // As if each picture had its own.
        light.reuseFarSun(false);
        return newShot();
    };
    auto test = [&](const char* what, auto change, bool kept, int most) {
        light.reuseFarSun(false), newShot(), light.reuseFarSun(true);
        light.cut(), shot();
        const auto all = stats.draws;
        change();
        const auto second = newShot();
        const bool less = stats.draws < all;
        const auto third = newShot();
        const auto good = right();
        const int late = other(second, good);
        print("far shadows:", what, "draws", all, "kept", less, "values that differ", late, "and then", other(third, good));
        CHECK(less == kept && late <= most && other(third, good) == 0);
    };
    test("still", [] {}, true, 0);
    test("a thing moves", [&] { stage.objects[moving].transform.position.x += .1f; }, false, 0);
    test("a thing turns", [&] { stage.objects[moving].transform.rotation.y += .3f; }, false, 0);
    test("a thing hardly moves", [&] { stage.objects[moving].transform.position.x += .005f; }, true, 60);
    test("a thing near the camera moves", [&] { stage.objects.back().transform.position.x += .5f; }, true, 0);
    test("the view goes on", [&] { look.eye.z += .1f, look.target.z += .1f; }, true, 60);
    test("the view turns", [&] { look.target.x += 60; }, false, 0);
    look.target.x -= 60;
    test("the sun moves", [&] { stage.sun.x += .1f; }, false, 0);
    test("cut", [&] { light.cut(); }, false, 0);
    test("a new thing", [&] { put({10, 2, 60}, {2, 4, 2}, 0xffffff); }, false, 0);
    light.reuseFarSun(false);
}
// Surfaces that somebody made look the same as a material with the same values.
void Tests::surfaces() {
    const auto simple = (folder / "simple.surface").string(), full = (folder / "full.surface").string();
    SurfaceGraph g;
    g.add("surface", 0, 0);
    const auto color = g.add("color", 0, 0).id;
    g.find(color)->in[0].value = {.2f, .5f, .9f};
    g.boxes[0].in[SurfaceGraph::Color].box = color;
    g.save(simple);
    auto dial = [&](int k) {
        auto& b = g.add("dial", 0, 0);
        b.choice = k;
        return b.id;
    };
    auto math = [&](int op, int a, int b) {
        auto& m = g.add("math", 0, 0);
        m.choice = op, m.in[0].box = a, m.in[1].box = b;
        return m.id;
    };
    const auto rough = g.add("number", 0, 0).id, green = g.add("color", 0, 0).id;
    g.find(rough)->in[0].value = {.3f}, g.find(green)->in[0].value = {0, 1, .25f};
    const auto place = g.add("place", 0, 0).id, parts = g.add("split", 0, 0).id, half = g.add("step", 0, 0).id, up = g.add("join", 0, 0).id;
    g.find(place)->choice = 1, g.find(parts)->in[0].box = place;
    g.find(half)->in[0].value = {.4999f}, g.find(half)->in[1].value = {.5001f}, g.find(half)->in[2].box = parts;
    g.find(up)->in[1].box = dial(2);
    const int hole = math(2, dial(0), half), glow = math(2, green, dial(1));
    g.boxes[0].in[SurfaceGraph::Roughness].box = rough, g.boxes[0].in[SurfaceGraph::Hole].box = hole, g.boxes[0].in[SurfaceGraph::Glow].box = glow, g.boxes[0].in[SurfaceGraph::Move].box = up;
    g.save(full);
    const fs::path shaders = runtime / "shaders", engine = runtime / "..";
    begin(2, .4f), stage.lights = {Light{}}, stage.sun = {.3f, .8f, -.5f}, post.ssao = true;
    look = {.eye = {0, 1.2f, -1}, .target = {0, -.3f, 3}, .fov = 60};
    put({0, 0, 3}, {1.5f, 1.5f, 1.5f}, 0xffffff).transform.rotation = {0, .4f, 0};
    put({0, -1.5f, 4}, {12, .5f, 12}, 0xffffff);
    for (auto& o : stage.objects)
        o.material.metallic = 0;
    const auto usual = newShot();
    stage.objects[0].material.graph = simple;
    CHECK(differ(usual, shot(), 1) == 0 && light.oldSurfaces().contains(simple)); // Its shaders are not made: the material as it is. By 1: drawn alone, OpenGL rounds in another way.
    const auto start = GetTickCount64();
    makeSurface(simple, shaders, engine), makeSurface(full, shaders, engine);
    print("two surfaces made in", GetTickCount64() - start, "ms");
    CHECK(surfaceReady(simple, shaders) && surfaceReady(full, shaders));
    light.forgetSurface(simple);
    int most = 0;
    for (int copies : {1, 3}) { // More of the same are another draw.
        stage.objects.resize(2);
        for (int k = 1; k < copies; k++)
            stage.objects.push_back(stage.objects[0]), stage.objects.back().transform.position = {k * 2.f - 3, 0, 5};
        auto things = [&](auto change) {
            for (size_t i = 0; i < stage.objects.size(); i++)
                if (i != 1)
                    change(stage.objects[i]);
        };
        Material own, plain;
        own.metallic = plain.metallic = 0, own.graph = simple, plain.color = Color{.2f, .5f, .9f};
        // The picture with the own surface. The material, moved up by this much, must look like it, also its shadow.
        auto same = [&](float up = 0) {
            things([&](Object& o) { o.material = own; });
            const auto p = shot();
            things([&](Object& o) { o.material = plain, o.transform.position.y += up; });
            most = std::max(most, differ(p, shot(), up ? 3 : 1));
            things([&](Object& o) { o.transform.position.y -= up; });
            return p;
        };
        CHECK(differ(same(), usual, 20) > 500 && !light.oldSurfaces().contains(simple));
        own.graph = full, plain.roughness = .3f;
        const auto whole = same();
        own.dial2 = 1.5f, plain.emissive = Color{0, 1.5f, .375f};
        CHECK(differ(same(), whole, 20) > 500);
        own.dial2 = 0, own.dial3 = .5f, plain.emissive = 0u;
        CHECK(differ(same(.5f), whole, 20) > 500);
        own.dial3 = 0, own.dial1 = 1;
        things([&](Object& o) { o.material = own; });
        const auto open = shot();
        things([](Object& o) { o.visible = false; });
        const auto empty = shot();
        things([](Object& o) { o.visible = true; });
        auto where = [&](const Picture& like) { // The pixels of the things that look like this now.
            return count([](auto* a, auto* b, auto* c, auto* d) { return std::abs(a[2] - b[2]) < 3 && std::abs(c[2] - d[2]) > 20; }, open, like, whole, empty);
        };
        const int through = where(empty), stays = where(whole);
        print("own surface", copies, "copies: colors that differ from the material", most, "seen through", through, "still there", stays);
        CHECK(through > 100 && stays > 100);
    }
    CHECK(most < 60);
    // A change of the file makes its shaders old, and the last ones still show.
    g.find(color)->in[0].value = {1, 0, 0};
    g.save(full), light.forgetSurface(full);
    shot();
    CHECK(light.oldSurfaces().contains(full));
}
// Light that bounces in a room.
void Tests::bounces() {
    begin(0, 1), look = {.eye = {0, 1.5f, -1.8f}, .target = {0, 1.5f, 2}};
    put({0, -.5f, 0}, {6, 1, 6}, 0xffffffu), put({0, 3.5f, 0}, {6, 1, 6}, 0xffffffu), put({0, 1.5f, 2.5f}, {4, 3, 1}, 0xffffffu), put({0, 1.5f, -2.5f}, {4, 3, 1}, 0xffffffu);
    put({-2.5f, 1.5f, 0}, {1, 3, 6}, 0xff0000u), put({2.5f, 1.5f, 0}, {1, 3, 6}, 0xffffffu);
    auto mean = [&](const Picture& p, int from, int to, int color) {
        size_t sum = 0;
        for (int y = sizePx / 3; y < sizePx * 2 / 3; y++)
            for (int x = from; x < to; x++)
                sum += p[size_t(y * sizePx + x) * 4 + size_t(color)];
        return double(sum) / (sizePx / 3 * (to - from));
    };
    const auto sky = newShot();
    {
        auto folder = fs::temp_directory_path() / ("AquaLighting-" + std::to_string(GetCurrentProcessId()));
        fs::create_directories(folder);
        auto path = (folder / "test.aqualight").string();
        auto copy = stage;
        copy.objects.push_back(bakeSceneLight(stage, path));
        copy.save(folder / "test.level");
        auto loaded = Level::load(folder / "test.level");
        auto grid = readSceneLight(loaded.objects.back().components.at(0).file);
        CHECK(grid.size[0] == 8 && grid.size[1] == 7 && grid.size[2] == 8);
        CHECK(grid.points.size() == 8*7*8*12);
        CHECK(grid.atlas.size() == 9*128*64*4);
        size_t covered = 0;
        for (size_t t = 128*64*4+3; t < grid.atlas.size(); t += 4)
            covered += grid.atlas[t] >= 1 && grid.atlas[t] <= 512;
        CHECK(covered > 1000 && covered < grid.atlas.size()/4);
        // Saint Barth spans seven 2048 m terrain tiles plus the probe margin.
        auto& volume = loaded.objects.back();
        volume.transform.scale.x = 14338;
        loaded.validate();
        CHECK(allowedScale(volume, volume.transform.scale).x == 14338);
        volume.components.clear();
        CHECK(throws<std::runtime_error>([&]{ loaded.validate(); }));
        writeFile(path, "AQUAGI01");
        CHECK(throws<std::runtime_error>([&]{readSceneLight(path);}));
        fs::remove(path);
        fs::remove(folder / "test.level");
        // A translated sector's emissive wall lights the other sector's floor.
        Level world, floor, wall;
        floor.objects={stage.objects[0]};
        wall.objects={stage.objects[2]};
        wall.objects[0].transform.position.z=0;
        world.objects.resize(2);
        auto a=folder/"floor.level", b=folder/"wall.level";
        floor.save(a);
        world.objects[0].components={{"Region"}};
        world.objects[1].components={{"Region"}};
        world.objects[0].components[0].file=a.string();
        world.objects[1].components[0].file=b.string();
        world.objects[1].transform.position.z=2;
        auto energy=[&](float red){
            wall.objects[0].material.emissive={red,0,0};
            wall.save(b);
            auto volumes=bakeWorldLighting(world,path);
            CHECK(volumes.size()>=2);
            auto light=readSceneLight(volumes.at(0).components.at(0).file);
            double result=0;
            for(size_t t=128*64*4;t<light.atlas.size();t+=4) result+=light.atlas[t];
            for(auto& o:volumes) fs::remove(o.components.at(0).file);
            return result;
        };
        const double dark=energy(0), lit=energy(10);
        CHECK(lit>dark+1);
        // A terrain in a translated neighboring file with a hidden,
        // multi-part plant. Plant indices are local to the source file.
        wall.objects.clear();
        Object root;
        root.model.clear();
        root.visible=false;
        auto crown=stage.objects[0];
        crown.parent=0;
        crown.transform.position={0,4,0};
        crown.transform.scale={6,1,6};
        crown.material.color=0x101010;
        auto land=std::make_shared<Terrain>(32,16.f);
        land->kinds.push_back({.object=0});
        Object tile;
        tile.model="@terrain";
        tile.transform.position.y=-1.5f;
        tile.terrain=land;
        wall.objects={root,crown,tile};
        auto amount=[&] {
            wall.save(b);
            auto volumes=bakeWorldLighting(world,path);
            auto light=readSceneLight(volumes.at(0).components.at(0).file);
            double sum=0;
            for(size_t t=128*64*4;t<light.atlas.size();t+=4) sum+=light.atlas[t];
            for(auto& o:volumes) fs::remove(o.components.at(0).file);
            return sum;
        };
        world.objects[1].transform.position.z=200;
        const double clear=amount();
        world.objects[1].transform.position.z=2;
        const double bare=amount();
        land->plants.push_back({0,-2,0,1,0});
        const double canopy=amount();
        print("neighbor absent, ground, canopy",clear,bare,canopy);
        CHECK(std::abs(clear-bare)>1 && canopy<bare-1);
        wall.objects[1].cast=false;
        CHECK(std::abs(amount()-bare)<.01);
        land->plants.clear();
        land->layers[0].color=0x101010;
        land->layers[3].color=0xff1010;
        const double soil=amount();
        land->weights.assign(land->heights.size(),{0,0,0,255});
        const double rock=amount();
        land->weights.assign(land->heights.size(),{127,0,0,128});
        const double mixed=amount();
        print("soil, rock, mixed red",soil,rock,mixed);
        CHECK(soil+1<mixed && mixed+1<rock);
        // A low alpha layer should yield to the other material. Both have white RGB.
        auto low=folder/"low.png";
        savePng({1,1,{255,255,255,0}},low);
        land->layers[3].texture=low.string();
        CHECK(std::abs(amount()-mixed)<.1);
        land->blend=1;
        const double lowRed=amount();
        land->layers[3].texture.clear();
        land->layers[0].texture=low.string();
        const double highRed=amount();
        CHECK(lowRed<mixed && highRed>mixed);
        fs::remove(low);
        land->layers[0].texture.clear();
        land->blend=0;
        // Two images have identical histograms. Only the location of the
        // bright texels changes. A per-image mean cannot distinguish them.
        auto stripeTexture=[&](bool reverse,float blend) {
            auto path=folder/(reverse?"ends.png":"center.png");
            Image image{8,1,{}};
            for(int j=0;j<8;++j) {
                uint8_t c=((j>=2 && j<6)!=reverse)?255:16;
                image.pixels.insert(image.pixels.end(),{c,c,c,255});
            }
            savePng(image,path);
            land->layers[3].tile=16;
            land->layers[3].texture=path.string();
            land->blend=blend;
            return path;
        };
        auto bands=[&](bool reverse,float blend) {
            auto path=stripeTexture(reverse,blend);
            double value=amount();
            fs::remove(path);
            return value;
        };
        const double middle=bands(false,0),ends=bands(true,0),raised=bands(false,1);
        print("alpha low/high, center, ends, brightness blend",lowRed,highRed,middle,ends,raised);
        CHECK(std::abs(middle-ends)>1 && std::abs(raised-middle)>1);
        // A live probe must see the actual pattern nearby and converge to
        // the same color mip far away, independently of stripe placement.
        Room live{naturalRoom,{-3,-2,-3},{3,3,3},2,false,1,true};
        auto skyLight=buildEnvironment(wall.environment,wall.zenith,wall.horizon,wall.ground,wall.turn);
        RoomFiles liveFiles;
        auto livePattern=[&](bool reverse,float slope,float width,float blend) {
            auto path=stripeTexture(reverse,blend);
            live.eye={0,6,0};
            live.pixelSlope=slope;
            live.pixelWidth=width;
            auto data=lightRoom(live,wall,wall.matrices(),wall.lights,skyLight,liveFiles);
            fs::remove(path);
            return data.points;
        };
        auto nearPattern=livePattern(false,.001f,0,0);
        CHECK(nearPattern!=livePattern(true,.001f,0,0));
        CHECK(nearPattern!=livePattern(false,.001f,0,1));
        auto farPattern=livePattern(false,4,0,0);
        CHECK(farPattern==livePattern(true,4,0,0));
        CHECK(farPattern==livePattern(false,0,16,0));
        CHECK(liveFiles.layers.at((folder/"center.png").string()).levels.size()==4);
        // No model asset. The neighboring road is generated from child points.
        wall.objects.clear();
        wall.objects.resize(4);
        for(auto& obj:wall.objects) obj.model.clear();
        wall.objects[0].components={{"Road",{{"width",4}}}};
        for(int j=1;j<=3;++j) {
            wall.objects[j].parent=0;
            wall.objects[j].transform.position={float(j-2)*4,2,-2};
        }
        const double road=amount();
        wall.objects[0].material.emissive={8,0,0};
        const double glowing=amount();
        world.objects[1].transform.position.z=200;
        const double away=amount();
        print("road, emissive road, distant road",road,glowing,away);
        CHECK(glowing>road+1 && std::abs(away-clear)<.01);
        fs::remove(a);
        fs::remove(b);

    }
    put({0, 1.5f, 0}, {4, 3, 4}, 0xffffff).components = {{"RoomLight"}};
    auto lit = [&] { // Until the light in the room has changed.
        auto first = shot(), next = first;
        for (int i = 0; i < 4000 && changed(first, next) < 100; i++)
            Sleep(2), next = shot();
        return next;
    };
    const auto closed = lit();
    print("closed room without/with bounces", mean(sky, 0, sizePx, 1), mean(closed, 0, sizePx, 1));
    CHECK(mean(sky, 0, sizePx, 1) > 80 && mean(closed, 0, sizePx, 1) < 3);
    stage.lights.push_back({.type = Light::Type::Spot, .position = {-1, 1.5f, 0}, .direction = {-1, 0, 0}, .intensity = 40, .range = 20});
    const auto red = lit(); // The lamp only shines on the red wall, and that wall lights the others.
    const double reds = mean(red, sizePx * 2 / 5, sizePx * 3 / 5, 0), greens = mean(red, sizePx * 2 / 5, sizePx * 3 / 5, 1);
    print("red light on the white wall", reds, greens);
    CHECK(reds > 40 && reds > 2 * greens);
    // A wall of 2 cm across the room, not in the middle between two points of the light: beyond it stays dark, also where the floor meets it.
    put({.3f, 1.5f, 0}, {.02f, 3, 4}, 0xffffffu);
    look = {.eye = {1.8f, 2, 0}, .target = {.3f, .2f, 0}, .fov = 80};
    const auto beside = lit();
    look = {.eye = {-1.2f, 2, 0}, .target = {.3f, .2f, 0}, .fov = 80};
    const auto within = shot();
    print("beside a thin wall in the dark/in the light", mean(beside, 0, sizePx, 0), mean(within, 0, sizePx, 0));
    CHECK(mean(beside, 0, sizePx, 0) < 2 && mean(within, 0, sizePx, 0) > 40);
}
void Tests::manyLamps() {
    begin(0, 0), look = {.eye = {0, 45, 0}, .up = {0, 0, 1}};
    std::vector<Light> many;
    for (int i = 0; i < 100; i++) {
        const Vec3 at{float(i % 10) * 4 - 18, 0, float(i / 10) * 4 - 18};
        put(at, {2, .2f, 2}, 0xffffffu);
        many.push_back({.position = {at.x, 1, at.z}, .intensity = 2, .range = 2});
    }
    light.lamps(many);
    const auto field = newShot();
    int bright = 0;
    const float across = 2 * 44.9f * std::tan(bx::toRad(look.fov) / 2);
    for (auto& tile : stage.objects)
        bright += at(field, .5f + tile.transform.position.x / across, .5f + tile.transform.position.z / across) > 60;
    print("tiles with their own lamp", bright);
    CHECK(bright == 100);
    // The same with 300 lamps over one floor, near and far, and from the side. Light that no block knows would show as a dark tile.
    stage.objects.clear();
    put({}, {60, .2f, 60}, 0xffffffu);
    many.clear();
    for (int i = 0; i < 300; i++)
        many.push_back({.position = {float(i % 20) * 2.5f - 23.75f, 1, float(i / 20) * 3 - 21}, .intensity = 1, .range = 2});
    for (const Vec3 eye : {Vec3{0, 65, 0}, Vec3{0, 12, -45}}) {
        look = {.eye = eye, .up = eye.z != 0 ? Vec3{0, 1, 0} : Vec3{0, 0, 1}};
        Matrix sees, lensOf, both;
        bx::mtxLookAt(sees.m, {eye.x, eye.y, eye.z}, {0, 0, 0}, {look.up.x, look.up.y, look.up.z});
        lens(lensOf.m, look, 1, false), bx::mtxMul(both.m, sees.m, lensOf.m);
        light.lamps(many);
        const auto carpet = newShot();
        int lit = 0, inView = 0;
        for (auto& l : many) {
            const float at[]{l.position.x, .1f, l.position.z, 1};
            float seen[4];
            bx::vec4MulMtx(seen, at, both.m);
            const float x = seen[0] / seen[3], y = seen[1] / seen[3];
            if (std::max(std::abs(x), std::abs(y)) > .98f)
                continue;
            inView++;
            const int row = int((.5f + (bgfx::getCaps()->originBottomLeft ? y : -y) / 2) * sizePx), column = int((.5f + x / 2) * sizePx);
            int best = 0; // Far away, a lamp lights only a few pixels.
            for (int k = 0; k < 9; k++)
                best = std::max(best, int(carpet[size_t((row + k / 3 - 1) * sizePx + column + k % 3 - 1) * 4]));
            lit += best > 60;
        }
        print("of 300 lamps, in view/that light the floor", inView, "/", lit);
        profileFrame();
        double blocks = 0;
        for (auto& frame : profileFrames())
            for (auto& span : frame->spans)
                if (!std::strcmp(span.name, "Light blocks"))
                    blocks = std::max(blocks, double(span.end - span.start) / 1e6);
        print("of 300 lamps, in blocks: at most", blocks, "ms");
        CHECK(inView > 200 && lit == inView);
    }
}
// A picture drawn at two thirds and made large again is nearer to the full one than the same made large by stretching.
void Tests::rebuilt() {
    begin(3.4f, .4f, false), look.eye = {0, 0, -9};
    for (int i = 0; i < 60; i++)
        put({float(i % 12) - 5.5f, float(i / 12) * 1.6f - 3.2f, float(i % 3)}, {.12f + .02f * float(i % 5), 1.3f, .1f}, i % 2 ? 0xffb040u : 0x3060ffu).transform.rotation = {0, 0, .35f * float(i % 7)};
    post.steady = true;
    const auto full = newShot(48);
    light.graphics({.size = 2});
    const auto rebuilt = shot(64);
    CHECK(std::abs(light.drawnSize() - .67f) < .001f);
    light.graphics({}), post.steady = false;
    const uint16_t little = uint16_t(std::round(sizePx * .67f));
    light.render(stage, stage.matrices(), look, little, little, post, 10, target.buffer.idx);
    const auto part = target.read();
    const int low = bgfx::getCaps()->originBottomLeft ? sizePx - little : 0; // Where its first row is.
    double stretched = 0, better = 0;
    for (int y = 0; y < sizePx; y++)
        for (int x = 0; x < sizePx; x++)
            for (int k = 0; k < 3; k++) {
                const float u = std::clamp((float(x) + .5f) * little / sizePx - .5f, 0.f, little - 1.001f), v = std::clamp((float(y) + .5f) * little / sizePx - .5f, 0.f, little - 1.001f);
                auto at = [&](int px, int py) { return float(part[size_t(((py + low) * sizePx + px) * 4 + k)]); };
                const int a = int(u), b = int(v);
                const float s = u - float(a), t = v - float(b), plain = std::lerp(std::lerp(at(a, b), at(a + 1, b), s), std::lerp(at(a, b + 1), at(a + 1, b + 1), s), t);
                const size_t i = size_t((y * sizePx + x) * 4 + k);
                stretched += std::abs(plain - full[i]), better += std::abs(float(rebuilt[i]) - full[i]);
            }
    stretched /= area * 3, better /= area * 3;
    print("two thirds, beside the full picture: stretched/rebuilt", stretched, better);
    CHECK(better < stretched / 2);
}
// Particles that the graphics card moves go the same way as the same ones that the processor moves.
void Tests::cardParticles() {
    begin(0, 0, false), look = {.eye = {0, 2, -12}, .target = {0, 2, 0}};
    light.prepare(stage, jobs);
    auto drops = [&](const std::map<std::string, float>& own, int turns) {
        Component c{"Particles", {}};
        for (auto& f : findComponent("Particles")->fields)
            c.values[f.name] = f.value;
        for (auto& [k, v] : own)
            c.values[k] = v;
        Emitter emitter(c, 3);
        Matrix place = Transform{{-2, 0, 0}, {0, 0, -.3f}}.matrix();
        for (int i = 0; i < turns; i++) {
            emitter.step(1 / 60.f, place);
            light.particles({emitter.particles()});
            light.render(stage, stage.matrices(), look, sizePx, sizePx, post, 10, target.buffer.idx), bgfx::frame();
        }
        light.particles({emitter.particles()});
        return shot();
    };
    const auto none = drops({{"rate", 0}}, 1);
    std::map<std::string, float> way{{"rate", 12}, {"life", 3}, {"speed", 6}, {"cone", 0}, {"vary", 0}, {"gravity", 5}, {"drag", .8f}, {"wind", 3}, {"wind_turn", 90}, {"swirl", 60}, {"size", .3f}, {"grow", 2}, {"glow", 1}, {"red", 1}, {"green", .5f}, {"blue", .2f}};
    for (int turns : {20, 60, 150}) {
        way["card"] = 0;
        const auto own = drops(way, turns);
        way["card"] = 1;
        const auto card = drops(way, turns);
        print("particles after", turns, "steps: pixels they light/pixels that differ/most", changed(own, none), changed(own, card), worst(own, card));
        CHECK(changed(own, none) > turns / 2 && worst(own, card) <= 12);
    }
    // Solid ones lie on the floor. Others fall through it, and it hides them.
    put({0, -.1f, 0}, {20, .2f, 20}, 0x000000u);
    look.eye = {0, 5, -10}, look.target = {};
    light.prepare(stage, jobs);
    std::map<std::string, float> rain{{"rate", 0}, {"burst", 400}, {"loop", 0}, {"life", 9}, {"speed", 2}, {"cone", 60}, {"gravity", 9.81f}, {"size", .2f}, {"glow", 1}, {"most", 400}, {"card", 1}, {"solid", 1}};
    const auto empty = drops({{"rate", 0}}, 1), lie = drops(rain, 120);
    rain["solid"] = 0;
    const auto fell = drops(rain, 120);
    print("on the floor/through it", changed(lie, empty), changed(fell, empty));
    CHECK(changed(lie, empty) > 150 && changed(fell, empty) < 10);
    light.particles({});
}
// Edges that stay still, and blur of what moves.
void Tests::steady() {
    stage = {}, stage.shadows = false, look = {.eye = {0, 0, -9}}, post = {.bloom = 0, .antialias = false, .ssao = false};
    for (int i = 0; i < 30; i++)
        put({float(i) * .3f - 4.5f, 0, 0}, {.03f, 6, .03f}, 0x000000u).transform.rotation = {0, 0, .1f};
    const auto hard = newShot();
    CHECK(hard == shot());
    post.steady = true;
    const auto soft = shot(40), later = shot(3);
    print("steady edges to hard/from picture to picture", worst(hard, soft), worst(soft, later));
    CHECK(worst(hard, soft) > 60 && worst(soft, later) < 40);
    post.steady = false, post.motion = 1;
    shot(2);
    const auto still = shot();
    look.target = {1, 0, 0};
    const auto swept = shot(), rested = shot(2);
    post.motion = 0;
    const auto plain = shot();
    print("motion blur still/moving", worst(hard, still), changed(swept, plain));
    CHECK(worst(hard, still) <= 2 && changed(swept, plain) > 200 && worst(rested, plain) <= 2);
    // Only the thing that moves blurs.
    stage.objects.clear(), look.target = {};
    put({-2, 0, 0}, {1, 1, 1}, 0xff0000u), put({2, 0, 0}, {1, 1, 1}, 0xff0000u);
    post.motion = 1;
    const auto stands = newShot(3);
    stage.objects[0].transform.position.x -= .6f;
    const auto moves = shot();
    post.motion = 0;
    const auto there = shot();
    auto side = [&](const Picture& p, int from) { return changed(columns(p, from, from + half), columns(there, from, from + half), 8); };
    print("a thing that moves blurs/one that stands", side(moves, 0), side(moves, half));
    CHECK(side(moves, 0) > 15 && side(moves, half) == 0 && side(stands, half) == 0);
}
// A thing that stands still leaves no red smear on what moves behind it.
void Tests::cleanBlur() {
    begin(0, 1, false), stage.zenith = stage.horizon = stage.ground = 0x808080;
    put({0, 0, 3}, {40, 40, 1}, 0x208020u), put({0, 0, -1}, {1, 1, 1}, 0xff0000u);
    auto red = [](const Picture& p) { return count([](auto* c) { return c[0] > c[1]; }, p); };
    post.motion = 1;
    const int still = red(newShot(3));
    stage.objects[0].transform.position.x += .8f;
    const int moving = red(shot());
    print("red pixels of a still thing before a still/a moving wall", still, moving);
    CHECK(still > 300 && moving <= still + 4);
}
// A red wall shows in a smooth floor, but not in a rough one.
// The thing is in no shadow map, as one that is too small for it. Its short shadow is beside it, away from the sun, and only there.
void Tests::contactShadows() {
    begin(3, .1f), stage.sun = {-1, 1, 0}, look = {.eye = {0, 1.6f, -1.6f}, .target = {0, 0, 0}};
    put({0, -.5f, 0}, {20, 1, 20}, 0xffffffu), put({0, .1f, 0}, {.2f, .2f, .6f}, 0xffffffu);
    stage.objects[1].cast = false;
    const auto off = newShot(3);
    post.contact = 1;
    const auto on = shot(3);
    const float x = .15f / 2.26f / std::tan(bx::toRad(look.fov) / 2), far = .75f;
    print("light away from the sun off/on", pixel(off, x), pixel(on, x), "to the sun", pixel(off, -x), pixel(on, -x), "far", pixel(on, far));
    CHECK(pixel(on, x) < pixel(off, x) * 7 / 10 && std::abs(pixel(on, -x) - pixel(off, -x)) < 6 && std::abs(pixel(on, far) - pixel(off, far)) < 3);
    post.contact = 0;
    CHECK(worst(shot(3), off) < 3);
    // The corner of the mesh at the ray, and none when something hides it.
    const auto poses = stage.matrices();
    const Vec3 at{-.1f, .2f, -.3f};
    auto all = [](size_t) { return true; };
    const auto near = light.corner(stage, poses, look.eye, at + Vec3{.01f, 0, 0} - look.eye, .02f, false, all);
    CHECK(near && length(*near - at) < 1e-4f);
    CHECK(!light.corner(stage, poses, look.eye, at + Vec3{.3f, 0, 0} - look.eye, .02f, false, all));
    CHECK(!light.corner(stage, poses, look.eye, at - look.eye, .02f, false, [](size_t i) { return i != 1; }));
    CHECK(!light.corner(stage, poses, look.eye, Vec3{-.1f, 0, .3f} - look.eye, .01f, false, all));
}
// A pane mirrors at its front and at its back: twice 4 % of the sky, less what goes around between them.
void Tests::twoFaces() {
    begin(0, 1, false), stage.zenith = stage.horizon = stage.ground = 0xffffffu;
    put({0, 0, 3}, {40, 40, 1}, 0x000000u), put({0, 0, 0}, {40, 40, .1f}, 0xffffffu);
    stage.objects[0].material.metallic = 1, stage.objects[1].material.metallic = 0, stage.objects[1].material.roughness = .05f;
    stage.objects[1].visible = false;
    const int dark = pixel(newShot(3), 0);
    stage.objects[1].visible = true, stage.objects[1].components = {{"Glass", {{"clear", 1}}}};
    const int pane = pixel(newShot(3), 0);
    print("black/behind a pane of glass", dark, pane);
    CHECK(dark < 15 && pane > 75 && pane < 105);
}
void Tests::shinyFloor() {
    begin(0, 1, false), look = {.eye = {0, 1.5f, -4}, .target = {0, .5f, 4}};
    put({0, -.5f, 0}, {20, 1, 20}, 0xffffffu), put({0, 2, 5}, {20, 4, 1}, 0x000000u);
    stage.objects[0].material.metallic = 1, stage.objects[0].material.roughness = .05f;
    stage.objects[1].material.emissive = {1, 0, 0};
    light.prepare(stage, jobs);
    auto redness = [&](const auto& p) { // Of the floor.
        int sum = 0;
        const int row = bgfx::getCaps()->originBottomLeft ? sizePx * 3 / 10 : sizePx * 7 / 10;
        for (int x = sizePx / 4; x < sizePx * 3 / 4; x++)
            sum += p[size_t(row * sizePx + x) * 4] - p[size_t(row * sizePx + x) * 4 + 2];
        return sum / (sizePx / 2);
    };
    const int dull = redness(shot());
    post.mirrors = 1;
    const int smooth = redness(shot(4));
    stage.objects[0].material.roughness = .8f;
    const int rough = redness(shot(4));
    post.mirrors = 0;
    print("red in the floor without/with/rough", dull, smooth, rough);
    CHECK(smooth > 120 && dull < 30 && rough < 30);
}
// A lamp in mist shows, and a wall in front of the lamp throws a shadow through it.
void Tests::mist() {
    begin(0, 0);
    put({0, 0, 8}, {40, 40, 1}, 0x000000u);
    put({0, 0, 3}, {12, 12, 6}, 0xffffffu);
    stage.objects[1].components = {{"Mist", {{"thick", .2f}, {"uneven", 0}}}};
    stage.lights = {{.position = {0, 0, 3}, .intensity = 60, .range = 20, .shadows = true}};
    const auto misty = newShot(2);
    put({.6f, 0, 3}, {.1f, 1.4f, 1.4f}, 0x000000u);
    const auto shaded = newShot(2);
    print("mist at the lamp/beside it/in a shadow", pixel(misty, 0), pixel(misty, .5f), pixel(shaded, .5f), "other side", pixel(shaded, -.5f));
    CHECK(pixel(misty, 0) > pixel(misty, .5f) + 20 && pixel(misty, .5f) > 20 && pixel(shaded, .5f) < pixel(misty, .5f) * 3 / 4 && std::abs(pixel(shaded, -.5f) - pixel(misty, -.5f)) < 8);
    // The shadow maps of a lamp are drawn again only when something in them moves.
    stage.objects[1].components.clear(), stage.objects[1].visible = false;
    const auto first = shot(2);
    const auto quiet = stats.draws;
    stage.objects.back().transform.position.y += .5f;
    shot();
    const auto busy = stats.draws;
    const auto later_ = shot();
    print("draws while the lamp's shadows stand/move", quiet, busy, stats.draws);
    CHECK(busy > quiet && stats.draws == quiet && first != later_);
}
// Red and green that look the same without red cones are apart afterwards.
void Tests::sight() {
    begin(3.4f, .4f, false);
    put({0, 0, 0}, {40, 40, 1}, 0xa02020u);
    const auto usual = newShot();
    post.sight = 1;
    const auto helped = shot();
    print("a red wall for all/for who does not see red", pixel(usual, 0), pixel(usual, 0, 2), pixel(helped, 0), pixel(helped, 0, 2));
    CHECK(pixel(helped, 0, 2) > pixel(usual, 0, 2) + 10 && std::abs(pixel(helped, 0) - pixel(usual, 0)) < 10);
}
// Glass shows what is behind it in its own color. A rough one mixes it, and a solid one hides it.
void Tests::glass() {
    auto pane = [&](Vec3 at, Vec3 size, Color color) {
        auto& o = put(at, size, color);
        o.material.roughness = .05f, o.material.metallic = 0, o.components = {{"Glass", {{"clear", 1}, {"bend", 0}}}};
    };
    begin(0, 1, false);
    put({-10, 0, 6}, {20, 40, 1}, 0x000000u), put({10, 0, 6}, {20, 40, 1}, 0x000000u);
    stage.objects[1].material.emissive = {.5f, .5f, .5f};
    pane({0, 0, 0}, {40, 40, .1f}, 0x20ff20u);
    const auto clear = newShot();
    stage.objects[2].material.roughness = 1;
    const auto frosted = shot();
    stage.objects[2].components[0].values["clear"] = 0;
    const auto solid = shot();
    auto step = [&](const auto& p, float x) { return pixel(p, x, 1) - pixel(p, -x, 1); };
    print("glass: green/red of the light behind it", pixel(clear, .5f, 1), pixel(clear, .5f, 0), "its edge clear/frosted/solid", step(clear, .06f), step(frosted, .06f), step(solid, .06f));
    CHECK(pixel(clear, .5f, 1) > pixel(clear, .5f, 0) + 60 && pixel(clear, .5f, 1) > pixel(clear, -.5f, 1) + 60 && step(clear, .06f) > 60 && step(frosted, .06f) < step(clear, .06f) * 3 / 4 && std::abs(step(solid, .06f)) < 12);
    // Behind green glass there is red glass: next to nothing is left of the white light, while each alone shows its color.
    begin(0, 1, false);
    put({0, 0, 6}, {60, 60, 1}, 0x000000u).material.emissive = {.5f, .5f, .5f};
    pane({0, 0, 2}, {40, 40, .1f}, 0xff2020u), pane({-10, 0, 0}, {20, 40, .1f}, 0x20ff20u);
    const auto twice = newShot();
    print("red glass red/green", pixel(twice, .5f, 0), pixel(twice, .5f, 1), "and behind green glass", pixel(twice, -.5f, 0), pixel(twice, -.5f, 1));
    CHECK(pixel(twice, .5f, 0) > pixel(twice, .5f, 1) + 60 && pixel(twice, -.5f, 0) < pixel(twice, .5f, 0) - 40 && pixel(twice, -.5f, 1) < pixel(twice, .5f, 0) - 40);
}
// White smoke in the sun, and the same in the shadow of a wall that is behind the camera.
void Tests::shadedSmoke() {
    begin(3, .1f), stage.sun = unit(Vec3{0, .02f, -1});
    put({0, 0, 60}, {200, 200, 1}, 0x000000u), put({5, 0, -30}, {10, 60, .1f}, 0xffffffu);
    Particles puffs;
    for (float x : {-2.f, 2.f})
        puffs.all.push_back({.position = {x, 0, 6}, .velocity = {}, .color = 0xffffffu, .opacity = 1, .size = 2.5f, .angle = 0});
    const auto inShade = showing({puffs});
    stage.objects[1].cast = false;
    const auto sunny = showing({puffs});
    auto side = [](const Picture& p, int from) { return brightest(columns(p, from, from + half), green); };
    print("smoke in the sun/in the shadow", side(inShade, 0), side(inShade, half), "without the wall", side(sunny, half));
    CHECK(side(inShade, half) < side(inShade, 0) - 50 && std::abs(side(sunny, half) - side(sunny, 0)) < 6);
}
// The sun shines through red glass on a white wall: red light on it, and white beside it. Nothing when it casts none.
void Tests::redLight() {
    begin(1.5f, .1f), stage.sun = unit(Vec3{0, .02f, -1});
    put({0, 0, 6}, {60, 60, 1}, 0xffffffu);
    auto& pane = put({5, 0, -30}, {10, 60, .1f}, 0xff1010u); // Behind the camera.
    pane.components = {{"Glass", {{"clear", 1}}}}, pane.material.metallic = 0;
    const auto redLight = newShot();
    pane.cast = false;
    const auto noLight = shot();
    auto isRed = [](const Picture& p) { return pixel(p, .5f, 0) > pixel(p, .5f, 1) + 60; };
    print("light through red glass, red/green", pixel(redLight, .5f, 0), pixel(redLight, .5f, 1), "beside it", pixel(redLight, -.5f, 0), pixel(redLight, -.5f, 1), "without", pixel(noLight, .5f, 1));
    CHECK(isRed(redLight) && std::abs(pixel(redLight, -.5f, 0) - pixel(redLight, -.5f, 1)) < 8 && std::abs(pixel(noLight, .5f, 1) - pixel(redLight, -.5f, 1)) < 8);
    // The picture on a window, red and blue, lies on the wall in the same order as one sees it from the side of the sun.
    pane.cast = true, pane.transform = {.position = {0, 0, -30}, .scale = {60, 60, .1f}};
    const auto plain = pane.material;
    pane.material.color = 0xffffff, pane.material.texture = file("window.png", paint([](int x, int) { return std::array{x < 32 ? 1.f : .05f, .05f, x < 32 ? .05f : 1.f, 1.f}; }));
    auto sides = [&](const Picture& p) { return std::pair{pixel(p, -.5f, 0) - pixel(p, -.5f, 2), pixel(p, .5f, 0) - pixel(p, .5f, 2)}; }; // How much more red than blue.
    const auto [left, right] = sides(newShot());
    const auto eye = look.eye;
    look.eye = {0, 0, -80};
    const auto [seenLeft, seenRight] = sides(shot());
    print("a window in two colors on the wall, red less blue", left, right, "the window", seenLeft, seenRight);
    CHECK(std::min(std::abs(left), std::abs(right)) > 60 && left * right < 0 && left * seenLeft > 0 && right * seenRight > 0);
    look.eye = eye, pane.material = plain, pane.transform = {.position = {5, 0, -30}, .scale = {10, 60, .1f}};
    // A lamp shines through the same glass. An area light is as bright as a point from far away, and gives nothing behind it.
    pane.cast = true, pane.transform.position.z = -20, stage.sunlight = 0;
    Light bulb{.type = Light::Type::Spot, .position = {0, 0, -30}, .direction = {0, 0, 1}, .color = 0xffffff, .intensity = 1500, .inner = .5f, .outer = .6f, .shadows = true};
    auto lampShot = [&] {
        light.lamps({bulb});
        return shot();
    };
    const auto lampRed = lampShot();
    bulb.shadows = false;
    const auto lampFree = lampShot();
    bulb.type = Light::Type::Area, bulb.wide = {.5f, 0, 0}, bulb.high = {0, .5f, 0}, bulb.outer = 70 * pi / 180, bulb.inner = 0;
    const auto area = lampShot();
    bulb.shadows = true;
    const auto areaRed = lampShot();
    bulb.direction = {0, 0, -1};
    const auto away = lampShot();
    light.lamps({});
    print("a lamp through red glass, red/green", pixel(lampRed, .5f, 0), pixel(lampRed, .5f, 1), "beside it", pixel(lampRed, -.5f, 1), "without shadows", pixel(lampFree, .5f, 1), "an area light", pixel(area, .5f, 1), "through glass", pixel(areaRed, .5f, 0), pixel(areaRed, .5f, 1), "from behind", pixel(away, .5f, 1));
    CHECK(isRed(lampRed) && std::abs(pixel(lampRed, -.5f, 0) - pixel(lampRed, -.5f, 1)) < 8 && std::abs(pixel(lampFree, .5f, 1) - pixel(lampRed, -.5f, 1)) < 8);
    CHECK(std::abs(pixel(area, .5f, 1) - pixel(lampFree, .5f, 1)) < 8 && isRed(areaRed) && pixel(away, .5f, 1) < pixel(area, .5f, 1) - 40);
}
// Lines around a thing, and steps of light on a ball.
void Tests::drawing() {
    begin(3.4f, 1, false);
    put({0, 0, 6}, {60, 60, 1}, 0xffffffu), put({0, 0, 0}, {2.5f, 2.5f, 2.5f}, 0xffffffu).transform.rotation = {.5f, .6f, 0};
    auto dark = [](const Picture& p) { return count([](auto* c) { return c[1] < 40; }, p); };
    const auto unlined = dark(newShot());
    post.ink = 1;
    const auto lined = dark(shot());
    post.ink = 0;
    print("dark pixels without/with lines", unlined, lined, "of", area);
    CHECK(unlined == 0 && lined > sizePx && lined < area / 8);
    stage.objects[1].model = "@sphere", stage.objects[1].transform.scale = {8, 8, 8};
    auto shades = [](const Picture& p) { // How many pixels each shade has, the most first.
        std::vector<int> all(256);
        for (size_t i = 0; i < p.size(); i += 4)
            all[p[i + 1]]++;
        std::ranges::sort(all, std::greater{});
        return all;
    };
    auto different = [](const std::vector<int>& all) { return 256 - std::ranges::count(all, 0); };
    auto flat = [](const std::vector<int>& all) { return all[0] + all[1] + all[2] + all[3]; }; // Pixels with one of the four shades that there are most of.
    const auto smooth = shades(newShot());
    post.tones = 2;
    const auto stepped = shades(shot());
    post.tones = 0, post.grain = 1;
    const auto noisy = shades(shot());
    print("pixels of the main shades smooth/in steps", flat(smooth), flat(stepped), "shades without/with grain", different(smooth), different(noisy));
    CHECK(flat(stepped) > flat(smooth) + area / 10 && different(noisy) > different(smooth));
}
// The colors part at the edge of the picture, and a lamp shows again on the other side of the middle.
void Tests::fringes() {
    begin(0, 0, false);
    put({0, 0, 6}, {60, 60, 1}, 0x000000u), put({-1.7f, 0, 0}, {.5f, .5f, .5f}, 0x000000u).material.emissive = {30, 30, 30};
    auto colored = [](const Picture& p) { return count([](auto* c) { return std::abs(c[0] - c[2]) > 40; }, p); };
    auto right = [](const Picture& p) { return brightest(columns(p, sizePx * 5 / 8 + 1, sizePx), green); };
    const auto plain = newShot();
    post.fringe = 1;
    const auto fringed = shot();
    post.fringe = 0, post.flare = 1;
    const auto flared = shot();
    print("colored pixels at an edge without/with fringes", colored(plain), colored(fringed), "other side of a lamp without/with flare", right(plain), right(flared));
    CHECK(colored(plain) == 0 && colored(fringed) > 2 && right(plain) < 10 && right(flared) > right(plain) + 10);
}
// Warmer light has more red and less blue, magenta takes green away, and gray stays as bright as it was.
void Tests::whites() {
    begin(0, 0, false);
    put({0, 0, 6}, {60, 60, 1}, 0x000000u).material.emissive = {.18f, .18f, .18f};
    newShot();
    auto with = [&](float warmth, float magenta) {
        post.warmth = warmth, post.magenta = magenta;
        const auto p = shot();
        print("white balance", warmth, magenta, ":", pixel(p, 0, 0), pixel(p, 0, 1), pixel(p, 0, 2));
        return std::array{pixel(p, 0, 0), pixel(p, 0, 1), pixel(p, 0, 2)};
    };
    const auto none = with(0, 0), warm = with(1, 0), cold = with(-1, 0), pink = with(0, 1), green = with(0, -1);
    CHECK(none[0] == none[1] && none[1] == none[2]);
    CHECK(warm[0] > none[0] + 15 && warm[2] < none[2] - 15 && cold[0] < none[0] - 5 && cold[2] > none[2] + 5);
    CHECK(pink[1] < pink[0] - 10 && pink[1] < pink[2] - 10 && green[1] > green[0] + 10 && green[1] > green[2] + 10);
    for (auto& c : {warm, cold, pink, green})
        CHECK(std::abs(c[0] * .299 + c[1] * .587 + c[2] * .114 - none[1]) < 12);
}
// Blue shadows and orange light: gray between them stays.
void Tests::splitColors() {
    begin(0, 0, false);
    for (int i = 0; i < 3; i++) {
        const float v = std::array{.05f, .42f, 2.f}[size_t(i)];
        put({float(i - 1) * 2, 0, 0}, {1.8f, 9, 1}, 0x000000u).material.emissive = {v, v, v};
    }
    const auto plain = newShot();
    post.shade = {.5f, .7f, 1}, post.shine = {1, .7f, .4f};
    const auto p = shot();
    auto warm = [&](const Picture& all, float x) { return pixel(all, x, 0) - pixel(all, x, 2); };
    print("red over blue in dark/middle/bright", warm(p, -.65f), warm(p, 0), warm(p, .65f), "before", warm(plain, -.65f), warm(plain, 0), warm(plain, .65f));
    CHECK(warm(p, -.65f) < -15 && std::abs(warm(p, 0)) < 3 && warm(p, .65f) > 15);
    CHECK(!warm(plain, -.65f) && !warm(plain, 0) && !warm(plain, .65f));
}
// The fog leaves a near box as it is, and hides a far one as much as before.
void Tests::fogStart() {
    begin(0, 1, false), stage.zenith = stage.horizon = stage.ground = 0x808080;
    put({-1.5f, 0, 0}, {1, 1, 1}, 0x000000u), put({15, 0, 60}, {12, 12, 1}, 0x000000u);
    const auto clear = newShot();
    post.fog = .05f;
    const auto all = shot();
    post.fogStart = 20;
    const auto from = shot();
    const float a = -.5f, b = .42f;
    print("near/far box without fog", pixel(clear, a), pixel(clear, b), "with", pixel(all, a), pixel(all, b), "from 20 m on", pixel(from, a), pixel(from, b));
    CHECK(pixel(all, a) > pixel(clear, a) + 20 && pixel(from, a) == pixel(clear, a) && pixel(from, b) == pixel(all, b) && pixel(from, b) > pixel(clear, b) + 60);
}
// A lamp shines into the fog of the level, and a thing beside it keeps its light from the fog behind. So does a roof with the light of the sun.
void Tests::fogLight() {
    begin(0, 0), stage.zenith = stage.horizon = stage.ground = 0x000000;
    put({0, 0, 8}, {40, 40, 1}, 0x000000u);
    stage.lights = {{.position = {0, 0, 3}, .intensity = 60, .range = 20, .shadows = true}};
    post.fog = .05f;
    const auto without = newShot();
    CHECK(changed(without, shot(2)) == 0);
    post.fogLight = 1;
    const auto lit = shot(20);
    put({.6f, 0, 3}, {.1f, 3, 3}, 0x000000u);
    const auto shaded = newShot(40);
    print("fog without light", pixel(without, 0), pixel(without, .5f), pixel(without, -.5f), "at the lamp/beside it/in a shadow", pixel(lit, 0), pixel(lit, .5f), pixel(shaded, .5f), "other side", pixel(lit, -.5f), pixel(shaded, -.5f));
    CHECK(pixel(lit, 0) > pixel(lit, .5f) + 20 && pixel(lit, .5f) > pixel(without, .5f) + 20 && pixel(shaded, .5f) - pixel(without, .5f) < (pixel(lit, .5f) - pixel(without, .5f)) * 4 / 5 && std::abs(pixel(shaded, -.5f) - pixel(lit, -.5f)) < 8);
    CHECK(std::abs(pixel(lit, .5f) - pixel(lit, -.5f)) < 8 && std::abs(at(lit, .5f, .25f) - at(lit, .5f, .75f)) < 8);
    // The camera turns: what the picture before knew comes along, so the lamp is where it was in the world.
    look.target = {1.5f, 0, 0};
    light.prepare(stage, jobs);
    const auto turned = shot(), later_ = shot(20);
    print("pixels that change after a turn", changed(turned, later_, 12));
    CHECK(changed(turned, later_, 12) < area / 50);
    begin(4, 0), stage.sun = {0, 1, .01f}, stage.zenith = stage.horizon = stage.ground = 0x000000;
    put({0, 0, 12}, {60, 60, 1}, 0x000000u);
    post.fog = .05f, post.fogLight = 1;
    const auto open = newShot(20);
    put({-10, 12, 0}, {20, 1, 40}, 0x000000u);
    const auto roof = newShot(40);
    print("fog in the sun", pixel(open, -.5f), pixel(open, .5f), "with a roof to the left", pixel(roof, -.5f), pixel(roof, .5f));
    CHECK(pixel(open, -.5f) > pixel(without, -.5f) + 20 && pixel(roof, -.5f) - pixel(without, -.5f) < (pixel(open, -.5f) - pixel(without, -.5f)) / 2 && std::abs(pixel(roof, .5f) - pixel(open, .5f)) < 12);
}
// The light in the fog also shows in a monitor and in flat water. In both, the lamp is where its mirror image is.
void Tests::fogLightMirrored() {
    begin(0, 0), stage.zenith = stage.horizon = stage.ground = 0x000000;
    put({0, 0, 4}, {4, 3, .1f}, 0u).transform.rotation.y = pi;
    stage.objects[0].components = {{.type = "Monitor", .values = {{"kind", 1}, {"pixels", 1024}}}};
    put({0, 0, -12}, {60, 60, 1}, 0x000000u);
    stage.lights = {{.position = {.8f, 0, -3}, .intensity = 60, .range = 4}};
    look = {.eye = {0, 0, 0}, .target = {0, 0, 4}, .fov = 50};
    post.fog = .05f;
    Physics physics(stage);
    Components parts(physics);
    light.prepare(stage, jobs);
    auto picture = [&](float shine) {
        post.fogLight = shine;
        Picture p;
        for (int i = 0; i < 20; i++) {
            light.meshes(parts.meshes());
            uint16_t view = 10;
            const auto poses = stage.matrices();
            for (auto& s : parts.screens(look, 1))
                view = light.monitor(s.image, stage, poses, s.camera, s.width, s.height, post, view);
            light.render(stage, poses, look, sizePx, sizePx, post, view, target.buffer.idx);
            p = target.read();
        }
        light.meshes({});
        return p;
    };
    auto brightest = [](const Picture& a, const Picture& b) { // Where the light adds the most.
        int most = 0, x = 0, y = 0;
        for (int i = 0; i < area; i++)
            if (const int more = a[size_t(i) * 4] - b[size_t(i) * 4]; more > most)
                most = more, x = i % sizePx, y = i / sizePx;
        return std::array{most, x, y};
    };
    const auto none = picture(0), glow = picture(1);
    const auto seen = brightest(glow, none);
    const float across = .8f / 10.9f / std::tan(25 * pi / 180); // The lamp seems to be 10.9 m away.
    print("light of the fog in a mirror", seen[0], "at", seen[1], seen[2], "and not", (1 + across) * half);
    CHECK(seen[0] > 30 && std::abs(seen[1] - (1 + across) * half) < 14 && std::abs(seen[2] - half) < 14);
    // Water, with the lamp over it and behind the upper edge of the picture.
    begin(0, .5f), stage.zenith = stage.horizon = stage.ground = 0x000000;
    auto& lake = put({0, -2, 10}, {60, 2, 60}, 0x000000u);
    lake.material.roughness = .03f, lake.cast = false, lake.components = {{"Water", {{"height", 0}, {"length", 4}}}};
    stage.lights = {{.position = {0, 6, 14}, .intensity = 200, .range = 4}};
    look = {.eye = {0, 2, 0}, .target = {0, -1, 7}, .fov = 40};
    post.fog = .05f;
    light.graphics({.reflections = 3});
    auto over = [&](float shine) {
        post.fogLight = shine;
        light.prepare(stage, jobs);
        return newShot(20);
    };
    const auto dark = over(0), bright = over(1);
    const auto wet = brightest(bright, dark);
    print("light of the fog in water", wet[0], "at", wet[1], wet[2]);
    CHECK(wet[0] > 15 && std::abs(wet[1] - half) < 8 && std::abs((bgfx::getCaps()->originBottomLeft ? sizePx - 1 - wet[2] : wet[2]) - 103) < 8);
    light.graphics({});
}
// Big pixels are squares of one color. An old television has black corners and lines.
void Tests::oldScreens() {
    begin(3.4f, 1, false);
    put({}, {2, 2, 2}, 0xc04020u).transform.rotation = {.5f, .6f, 0};
    const auto fine = newShot();
    post.rows = 16;
    const auto big = shot();
    auto uneven = [](const Picture& p) { // Pixels unlike the first one of their square of 8 x 8.
        int n = 0;
        for (int y = 0; y < sizePx; y++)
            for (int x = 0; x < sizePx; x++)
                n += std::abs(p[size_t(y * sizePx + x) * 4] - p[size_t(y / 8 * 8 * sizePx + x / 8 * 8) * 4]) > 3; // The noise against bands changes 1.
        return n;
    };
    post.rows = 0, post.screen = 1;
    const auto old = shot();
    print("pixels unlike their square without/with big pixels", uneven(fine), uneven(big), "corner without/with an old television", at(fine, .004f, .004f, 2), at(old, .004f, .004f, 2), "pixels that change", changed(fine, old));
    CHECK(uneven(fine) > 300 && uneven(big) == 0 && changed(fine, big) > 100);
    CHECK(at(fine, .004f, .004f, 2) > 40 && at(old, .004f, .004f, 2) == 0 && changed(fine, old) > area / 4);
}
// In water, far things go over into its color.
void Tests::underwater() {
    begin(3.4f, 1, false);
    put({0, 0, 20}, {60, 60, 1}, 0xff2020u);
    const auto dry = newShot();
    put({0, -5, 0}, {100, 20, 100}, 0x2050ffu).components = {{"Water", {{"clear", 4}, {"height", 0}}}};
    const auto wet = newShot();
    print("red and blue of a wall in air/in water", pixel(dry, 0, 0), pixel(dry, 0, 2), "/", pixel(wet, 0, 0), pixel(wet, 0, 2));
    CHECK(pixel(dry, 0, 0) > pixel(dry, 0, 2) + 60 && pixel(wet, 0, 2) > pixel(wet, 0, 0) + 40);
}
// The ground under the plants of a terrain gets less of the sky, and all of it again when they go.
void Tests::naturalLight() {
    begin(0, 1, false), look = {.eye = {0, 1.5f, -6}, .target = {0, .4f, 0}};
    put({0, -100, 0}, {5, .3f, 5}, 0x303030u); // A crown 3 m over its foot, and hidden far below.
    stage.objects[0].visible = false;
    auto& foot = stage.objects[0];
    foot.model.clear(), foot.transform.scale = {1, 1, 1};
    for (float x : {-1.f, 0.f, 1.f})
        put({x, 3.5f, 0}, {.9f, 1, 4}, 0x303030u).parent = 0;
    auto land = std::make_shared<Terrain>(32, 64.f);
    land->kinds.push_back({.object = 0});
    auto& ground = put({}, {1, 1, 1}, 0xffffff);
    ground.model = "@terrain", ground.terrain = land;
    auto grow = [&](std::vector<Terrain::Plant> plants) {
        auto next = std::make_shared<Terrain>(*land);
        next->plants = std::move(plants), stage.objects.back().terrain = next;
    };
    auto mean = [&](const Picture& p) { // Of the ground in the middle.
        double sum = 0;
        for (int y = sizePx * 45 / 100; y < sizePx * 55 / 100; y++)
            for (int x = sizePx * 2 / 5; x < sizePx * 3 / 5; x++)
                sum += p[size_t(y * sizePx + x) * 4 + 1];
        return sum / (sizePx / 5 * (sizePx * 55 / 100 - sizePx * 45 / 100));
    };
    auto settled = [&] { // The light comes some pictures later. It is there when nothing changed for a second.
        auto last = newShot();
        for (int still = 0, i = 0; still < 60 && i < 1500; i++) {
            Sleep(16);
            auto next = shot();
            still = changed(last, next, 0) ? 0 : still + 1, last = std::move(next);
        }
        return last;
    };
    const std::vector<Terrain::Plant> wood{{0, 0, 0, 1, 0}, {0, 4, 0, 1, 0}, {4, 0, 0, 1, 0}, {-4, 0, 0, 1, 0}, {0, -4, 0, 1, 0}};
    grow(wood);
    const double old = mean(settled());
    stage.look.natural = 32;
    const double shade = mean(settled());
    light.plantLimit(1);
    const double one = mean(settled());
    light.plantLimit(Terrain::mostPlants);
    look.eye = {6, 1.5f, 0}; // From the side, the same place is as dark.
    const double side = mean(settled());
    look.eye = {0, 1.5f, -6};
    grow({});
    const double open = mean(settled());
    stage.look.natural = 0;
    const double bare = mean(settled());
    print("ground under plants without/with natural light, one plant, from the side, no plants with/without", old, shade, one, side, open, bare);
    CHECK(std::pow(shade / old, 2.2) < .8 && one > shade + 4 && one < open - 4 && std::abs(side - shade) < 6 && std::abs(open - bare) < .1 * bare);
    // A closed room with thin walls is dark up to its corners, where the nearest point of the light is outside.
    begin(0, 1, false), look = {.eye = {1, 1.6f, 2.5f}, .target = {4, 1.2f, -3}, .fov = 70};
    for (auto& [at, size] : std::initializer_list<std::pair<Vec3, Vec3>>{{{3, -.1f, 0}, {6.2f, .2f, 6.2f}}, {{3, 3, 0}, {6.2f, .1f, 6.2f}}, {{0, 1.5f, 0}, {.1f, 3, 6}}, {{6, 1.5f, 0}, {.1f, 3, 6}}, {{3, 1.5f, -3}, {6, 3, .1f}}, {{3, 1.5f, 3}, {6, 3, .1f}}})
        put(at, size, 0xffffffu);
    auto lit = [](const Picture& p) { return count([](auto* c) { return c[1] > 30; }, p); };
    const int before = lit(settled());
    stage.look.natural = 32;
    const int closed = lit(settled());
    print("pixels with light in a closed room without/with natural light", before, closed);
    CHECK(before > sizePx * sizePx / 2 && closed < sizePx * sizePx / 50);
}
// Plants bend away from who stands between them.
void Tests::plants() {
    begin(3.4f, 1, false), look = {.eye = {0, 1.2f, -6}, .target = {0, 1, 0}};
    put({0, -100, 0}, {.2f, 2, .2f}, 0xffffffu);
    auto land = std::make_shared<Terrain>(32, 16.f);
    land->kinds.push_back({.object = 0, .sway = .2f});
    for (int i = 0; i < 24; i++)
        land->plants.push_back({(float(i) - 11.5f) * .3f, 0, 0, 1, 0});
    auto& ground = put({}, {1, 1, 1}, 0xffffff);
    ground.model = "@terrain", ground.terrain = land;
    const auto alone = newShot(2);
    light.push({{0, 0, 0, 1.5f}});
    const auto parted = shot(2);
    light.push({});
    const auto back = shot(2);
    auto differs = [](const Picture& a, const Picture& b) { return changed(a, b, 12); };
    print("pixels that change when someone stands in plants/is gone", differs(alone, parted), differs(alone, back));
    CHECK(differs(alone, parted) > sizePx && differs(alone, back) == 0);
    // Dark roots: the foot of plants is darker and their top is not, and so is the terrain under them. Many shades: they get different colors.
    auto darker = [&](const auto& a, const auto& b, bool upper) { // Pixels of b in one half of the picture. -1: one is brighter.
        int n = 0;
        const size_t from = upper != bgfx::getCaps()->originBottomLeft ? 0 : a.size() / 2;
        for (size_t i = from; i < from + a.size() / 2; i += 4)
            if (b[i] > a[i] + 2)
                return -1;
            else
                n += b[i] + 12 < a[i];
        return n;
    };
    auto& plant = stage.objects[0].material;
    plant.roots = .5f;
    const auto rooted = shot(2);
    print("pixels that dark roots change above/below", darker(alone, rooted, true), darker(alone, rooted, false));
    CHECK(darker(alone, rooted, true) == 0 && darker(alone, rooted, false) > 100);
    plant.roots = 0, plant.shades = 1;
    CHECK(differs(alone, shot(2)) > 100);
    plant.shades = 0;
    look.eye = {0, 8, -.1f}, look.target = {0, 0, 0};
    for (int cells : {32, 64}) { // The second one has another size: its texture is made again.
        auto bare = std::make_shared<Terrain>(cells, 16.f);
        bare->kinds = land->kinds, bare->plants = land->plants;
        bare->kinds[0].distance = 1; // Too far away to be drawn: only the ground is left.
        ground.terrain = bare, plant.roots = 0;
        const auto before = shot(2);
        plant.roots = .5f;
        const auto under = shot(2);
        auto none = std::make_shared<Terrain>(*bare);
        none->plants.clear(), ground.terrain = none;
        const auto cleared = shot(2);
        print("ground under dark roots", cells, "cells:", darker(before, under, true) + darker(before, under, false), "without the plants", differs(before, cleared));
        CHECK(darker(before, under, true) >= 0 && darker(before, under, false) > 50 && differs(before, cleared) == 0);
    }
    // Grass that stands on the terrain as an object darkens all of its square. Without blades only the ground is left.
    auto& grass = put({}, {1, 1, 1}, 0xffffff);
    grass.model = asset("grass.glb#mesh0.0");
    light.grass({.density = 0}, 0, false);
    const auto before = newShot(2);
    grass.material.roots = .1f;
    const auto under = shot(2);
    grass.visible = false;
    const auto hidden = differs(before, shot(2));
    print("ground under grass with dark roots", darker(before, under, true) + darker(before, under, false), "hidden", hidden);
    CHECK(darker(before, under, true) > 500 && darker(before, under, false) > 500 && hidden == 0);
    light.grass({}, 0, false);
}
// Cut out: half of a red card is not there. That half shows the wall behind it, and casts no shadow on it.
void Tests::cutOut() {
    auto reds = [](const Picture& p) { return count([](auto* c) { return c[0] > c[1] + 50; }, p); };
    auto darks = [](const Picture& p) { return count([](auto* c) { return c[0] < 90 && c[1] < 90; }, p); };
    auto isHalf = [](int part, int whole) { return whole > 300 && part > whole * .4f && part < whole * .6f; };
    begin(3.4f, .05f), stage.sun = {-.7f, .02f, -1}, look.eye = {0, 0, -5};
    put({0, 0, 3}, {20, 20, .1f}, 0xffffffu);
    auto& card = put({-.8f, 0, 0}, {1.6f, 1.6f, 1.6f}, 0xffffffu);
    card.model = "@sheet", card.material.texture = file("half.png", paint([](int x, int) { return std::array{1.f, 0.f, 0.f, x < 32 ? 0.f : 1.f}; }));
    light.prepare(stage, jobs);
    for (bool lamp : {false, true}) {
        if (lamp)
            stage.sunlight = 0, stage.lights = {{.type = Light::Type::Point, .position = {-3, 0, -3}, .color = 0xffffff, .intensity = 90, .range = 60, .shadows = true}};
        for (bool first : {false, true}) { // With SSAO the depth is drawn first.
            post.ssao = first;
            card.material.cutout = 0;
            const auto whole = shot(2);
            card.material.cutout = .5f;
            const auto part = shot(2);
            print("a card and its half, red", reds(whole), reds(part), "shadow", darks(whole), darks(part));
            CHECK(isHalf(reds(part), reds(whole)) && isHalf(darks(part), darks(whole)));
        }
    }
    post.ssao = false, stage.lights.clear(), stage.sunlight = 1;
    // Its back is as bright as a front that faces the light.
    stage.shadows = false, card.material.cutout = .5f;
    auto ofCard = [](auto* c) { return c[0] > c[1] + 50 ? c[0] : 0; };
    const int front = brightest(shot(2), ofCard);
    card.transform.rotation = {0, pi, 0};
    const int behind = brightest(shot(2), ofCard);
    card.transform.rotation = {};
    print("brightness of the front and the back of a card", front, behind);
    CHECK(front > 100 && std::abs(front - behind) < 30);
    // The picture of it for far away has the same hole.
    card.details = {{DetailStep::Show::Impostor, .9f}};
    look.eye = {-.8f, 0, -4}, look.target = {-.8f, 0, 0}, look.fov = 90;
    const int pictured = reds(shot(3)), flat = int(stats.impostors), few = int(stats.triangles);
    card.details[0].below = light.detailOf(1).size; // At the limit both are drawn, and each has a part of the pixels.
    const int changing = reds(shot(3)), alsoFlat = int(stats.impostors), drawn = int(stats.triangles);
    card.material.cutout = 0;
    const int whole = reds(shot(3));
    print("red of a card/with a hole/as a picture/on the way to it", whole, pictured, changing, "triangles as a picture/on the way", few, drawn);
    CHECK(flat == 1 && isHalf(pictured, whole) && isHalf(changing, whole) && alsoFlat == 1 && drawn > few);
    card.details.clear();
    // Nothing is left of a picture that is see-through everywhere: also of a character with bones.
    card.material.texture = file("none.png", paint([](int, int) { return std::array{1.f, 0.f, 0.f, 0.f}; })), card.material.cutout = .5f, stage.shadows = true;
    card.visible = false;
    const auto empty = newShot(2);
    card.visible = true;
    CHECK(changed(empty, shot(2)) == 0);
    RigSkin skin;
    skin.vertices = readModel("@box");
    skin.nodes = {0}, skin.binds = {Matrix{}};
    skin.joints.assign(skin.vertices.size(), {}), skin.weights.assign(skin.vertices.size(), {1, 0, 0, 0});
    light.setSkin("@boned", skin);
    const Matrix rest;
    light.poseMesh("@posed box", "@boned", std::span(&rest, 1));
    card.model = "@posed box", card.material.cutout = 0;
    const auto boned = changed(empty, shot(2));
    card.material.cutout = .5f;
    const auto holed = changed(empty, shot(2));
    print("pixels of a character without/with holes", boned, holed);
    CHECK(boned > 100 && holed == 0);
}
// Fur: hairs stand out of a ball and of a character, a shorter one has fewer, and far away there are none.
void Tests::fur() {
    begin(3.4f, .4f), stage.shadows = false, stage.zenith = stage.horizon = stage.ground = 0x4040ff, look.eye = {0, 0, -5}, look.target = {};
    auto& ball = put({}, {1, 1, 1}, 0xff4020u);
    ball.model = "@sphere";
    auto reds = [](const Picture& p) { return count([](auto* c) { return c[0] > c[2]; }, p); };
    light.prepare(stage, jobs);
    RigSkin skin;
    skin.vertices = readModel("@sphere");
    skin.nodes = {0}, skin.binds = {Matrix{}};
    skin.joints.assign(skin.vertices.size(), {}), skin.weights.assign(skin.vertices.size(), {1, 0, 0, 0});
    light.setSkin("@ball with bones", skin);
    const Matrix rest;
    light.poseMesh("@posed ball", "@ball with bones", std::span(&rest, 1));
    for (bool bones : {false, true}) {
        ball.model = bones ? "@posed ball" : "@sphere";
        for (bool first : {false, true}) { // With SSAO the depth is drawn first.
            post.ssao = first;
            int seen[3];
            uint32_t draws[3];
            for (int i = 0; i < 3; i++)
                ball.material.fur = float(i) * .1f, seen[i] = reds(shot(2)), draws[i] = stats.draws;
            print("a ball without fur, with short and with long hairs", seen[0], seen[1], seen[2], "draws", draws[0], draws[1], draws[2]);
            CHECK(seen[0] > 100 && seen[1] > seen[0] * 1.1f && seen[2] > seen[1] * 1.1f && draws[1] >= draws[0] + 4 && draws[2] >= draws[1]);
            ball.material.fur = .005f;
            shot(2);
            CHECK(stats.draws == draws[0]); // Thinner than a pixel.
        }
    }
}
// Background loading: nothing is drawn before poll uploads it, then everything is.
void Tests::loading() {
    beginBeacon();
    Lighting fresh(runtime / "shaders");
    auto load = [&] { // Until all is there.
        for (int i = 0; i < 2000 && fresh.poll(); i++)
            Sleep(1);
    };
    auto shows = [&](uint32_t objects, uint32_t missing) {
        drawn(fresh);
        return stats.objects == objects && stats.loading == missing;
    };
    fresh.request(stage, jobs);
    CHECK(shows(0, 3));
    load();
    CHECK(!fresh.pending() && fresh.failures().empty());
    CHECK(shows(3, 0));
    put({}, {1, 1, 1}, 0xffffff).model = "absent-model.obj";
    fresh.request(stage, jobs);
    load();
    CHECK(fresh.failures().contains("absent-model.obj"));
    CHECK(shows(3, 1));
    CHECK(throws<std::runtime_error>([&] { fresh.prepare(stage, jobs); }));
    stage.objects.pop_back();
    // Hot reload: a changed file is reloaded, a broken one is reported, a fixed one recovers.
    const auto texture = folder / "reload.ppm";
    const auto grid = readFile(asset("grid.ppm"));
    write(texture, grid);
    stage.objects[1].material.texture = texture.string();
    fresh.prepare(stage, jobs);
    CHECK(fresh.failures().empty() && fresh.reload(stage, jobs) == 0);
    int bump = 0;
    auto rewrite = [&](const std::string& bytes, size_t reloaded = 1) {
        write(texture, bytes);
        fs::last_write_time(texture, fs::last_write_time(texture) + std::chrono::seconds(++bump * 5));
        CHECK(fresh.reload(stage, jobs) == reloaded);
        load();
    };
    rewrite(std::string("P6 1 1 255\n\xff\0\0", 14));
    CHECK(fresh.failures().empty());
    rewrite("not an image");
    CHECK(fresh.failures().contains(texture.string()));
    CHECK(shows(3, 0)); // Falls back to white.
    rewrite(std::string("P6 1 1 255\n\0\xff\0", 14));
    CHECK(fresh.failures().empty() && !fresh.pending());
    rewrite(grid);
    stage.environment = texture.string();
    fresh.prepare(stage, jobs);
    CHECK(fresh.reload(stage, jobs) == 0);
    rewrite(grid, 2); // The object has it too.
    CHECK(fresh.failures().empty() && fresh.reload(stage, jobs) == 0);
}
// A stage with only this land.
Object ground(const Terrain& t) {
    Object o;
    o.model = "@terrain", o.material.roughness = 1, o.material.metallic = 0, o.terrain = std::make_shared<Terrain>(t);
    return o;
}
// Heights, layers and textures change the picture, and a changed part looks like a full upload.
void Tests::terrain() {
    begin(3.4f, .4f), look.eye = {0, 55, -35};
    Terrain t(64, 64);
    auto change = [&] {
        stage.objects = {ground(t)};
        return drawn();
    };
    stage.objects = {ground(t)}, light.prepare(stage, jobs);
    const auto level = change();
    CHECK(stats.queued == 4);
    t.apply({.x = 0, .z = 2, .radius = 14, .amount = 9});
    const auto hill = change();
    t.apply({.kind = Terrain::Brush::Kind::Paint, .x = 8, .z = 0, .radius = 14, .amount = 1, .layer = 3});
    const auto painted = change();
    t.layers[0].texture = asset("grid.ppm"), t.layers[0].color = 0xffffff;
    stage.objects = {ground(t)}, light.prepare(stage, jobs);
    const auto textured = drawn();
    Lighting whole(runtime / "shaders");
    whole.prepare(stage, jobs);
    print("changed pixels terrain hill/paint/texture", changed(level, hill), changed(hill, painted), changed(painted, textured));
    CHECK(changed(level, hill) > 300 && changed(hill, painted) > 300 && changed(painted, textured) > 2000);
    CHECK(changed(textured, drawn(whole)) == 0);
    float reach = 0;
    CHECK(light.pick(stage, stage.matrices(), {0, 50, 2}, {0, -1, 0}, &reach) == 0 && std::abs(reach - 41) < .01f);
}
// Large land has tiles by distance. It looks as the same land in small, without gaps, and also after a stroke.
void Tests::largeLand() {
    begin(3.4f, .4f), look = {.eye = {0, 75, -240}, .target = {0, 40, 0}};
    Terrain small(256, 512), large(512, 512);
    small.hills(5, 60, 90), small.paintBySlope();
    auto copy = [&](bool layers) {
        for (int z = 0; z <= 512; z++)
            for (int x = 0; x <= 512; x++) {
                large.heights[size_t(z * 513 + x)] = small.height(float(x) - 256, float(z) - 256);
                if (layers)
                    large.weights[size_t(z * 513 + x)] = std::as_const(small).weights[size_t(z / 2 * 257 + x / 2)];
            }
    };
    copy(true);
    auto show = [&](Lighting& l, const Terrain& land) {
        stage.objects = {ground(land)}, l.prepare(stage, jobs);
        return drawn(l);
    };
    for (auto* l : {&small, &large}) // One look for all, as the layers do not meet at the same points.
        l->layers[1] = l->layers[2] = l->layers[3] = l->layers[0];
    const auto one = show(light, small), two = show(light, large);
    for (auto* l : {&small, &large})
        l->apply({.x = 40, .z = -60, .radius = 60, .amount = 30});
    copy(false);
    const auto after = show(light, large);
    Lighting whole(runtime / "shaders");
    const auto anew = show(whole, large);
    print("large land: pixels that differ from the small/after a stroke/from a new one", changed(one, two), changed(two, after), changed(after, anew));
    CHECK(changed(one, two) < area / 25 && changed(two, after) > 1000 && changed(after, anew) == 0);
    // The time for the largest one.
    Terrain land(2048, 4096);
    land.hills(3, 120, 400);
    auto clock = [] { return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now().time_since_epoch()).count(); };
    auto from = clock();
    show(light, land);
    const double first = clock() - from;
    double most = 0;
    for (int i = 0; i < 10; i++) {
        from = clock();
        auto next = std::make_shared<Terrain>(*stage.objects[0].terrain);
        next->apply({.x = float(i * 10), .z = -1900, .radius = 60, .amount = 3});
        stage.objects[0].terrain = std::move(next);
        light.draw(stage, stage.matrices(), look, sizePx, sizePx);
        most = std::max(most, clock() - from);
        bgfx::frame();
    }
    print("2,048 cells: first picture/a stroke at most", first, most, "ms");
    CHECK(most < 30);
}
void Tests::layers() {
    begin(3.4f, .4f), look.eye = {0, 55, -35};
    auto show = [&](const Terrain& t, float x = 0) {
        stage.objects = {ground(t)}, stage.objects[0].transform.position.x = x;
        light.prepare(stage, jobs);
        return drawn();
    };
    // Layers that meet by height: bright stripes of the first come through the second. Then the same with the height in the alpha.
    Terrain two(32, 64);
    for (size_t i = 0; i < two.weights.size(); i++)
        if (i % 33 > 16)
            two.weights[i] = {128, 127, 0, 0};
    two.layers[0].color = {1, 0, 0}, two.layers[1].color = {0, 1, 0}, two.layers[0].tile = 16;
    for (bool alpha : {false, true}) {
        two.layers[0].texture = file(alpha ? "stripes-alpha.png" : "stripes.png", paint([&](int x, int) {
            const float dark = x < 32 ? .394f : 1, color = alpha ? 1 : dark;
            return std::array{color, color, color, alpha ? dark : 1};
        }));
        two.blend = 0;
        const auto fade = show(two);
        two.blend = 1;
        const auto meet = show(two);
        // The red pixels with some green in the half that has both, and those of the other half that changed.
        auto mixed = [](auto* c) { return c[1] > 60; };
        auto red = [](auto* c) { return c[0] > c[1] * 3 / 2; };
        const int both = count(mixed, fade), before = count([&](auto* a) { return mixed(a) && red(a); }, fade);
        const int after = count([&](auto* a, auto* b) { return mixed(a) && red(b); }, fade, meet);
        const int alone = count([](auto* a, auto* b) { return a[0] > 60 && a[1] < 20 && std::abs(a[0] - b[0]) > 3; }, fade, meet);
        print("red where two layers fade/meet by height", before, after, "of", both, "changes in the layer alone", alone);
        CHECK(both > 1000 && before < both / 50 && after > both / 4 && after < both * 3 / 4 && alone == 0);
    }
    // A step of one copy of the texture to the side gives the same picture, but not when the layer hides its repeats.
    Terrain wide(32, 512);
    wide.layers[0] = {0xffffff, file("spots.png", paint([](int x, int y) {
        const float color = x < 24 && y < 24 ? .158f : 1;
        return std::array{color, color, color, 1.f};
    })), 8};
    light.graphics({.noise = 0});
    auto brightness = [](const Picture& p) { return count([](auto* c) { return c[0]; }, p) / double(area); };
    const auto first = show(wide);
    const auto same = changed(first, show(wide, 8));
    wide.layers[0].vary = true;
    const auto one = show(wide);
    const auto other = changed(one, show(wide, 8));
    print("pixels that differ one copy further/with hidden repeats", same, other, "brightness", brightness(first), brightness(one));
    CHECK(same < 100 && other > 2000 && std::abs(brightness(first) - brightness(one)) < brightness(first) * .05);
    light.graphics({});
}
// Layers of terrain with their own bumps and roughness. What is raised is bright on the side of the sun, as on a box.
void Tests::layerBumps() {
    // A dome in the middle of the picture. Green points up in the picture, as in glTF.
    const auto dome = file("dome.png", paint([](int x, int y) {
        const float dx = (float(x) - 31.5f) / 24, dy = (float(y) - 31.5f) / 24, r = dx * dx + dy * dy;
        const float nx = r < 1 ? dx * .8f : 0, ny = r < 1 ? -dy * .8f : 0, nz = std::sqrt(1 - nx * nx - ny * ny);
        return std::array{nx * .498f + .502f, ny * .498f + .502f, nz * .498f + .502f, 1.f};
    }));
    begin(3, .1f, false), light.graphics({.noise = 0}), look = {.eye = {0, 9, 0}, .target = {0, 0, 0}, .up = {0, 0, 1}, .fov = 50};
    Terrain t(32, 32);
    for (auto& l : t.layers)
        l.color = 0x808080, l.tile = 8;
    auto show = [&](Vec3 sun, bool box) {
        stage.sun = unit(sun), stage.objects.clear();
        if (box) {
            auto& o = put({4, -.5f, 4}, {8, 1, 8}, 0x808080);
            o.material.normal = dome, o.material.roughness = .9f, o.material.metallic = 0;
        } else {
            auto o = ground(t);
            o.material.roughness = .9f, o.material.metallic = 0, stage.objects.push_back(o);
        }
        light.prepare(stage, jobs);
        return shot(2);
    };
    t.layers[0].normal = dome;
    look.eye.x = look.target.x = 4, look.eye.z = look.target.z = 4; // The middle of a copy.
    for (bool box : {false, true})
        for (Vec3 sun : {Vec3{1, .7f, 0}, Vec3{-1, .7f, 0}, Vec3{0, .7f, 1}, Vec3{0, .7f, -1}}) {
            const auto p = show(sun, box);
            // Where the sides are in the picture, from the camera.
            const auto view = [&](Vec3 place) {
                const Vec3 ahead{0, -1, 0}, up{0, 0, 1}, right = cross(up, ahead);
                const Vec3 to = place - look.eye;
                const float away = dot(to, ahead) * std::tan(25 * 3.14159f / 180);
                return at(p, .5f + dot(to, right) / away / 2, .5f + (bgfx::getCaps()->originBottomLeft ? 1 : -1) * dot(to, up) / away / 2);
            };
            const Vec3 side{sun.x * 1.8f, 0, sun.z * 1.8f}, middle{4, 0, 4};
            const int toward = view(middle + side), from = view(middle - side);
            print(box ? "box" : "terrain", "sun", sun.x, sun.z, "toward it", toward, "away", from);
            CHECK(toward > from + 40);
        }
    // Even maps change nothing.
    t.layers[0].normal.clear();
    const auto none = show({.5f, 1, 0}, false);
    t.layers[0].normal = file("even.png", paint([](int, int) { return std::array{.502f, .502f, 1.f, 1.f}; }));
    t.layers[0].surface = file("white.png", paint([](int, int) { return std::array{1.f, 1.f, 1.f, 1.f}; }));
    CHECK(changed(none, show({.5f, 1, 0}, false), 2) == 0);
    // Two layers of one color, and only their roughness differs: one of them has a bright spot where the sun mirrors.
    for (size_t i = 0; i < t.weights.size(); i++)
        t.weights[i] = i % 33 > 16 ? std::array<uint8_t, 4>{0, 255, 0, 0} : std::array<uint8_t, 4>{255, 0, 0, 0};
    t.layers[0].normal.clear(), t.layers[1].surface = file("smooth.png", paint([](int, int) { return std::array{1.f, .25f, 0.f, 1.f}; }));
    look = {.eye = {0, 4, -6}, .target = {0, 0, 0}};
    auto brightestOf = [&](const Picture& p, int from, int to) { return brightest(columns(p, from, to), green); };
    auto differ = [&] { // Between the two halves.
        const auto p = show({0, 4, 6}, false);
        return std::abs(brightestOf(p, 0, sizePx * 45 / 100) - brightestOf(p, sizePx * 55 / 100, sizePx));
    };
    const int with = differ();
    t.layers[1].surface.clear();
    const int without = differ();
    print("two layers of one color differ by, with/without the roughness of one of them", with, without);
    CHECK(with > 30 && without < 4);
    light.graphics({});
}
// PostSettings::exact: a fine checker of black and white is as bright far away as near, and off it is as before.
void Tests::trueDistance() {
    begin(3, 0, false), stage.sun = {0, 1, 0}, light.graphics({.noise = 0}), look = {.eye = {0, 40, -.1f}, .target = {0, 0, 0}, .fov = 20};
    auto& floor = put({0, -.5f, 0}, {40, 1, 40}, 0xffffffu);
    floor.material.roughness = 1, floor.material.metallic = 0, floor.material.detail = 0;
    floor.material.sides = .5f, floor.material.texture = file("checker.png", paint([](int x, int y) { const float v = float((x + y) % 2); return std::array{v, v, v, 1.f}; }));
    const int old = pixel(newShot(2), 0);
    stage.look.exact = true;
    const int far_ = pixel(newShot(2), 0);
    stage.objects[0].material.texture.clear(), stage.objects[0].material.color = {.5f, .5f, .5f}; // Half of the light.
    const int half = pixel(newShot(2), 0);
    print("a checker from afar before/now, and half of the light", old, far_, half);
    CHECK(std::abs(far_ - half) <= 2 && old < half - 15);
    // A mirror with bumps too small to see is dull. Even ones, and an even map, stay as smooth.
    begin(0, 1, false), stage.zenith = {0, 0, 0}, stage.ground = {0, 0, 0}, stage.horizon = {1, 1, 1}, look = {.eye = {0, 6, -.1f}, .target = {0, 0, 0}, .fov = 40};
    auto& plate = put({0, -.5f, 0}, {40, 1, 40}, 0xffffffu);
    plate.material.metallic = 1, plate.material.roughness = .1f, plate.material.normalScale = 1;
    auto shine = [&](const std::string& map, bool exact) {
        stage.objects[0].material.normal = map, stage.objects[0].material.sides = 0, stage.look.exact = exact;
        return pixel(newShot(2), 0);
    };
    const auto even = file("flat.png", paint([](int, int) { return std::array{.502f, .502f, 1.f, 1.f}; }));
    CHECK(shine(even, true) == shine(even, false));
    light.graphics({});
}
// Material::soak: what takes up water gets dark and stays dull, the other gets smooth. Walls have no pools, and nothing is wet under a roof.
void Tests::soaking() {
    begin(2, .4f), stage.sun = {1, .8f, -.6f}, look = {.eye = {0, 1.7f, 0}, .target = {0, -1, 3}, .fov = 70}; // Only what the map from above has.
    put({}, {40, .2f, 40}, 0x808080).material.roughness = .8f;
    put({0, 60, 0}, {60, .2f, 60}, 0x808080);
    auto show = [&](float soak, float wet, bool roof = false, float roughness = .8f) {
        stage.objects[0].material.soak = soak, stage.objects[0].material.roughness = roughness, stage.objects[0].material.metallic = 0;
        stage.objects[1].transform.position.y = roof ? 6.f : -60.f;
        return under({.wet = wet});
    };
    auto mean = [](const Picture& p) { return count([](auto* c) { return c[1]; }, columns(p, sizePx / 3, sizePx * 2 / 3)) / double(area / 3); };
    CHECK(changed(show(.8f, 0), show(0, 0), 0) == 0); // Dry: no difference.
    const double dry = mean(show(.8f, 0)), wood = mean(show(.9f, .3f)), road = mean(show(.1f, .3f));
    print("dry/a little rain on wood/on asphalt", dry, wood, road);
    CHECK(wood < road - 4 && road < dry);
    const int covered = changed(show(.8f, 1, true), show(.8f, 0, true)), coveredOld = changed(show(0, 1, true), show(0, 0, true)), apart = changed(show(.8f, 1), show(0, 1));
    print("pixels that rain changes under a roof with/without soak", covered, coveredOld, "and that soak changes in the open", apart);
    CHECK(covered == 0 && coveredOld == 0 && apart > 500);
    stage.objects.clear();
    put({0, 0, 4}, {40, 40, 1}, 0x808080).material.roughness = .8f, put({0, -90, 0}, {1, 1, 1}, 0x808080);
    look = {.eye = {0, 0, -6}};
    const auto wall = show(.1f, 1), wallMore = show(.1f, .99f);
    CHECK(changed(wall, wallMore, 3) == 0); // A pool would begin here and there.
}
// PostSettings::fogShade: fog below a wide roof is darker than in the open, by as much as the light of the sky that is missing there.
void Tests::fogShade() {
    begin(0, 1, false), stage.zenith = stage.horizon = stage.ground = 0xa0a0a0, look = {.eye = {0, 1.5f, -14}, .target = {0, 1.5f, 20}, .farPlane = 200};
    put({0, -.5f, 0}, {80, 1, 80}, 0x303030);
    put({0, 4, 8}, {24, .5f, 30}, 0x303030), put({0, 2, 23}, {24, 4, .5f}, 0x303030);
    post.fog = .06f, post.fogHeight = 60, stage.look.natural = 32;
    auto settled = [&](float part) {
        post.fogShade = part;
        auto last = newShot();
        for (int still = 0, i = 0; still < 40 && i < 900; i++) {
            Sleep(16);
            auto next = shot();
            still = changed(last, next, 1) ? 0 : still + 1, last = std::move(next);
        }
        return pixel(last, 0);
    };
    const int bright = settled(0), shaded = settled(1);
    stage.look.natural = 0;
    const int old = settled(1);
    print("fog in a deep porch without/with its shade, and without natural light", bright, shaded, old);
    CHECK(shaded < bright - 25 && shaded > 0 && old >= bright);
}
// PostSettings::adapt: the exposure follows slowly, and after a cut it is right at once.
void Tests::exposureCut() {
    begin(3, .3f), put({0, 0, 3}, {40, 40, 1}, 0xffffffu);
    post.adapt = 1;
    auto wait = [&] {
        for (int i = 0; i < 60; i++)
            Sleep(33), shot();
        return pixel(shot(), 0);
    };
    light.prepare(stage, jobs);
    wait();
    stage.sunlight = .1f, stage.ambient = .02f;
    const int slow = pixel(newShot(3), 0);
    light.cut();
    const int cut = pixel(shot(3), 0), settled = wait();
    print("a dark place at once/after a cut/after 2 s", slow, cut, settled);
    CHECK(std::abs(cut - settled) <= 4 && slow < settled - 10);
}
// Fine lines stand out more with each level, also after FXAA, and what is even stays as it is.
void Tests::sharpness() {
    begin(0, 1, false), stage.zenith = stage.horizon = stage.ground = 0x808080;
    look.eye = {0, 0, -3};
    light.setImage("@test lines", paint([](int x, int) { // Even on the left, lines on the right.
        const float v = x < 32 ? .3f : x % 2 ? .4f : .2f;
        return std::array{v, v, v, 1.f};
    }));
    put({}, {8, 8, .1f}, 0xffffff).material.texture = "@test lines";
    std::vector<Picture> all;
    std::vector<int> range; // From the darkest to the brightest, in the part with lines.
    for (bool smooth : {false, true})
        for (int k = 0; k < 4; k++) {
            post.antialias = smooth, light.graphics({.sharp = k});
            const auto& p = all.emplace_back(newShot());
            int least = 255, most = 0;
            for (int x = half + 8; x < sizePx - 8; x++) {
                const int v = p[(size_t(half) * sizePx + size_t(x)) * 4];
                least = std::min(least, v), most = std::max(most, v);
            }
            range.push_back(most - least);
        }
    post.antialias = false, light.graphics({});
    print("the range of lines without sharpness and at each level", range[0], range[1], range[2], range[3], "after FXAA", range[4], range[5], range[6], range[7], "what is even", differ(columns(all[0], 8, half - 8), columns(all[3], 8, half - 8), 1));
    for (int k : {1, 2, 3, 5, 6, 7})
        CHECK(range[k] > range[k - 1]);
    CHECK(other(all[0], newShot()) == 0 && differ(columns(all[0], 8, half - 8), columns(all[3], 8, half - 8), 1) == 0);
}
// An orange line around what is marked, also behind others, and nothing in it or elsewhere.
void Tests::outline() {
    begin(0, 1, false), stage.zenith = stage.horizon = stage.ground = 0x808080;
    put({-1, 0, 0}, {1, 1, 1}, 0x4040c0), put({1.2f, 0, 0}, {1, 1, 1}, 0x4040c0), put({1.2f, 0, -1}, {1.6f, 1.6f, .1f}, 0x40c040);
    auto lines = [](const Picture& p, int from, int to) { return count([](auto* c) { return c[0] > 230 && c[1] > 100 && c[1] < 155 && c[2] < 30; }, columns(p, from, to)); };
    for (bool smooth : {false, true}) {
        post.antialias = smooth;
        const auto plain = newShot();
        light.mark({0});
        const auto left = shot();
        light.mark({1});
        const auto hidden = shot();
        light.mark({0, 1, 99});
        const auto both = shot();
        light.mark({});
        print("orange pixels: none", lines(plain, 0, sizePx), "the left one", lines(left, 0, half), lines(left, half, sizePx), "one behind a wall", lines(hidden, 0, half), lines(hidden, half, sizePx));
        CHECK(!lines(plain, 0, sizePx) && lines(left, 0, half) > 60 && !lines(left, half, sizePx) && !lines(hidden, 0, half) && lines(hidden, half, sizePx) > 60);
        CHECK(other(plain, left) == lines(left, 0, sizePx) && lines(both, 0, half) == lines(left, 0, half) && lines(both, half, sizePx) == lines(hidden, half, sizePx));
        CHECK(other(plain, shot()) == 0);
    }
    // A character: the line is around the pose that shows, not around the one of the file.
    stage = {}, stage.shadows = false, look = {.eye = {2.2f, 1.6f, -2.6f}, .target = {0, .9f, 0}};
    const auto rigged = asset("walker.glb");
    appendObjects(stage, importGltf(rigged));
    light.prepare(stage, jobs);
    std::vector<size_t> all;
    const auto nodes = Rig::load(rigged)->solve({{{"walk", 1, 0, true, .3f, 1}}});
    auto posed = [&](const std::vector<Matrix>& pose) {
        for (size_t i : all) {
            const auto model = stage.objects[i].model.substr(stage.objects[i].model.find(' ') + 1);
            const auto skin = RigSkin::load(model);
            if (!light.hasSkin(model))
                light.setSkin(model, skin);
            light.poseMesh("@marked " + model, model, skinBones(skin, pose));
        }
        const auto plain = shot();
        light.mark(all);
        const auto marked = shot();
        light.mark({});
        CHECK(other(plain, marked) == lines(marked, 0, sizePx) && lines(marked, 0, sizePx) > 100);
        return marked;
    };
    for (size_t i = 0; i < stage.objects.size(); i++)
        if (isRigModel(stage.objects[i].model))
            stage.objects[i].model = "@marked " + stage.objects[i].model, all.push_back(i);
    CHECK(all.size() == 2 && changed(posed(Rig::load(rigged)->solve({})), posed(nodes)) > 100);
}
int main(int argc, char** argv) {
    if (argc != 4)
        return 1;
    return withGraphics(argv[1], [&] {
        bgfx::RendererType::Enum available[bgfx::RendererType::Count];
        const auto count = bgfx::getSupportedRenderers(bgfx::RendererType::Count, available);
        for (uint8_t i = 0; i < count; ++i) {
            // Noop is bgfx's internal null device, never an AQUA renderer.
            CHECK(available[i] == bgfx::RendererType::Noop || available[i] == bgfx::RendererType::Direct3D12);
        }
        // A diagonal sliver beyond the upper right corner overlaps each plane separately.
        Matrix diagonal;
        diagonal.m[0] = 1; diagonal.m[1] = -1;
        diagonal.m[12] = diagonal.m[13] = 1.3f;
        Bounds strip{{0,0,.5f},{1,.01f,.1f}};
        CHECK(outside(strip,diagonal,Matrix{},false));
        diagonal.m[12] = diagonal.m[13] = 1;
        CHECK(!outside(strip,diagonal,Matrix{},false));
        Tests tests(argv[2], argv[3]);
        for (auto part : {&Tests::firstRenderer, &Tests::dressed, &Tests::shadowCasters, &Tests::crystal, &Tests::beaconMaps, &Tests::lampShadows, &Tests::beams, &Tests::plantShadows, &Tests::grading, &Tests::water, &Tests::flatLamp,
                          &Tests::weather, &Tests::clouds, &Tests::deepClouds, &Tests::cloudsInMirror, &Tests::particles, &Tests::frameGraph, &Tests::culling, &Tests::wall, &Tests::hills, &Tests::character, &Tests::faces, &Tests::shadowEnd, &Tests::shadowEdges, &Tests::towerShadow, &Tests::corners,
                          &Tests::mirror, &Tests::voxels, &Tests::graphics, &Tests::materials, &Tests::manyParts, &Tests::farSun, &Tests::surfaces, &Tests::bounces, &Tests::manyLamps, &Tests::rebuilt, &Tests::cardParticles, &Tests::steady, &Tests::cleanBlur,
                          &Tests::contactShadows, &Tests::twoFaces, &Tests::shinyFloor, &Tests::mist, &Tests::sight, &Tests::glass, &Tests::shadedSmoke, &Tests::redLight, &Tests::drawing, &Tests::fringes, &Tests::whites, &Tests::splitColors, &Tests::fogStart, &Tests::fogLight, &Tests::fogLightMirrored, &Tests::oldScreens, &Tests::underwater, &Tests::plants, &Tests::naturalLight,
                          &Tests::cutOut, &Tests::fur, &Tests::loading, &Tests::terrain, &Tests::largeLand, &Tests::layers, &Tests::layerBumps, &Tests::trueDistance, &Tests::soaking, &Tests::fogShade, &Tests::exposureCut, &Tests::sharpness, &Tests::outline})
            (tests.*part)();
    });
}
