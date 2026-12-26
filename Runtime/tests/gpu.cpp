#include <bgfx/bgfx.h>
#include <bx/math.h>
#include <engine/animation.hpp>
#include <engine/flat.hpp>
#include <engine/math.hpp>
#include <engine/studio.hpp>
#include <fstream>
#include <iostream>
#include <ranges>
#include <set>
#include <stdexcept>
#include <windows.h>
using namespace engine;
#define CHECK(x)                                                                                             \
    if (!(x))                                                                                                \
    throw std::runtime_error(#x)
constexpr uint16_t sizePx = 128;
void exercise(const char* root, std::filesystem::path runtime) {
    Renderer renderer(root);
    Vertex triangles[] = {{-1, -1, 0, ~0u}, {1, -1, 0, ~0u}, {0, 1, 0, ~0u}};
    bool invalid = false;
    try {
        renderer.upload(std::span(triangles, 2));
    } catch (const std::invalid_argument&) {
        invalid = true;
    }
    CHECK(invalid);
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
    auto rt = bgfx::createTexture2D(sizePx, sizePx, false, 1, bgfx::TextureFormat::RGBA8, BGFX_TEXTURE_RT);
    auto depth = bgfx::createTexture2D(sizePx, sizePx, false, 1, bgfx::TextureFormat::D32F, BGFX_TEXTURE_RT);
    bgfx::TextureHandle attachments[] = {rt, depth};
    auto fb = bgfx::createFrameBuffer(2, attachments, true);
    auto cpu = bgfx::createTexture2D(sizePx, sizePx, false, 1, bgfx::TextureFormat::RGBA8,
                                     BGFX_TEXTURE_BLIT_DST | BGFX_TEXTURE_READ_BACK);
    for (int i = 0; i < 4; i++)
        bgfx::setViewFrameBuffer(i, fb);
    scene.enqueue(renderer);
    CHECK(!renderer.release(custom));
    Camera camera;
    camera.clear = 0x101010ff;
    bool rejected = false;
    try {
        renderer.submit(0, sizePx, camera);
    } catch (const std::invalid_argument&) {
        rejected = true;
    }
    CHECK(rejected);
    auto stats = renderer.submit(sizePx, sizePx, camera);
    CHECK(stats.queued == 5 && stats.culled == 2 && stats.draws == 2 && stats.objects == 3 && !stats.dropped);
    std::vector<unsigned char> pixels(sizePx * sizePx * 4); // Heap: the test keeps many frames.
    bgfx::blit(4, {.handle = cpu}, {.handle = rt});
    uint32_t ready = bgfx::read({.handle = cpu}, pixels.data());
    for (int i = 0; i < 12; i++)
        if (bgfx::frame() >= ready)
            break;
    CHECK(renderer.release(custom) && !renderer.release(custom));
    CHECK(renderer.submit(sizePx, sizePx, camera).queued == 0);
    bgfx::frame();
    Lighting light(runtime / "shaders");
    Jobs jobs;
    Level level;
    Object floor;
    floor.transform.scale = {10, .4f, 10};
    floor.transform.position.y = -.2f;
    floor.body = Body::Fixed;
    floor.material.texture = (runtime / "assets/grid.ppm").string();
    Object crystal;
    crystal.model = (runtime / "assets/crystal.obj").string();
    crystal.body = Body::Dynamic;
    crystal.transform.position.y = 3;
    level.objects = {floor, crystal};
    light.prepare(level, jobs);
    {
        // A box above the camera can still shadow the floor ahead. Behind the
        // camera it remains inside the atlas, but its shadow misses every slice.
        Level probe;
        probe.sun = {0, 1, 0};
        probe.objects = {Object{}};
        Camera camera;
        auto cast = [&](float z) {
            probe.objects[0].transform.position = {0, 10, z};
            auto stats = light.draw(probe, probe.matrices(), camera, sizePx, sizePx);
            bgfx::frame();
            CHECK(stats.objects == 0);
            return stats.draws;
        };
        CHECK(cast(0) > 0);
        CHECK(cast(-10) == 0);
    }
    Physics sim(level);
    Camera c;
    c.eye = {1, 3, -5};
    c.target = {0, 1, 0};
    auto capture = [&] {
        auto poses = sim.matrices();
        auto stats = light.draw(level, poses, c, sizePx, sizePx);
        CHECK(stats.objects == 2 && (level.shadows ? stats.draws >= 4 : stats.draws == 2));
        std::vector<unsigned char> result(sizePx * sizePx * 4); // Heap: the test keeps many frames.
        bgfx::blit(4, {.handle = cpu}, {.handle = rt});
        auto completion = bgfx::read({.handle = cpu}, result.data());
        for (int i = 0; i < 12; i++)
            if (bgfx::frame() >= completion)
                return result;
        throw std::runtime_error("GPU timeout");
    };
    auto own = [](const std::string& name) { // The tests of all graphics APIs run at the same time, in one folder.
        return std::filesystem::absolute(std::string(bgfx::getRendererName(bgfx::getRendererType())) + "-" + name);
    };
    auto changed = [](const auto& a, const auto& b) {
        size_t count = 0;
        for (size_t i = 0; i < a.size(); i += 4)
            if (std::abs(int(a[i]) - int(b[i])) > 4)
                count++;
        return count;
    };
    float reach = 0;
    CHECK(light.pick(level, sim.matrices(), {0, 3, -4}, {0, 0, 1}, &reach) == 1 && reach > 0 && reach < 4);
    auto box = light.mesh("@box");
    CHECK(box && box->triangles == 12 && box->extent.x == .5f && !light.mesh("absent"));
    CHECK(!light.pick(level, sim.matrices(), {0, 5, -4}, {0, 0, 1}));
    auto falling = capture();
    for (int i = 0; i < 300; i++)
        sim.step(1.f / 120);
    auto settled = capture();
    level.shadows = false;
    auto unshadowed = capture();
    level.lights[0].intensity = 0;
    auto unlit = capture();
    level.objects[1].material.metallic = 1;
    level.objects[1].material.roughness = .15f;
    auto metal = capture();
    level.objects[0].material.texture.clear();
    light.prepare(level, jobs);
    auto plain = capture();
    std::cout << "changed pixels physics/shadow/light/metal/texture " << changed(falling, settled) << " "
              << changed(settled, unshadowed) << " " << changed(unshadowed, unlit) << " "
              << changed(unlit, metal) << " " << changed(metal, plain) << "\n";
    CHECK(changed(falling, settled) > 50 && changed(settled, unshadowed) > 10 &&
          changed(unshadowed, unlit) > 100 && changed(unlit, metal) > 30 && changed(metal, plain) > 100);
    {
        // Light list: each light type adds light, a short range removes it, and the spot cone limits it.
        // A shadow distance shorter than the camera's distance to the crystal removes its shadow.
        auto saved = level;
        level.sunlight = 0;
        level.shadows = false;
        level.lights.clear();
        auto dark = capture();
        Light sky;
        sky.type = Light::Type::Directional;
        sky.direction = {.3f, -1, .2f};
        sky.intensity = 2;
        level.lights = {sky};
        auto directional = capture();
        Light bulb;
        bulb.position = {0, 2.5f, 0};
        bulb.intensity = 20;
        level.lights = {bulb};
        auto point = capture();
        level.lights.clear();
        // Lamps of objects: the same light, for one picture. The nearest of many stay.
        std::vector<Light> street(20, bulb);
        for (int i = 0; i < 19; i++)
            street[i].position.x = 500.f + i;
        light.lamps(street);
        auto lamplit = capture(), after = capture();
        std::cout << "lamp not as the light/still on " << changed(point, lamplit) << " " << changed(dark, after) << "\n";
        CHECK(changed(point, lamplit) == 0 && changed(dark, after) == 0);
        level.lights = {bulb};
        level.lights[0].range = .5f; // Ends above the crystal and floor.
        auto shortRange = capture();
        Light spot = bulb;
        spot.type = Light::Type::Spot;
        spot.position = {0, 4, 0};
        spot.direction = {0, -1, 0};
        spot.inner = .1f;
        spot.outer = .2f;
        level.lights = {spot};
        auto narrow = capture();
        level.lights[0].inner = .9f;
        level.lights[0].outer = 1.2f;
        auto wide = capture();
        level = saved;
        level.shadows = true;
        auto shadowed = capture();
        level.shadowDistance = 2;
        auto clipped = capture();
        level.shadows = false;
        level.shadowDistance = 60;
        auto off = capture();
        CHECK(changed(shadowed, off) > 10); // Shadows are present inside the distance.
        level = saved;
        std::cout << "changed pixels directional/point/range/cone/distance " << changed(dark, directional) << " "
                  << changed(dark, point) << " " << changed(dark, shortRange) << " " << changed(narrow, wide) << " "
                  << changed(shadowed, clipped) << "\n";
        CHECK(changed(dark, directional) > 1000 && changed(dark, point) > 300 && changed(dark, shortRange) < 20 &&
              changed(narrow, wide) > 300 && changed(shadowed, clipped) > 10);
    }
    // Render both APIs to the same target, retaining the first pass color and depth.
    for (int view = 0; view < 4; ++view)
        bgfx::setViewFrameBuffer(view, fb);
    renderer.enqueue({Box, 0xff0000}, Transform{{0, 2, 0}}.matrix());
    CHECK(renderer.submit(sizePx, sizePx, c).objects == 1);
    bgfx::setViewFrameBuffer(7, fb); // Views 4 to 6 are the shadow cascades. View 7 is color.
    CHECK(light.draw(level, sim.matrices(), c, sizePx, sizePx, 4, false).objects == 2);
    std::vector<unsigned char> composite(sizePx * sizePx * 4); // Heap: the test keeps many frames.
    bgfx::blit(8, {.handle = cpu}, {.handle = rt});
    auto finish = bgfx::read({.handle = cpu}, composite.data());
    for (int i = 0; i < 12; i++)
        if (bgfx::frame() >= finish)
            break;
    int legacyRed = 0;
    for (size_t i = 0; i < composite.size(); i += 4)
        legacyRed += composite[i] > 100 && composite[i + 1] < 8 && composite[i + 2] < 8;
    CHECK(legacyRed > 50 && changed(composite, plain) > 50);
    // glTF materials: emission and normal maps must each change the image.
    Level beacon;
    beacon.objects = importGltf((runtime / "assets/beacon.glb").string());
    beacon.shadows = false;
    light.prepare(beacon, jobs);
    Camera bc;
    bc.eye = {1.4f, 1.5f, -2};
    bc.target = {0, .6f, 0};
    auto shot = [&] {
        CHECK(light.draw(beacon, beacon.matrices(), bc, sizePx, sizePx).objects == 3);
        std::vector<unsigned char> result(sizePx * sizePx * 4); // Heap: the test keeps many frames.
        bgfx::blit(4, {.handle = cpu}, {.handle = rt});
        auto completion = bgfx::read({.handle = cpu}, result.data());
        for (int i = 0; i < 12; i++)
            if (bgfx::frame() >= completion)
                return result;
        throw std::runtime_error("GPU timeout");
    };
    auto glowing = shot();
    for (auto& o : beacon.objects)
        o.material.emissive = 0x000000;
    auto dark = shot();
    beacon.objects[1].material.normalScale = 0;
    auto flat = shot();
    std::cout << "changed pixels emission/normal map " << changed(glowing, dark) << " " << changed(dark, flat)
              << "\n";
    CHECK(changed(glowing, dark) > 100 && changed(dark, flat) > 30);
    {
        // Lamp shadows: in each direction from the light, a block darkens the middle of the wall behind it and not the corner.
        PostSettings post;
        post.ssao = post.antialias = false, post.bloom = 0;
        Level room;
        room.zenith = room.horizon = room.ground = 0x000000;
        room.sunlight = 0;
        light.air({});
        Stats stats;
        auto view = [&](const Camera& cam) {
            light.prepare(room, jobs);
            stats = light.render(room, room.matrices(), cam, sizePx, sizePx, post, 10, fb.idx);
            std::vector<unsigned char> result(sizePx * sizePx * 4);
            bgfx::blit(60, {.handle = cpu}, {.handle = rt});
            auto completion = bgfx::read({.handle = cpu}, result.data());
            for (int i = 0; i < 12; i++)
                if (bgfx::frame() >= completion)
                    return result;
            throw std::runtime_error("GPU timeout");
        };
        auto level = [&](auto& p, float x, float y) { return int(p[(size_t(y * sizePx) * sizePx + size_t(x * sizePx)) * 4]); };
        const Vec3 at{5, 3, -7};
        for (bool spot : {false, true})
            for (Vec3 way : {Vec3{1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1}, {.6f, -.8f, 0}, {.7071f, 0, .7071f}}) {
                Object block, wall;
                block.transform.position = at + way * 2, block.transform.scale = {.6f, .6f, .6f};
                wall.transform.position = at + way * 6, wall.transform.scale = {4, 4, 4};
                const float grown = std::max({std::abs(way.x), std::abs(way.y), std::abs(way.z)}) < .9f ? 3.f : 1.f; // A corner of the box points at the lamp.
                wall.transform.scale = wall.transform.scale * grown, wall.transform.position = at + way * (4 + 2 * grown * 1.4142f * (grown > 1 ? 1 : .7071f));
                room.objects = {block, wall};
                Light lamp{.type = spot ? Light::Type::Spot : Light::Type::Point, .position = at, .direction = way, .color = 0xffffff, .intensity = 60, .range = 30, .inner = 1.1f, .outer = 1.2f, .shadows = true};
                Light first{.position = at + way * 2.8f, .color = 0xffffff, .intensity = .001f, .range = 1, .shadows = true}; // Nearer: it takes the first maps.
                room.lights = {lamp, first};
                Camera cam;
                cam.eye = at + way * 2.8f, cam.target = at + way * 4;
                cam.up = std::abs(way.y) > .7f ? Vec3{0, 0, 1} : Vec3{0, 1, 0};
                cam.fov = 100;
                auto on = view(cam);
                CHECK(stats.passes == 4 && stats.views == 5 + (spot ? 7 : 12));
                room.lights[0].shadows = false;
                auto off = view(cam);
                int middle = level(on, .5f, .5f), before = level(off, .5f, .5f), edge = level(on, .04f, .04f), edgeBefore = level(off, .04f, .04f);
                std::cout << "lamp " << spot << " toward " << way.x << " " << way.y << " " << way.z << ": middle " << before << " to " << middle << ", corner " << edgeBefore << " to " << edge << "\n";
                CHECK(before > 60 && middle < 8 && std::abs(edge - edgeBefore) < 6 && (grown > 1 || edge > 30));
            }
        { // Plants cast the shadow of a lamp as objects do, and bend in the wind with their shadow.
            Object ground, tree;
            ground.name = "Ground", ground.model = "@terrain", ground.terrain = std::make_shared<Terrain>(32, 64.f);
            tree.transform.scale = {.6f, 3, .6f}, tree.visible = false;
            Terrain field(32, 64.f);
            for (auto& layer : field.layers)
                layer.color = 0xffffff;
            field.kinds = {{1, 3}}, field.plants = {{0, 0, 0, 1, 0}};
            auto show = [&](bool plants, float sway, double seconds) {
                auto t = field;
                t.kinds[0].sway = sway;
                if (!plants)
                    t.plants.clear();
                ground.terrain = std::make_shared<Terrain>(t);
                room.objects = {ground, tree};
                light.air({.seconds = seconds});
                Camera above; // Only the ground beside the plant, on the side away from the lamp.
                above.eye = {3.2f, 9, 0}, above.target = {3.2f, 0, 0}, above.up = {0, 0, 1}, above.fov = 24;
                return view(above);
            };
            room.lights = {{.type = Light::Type::Point, .position = {-3, 3, 0}, .color = 0xffffff, .intensity = 60, .range = 30, .shadows = true}};
            const auto bare = show(false, 0, 0), planted = show(true, 0, 0), still = show(true, 0, 1), bent = show(true, .4f, 0), later = show(true, .4f, 1);
            const auto one = changed(bare, planted), rest = changed(planted, still), wind = changed(bent, later);
            std::cout << "shadow of a plant from a lamp/without wind/in the wind " << one << " " << rest << " " << wind << "\n";
            CHECK(one > 300 && one < sizePx * sizePx / 2 && rest == 0 && wind > 50);
            light.air({});
        }
        { // Color grading of a lit wall.
            Object wall;
            wall.transform.position = {0, 0, 5}, wall.transform.scale = {40, 40, 1}, wall.material.color = 0x406020;
            room.objects = {wall}, room.lights = {{.type = Light::Type::Directional, .direction = {0, 0, 1}, .color = 0xffffff, .intensity = .6f}};
            Camera front;
            front.eye = {}, front.target = {0, 0, 1};
            auto at = [&](auto& p, float x, int channel) { return int(p[(size_t(sizePx / 2) * sizePx + size_t(x * sizePx)) * 4 + channel]); };
            const auto plain = view(front);
            post.saturation = 0;
            const auto gray = view(front);
            std::cout << "graded wall " << at(plain, .5f, 0) << " " << at(plain, .5f, 1) << ", gray " << at(gray, .5f, 0) << " " << at(gray, .5f, 1) << "\n";
            CHECK(std::abs(at(plain, .5f, 0) - at(plain, .5f, 1)) > 15 && std::abs(at(gray, .5f, 0) - at(gray, .5f, 1)) < 2);
            post.saturation = 1, post.contrast = 2;
            const auto strong = view(front);
            CHECK(std::abs((at(strong, .5f, 1) - 127.5f) - 2 * (at(plain, .5f, 1) - 127.5f)) < 3 || at(strong, .5f, 1) == 255);
            post.contrast = 1, post.vignette = .8f;
            const auto corners = view(front);
            CHECK(at(corners, .5f, 1) == at(plain, .5f, 1) && at(corners, .01f, 1) < at(plain, .01f, 1) * .8f);
            post.vignette = 0, post.tint = {0, 1, 1};
            const auto tinted = view(front);
            CHECK(at(tinted, .5f, 0) == 0 && at(tinted, .5f, 1) == at(plain, .5f, 1));
            post.tint = 0xffffff;
        }
        { // Water, a decal, a road, and the passes that only run when they are used.
            Object floor, pole;
            floor.name = "Floor", floor.transform.position = {0, -3, 6}, floor.transform.scale = {30, 1, 30}, floor.material.color = 0xc0c0c0, floor.material.roughness = .9f;
            pole.name = "Pole", pole.transform.position = {1.5f, 0, 6}, pole.transform.scale = {.5f, 8, .5f}, pole.material.color = 0xff8040;
            room.objects = {floor, pole}, room.lights = {{.type = Light::Type::Directional, .direction = unit(Vec3{.3f, -1, .4f}), .color = 0xffffff, .intensity = 1}};
            room.horizon = room.zenith = 0x304060;
            Camera eye;
            eye.eye = {0, 2, 0}, eye.target = {0, -1.5f, 6};
            const auto sun = room.sun;
            const auto dry = view(eye);
            const auto passes = stats.passes;
            Object lake;
            lake.name = "Lake", lake.transform.position = {0, -1.5f, 6}, lake.transform.scale = {20, 2, 20}, lake.material.color = 0x103840, lake.material.roughness = .05f, lake.cast = false;
            lake.components = {{"Water", {{"height", .3f}, {"length", 4}}}};
            room.objects.push_back(lake);
            const auto wet = view(eye);
            CHECK(stats.passes > passes);
            light.air({.seconds = 1.5});
            const auto moving = view(eye);
            light.air({});
            const auto covers = changed(dry, wet), waves = changed(wet, moving);
            std::cout << "water covers/moves " << covers << " " << waves << "\n";
            CHECK(covers > sizePx * sizePx / 4 && waves > 1000);
            { // A current moves the water, by a picture only where that one says it: here the left half stands still.
                auto& water = room.objects.back().components[0];
                Image way{64, 64, std::vector<uint8_t>(64 * 64 * 4, 255)};
                for (size_t i = 0; i < way.pixels.size(); i += 4)
                    way.pixels[i] = 128, way.pixels[i + 1] = i / 4 % 64 < 32 ? 128 : 255;
                const auto file = own("way.png");
                savePng(way, file);
                water.file = file.string();
                light.prepare(room, jobs);
                light.air({.seconds = 1.5});
                const auto still = view(eye);
                water.values["flow"] = 3;
                const auto flows = view(eye);
                water.file.clear();
                const auto all = view(eye);
                int left = 0, right = 0, before = 0, whole = 0;
                for (size_t i = 0; i < flows.size(); i += 4) {
                    const bool side = i / 4 % sizePx < sizePx / 2;
                    auto other = [&](auto& a) { return std::abs(a[i] - moving[i]) + std::abs(a[i + 1] - moving[i + 1]) > 6; };
                    before += other(still), whole += other(all), (side ? left : right) += other(flows);
                }
                std::cout << "water with a current: changed left/right by the picture " << left << " " << right << ", all " << whole << "\n";
                CHECK(before == 0 && right > 500 && left < right / 5 && whole > right * 3 / 2);
                light.air({}), water.values.erase("flow");
                std::filesystem::remove(file);
            }
            room.objects.pop_back();
            Object mark;
            mark.name = "Mark", mark.transform.position = {-1, -2.5f, 5}, mark.transform.scale = {2, 2, 1}, mark.transform.rotation.x = -pi / 2, mark.material.color = 0x20ff20;
            mark.model = "@box", mark.components = {{"Decal", {}}};
            room.objects.push_back(mark);
            const auto marked = view(eye);
            int green = 0, others = 0;
            for (size_t i = 0; i < marked.size(); i += 4)
                if (std::abs(marked[i] - dry[i]) + std::abs(marked[i + 1] - dry[i + 1]) > 12)
                    (marked[i + 1] > marked[i] + 20 ? green : others)++;
            std::cout << "decal green/other pixels " << green << " " << others << "\n";
            CHECK(green > 200 && green < sizePx * sizePx / 4 && others < green / 5);
            room.objects.pop_back();
            Object road;
            road.name = "Road", road.model.clear(), road.material.color = 0x202020, road.components = {{"Road", {{"width", 2}}}};
            room.objects.push_back(road);
            for (float x : {-8.f, 0.f, 8.f}) {
                Object point;
                point.model.clear(), point.parent = 2, point.transform.position = {x, -2.45f, 5};
                room.objects.push_back(point);
            }
            const auto road1 = view(eye);
            const auto paved = changed(dry, road1);
            std::cout << "road " << paved << "\n";
            CHECK(paved > 500 && paved < sizePx * sizePx / 2);
            room.objects.resize(2);
            const auto again = view(eye);
            CHECK(changed(dry, again) == 0);
            post.focus = 2, post.blur = 1;
            const auto near1 = view(eye);
            const auto soft = changed(dry, near1);
            post.focus = 0;
            room.sunlight = 3, room.sun = unit(Vec3{.2f, .5f, 1}), room.shadows = true;
            const auto clear = view(eye);
            post.shafts = 4, post.fog = .02f;
            const auto air = view(eye);
            const auto rays = changed(clear, air);
            post.shafts = post.fog = 0;
            post.adapt = 1;
            auto mean = [&] {
                const float how = std::exchange(post.adapt, 0.f);
                view(eye), post.adapt = how; // The eye begins anew, so that the test does not wait.
                auto p = view(eye);
                double sum = 0;
                for (size_t i = 0; i < p.size(); i += 4)
                    sum += p[i + 1];
                return sum / double(p.size() / 4);
            };
            const double day = mean();
            room.sunlight = .05f, room.lights.clear(), room.zenith = room.horizon = 0x040608;
            const double adapted = mean();
            post.adapt = 0;
            const double night = mean();
            std::cout << "blurred " << soft << ", shafts " << rays << ", brightness by day/adapted at night/not adapted " << day << " " << adapted << " " << night << "\n";
            CHECK(soft > 300 && rays > 500 && adapted > night * 1.3 && adapted < day);
            room.sunlight = 0, room.sun = sun, room.zenith = room.horizon = 0x000000;
        }
        { // A lamp in a 2D level: dark behind what stops it, and not beside that.
            auto night = flatLevel(Plane::Side);
            std::swap(room, night);
            Camera flat;
            flat.eye = {0, 0, -200}, flat.target = {}, flat.ortho = 10, flat.farPlane = 400, flat.light = .05f;
            auto show = [&](bool stopped) {
                Sprites wall{.layer = 0};
                wall.all.push_back({.at = {}, .right = {10, 0, 0}, .up = {0, 10, 0}, .rect = {0, 0, 1, 1}});
                light.sprites({wall});
                Light lamp{.position = {}, .color = 0xffffff, .intensity = 40};
                if (stopped)
                    lamp.stops.assign(256, 1e9f), std::fill(lamp.stops.begin() + 112, lamp.stops.begin() + 144, 1.f); // To the right.
                light.lamps({lamp});
                return view(flat);
            };
            const auto open = show(false), stopped = show(true);
            const int right = level(stopped, .9f, .5f), left = level(stopped, .1f, .5f), near1 = level(stopped, .55f, .5f);
            std::cout << "2D lamp right/left/near " << level(open, .9f, .5f) << " to " << right << ", " << left << ", " << near1 << "\n";
            CHECK(right < level(open, .9f, .5f) * .7f && std::abs(left - level(open, .1f, .5f)) < 2 && std::abs(near1 - level(open, .55f, .5f)) < 2);
            light.sprites({}), light.lamps({});
            std::swap(room, night);
        }
        // Rain falls in the open and not under a roof. At night the sky has stars.
        Object ground, roof;
        ground.transform.scale = {60, .2f, 60};
        roof.transform.position = {0, 6, 0}, roof.transform.scale = {60, .2f, 60};
        room.objects = {ground, roof};
        room.lights.clear();
        room.zenith = room.horizon = 0x8090a0;
        Camera cam;
        cam.eye = {0, 1.7f, 0}, cam.target = {0, 1.8f, 5}, cam.fov = 70;
        auto rainy = [&](float height, Air air) {
            room.objects[1].transform.position.y = height;
            light.air({});
            auto dry = view(cam);
            light.air(air);
            auto wet = view(cam);
            light.air({});
            return changed(dry, wet);
        };
        Air rain{.rain = 1, .seconds = 3}, snow{.snow = 1, .seconds = 3}, night{.hour = 0};
        auto open = rainy(-9, rain), covered = rainy(6, rain), flakes = rainy(-9, snow), dryFlakes = rainy(6, snow);
        cam.target = {0, 5, 5};
        auto stars = rainy(-9, night);
        std::cout << "rain/under a roof/snow/under a roof/stars " << open << " " << covered << " " << flakes << " " << dryFlakes << " " << stars << "\n";
        CHECK(open > 50 && covered == 0 && flakes > 20 && dryFlakes == 0 && stars > 5);
        // Black smoke and a light: far away, the fog takes them as it takes everything.
        cam.target = {0, 2.7f, 5}, room.objects[1].transform.position.y = -9;
        auto smoke = [&](float glow, float away, float fog) {
            post.fog = fog;
            auto clear = view(cam);
            Particles p{.glow = glow};
            p.all.push_back({.position = {0, 1.7f + away * .2f, away}, .velocity = {}, .color = glow > 0 ? 0xffffffu : 0u, .opacity = 1, .size = away / 2, .angle = 0});
            light.particles({p});
            auto with = view(cam);
            light.particles({}), post.fog = 0;
            return std::abs(level(with, .5f, .5f) - level(clear, .5f, .5f));
        };
        for (float glow : {0.f, 1.f}) {
            const int far0 = smoke(glow, 60, 0), near1 = smoke(glow, 2, .08f), far1 = smoke(glow, 60, .08f);
            std::cout << "particle " << glow << " far without fog/near/far in fog " << far0 << " " << near1 << " " << far1 << "\n";
            CHECK(far0 > 30 && near1 > far0 * .7f && far1 < far0 * .3f);
        }
        // Smoke that touches the ground has a soft edge there. A cord stays sharp.
        cam.eye = {0, 1.7f, 0}, cam.target = {0, .1f, 3};
        auto touching = [&](bool cord, float before) {
            const Vec3 way = unit(cam.target - cam.eye);
            Particles p{.glow = 1, .cord = cord};
            p.all.push_back({.position = cam.target - way * before, .velocity = {}, .color = 0xffffffu, .opacity = 1, .size = 3, .angle = 0});
            auto clear = view(cam);
            light.particles({p});
            auto with = view(cam);
            light.particles({});
            return std::abs(level(with, .5f, .5f) - level(clear, .5f, .5f));
        };
        const int hard = touching(false, .2f);
        post.ssao = true;
        const int soft = touching(false, .2f), clearOf = touching(false, 1.2f), sharp = touching(true, .2f);
        post.ssao = false;
        std::cout << "at the ground: hard/soft/before it/a cord " << hard << " " << soft << " " << clearOf << " " << sharp << "\n";
        CHECK(hard > 80 && soft < hard * .85f && soft > 0 && clearOf > hard * .8f && sharp > hard * .8f);
        { // Emitters with another glow go together in one draw: black smoke still covers, and light still adds.
            cam.eye = {0, 9, 0}, cam.target = {0, 9, 5};
            Particles light1{.glow = 1}, smoke;
            const auto clear = view(cam);
            const auto draws = stats.draws;
            for (int i = 0; i < 5; i++) {
                light1.all.push_back({{-1, 9, 5 + i * .2f}, {}, 0xffffffu, .3f, 1, 0});
                smoke.all.push_back({{1, 9, 5.1f + i * .2f}, {}, 0u, .5f, 1, 0});
            }
            light.particles({light1, smoke});
            const auto with = view(cam);
            const auto more = stats.draws - draws;
            light.particles({});
            const float x = 1.1f / (5 * std::tan(cam.fov * 3.14159f / 360)) / 2;
            std::cout << "light and smoke in " << more << " draws: " << level(clear, .5f - x, .5f) << " to " << level(with, .5f - x, .5f) << ", " << level(clear, .5f + x, .5f) << " to " << level(with, .5f + x, .5f) << "\n";
            CHECK(more == 1 && level(with, .5f - x, .5f) > level(clear, .5f - x, .5f) + 20 && level(with, .5f + x, .5f) < level(clear, .5f + x, .5f) / 2);
        }
        { // A trail of two pieces around a corner has no gap and no seam where they meet, and fades to its end.
            cam.eye = {0, 9, 0}, cam.target = {0, 9, 5};
            auto clear = view(cam);
            Particles p{.glow = 1};
            const Particles::Piece::End a{{-1, 9, 5}, {1, 0, 0}, 1, .8f}, b{{0, 9, 5}, {1, -1, 0}, .5f, .8f}, c{{0, 8, 5}, {0, -1, 0}, 0, .8f};
            p.trails = {{a, b, 0xffffffu}, {b, c, 0xffffffu}};
            light.particles({p});
            auto with = view(cam);
            light.particles({});
            auto at = [&](float x, float y) { const float half = 5 * std::tan(cam.fov * 3.14159f / 360); return level(with, .5f + x / half / 2, .5f - y / half / 2) - level(clear, .5f + x / half / 2, .5f - y / half / 2); };
            std::cout << "trail: start/before/at/after the corner/end/beside " << at(-.9f, 0) << " " << at(-.1f, 0) << " " << at(0, 0) << " " << at(0, -.1f) << " " << at(0, -.95f) << " " << at(-.7f, -.7f) << "\n";
            CHECK(at(-.9f, 0) > at(-.1f, 0) && at(0, 0) > 20 && std::abs(at(-.1f, 0) - at(0, 0)) < 25 && std::abs(at(0, -.1f) - at(0, 0)) < 25 && at(0, -.95f) < at(0, 0) / 2 && at(-.7f, -.7f) == 0);
        }
        // The ground gets wet in the open and stays the same under a roof.
        cam.eye = {0, 1.7f, 0}, cam.target = {0, -1, 3}; // Only what the map from above has.
        room.objects[0].material.roughness = .8f;
        auto soaked = rainy(-9, {.wet = 1}), damp = rainy(-9, {.wet = .3f}), indoors = rainy(6, {.wet = 1});
        std::cout << "wet/damp/under a roof " << soaked << " " << damp << " " << indoors << "\n";
        CHECK(soaked > 5000 && damp > 500 && indoors == 0);
        room.objects[0].material.color = 0x303030;
        auto patches = rainy(-9, {.white = .4f}), blanket = rainy(-9, {.white = 1}), bare = rainy(6, {.white = 1});
        std::cout << "snow lies .4/1/under a roof " << patches << " " << blanket << " " << bare << "\n";
        CHECK(patches > 500 && blanket > patches * 1.2f && bare == 0);
        // Marks in the snow show on the ground, and not on snow that is higher.
        auto tracks = std::make_shared<Tracks>();
        tracks->press({-1, .1f, 1.5f}, {1, .1f, 1.5f}, .3f);
        room.objects[1].transform.position.y = -9;
        auto trodden = [&] {
            light.air({.white = 1});
            auto fresh = view(cam);
            light.air({.white = 1, .tracks = tracks});
            auto marked = view(cam);
            light.air({});
            return changed(fresh, marked);
        };
        const auto marks = trodden();
        tracks->press({0, 3, 0}, {0, 3, 0}, 20);
        const auto above = trodden();
        std::cout << "marks in the snow/of another height " << marks << " " << above << "\n";
        CHECK(marks > 500 && marks < sizePx * sizePx / 2 && above == 0);
        cam.target = {0, 5, 5};
        // Clouds: more of them cover more of the sky, the wind moves them, and nothing changes below the horizon.
        auto few = rainy(-9, {.clouds = .3f}), many = rainy(-9, {.clouds = .7f}), full = rainy(-9, {.clouds = 1});
        light.air({.clouds = .5f});
        auto first = view(cam);
        light.air({.clouds = .5f, .seconds = 20});
        auto later = view(cam);
        auto moved = changed(first, later);
        room.objects[1].transform.position.y = 6; // Only the ground and the roof.
        cam.target = {0, 1, 1};
        std::cout << "clouds .3/.7/1/moved " << few << " " << many << " " << full << " " << moved << "\n";
        CHECK(few > 20 && many > few * 1.3f && full >= many && moved > 100 && rainy(6, {.clouds = .3f}) == 0);
        // Their shadows: some of a wide ground with a few clouds, all of it with many, and the wind moves them.
        room.sunlight = 3, room.shadows = false;
        room.objects[0].transform.scale = {600, .2f, 600};
        room.objects[1].transform.position.y = -9;
        cam.eye = {0, 120, 0}, cam.target = {0, 0, 1};
        light.air({});
        auto sunny = view(cam);
        light.air({.clouds = .45f});
        auto shaded = view(cam);
        light.air({.clouds = .45f, .seconds = 60});
        auto blown = view(cam);
        light.air({.clouds = 1});
        auto grey = view(cam);
        light.air({});
        const auto some = changed(sunny, shaded), all = changed(sunny, grey), drift = changed(shaded, blown);
        std::cout << "shadows of clouds .45/1/moved " << some << " " << all << " " << drift << "\n";
        CHECK(some > 1000 && all > sizePx * sizePx * 9 / 10 && some < all * 9 / 10 && drift > 500);
        // Where the ground is dark, a cloud covers the sun in the sky.
        room.sun = {.3f, .6f, .6f};
        int darkSpots = 0, sunnySpots = 0, wrong = 0;
        for (int i = 0; i < 24; i++) {
            Camera up, down;
            up.eye = down.eye = {float(i % 6) * 70 - 175, 20, float(i / 6) * 70 - 105};
            up.target = up.eye + room.sun, down.target = down.eye + Vec3{0, -1, .01f};
            auto differs = [&](const Camera& from) {
                light.air({});
                auto before = view(from);
                light.air({.clouds = .4f});
                auto after = view(from);
                light.air({});
                return std::abs(level(before, .5f, .5f) - level(after, .5f, .5f));
            };
            const int sky = differs(up), soil = differs(down);
            darkSpots += soil > 30, sunnySpots += soil < 3;
            wrong += (soil > 30 && sky < 10) || (soil < 3 && sky > 15);
        }
        std::cout << "in the shadow of a cloud/in the sun/not as in the sky " << darkSpots << " " << sunnySpots << " " << wrong << "\n";
        CHECK(darkSpots > 2 && sunnySpots > 2 && wrong == 0);
        light.prepare(beacon, jobs);
    }
    {
        // HDR frame graph: bloom, exposure and FXAA each change the image. The sky keeps the clear color.
        auto frame = [&](PostSettings post, Stats& stats) {
            stats = light.render(beacon, beacon.matrices(), bc, sizePx, sizePx, post, 10, fb.idx);
            std::vector<unsigned char> result(sizePx * sizePx * 4); // Heap: the test keeps many frames.
            bgfx::blit(60, {.handle = cpu}, {.handle = rt});
            auto completion = bgfx::read({.handle = cpu}, result.data());
            for (int i = 0; i < 12; i++)
                if (bgfx::frame() >= completion)
                    return result;
            throw std::runtime_error("GPU timeout");
        };
        Stats full, plain, bright, sharp;
        PostSettings post;
        post.ssao = false; // Checked separately below.
        post.threshold = .5f;
        post.bloom = .6f;
        auto bloomed = frame(post, full);
        CHECK(full.objects == 3 && full.passes == 11 && full.views == 13 && full.targets >= 5);
        post.bloom = 0;
        auto noBloom = frame(post, plain);
        CHECK(plain.passes == 4 && plain.views == 6 && plain.targets == 3);
        post.exposure = 2;
        auto brighter = frame(post, bright);
        post.exposure = 1;
        post.antialias = false;
        auto aliased = frame(post, sharp);
        CHECK(sharp.passes == 3);
        std::cout << "changed pixels bloom/exposure/fxaa " << changed(bloomed, noBloom) << " "
                  << changed(noBloom, brighter) << " " << changed(noBloom, aliased) << "\n";
        CHECK(changed(bloomed, noBloom) > 200 && changed(noBloom, brighter) > 1000 && changed(noBloom, aliased) > 20);
        // SSAO only darkens: it adds three passes, and no pixel gets brighter.
        Stats occluded;
        post.ssao = true;
        auto withAo = frame(post, occluded);
        size_t darker = 0, lighter = 0;
        for (size_t i = 0; i < withAo.size(); i += 4) {
            int delta = int(withAo[i]) + withAo[i + 1] + withAo[i + 2] - aliased[i] - aliased[i + 1] - aliased[i + 2];
            darker += delta < -6;
            lighter += delta > 6;
        }
        std::cout << "SSAO darker/brighter pixels " << darker << " " << lighter << "\n";
        CHECK(occluded.passes == 6 && occluded.views == 8 && occluded.objects == 3 && darker > 200 && lighter < 20);
        {
            // Editor viewport: the final image lands at an offset. The left half keeps the black clear.
            bgfx::setViewFrameBuffer(9, fb);
            bgfx::setViewRect(9, 0, 0, sizePx, sizePx);
            bgfx::setViewClear(9, BGFX_CLEAR_COLOR, 0x000000ff);
            bgfx::touch(9);
            light.render(beacon, beacon.matrices(), bc, sizePx / 2, sizePx, post, 10, fb.idx, sizePx / 2, 0);
            std::vector<unsigned char> half(sizePx * sizePx * 4);
            bgfx::blit(60, {.handle = cpu}, {.handle = rt});
            auto done = bgfx::read({.handle = cpu}, half.data());
            for (int i = 0; i < 12 && bgfx::frame() < done; i++) {
            }
            size_t leftLit = 0, rightLit = 0;
            for (size_t i = 0; i < half.size(); i += 4) {
                bool lit = half[i] + half[i + 1] + half[i + 2] > 0;
                ((i / 4) % sizePx < sizePx / 2 ? leftLit : rightLit) += lit;
            }
            std::cout << "offset viewport lit pixels left/right " << leftLit << " " << rightLit << "\n";
            CHECK(leftLit == 0 && rightLit > size_t(sizePx * sizePx / 2 * 9 / 10));
        }
        {
            // Debug views: each differs from the shaded frame and from the others, and leaves the next frame alone.
            using V = Lighting::View;
            Stats s;
            std::vector<std::vector<unsigned char>> seen{withAo};
            for (int v = 1; v < int(V::Count); v++) {
                light.show(V(v));
                seen.push_back(frame(post, s));
                CHECK(s.objects == 3);
            }
            light.show(V::Shaded);
            for (size_t a = 0; a < seen.size(); a++)
                for (size_t b = 0; b < a; b++) {
                    auto n = changed(seen[a], seen[b]);
                    if (n < 200)
                        std::cout << "views " << b << " and " << a << " differ in " << n << " pixels\n";
                    CHECK(n >= 200);
                }
            auto after = frame(post, s);
            CHECK(changed(withAo, after) == 0);
        }
        Stats defaults; // Studio's settings: SSAO, bloom and FXAA together.
        frame(PostSettings{}, defaults);
        CHECK(defaults.passes == 14 && defaults.objects == 3);
        post.ssao = false;
        // The top-left corner shows the environment's blue sky. OpenGL reads rows bottom-up.
        auto sky = &aliased[bgfx::getCaps()->originBottomLeft ? aliased.size() - sizePx * 4 : 0];
        CHECK(sky[2] > sky[0] + 20);
        // Image-based lighting: the ambient scale and the environment image each change the lit objects.
        Stats ibl;
        beacon.ambient = 0;
        light.prepare(beacon, jobs);
        auto noAmbient = frame(post, ibl);
        beacon.ambient = .4f;
        beacon.environment = (runtime / "assets/grid.ppm").string();
        light.prepare(beacon, jobs);
        auto grid = frame(post, ibl);
        beacon.environment.clear();
        light.prepare(beacon, jobs);
        std::cout << "changed pixels ambient/environment " << changed(aliased, noAmbient) << " "
                  << changed(aliased, grid) << "\n";
        CHECK(changed(aliased, noAmbient) > 500 && changed(aliased, grid) > 2000 && light.failures().empty());
    }
    {
        // Frustum culling: a box behind the camera is skipped in the color pass.
        Object behind;
        behind.transform.position = {0, 0, -60};
        beacon.objects.push_back(behind);
        light.prepare(beacon, jobs);
        auto culled = light.draw(beacon, beacon.matrices(), bc, sizePx, sizePx);
        CHECK(culled.queued == 4 && culled.objects == 3 && culled.culled == 1 && culled.draws == 3);
        bgfx::frame();
        beacon.objects.pop_back();
        // A turned box in a stretched group is skewed. Only its tip is in view.
        Level skew;
        Object group, box;
        group.model.clear(), group.transform = {{26, 0, 0}, {}, {40, 1, 1}};
        box.model = "@box", box.parent = 0, box.transform.rotation = {0, 0, .7853982f};
        skew.objects = {group, box};
        Camera narrow;
        narrow.eye = {0, 0, -10}, narrow.target = {}, narrow.fov = 10;
        light.prepare(skew, jobs);
        auto tip = light.draw(skew, skew.matrices(), narrow, sizePx, sizePx);
        CHECK(tip.objects == 1 && !tip.culled);
        bgfx::frame();
        light.prepare(beacon, jobs);
    }
    auto fineBall = [] { // 5,000 triangles.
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
    };
    {
        // A wall hides what is behind it: fewer objects, and not one other pixel.
        Level street;
        Object wall;
        wall.model = "@box", wall.transform = {{0, 0, 0}, {0, .3f, 0}, {8, 5, .4f}};
        street.objects = {wall};
        for (int i = 0; i < 180; i++) {
            Object thing;
            thing.model = i % 2 ? "@box" : "@fine", thing.transform.position = {float(i % 12) * 1.2f - 6.6f, float(i / 12) * .4f - 2, 3 + float(i % 5)};
            street.objects.push_back(thing);
        }
        light.setMesh("@fine", fineBall());
        light.prepare(street, jobs);
        Camera look;
        look.eye = {0, 1, -9}, look.target = {0, 0, 0};
        auto shot = [&](bool on, Stats& stats) {
            light.occlusion(on);
            stats = light.draw(street, street.matrices(), look, sizePx, sizePx);
            std::vector<unsigned char> result(sizePx * sizePx * 4);
            bgfx::blit(4, {.handle = cpu}, {.handle = rt});
            auto done = bgfx::read({.handle = cpu}, result.data());
            while (bgfx::frame() < done)
                ;
            return result;
        };
        Stats all, some;
        auto reference = shot(false, all);
        auto picture = shot(true, some);
        std::cout << "objects behind a wall/all " << some.hidden << " " << all.objects << "\n";
        CHECK(picture == reference && !all.hidden && some.hidden > 10 && some.objects + some.hidden == all.objects);
        light.prepare(beacon, jobs);
    }
    {
        // Hills hide objects, plants, characters and their own far parts, and not one other pixel changes. Also with the
        // eye close to the ground, under it, or next to the field.
        Level land;
        Object ground;
        auto field = std::make_shared<Terrain>(128, 200.f);
        field->hills(5, 45, 60);
        ground.model = "@terrain", ground.transform = {{3, 2, -4}, {0, .4f, .03f}, {1, 1.2f, 1}};
        Object thing;
        thing.model = "@fine", thing.visible = false, thing.cast = false;
        field->kinds = {{1, 3}};
        field->plant(0, 0, 0, 90, 2, 7);
        ground.terrain = field;
        land.objects = {ground, thing};
        thing.visible = true;
        for (int i = 0; i < 200; i++) {
            const float x = float(i % 20) * 9 - 86, z = float(i / 20) * 18 - 81;
            thing.transform.position = {x, field->height(x, z) * 1.2f + 3, z};
            land.objects.push_back(thing);
        }
        land.shadows = false;
        light.setMesh("@fine", fineBall());
        light.prepare(land, jobs);
        light.updateMesh("@moving", fineBall());
        for (size_t i = 2; i < land.objects.size(); i += 8)
            land.objects[i].model = "@moving";
        const auto poses = land.matrices();
        uint32_t most = 0;
        for (int n = 0; n < 24; n++) {
            Camera look;
            const float a = n * 2.4f, r = n % 6 == 5 ? 130.f : float(n * 4), x = std::cos(a) * r, z = std::sin(a) * r;
            auto on = bx::mul(bx::Vec3{x, field->height(x, z) + (n % 6 == 4 ? -1.f : n % 2 ? .5f : 6.f), z}, poses[0].m);
            look.eye = {on.x, on.y, on.z}, look.target = look.eye + Vec3{std::cos(a * 3), n % 3 * -.1f, std::sin(a * 3)};
            Stats stats[2];
            std::vector<unsigned char> pictures[2];
            for (int k : {0, 1}) {
                light.occlusion(k);
                stats[k] = light.draw(land, poses, look, sizePx, sizePx);
                pictures[k].resize(sizePx * sizePx * 4);
                bgfx::blit(4, {.handle = cpu}, {.handle = rt});
                auto done = bgfx::read({.handle = cpu}, pictures[k].data());
                while (bgfx::frame() < done)
                    ;
            }
            most = std::max(most, stats[1].hidden);
            CHECK(pictures[0] == pictures[1] && !stats[0].hidden);
        }
        std::cout << "behind hills " << most << "\n";
        CHECK(most > 30);
        light.prepare(beacon, jobs);
    }
    {
        // A character that the GPU bends looks like one that the CPU bends, also its shadow.
        const auto file = (runtime / "assets/walker.glb").string();
        Level stage;
        Object ground;
        ground.model = "@box", ground.transform = {{0, -.5f, 0}, {}, {12, 1, 12}};
        stage.objects = {ground};
        appendObjects(stage, importGltf(file));
        stage.sun = {.5f, .7f, -.6f};
        light.prepare(stage, jobs);
        auto poses = stage.matrices();
        auto rig = Rig::load(file);
        auto nodes = rig->solve({{{"walk", 1, 0, true, .3f, 1}}});
        Camera look;
        look.eye = {2.2f, 1.6f, -2.6f}, look.target = {0, .9f, 0};
        Stats stats;
        auto shot = [&] {
            stats = light.draw(stage, poses, look, sizePx, sizePx);
            std::vector<unsigned char> result(sizePx * sizePx * 4);
            bgfx::blit(4, {.handle = cpu}, {.handle = rt});
            auto done = bgfx::read({.handle = cpu}, result.data());
            while (bgfx::frame() < done)
                ;
            return result;
        };
        light.detail(0);
        auto rest = shot();
        std::vector<std::pair<std::string, std::string>> parts; // Model and key.
        for (auto& o : stage.objects)
            if (isRigModel(o.model))
                parts.push_back({o.model, "@pose " + o.model}), o.model = parts.back().second;
        CHECK(parts.size() == 2);
        std::vector<LitVertex> moved;
        std::vector<Lighting::MeshInfo> boxes;
        for (auto& [model, key] : parts)
            deform(RigSkin::load(model), nodes, moved), light.updateMesh(key, moved), boxes.push_back(*light.mesh(key));
        auto bent = shot();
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
        auto posed = shot();
        stage.shadows = false;
        auto bare = shot();
        std::cout << "character in rest/CPU to GPU/shadow " << changed(rest, bent) << " " << changed(bent, posed) << " " << changed(posed, bare) << "\n";
        CHECK(changed(rest, bent) > 100 && changed(bent, posed) <= 3 && changed(posed, bare) > 50);
        look.eye = look.eye * 6.f; // Far away: fewer triangles, nearly the same picture.
        light.detail(1);
        for (int i = 0; i < 2000 && stats.triangles > 400; i++) { // A job makes them.
            for (auto& [model, key] : parts)
                light.poseMesh(key, model, skinBones(RigSkin::load(model), nodes));
            shot();
            Sleep(1);
        }
        auto away = shot();
        const auto fewer = stats.triangles;
        light.detail(0);
        auto whole = shot();
        light.detail(1);
        std::cout << "far character changed/triangles/of " << changed(away, whole) << " " << fewer << " " << stats.triangles << "\n";
        CHECK(fewer * 2 < stats.triangles && changed(away, whole) < 8);
        light.prepare(beacon, jobs);
        CHECK(!light.hasSkin(parts[0].first));
        releaseImports();
    }
    {
        // The end of the shadows, and the dark in corners.
        Level stage;
        Object box;
        box.model = "@box";
        auto put = [&](Vec3 at, Vec3 size, Color color) { box.transform = {at, {}, size}, box.material.color = color, stage.objects.push_back(box); };
        stage.sun = {0, 1, 0}, stage.ambient = .1f, stage.shadowDistance = 14;
        put({0, -.5f, 0}, {200, 1, 200}, 0xffffffu), put({0, 20, 0}, {200, 1, 200}, 0xffffffu);
        Camera look;
        look.eye = {0, 10, 0}, look.target = {0, 0, 10};
        PostSettings post;
        post.bloom = 0, post.antialias = false, post.ssao = false;
        auto shot = [&] {
            light.prepare(stage, jobs);
            light.render(stage, stage.matrices(), look, sizePx, sizePx, post, 10, fb.idx);
            std::vector<unsigned char> result(sizePx * sizePx * 4);
            bgfx::blit(60, {.handle = cpu}, {.handle = rt});
            auto done = bgfx::read({.handle = cpu}, result.data());
            while (bgfx::frame() < done)
                ;
            return result;
        };
        // The roof shades all of the ground up to 14 m. There the light comes back over some rows, not in one.
        auto rows = shot();
        int jump = 0, least = 255, most = 0;
        for (int y = 0; y < sizePx; y++) {
            const int now = rows[size_t(y * sizePx + sizePx / 2) * 4], before = rows[size_t(std::max(0, y - 1) * sizePx + sizePx / 2) * 4];
            jump = std::max(jump, std::abs(now - before)), least = std::min(least, now), most = std::max(most, now);
        }
        std::cout << "end of the shadows dark/light/largest step " << least << " " << most << " " << jump << "\n";
        CHECK(most - least > 60 && jump < (most - least) / 2);
        // A dark corner that ends before a far red wall: the dark stays on the near things.
        stage.objects.clear(), stage.lights.clear(), stage.sunlight = 0, stage.ambient = 1;
        put({0, 0, 40}, {200, 200, 1}, 0xff0000u), put({-2, -1.5f, 5}, {4, 1, 4}, 0x0000ffu), put({-2, 0, 5.5f}, {4, 2, 1}, 0x0000ffu);
        look.eye = {}, look.target = {0, 0, 1};
        auto open = shot();
        post.ssao = true, post.aoStrength = 2;
        auto dark = shot();
        size_t corner = 0, behind = 0;
        for (size_t i = 0; i < open.size(); i += 4) {
            const bool wall = open[i] > open[i + 2];
            (wall ? behind : corner) += open[i + (wall ? 0 : 2)] - dark[i + (wall ? 0 : 2)] > 6;
        }
        std::cout << "darker by the corner/on the wall behind " << corner << " " << behind << "\n";
        CHECK(corner > 100 && behind < corner / 20);
        light.prepare(beacon, jobs);
    }
    {
        // A mirror shows the same as a hole with everything on its other side. And two pictures in one frame.
        Level stage;
        stage.lights.clear(), stage.sunlight = 0, stage.ambient = 0;
        auto put = [&](Vec3 at, Vec3 size, Color glow) {
            Object o;
            o.model = "@box", o.transform = {at, {}, size}, o.material.color = 0u, o.material.emissive = glow;
            stage.objects.push_back(o);
        };
        put({-1.5f, .5f, -3}, {1, 1, 1}, Color{.5f, 0, 0}), put({1.2f, -.6f, -4}, {.6f, 2, .6f}, Color{0, .5f, 0});
        put({0, 0, 4}, {4, 3, .1f}, 0u); // The mirror.
        stage.objects[2].transform.rotation.y = 3.14159265f, stage.objects[2].components = {{.type = "Monitor", .values = {{"kind", 1}, {"pixels", 1024}}}};
        Camera look;
        look.eye = {.3f, .2f, 0}, look.target = {.1f, 0, 4}, look.fov = 50;
        PostSettings post;
        post.bloom = 0, post.antialias = false, post.ssao = false;
        auto shot = [&](Level& level, bool two = false) {
            Physics physics(level);
            Components parts(physics);
            light.prepare(level, jobs), light.meshes(parts.meshes());
            uint16_t view = 10;
            const auto poses = level.matrices();
            for (auto& s : parts.screens(look, 1))
                view = light.monitor(s.image, level, poses, s.camera, s.width, s.height, post, view);
            if (two) {
                view = uint16_t(view + light.render(level, poses, look, sizePx / 2, sizePx, post, view, fb.idx).views);
                light.choose(1), light.render(level, poses, look, sizePx / 2, sizePx, post, view, fb.idx, sizePx / 2, 0), light.choose(0);
            } else
                light.render(level, poses, look, sizePx, sizePx, post, view, fb.idx);
            std::vector<unsigned char> result(sizePx * sizePx * 4);
            bgfx::blit(200, {.handle = cpu}, {.handle = rt});
            auto done = bgfx::read({.handle = cpu}, result.data());
            while (bgfx::frame() < done)
                ;
            light.meshes({});
            return result;
        };
        const auto mirror = shot(stage), both = shot(stage, true);
        stage.objects[2].components.clear(), stage.objects[2].transform.position = {0, 0, 30};
        for (int i : {0, 1}) // As if behind the mirror, whose front is at 3.947.
            stage.objects[size_t(i)].transform.position.z = 2 * 3.947f - stage.objects[size_t(i)].transform.position.z;
        const auto real = shot(stage);
        size_t off = 0, lit = 0, halves = 0;
        for (size_t i = 0; i < real.size(); i += 4) {
            lit += real[i] + real[i + 1] > 60;
            off += std::abs(int(real[i]) - mirror[i]) + std::abs(int(real[i + 1]) - mirror[i + 1]) > 40;
        }
        for (int y = 0; y < sizePx; y++)
            for (int x = 0; x < sizePx / 2; x++)
                halves += std::abs(int(both[size_t(y * sizePx + x) * 4]) - both[size_t(y * sizePx + x + sizePx / 2) * 4]) > 10;
        std::cout << "mirror: lit/other pixels, and between two pictures " << lit << " " << off << " " << halves << "\n";
        CHECK(lit > 300 && off < lit / 10 && halves == 0);
        light.prepare(beacon, jobs);
    }
    {
        // Each level of each graphics setting changes the picture, and the first levels change nothing.
        Image bumps{64, 64, {}}, smooth{64, 64, {}};
        for (int y = 0; y < 64; y++)
            for (int x = 0; x < 64; x++) {
                const float a = std::sin(x * .785f) * .5f, b = std::cos(y * .785f) * .5f;
                for (float v : {a * .5f + .5f, b * .5f + .5f, std::sqrt(1 - a * a - b * b) * .5f + .5f, .5f + 2 * a * b})
                    bumps.pixels.push_back(uint8_t(v * 255));
                for (int v : {255, (x / 4 + y / 4) % 2 ? 40 : 255, 255, 255})
                    smooth.pixels.push_back(uint8_t(v));
            }
        light.setImage("@test bumps", bumps), light.setImage("@test smooth", smooth);
        Level stage;
        Object box;
        box.model = "@box";
        auto put = [&](Vec3 at, Vec3 size, Color color) -> Object& {
            box.transform = {at, {}, size}, box.material = {}, box.material.color = color, box.material.metallic = 0;
            return stage.objects.emplace_back(box);
        };
        put({0, -2.5f, 6}, {40, 1, 40}, Color{.8f, .7f, .5f}).material.uneven = 1;
        auto& wall = put({-3, 1, 7}, {3, 6, 1}, Color{.6f, .6f, .6f}).material;
        wall.normal = "@test bumps", wall.surface = "@test smooth", wall.roughness = .5f, wall.uneven = .5f;
        put({2.5f, .5f, 6}, {1.5f, 4, .3f}, Color{.3f, .8f, .2f}).material.scatter = 1;
        put({0, .5f, 9}, {.5f, .5f, .5f}, Color{0, 0, 0}).material.emissive = {6, 4, 2};
        put({1, 7.5f, 12}, {5, 2, 1}, Color{0, 0, 0}).material.emissive = {20, 0, 0}; // Above the view: only a real mirror shows it.
        stage.objects.back().cast = false;
        const size_t above = stage.objects.size() - 1;
        put({0, -.5f, 6}, {30, 1, 30}, Color{.1f, .4f, .5f}).components = {{.type = "Water", .values = {{"height", .05f}, {"length", 9}, {"speed", 1}, {"clear", 8}, {"foam", 0}}}};
        put({0, 2, 6}, {12, 5, 6}, Color{1, 1, 1}).components = {{.type = "Mist", .values = {{"thick", .015f}, {"uneven", 1}}}};
        stage.objects.back().model.clear();
        stage.sun = {.5f, .7f, -.4f}, stage.sunlight = 3;
        stage.lights = {{.position = {1, 1.5f, 4.5f}, .color = {1, .5f, .2f}, .intensity = 40, .range = 14, .shadows = true}};
        Camera look;
        look.eye = {0, 1.6f, -2}, look.target = {0, .2f, 6}, look.fov = 50;
        PostSettings post;
        post.antialias = false, post.shafts = 2, post.bloom = .3f;
        light.prepare(stage, jobs);
        Air still;
        still.seconds = 5, still.clouds = .4f;
        light.air(still);
        auto shot = [&](const GraphicsSettings& levels) {
            light.graphics(levels);
            const auto views = light.render(stage, stage.matrices(), look, sizePx, sizePx, post, 10, fb.idx).views;
            CHECK(views < 100);
            std::vector<unsigned char> result(sizePx * sizePx * 4);
            bgfx::blit(200, {.handle = cpu}, {.handle = rt});
            auto done = bgfx::read({.handle = cpu}, result.data());
            while (bgfx::frame() < done)
                ;
            return result;
        };
        auto other = [](const std::vector<unsigned char>& a, const std::vector<unsigned char>& b) { // Another number of steps changes little, but the same picture is exactly the same.
            size_t n = 0;
            for (size_t i = 0; i < a.size(); i += 4)
                n += std::memcmp(&a[i], &b[i], 3) != 0;
            return n;
        };
        const auto usual = shot({});
        CHECK(other(usual, shot({})) == 0);
        size_t mirrors[4]{}, weak = 0;
        for (auto& o : graphicsOptions) {
            std::vector<std::vector<unsigned char>> seen;
            GraphicsSettings levels;
            for (int k = 0; k < 4; k++) {
                levels.*o.value = k;
                seen.push_back(shot(levels));
                if (std::string(o.key) == "reflections") {
                    stage.objects[above].visible = false;
                    mirrors[k] = changed(seen.back(), shot(levels));
                    stage.objects[above].visible = true;
                }
            }
            std::cout << o.key << " changes";
            for (int k = 1; k < 4; k++) {
                const auto n = other(seen[size_t(k)], seen[size_t(k - 1)]);
                std::cout << " " << n;
                weak += n <= 15; // In 128 x 128, sharper shadows change only an edge. The same picture gives 0.
            }
            std::cout << std::endl;
        }
        std::cout << "what is over the view, in the water " << mirrors[0] << " " << mirrors[1] << " " << mirrors[2] << " " << mirrors[3] << "\n";
        CHECK(!weak);
        CHECK(!mirrors[0] && !mirrors[1] && mirrors[2] > 200 && mirrors[3] > 200);
        CHECK(other(usual, shot({})) == 0);
        bool refused = false;
        try {
            light.graphics({.noise = 4});
        } catch (const std::invalid_argument&) {
            refused = true;
        }
        CHECK(refused);
        // Each value of a material shows, and its usual value changes nothing.
        light.graphics({});
        stage.lights[0].shadows = false;
        const auto plain = shot({});
        for (auto& v : materialValues) {
            if (v.value == &Material::cutout) // It needs a picture with holes, see below.
                continue;
            auto& m = stage.objects[1].material; // The wall.
            const float before = m.*v.value;
            m.*v.value = v.usual();
            const auto without = shot({});
            m.*v.value = v.key == std::string("depth") ? .3f : v.key == std::string("detail") ? 5.f : v.high > 1 ? std::min(v.high, 2.f) : v.high;
            const auto n = other(without, shot({}));
            std::cout << "material " << v.key << " changes " << n << std::endl;
            CHECK(n > 200);
            m.*v.value = before;
        }
        {
            auto& m = stage.objects[1].material; // Black and without shine: there is nothing that roughness could change, also not at the edges.
            const auto before = m;
            m = {.color = Color{0, 0, 0}, .metallic = 0, .roughness = .2f};
            m.specular = 0;
            const auto smoothOne = shot({});
            m.roughness = .9f;
            CHECK(other(smoothOne, shot({})) == 0);
            m = before;
        }
        CHECK(other(plain, shot({})) == 0);
        light.air({}), light.prepare(beacon, jobs);
    }
    {
        // Light that bounces in a room, many lamps, and edges that stay still.
        Level stage;
        Object box;
        box.model = "@box";
        auto put = [&](Vec3 at, Vec3 size, Color color) { box.transform = {at, {}, size}, box.material.color = color, stage.objects.push_back(box); };
        put({0, -.5f, 0}, {6, 1, 6}, 0xffffffu), put({0, 3.5f, 0}, {6, 1, 6}, 0xffffffu), put({0, 1.5f, 2.5f}, {4, 3, 1}, 0xffffffu), put({0, 1.5f, -2.5f}, {4, 3, 1}, 0xffffffu);
        put({-2.5f, 1.5f, 0}, {1, 3, 6}, 0xff0000u), put({2.5f, 1.5f, 0}, {1, 3, 6}, 0xffffffu);
        stage.lights.clear(), stage.sunlight = 0, stage.ambient = 1;
        Camera look;
        look.eye = {0, 1.5f, -1.8f}, look.target = {0, 1.5f, 2};
        PostSettings post;
        post.bloom = 0, post.antialias = false, post.ssao = false;
        Stats stats;
        auto shot = [&](int turns = 1) {
            while (turns--)
                light.poll(), stats = light.render(stage, stage.matrices(), look, sizePx, sizePx, post, 10, fb.idx), bgfx::frame();
            std::vector<unsigned char> result(sizePx * sizePx * 4);
            bgfx::blit(200, {.handle = cpu}, {.handle = rt});
            auto done = bgfx::read({.handle = cpu}, result.data());
            while (bgfx::frame() < done)
                ;
            return result;
        };
        auto mean = [&](const std::vector<unsigned char>& p, int from, int to, int color) {
            size_t sum = 0;
            for (int y = sizePx / 3; y < sizePx * 2 / 3; y++)
                for (int x = from; x < to; x++)
                    sum += p[size_t(y * sizePx + x) * 4 + size_t(color)];
            return double(sum) / (sizePx / 3 * (to - from));
        };
        light.prepare(stage, jobs);
        const auto sky = shot();
        Object room;
        room.transform = {{0, 1.5f, 0}, {}, {4, 3, 4}};
        room.components.push_back({.type = "RoomLight"});
        stage.objects.push_back(room);
        auto lit = [&] { // Until the light in the room has changed.
            auto first = shot(), next = first;
            for (int i = 0; i < 4000 && changed(first, next) < 100; i++)
                Sleep(2), next = shot();
            return next;
        };
        const auto closed = lit();
        std::cout << "closed room without/with bounces " << mean(sky, 0, sizePx, 1) << " " << mean(closed, 0, sizePx, 1) << "\n";
        CHECK(mean(sky, 0, sizePx, 1) > 80 && mean(closed, 0, sizePx, 1) < 3);
        stage.lights.push_back({.type = Light::Type::Spot, .position = {-1, 1.5f, 0}, .direction = {-1, 0, 0}, .intensity = 40, .range = 20});
        const auto red = lit(); // The lamp only shines on the red wall, and that wall lights the others.
        std::cout << "red light on the white wall " << mean(red, sizePx * 2 / 5, sizePx * 3 / 5, 0) << " " << mean(red, sizePx * 2 / 5, sizePx * 3 / 5, 1) << "\n";
        CHECK(mean(red, sizePx * 2 / 5, sizePx * 3 / 5, 0) > 40 && mean(red, sizePx * 2 / 5, sizePx * 3 / 5, 0) > 2 * mean(red, sizePx * 2 / 5, sizePx * 3 / 5, 1));

        stage = {}, stage.lights.clear(), stage.sunlight = 0, stage.ambient = 0;
        std::vector<Light> many;
        for (int i = 0; i < 100; i++) {
            const Vec3 at{float(i % 10) * 4 - 18, 0, float(i / 10) * 4 - 18};
            put(at, {2, .2f, 2}, 0xffffffu);
            many.push_back({.position = {at.x, 1, at.z}, .intensity = 2, .range = 2});
        }
        look.eye = {0, 45, 0}, look.target = {}, look.up = {0, 0, 1};
        light.prepare(stage, jobs), light.lamps(many);
        const auto field = shot();
        std::set<int> bright;
        const float across = 2 * 44.9f * std::tan(bx::toRad(look.fov) / 2);
        for (int i = 0; i < 100; i++) {
            const int x = int((.5f + (float(i % 10) * 4 - 18) / across) * sizePx), y = int((.5f + (float(i / 10) * 4 - 18) / across) * sizePx);
            if (field[size_t(y * sizePx + x) * 4] > 60)
                bright.insert(i);
        }
        std::cout << "tiles with their own lamp " << bright.size() << "\n";
        CHECK(bright.size() == 100);

        stage = {}, stage.shadows = false;
        for (int i = 0; i < 30; i++)
            put({float(i) * .3f - 4.5f, 0, 0}, {.03f, 6, .03f}, 0x000000u), stage.objects.back().transform.rotation = {0, 0, .1f};
        look = {}, look.eye = {0, 0, -9}, look.target = {};
        light.prepare(stage, jobs);
        const auto hard = shot();
        CHECK(hard == shot());
        post.steady = true;
        const auto soft = shot(40), later = shot(3);
        auto worst = [&](const auto& a, const auto& b) {
            int most = 0;
            for (size_t i = 0; i < a.size(); i++)
                most = std::max(most, std::abs(a[i] - b[i]));
            return most;
        };
        std::cout << "steady edges to hard/from picture to picture " << worst(hard, soft) << " " << worst(soft, later) << "\n";
        CHECK(worst(hard, soft) > 60 && worst(soft, later) < 40);
        post.steady = false, post.motion = 1;
        shot(2);
        const auto still = shot();
        look.target = {1, 0, 0};
        const auto swept = shot(), rested = shot(2);
        post.motion = 0;
        const auto plain = shot();
        std::cout << "motion blur still/moving " << worst(hard, still) << " " << changed(swept, plain) << "\n";
        CHECK(worst(hard, still) <= 2 && changed(swept, plain) > 200 && worst(rested, plain) <= 2);
        // Only the thing that moves blurs.
        stage = {}, stage.shadows = false;
        put({-2, 0, 0}, {1, 1, 1}, 0xff0000u), put({2, 0, 0}, {1, 1, 1}, 0xff0000u);
        look = {}, look.eye = {0, 0, -9}, look.target = {}, post.motion = 1;
        light.prepare(stage, jobs);
        const auto stands = shot(3);
        stage.objects[0].transform.position.x -= .6f;
        const auto moves = shot();
        post.motion = 0;
        const auto there = shot();
        auto half = [&](const auto& a, const auto& b, int from) {
            size_t n = 0;
            for (int y = 0; y < sizePx; y++)
                for (int x = from; x < from + sizePx / 2; x++)
                    n += std::abs(a[size_t(y * sizePx + x) * 4] - b[size_t(y * sizePx + x) * 4]) > 8;
            return n;
        };
        std::cout << "a thing that moves blurs/one that stands " << half(moves, there, 0) << " " << half(moves, there, sizePx / 2) << "\n";
        CHECK(half(moves, there, 0) > 15 && half(moves, there, sizePx / 2) == 0 && half(stands, there, sizePx / 2) == 0);

        // A red wall shows in a smooth floor, but not in a rough one.
        stage = {}, stage.shadows = false, stage.lights.clear(), stage.sunlight = 0, stage.ambient = 1;
        put({0, -.5f, 0}, {20, 1, 20}, 0xffffffu), put({0, 2, 5}, {20, 4, 1}, 0x000000u);
        stage.objects[0].material.metallic = 1, stage.objects[0].material.roughness = .05f;
        stage.objects[1].material.emissive = {1, 0, 0};
        look.eye = {0, 1.5f, -4}, look.target = {0, .5f, 4};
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
        std::cout << "red in the floor without/with/rough " << dull << " " << smooth << " " << rough << "\n";
        CHECK(smooth > 120 && dull < 30 && rough < 30);

        // Mist: a lamp in it shows, and a wall in front of the lamp throws a shadow through it.
        stage = {}, stage.lights.clear(), stage.sunlight = 0, stage.ambient = 0;
        put({0, 0, 8}, {40, 40, 1}, 0x000000u);
        put({0, 0, 3}, {12, 12, 6}, 0xffffffu);
        stage.objects[1].components.push_back({.type = "Mist", .values = {{"thick", .2f}, {"uneven", 0.f}}});
        stage.lights = {{.position = {0, 0, 3}, .intensity = 60, .range = 20, .shadows = true}};
        look = {}, look.eye = {0, 0, -6}, look.target = {};
        light.prepare(stage, jobs);
        auto at = [&](const auto& p, float x, float y) { return int(p[(size_t((.5f - y / 2) * sizePx) * sizePx + size_t((.5f + x / 2) * sizePx)) * 4]); };
        const auto misty = shot(2);
        put({.6f, 0, 3}, {.1f, 1.4f, 1.4f}, 0x000000u);
        light.prepare(stage, jobs);
        const auto shaded = shot(2);
        std::cout << "mist at the lamp/beside it/in a shadow " << at(misty, 0, 0) << " " << at(misty, .5f, 0) << " " << at(shaded, .5f, 0) << " other side " << at(shaded, -.5f, 0) << "\n";
        CHECK(at(misty, 0, 0) > at(misty, .5f, 0) + 20 && at(misty, .5f, 0) > 20 && at(shaded, .5f, 0) < at(misty, .5f, 0) * 3 / 4 && std::abs(at(shaded, -.5f, 0) - at(misty, -.5f, 0)) < 8);

        // The shadow maps of a lamp are drawn again only when something in them moves.
        stage.objects[1].components.clear(), stage.objects[1].visible = false;
        const auto first = shot(2);
        const auto quiet = stats.draws;
        stage.objects.back().transform.position.y += .5f;
        shot();
        const auto busy = stats.draws;
        const auto later_ = shot();
        std::cout << "draws while the lamp's shadows stand/move " << quiet << " " << busy << " " << stats.draws << "\n";
        CHECK(busy > quiet && stats.draws == quiet && first != later_);

        // Red and green that look the same without red cones are apart afterwards.
        stage = {}, stage.lights.clear(), stage.shadows = false;
        put({0, 0, 0}, {40, 40, 1}, 0xa02020u);
        light.prepare(stage, jobs);
        const auto usual = shot();
        post.sight = 1;
        const auto helped = shot();
        post.sight = 0;
        const size_t mid = size_t(sizePx / 2 * sizePx + sizePx / 2) * 4;
        std::cout << "a red wall for all/for who does not see red " << int(usual[mid]) << " " << int(usual[mid + 2]) << " " << int(helped[mid]) << " " << int(helped[mid + 2]) << "\n";
        CHECK(helped[mid + 2] > usual[mid + 2] + 10 && std::abs(helped[mid] - usual[mid]) < 10);

        // Glass shows what is behind it in its own color. A rough one mixes it, and a solid one hides it.
        stage = {}, stage.lights.clear(), stage.shadows = false, stage.sunlight = 0, stage.ambient = 1;
        put({-10, 0, 6}, {20, 40, 1}, 0x000000u), put({10, 0, 6}, {20, 40, 1}, 0x000000u);
        stage.objects[1].material.emissive = {.5f, .5f, .5f};
        put({0, 0, 0}, {40, 40, .1f}, 0x20ff20u);
        stage.objects[2].components.push_back({.type = "Glass", .values = {{"clear", 1.f}, {"bend", 0.f}}});
        stage.objects[2].material.roughness = .05f, stage.objects[2].material.metallic = 0;
        light.prepare(stage, jobs);
        const int row = sizePx / 2;
        auto pixel = [&](const auto& p, float x, int color) { return int(p[size_t(row * sizePx + int((.5f + x / 2) * sizePx)) * 4 + size_t(color)]); };
        const auto clear = shot();
        stage.objects[2].material.roughness = 1;
        const auto frosted = shot();
        stage.objects[2].components[0].values["clear"] = 0;
        const auto solid = shot();
        auto step = [&](const auto& p, float x) { return pixel(p, x, 1) - pixel(p, -x, 1); };
        std::cout << "glass: green/red of the light behind it " << pixel(clear, .5f, 1) << " " << pixel(clear, .5f, 0) << ", its edge clear/frosted/solid " << step(clear, .06f) << " " << step(frosted, .06f) << " " << step(solid, .06f) << "\n";
        CHECK(pixel(clear, .5f, 1) > pixel(clear, .5f, 0) + 60 && pixel(clear, .5f, 1) > pixel(clear, -.5f, 1) + 60 && step(clear, .06f) > 60 && step(frosted, .06f) < step(clear, .06f) * 3 / 4 && std::abs(step(solid, .06f)) < 12);

        // Behind green glass there is red glass: next to nothing is left of the white light, while each alone shows its color.
        stage = {}, stage.lights.clear(), stage.shadows = false, stage.sunlight = 0, stage.ambient = 1;
        put({0, 0, 6}, {60, 60, 1}, 0x000000u), put({0, 0, 2}, {40, 40, .1f}, 0xff2020u), put({-10, 0, 0}, {20, 40, .1f}, 0x20ff20u);
        stage.objects[0].material.emissive = {.5f, .5f, .5f};
        for (size_t i : {1, 2})
            stage.objects[i].components.push_back({.type = "Glass", .values = {{"clear", 1.f}, {"bend", 0.f}}}), stage.objects[i].material.roughness = .05f, stage.objects[i].material.metallic = 0;
        light.prepare(stage, jobs);
        const auto twice = shot();
        std::cout << "red glass red/green " << pixel(twice, .5f, 0) << " " << pixel(twice, .5f, 1) << ", and behind green glass " << pixel(twice, -.5f, 0) << " " << pixel(twice, -.5f, 1) << "\n";
        CHECK(pixel(twice, .5f, 0) > pixel(twice, .5f, 1) + 60 && pixel(twice, -.5f, 0) < pixel(twice, .5f, 0) - 40 && pixel(twice, -.5f, 1) < pixel(twice, .5f, 0) - 40);

        // White smoke in the sun, and the same in the shadow of a wall that is behind the camera.
        stage = {}, stage.lights.clear(), stage.sun = unit(Vec3{0, .02f, -1}), stage.sunlight = 3, stage.ambient = .1f;
        put({0, 0, 60}, {200, 200, 1}, 0x000000u), put({5, 0, -30}, {10, 60, .1f}, 0xffffffu);
        light.prepare(stage, jobs);
        Particles puffs;
        for (float x : {-2.f, 2.f})
            puffs.all.push_back({.position = {x, 0, 6}, .velocity = {}, .color = 0xffffffu, .opacity = 1, .size = 2.5f, .angle = 0});
        light.particles({puffs});
        const auto inShade = shot();
        stage.objects[1].cast = false;
        const auto sunny = shot();
        light.particles({});
        auto brightest = [&](const auto& p, bool right) {
            int most = 0;
            for (int y = 0; y < sizePx; y++)
                for (int x = right ? sizePx / 2 : 0; x < (right ? sizePx : sizePx / 2); x++)
                    most = std::max(most, int(p[size_t(y * sizePx + x) * 4 + 1]));
            return most;
        };
        std::cout << "smoke in the sun/in the shadow " << brightest(inShade, false) << " " << brightest(inShade, true) << ", without the wall " << brightest(sunny, true) << "\n";
        CHECK(brightest(inShade, true) < brightest(inShade, false) - 50 && std::abs(brightest(sunny, true) - brightest(sunny, false)) < 6);

        // The sun shines through red glass on a white wall: red light on it, and white beside it. Nothing when it casts none.
        stage = {}, stage.lights.clear(), stage.sun = unit(Vec3{0, .02f, -1}), stage.sunlight = 1.5f, stage.ambient = .1f;
        put({0, 0, 6}, {60, 60, 1}, 0xffffffu), put({0, 40, 0}, {60, 60, .1f}, 0xff1010u);
        stage.objects[1].components.push_back({.type = "Glass", .values = {{"clear", 1.f}}}), stage.objects[1].material.metallic = 0;
        stage.objects[1].transform.position = {5, 0, -30}, stage.objects[1].transform.scale = {10, 60, .1f}; // Behind the camera.
        light.prepare(stage, jobs);
        const auto redLight = shot();
        stage.objects[1].cast = false;
        const auto noLight = shot();
        std::cout << "light through red glass, red/green " << pixel(redLight, .5f, 0) << " " << pixel(redLight, .5f, 1) << ", beside it " << pixel(redLight, -.5f, 0) << " " << pixel(redLight, -.5f, 1) << ", without " << pixel(noLight, .5f, 1) << "\n";
        CHECK(pixel(redLight, .5f, 0) > pixel(redLight, .5f, 1) + 60 && std::abs(pixel(redLight, -.5f, 0) - pixel(redLight, -.5f, 1)) < 8 && std::abs(pixel(noLight, .5f, 1) - pixel(redLight, -.5f, 1)) < 8);

        // Lines around a thing, and steps of light on a ball.
        stage = {}, stage.lights.clear(), stage.shadows = false, stage.ambient = 1;
        put({0, 0, 6}, {60, 60, 1}, 0xffffffu), put({0, 0, 0}, {2.5f, 2.5f, 2.5f}, 0xffffffu);
        stage.objects[1].transform.rotation = {.5f, .6f, 0};
        light.prepare(stage, jobs);
        auto dark = [&](const auto& p) { return std::ranges::count_if(std::views::iota(0, int(p.size() / 4)), [&](int k) { const size_t i = size_t(k); return p[i * 4 + 1] < 40; }); };
        const auto unlined = dark(shot());
        post.ink = 1;
        const auto lined = dark(shot());
        post.ink = 0;
        std::cout << "dark pixels without/with lines " << unlined << " " << lined << " of " << sizePx * sizePx << "\n";
        CHECK(unlined == 0 && lined > sizePx && lined < sizePx * sizePx / 8);
        stage.objects[1].model = "@sphere", stage.objects[1].transform.scale = {8, 8, 8};
        light.prepare(stage, jobs);
        auto shades = [&](const auto& p) {
            std::set<int> all;
            for (size_t i = 0; i < p.size(); i += 4)
                all.insert(p[i + 1]);
            return all.size();
        };
        const auto smoothly = shades(shot());
        auto flat = [&](const auto& p) { // Pixels with one of the four shades that there are most of.
            std::vector<int> all(256);
            for (size_t i = 0; i < p.size(); i += 4)
                all[p[i + 1]]++;
            std::ranges::sort(all, std::greater{});
            return all[0] + all[1] + all[2] + all[3];
        };
        const int even = flat(shot());
        post.tones = 2;
        const int stepped = flat(shot());
        post.tones = 0;
        post.grain = 1;
        const auto noisy = shot();
        post.grain = 0;
        std::cout << "pixels of the main shades smooth/in steps " << even << " " << stepped << ", shades without/with grain " << smoothly << " " << shades(noisy) << "\n";
        CHECK(stepped > even + sizePx * sizePx / 10 && shades(noisy) > smoothly);

        // The colors part at the edge of the picture, and a lamp shows again on the other side of the middle.
        stage = {}, stage.lights.clear(), stage.shadows = false, stage.sunlight = 0, stage.ambient = 0;
        put({0, 0, 6}, {60, 60, 1}, 0x000000u), put({-1.7f, 0, 0}, {.5f, .5f, .5f}, 0x000000u);
        stage.objects[1].material.emissive = {30, 30, 30};
        light.prepare(stage, jobs);
        auto colored = [&](const auto& p) { return std::ranges::count_if(std::views::iota(0, int(p.size() / 4)), [&](int k) { const size_t i = size_t(k); return std::abs(p[i * 4] - p[i * 4 + 2]) > 40; }); };
        const auto together = colored(shot());
        post.fringe = 1;
        const auto apart = colored(shot());
        post.fringe = 0;
        auto right = [&](const auto& p) {
            int most = 0;
            for (size_t i = 0; i < p.size() / 4; i++)
                most = i % sizePx > sizePx * 5 / 8 ? std::max(most, int(p[i * 4 + 1])) : most;
            return most;
        };
        const int plainly = right(shot());
        post.flare = 1;
        const int flares = right(shot());
        post.flare = 0;
        std::cout << "colored pixels at an edge without/with fringes " << together << " " << apart << ", other side of a lamp without/with flare " << plainly << " " << flares << "\n";
        CHECK(together == 0 && apart > 2 && plainly < 10 && flares > plainly + 10);

        // In water, far things go over into its color.
        stage = {}, stage.lights.clear(), stage.shadows = false, stage.ambient = 1;
        put({0, 0, 20}, {60, 60, 1}, 0xff2020u);
        light.prepare(stage, jobs);
        const auto dry = shot();
        put({0, -5, 0}, {100, 20, 100}, 0x2050ffu);
        stage.objects[1].components.push_back({.type = "Water", .values = {{"clear", 4.f}, {"height", 0.f}}});
        light.prepare(stage, jobs);
        const auto wet = shot();
        std::cout << "red and blue of a wall in air/in water " << pixel(dry, 0, 0) << " " << pixel(dry, 0, 2) << " / " << pixel(wet, 0, 0) << " " << pixel(wet, 0, 2) << "\n";
        CHECK(pixel(dry, 0, 0) > pixel(dry, 0, 2) + 60 && pixel(wet, 0, 2) > pixel(wet, 0, 0) + 40);

        // Plants bend away from who stands between them.
        stage = {}, stage.lights.clear(), stage.shadows = false, stage.ambient = 1;
        put({0, -100, 0}, {.2f, 2, .2f}, 0xffffffu);
        Object meadow;
        meadow.model = "@terrain";
        auto land = std::make_shared<Terrain>(32, 16.f);
        land->kinds.push_back({.object = 0, .sway = .2f});
        for (int i = 0; i < 24; i++)
            land->plants.push_back({(float(i) - 11.5f) * .3f, 0, 0, 1, 0});
        meadow.terrain = land;
        stage.objects.push_back(meadow);
        look = {}, look.eye = {0, 1.2f, -6}, look.target = {0, 1, 0};
        light.prepare(stage, jobs);
        const auto alone = shot(2);
        light.push({{0, 0, 0, 1.5f}});
        const auto parted = shot(2);
        light.push({});
        const auto back_ = shot(2);
        auto differs = [&](const auto& a, const auto& b) { return std::ranges::count_if(std::views::iota(0, int(a.size() / 4)), [&](int k) { const size_t i = size_t(k); return std::abs(a[i * 4] - b[i * 4]) > 12; }); };
        std::cout << "pixels that change when someone stands in plants/is gone " << differs(alone, parted) << " " << differs(alone, back_) << "\n";
        CHECK(differs(alone, parted) > sizePx && differs(alone, back_) == 0);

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
        std::cout << "pixels that dark roots change above/below " << darker(alone, rooted, true) << " " << darker(alone, rooted, false) << "\n";
        CHECK(darker(alone, rooted, true) == 0 && darker(alone, rooted, false) > 100);
        plant.roots = 0, plant.shades = 1;
        CHECK(differs(alone, shot(2)) > 100);
        plant.shades = 0;
        look.eye = {0, 8, -.1f}, look.target = {0, 0, 0};
        for (int cells : {32, 64}) { // The second one has another size: its texture is made again.
            auto bare = std::make_shared<Terrain>(cells, 16.f);
            bare->kinds = land->kinds, bare->plants = land->plants;
            bare->kinds[0].distance = 1; // Too far away to be drawn: only the ground is left.
            auto& shown = stage.objects[1].terrain;
            shown = bare, plant.roots = 0;
            const auto before = shot(2);
            plant.roots = .5f;
            const auto under = shot(2);
            auto none = std::make_shared<Terrain>(*bare);
            none->plants.clear(), shown = none;
            const auto cleared = shot(2);
            std::cout << "ground under dark roots, " << cells << " cells: " << darker(before, under, true) + darker(before, under, false) << ", without the plants " << differs(before, cleared) << "\n";
            CHECK(darker(before, under, true) >= 0 && darker(before, under, false) > 50 && differs(before, cleared) == 0);
        }
        { // Grass that stands on the terrain as an object darkens all of its square. Without blades only the ground is left.
            Object grass;
            grass.model = (runtime / "assets/grass.glb#mesh0.0").string();
            stage.objects.push_back(grass);
            light.prepare(stage, jobs), light.grass({.density = 0}, 0, false);
            const auto before = shot(2);
            stage.objects[2].material.roots = .1f;
            const auto under = shot(2);
            stage.objects[2].visible = false;
            std::cout << "ground under grass with dark roots " << darker(before, under, true) + darker(before, under, false) << ", hidden " << differs(before, shot(2)) << "\n";
            CHECK(darker(before, under, true) > 500 && darker(before, under, false) > 500 && differs(before, shot(2)) == 0);
            light.grass({}, 0, false);
        }
        { // Cut out: half of a red card is not there. That half shows the wall behind it, and casts no shadow on it.
            const auto halfFile = own("half.png");
            Image half{64, 64, std::vector<uint8_t>(64 * 64 * 4, 255)};
            for (size_t i = 0; i < half.pixels.size(); i += 4)
                half.pixels[i + 1] = half.pixels[i + 2] = 0, half.pixels[i + 3] = i / 4 % 64 < 32 ? 0 : 255;
            savePng(half, halfFile);
            auto count = [&](const auto& p, auto fits) {
                int n = 0;
                for (size_t i = 0; i < p.size(); i += 4)
                    n += fits(int(p[i]), int(p[i + 1]));
                return n;
            };
            auto reds = [&](const auto& p) { return count(p, [](int r, int g) { return r > g + 50; }); };
            auto darks = [&](const auto& p) { return count(p, [](int r, int g) { return r < 90 && g < 90; }); };
            auto isHalf = [](int part, int whole) { return whole > 300 && part > whole * .4f && part < whole * .6f; };
            stage = {}, stage.lights.clear(), stage.ambient = .05f, stage.sun = {-.7f, .02f, -1};
            put({0, 0, 3}, {20, 20, .1f}, 0xffffffu), put({-.8f, 0, 0}, {1.6f, 1.6f, 1.6f}, 0xffffffu);
            auto& card = stage.objects[1];
            card.model = "@sheet", card.material.texture = halfFile.string();
            look = {}, look.eye = {0, 0, -5}, look.target = {0, 0, 0};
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
                    std::cout << "a card and its half, red " << reds(whole) << " " << reds(part) << ", shadow " << darks(whole) << " " << darks(part) << "\n";
                    CHECK(isHalf(reds(part), reds(whole)) && isHalf(darks(part), darks(whole)));
                }
            }
            post.ssao = false, stage.lights.clear(), stage.sunlight = 1;
            // Its back is as bright as a front that faces the light.
            stage.shadows = false, card.material.cutout = .5f;
            auto brightest = [&](const auto& p) {
                int most = 0;
                for (size_t i = 0; i < p.size(); i += 4)
                    most = p[i] > p[i + 1] + 50 ? std::max(most, int(p[i])) : most;
                return most;
            };
            const int front = brightest(shot(2));
            card.transform.rotation = {0, 3.14159f, 0};
            const int behind = brightest(shot(2));
            card.transform.rotation = {};
            std::cout << "brightness of the front and the back of a card " << front << " " << behind << "\n";
            CHECK(front > 100 && std::abs(front - behind) < 30);
            // The picture of it for far away has the same hole.
            card.details = {{DetailStep::Show::Impostor, .9f}};
            look.eye = {-.8f, 0, -4}, look.target = {-.8f, 0, 0}, look.fov = 90;
            const int pictured = reds(shot(3)), flat = int(stats.impostors), few = int(stats.triangles);
            card.details[0].below = light.detailOf(1).size; // At the limit both are drawn, and each has a part of the pixels.
            const int changing = reds(shot(3)), alsoFlat = int(stats.impostors), drawn = int(stats.triangles);
            card.material.cutout = 0;
            const int whole = reds(shot(3));
            std::cout << "red of a card/with a hole/as a picture/on the way to it " << whole << " " << pictured << " " << changing << ", triangles as a picture/on the way " << few << " " << drawn << "\n";
            CHECK(flat == 1 && isHalf(pictured, whole) && isHalf(changing, whole) && alsoFlat == 1 && drawn > few);
            card.details.clear();
            // Nothing is left of a picture that is see-through everywhere: also of a character with bones.
            for (size_t i = 3; i < half.pixels.size(); i += 4)
                half.pixels[i] = 0;
            savePng(half, own("none.png"));
            card.material.texture = own("none.png").string(), card.material.cutout = .5f, stage.shadows = true;
            card.visible = false;
            light.prepare(stage, jobs);
            const auto empty = shot(2);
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
            std::cout << "pixels of a character without/with holes " << boned << " " << changed(empty, shot(2)) << "\n";
            CHECK(boned > 100 && changed(empty, shot(2)) == 0);
            std::filesystem::remove(halfFile), std::filesystem::remove(own("none.png"));
        }
        light.prepare(beacon, jobs);
    }
    {
        // Background loading: nothing is drawn before poll uploads it, then everything is.
        Lighting fresh(runtime / "shaders");
        fresh.request(beacon, jobs);
        auto before = fresh.draw(beacon, beacon.matrices(), bc, sizePx, sizePx);
        CHECK(before.objects == 0 && before.loading == 3);
        bgfx::frame();
        for (int i = 0; i < 2000 && fresh.poll(); i++)
            Sleep(1);
        CHECK(!fresh.pending() && fresh.failures().empty());
        auto after = fresh.draw(beacon, beacon.matrices(), bc, sizePx, sizePx);
        CHECK(after.objects == 3 && after.loading == 0);
        bgfx::frame();
        Object missing;
        missing.model = "absent-model.obj";
        beacon.objects.push_back(missing);
        fresh.request(beacon, jobs);
        for (int i = 0; i < 2000 && fresh.poll(); i++)
            Sleep(1);
        CHECK(fresh.failures().contains("absent-model.obj"));
        auto partial = fresh.draw(beacon, beacon.matrices(), bc, sizePx, sizePx);
        CHECK(partial.objects == 3 && partial.loading == 1);
        bgfx::frame();
        bool threw = false;
        try {
            fresh.prepare(beacon, jobs);
        } catch (const std::runtime_error&) {
            threw = true;
        }
        CHECK(threw);
        beacon.objects.pop_back();
        // Hot reload: a changed file is reloaded, a broken one is reported, a fixed one recovers.
        namespace fs = std::filesystem;
        auto texture = fs::absolute(std::string("reload-check-") + bgfx::getRendererName(bgfx::getRendererType()) + ".ppm"); // The tests of all graphics APIs run at the same time here.
        fs::copy_file(runtime / "assets/grid.ppm", texture, fs::copy_options::overwrite_existing);
        beacon.objects[1].material.texture = texture.string();
        fresh.prepare(beacon, jobs);
        CHECK(fresh.failures().empty() && fresh.reload(beacon, jobs) == 0);
        int bump = 0;
        auto rewrite = [&](std::string bytes) {
            std::ofstream(texture, std::ios::binary) << bytes;
            fs::last_write_time(texture, fs::last_write_time(texture) + std::chrono::seconds(++bump * 5));
            CHECK(fresh.reload(beacon, jobs) == 1);
            for (int i = 0; i < 2000 && fresh.poll(); i++)
                Sleep(1);
        };
        rewrite(std::string("P6 1 1 255\n") + std::string("\xff\0\0", 3));
        CHECK(fresh.failures().empty());
        rewrite("not an image");
        CHECK(fresh.failures().contains(texture.string()));
        CHECK(fresh.draw(beacon, beacon.matrices(), bc, sizePx, sizePx).objects == 3); // Falls back to white.
        bgfx::frame();
        rewrite(std::string("P6 1 1 255\n") + std::string("\0\xff\0", 3));
        CHECK(fresh.failures().empty() && !fresh.pending());
        fs::copy_file(runtime / "assets/grid.ppm", texture, fs::copy_options::overwrite_existing);
        fresh.reload(beacon, jobs);
        beacon.environment = texture.string();
        fresh.prepare(beacon, jobs);
        CHECK(fresh.reload(beacon, jobs) == 0);
        fs::last_write_time(texture, fs::last_write_time(texture) + std::chrono::seconds(++bump * 5));
        CHECK(fresh.reload(beacon, jobs) == 2); // The object has it too.
        for (int i = 0; i < 2000 && fresh.poll(); i++)
            Sleep(1);
        CHECK(fresh.failures().empty() && fresh.reload(beacon, jobs) == 0);
        beacon.environment.clear();
        fs::remove(texture);
    }
    {
        // Terrain: heights, layers and textures change the picture, and a changed part looks like a full upload.
        Level field;
        field.lights.clear();
        Object o;
        o.model = "@terrain", o.material.roughness = 1, o.material.metallic = 0;
        Terrain t(64, 64);
        o.terrain = std::make_shared<Terrain>(t);
        field.objects = {o};
        Camera above;
        above.eye = {0, 55, -35};
        light.prepare(field, jobs);
        auto look = [&](Lighting& l, uint32_t* parts = nullptr) {
            auto s = l.draw(field, field.matrices(), above, sizePx, sizePx);
            if (parts)
                *parts = s.queued;
            std::vector<unsigned char> result(sizePx * sizePx * 4);
            bgfx::blit(4, {.handle = cpu}, {.handle = rt});
            auto completion = bgfx::read({.handle = cpu}, result.data());
            for (int i = 0; i < 12; i++)
                if (bgfx::frame() >= completion)
                    return result;
            throw std::runtime_error("GPU timeout");
        };
        uint32_t parts = 0;
        auto level0 = look(light, &parts);
        CHECK(parts == 4);
        t.apply({.x = 0, .z = 2, .radius = 14, .amount = 9});
        field.objects[0].terrain = std::make_shared<Terrain>(t);
        auto hill = look(light);
        t.apply({.kind = Terrain::Brush::Kind::Paint, .x = 8, .z = 0, .radius = 14, .amount = 1, .layer = 3});
        field.objects[0].terrain = std::make_shared<Terrain>(t);
        auto painted = look(light);
        t.layers[0].texture = (runtime / "assets/grid.ppm").string(), t.layers[0].color = 0xffffff;
        field.objects[0].terrain = std::make_shared<Terrain>(t);
        light.prepare(field, jobs);
        auto textured = look(light);
        Lighting whole(runtime / "shaders");
        whole.prepare(field, jobs);
        auto complete = look(whole);
        std::cout << "changed pixels terrain hill/paint/texture " << changed(level0, hill) << " " << changed(hill, painted) << " "
                  << changed(painted, textured) << "\n";
        CHECK(changed(level0, hill) > 300 && changed(hill, painted) > 300 && changed(painted, textured) > 2000);
        CHECK(changed(textured, complete) == 0);
        float reach = 0;
        CHECK(light.pick(field, field.matrices(), {0, 50, 2}, {0, -1, 0}, &reach) == 0 && std::abs(reach - 41) < .01f);
        // Layers that meet by height: bright stripes of the first come through the second. Then the same with the height in the alpha.
        Terrain two(32, 64);
        for (size_t i = 0; i < two.weights.size(); i++)
            if (i % 33 > 16)
                two.weights[i] = {128, 127, 0, 0};
        two.layers[0].color = {1, 0, 0}, two.layers[1].color = {0, 1, 0}, two.layers[0].tile = 16;
        for (bool alpha : {false, true}) {
            Image stripes{64, 64, std::vector<uint8_t>(64 * 64 * 4, 255)};
            for (size_t i = 0; i < stripes.pixels.size(); i++)
                if (i / 4 % 64 < 32 && (i % 4 == 3) == alpha)
                    stripes.pixels[i] = 100;
            const auto file = own(alpha ? "stripes-alpha.png" : "stripes.png");
            savePng(stripes, file);
            two.layers[0].texture = file.string();
            auto show = [&](float blend) {
                two.blend = blend;
                field.objects[0].terrain = std::make_shared<Terrain>(two);
                light.prepare(field, jobs);
                return look(light);
            };
            // The red pixels with some green in the half that has both, and those of the other half that changed.
            const auto fade = show(0), meet = show(1);
            int before = 0, after = 0, alone = 0, sides[2]{};
            for (size_t i = 0; i < fade.size(); i += 4) {
                const bool mixed = fade[i + 1] > 60;
                sides[mixed]++;
                auto red = [&](auto& p) { return p[i] > p[i + 1] * 3 / 2; };
                before += mixed && red(fade), after += mixed && red(meet);
                alone += fade[i] > 60 && fade[i + 1] < 20 && std::abs(fade[i] - meet[i]) > 3;
            }
            std::cout << "red where two layers fade/meet by height " << before << " " << after << " of " << sides[1] << ", changes in the layer alone " << alone << "\n";
            CHECK(sides[1] > 1000 && before < sides[1] / 50 && after > sides[1] / 4 && after < sides[1] * 3 / 4 && alone == 0);
            std::filesystem::remove(file);
        }
        { // A step of one copy of the texture to the side gives the same picture, but not when the layer hides its repeats.
            Image spots{64, 64, std::vector<uint8_t>(64 * 64 * 4, 255)};
            for (size_t i = 0; i < spots.pixels.size(); i++)
                if (i % 4 != 3 && (i / 4 % 64 < 24) && i / 256 < 24)
                    spots.pixels[i] = 40;
            const auto file = own("spots.png");
            savePng(spots, file);
            Terrain wide(32, 512);
            wide.layers[0] = {0xffffff, file.string(), 8};
            light.graphics({.noise = 0});
            auto at = [&](float x) {
                field.objects[0].terrain = std::make_shared<Terrain>(wide), field.objects[0].transform.position.x = x;
                light.prepare(field, jobs);
                return look(light);
            };
            auto bright = [](const auto& p) {
                double sum = 0;
                for (size_t i = 0; i < p.size(); i += 4)
                    sum += p[i];
                return sum / double(p.size() / 4);
            };
            const auto same = changed(at(0), at(8));
            const auto plain = bright(at(0));
            wide.layers[0].vary = true;
            const auto one = at(0);
            const auto other = changed(one, at(8));
            std::cout << "pixels that differ one copy further/with hidden repeats " << same << " " << other << ", brightness " << plain << " " << bright(one) << "\n";
            CHECK(same < 100 && other > 2000 && std::abs(plain - bright(one)) < plain * .05);
            light.graphics({}), field.objects[0].transform.position.x = 0;
            std::filesystem::remove(file);
        }
        field.objects.clear();
        look(light); // Frees the terrain.
    }
    bgfx::destroy(cpu);
    bgfx::destroy(fb);
    int green = 0, red = 0;
    for (size_t i = 0; i < pixels.size(); i += 4) {
        green += pixels[i + 1] > 200 && pixels[i] < 80;
        red += pixels[i] > 110 && pixels[i + 1] < 50;
    }
    std::cout << bgfx::getRendererName(bgfx::getRendererType()) << " green=" << green << " red=" << red
              << "\n";
    CHECK(green > 300 && red > 300);
}
int main(int argc, char** argv) {
    if (argc != 4)
        return 1;
    HWND hwnd = CreateWindowW(L"STATIC", L"Engine renderer test", WS_OVERLAPPEDWINDOW, 0, 0, 320, 240,
                              nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
    if (!hwnd)
        return 2;
    std::string api = argv[1];
    auto type = api == "vk" ? bgfx::RendererType::Vulkan
                            : api == "gl" ? bgfx::RendererType::OpenGL : api == "d3d12" ? bgfx::RendererType::Direct3D12 : bgfx::RendererType::Direct3D11;
    bgfx::renderFrame();
    bgfx::Init init;
    init.type = type;
    init.swapChain.nwh = hwnd;
    init.swapChain.width = 320;
    init.swapChain.height = 240;
    if (!bgfx::init(init))
        return 3;
    int result = 0;
    try {
        CHECK(bgfx::getRendererType() == type);
        exercise(argv[2], argv[3]);
    } catch (const std::exception& e) {
        std::cerr << e.what() << "\n";
        result = 4;
    }
    bgfx::shutdown();
    DestroyWindow(hwnd);
    return result;
}
