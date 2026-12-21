#pragma once
#include <engine/course.hpp>
namespace engine {
inline Level fluxRun(int theme = 0) {
    if (theme < 0 || theme > 3)
        throw std::invalid_argument("Unknown course template");
    Level scene;
    scene.lights.clear();
    scene.zenith = 0x100c3d;
    scene.horizon = 0xe673a3;
    scene.ground = 0x141634;
    scene.sun = {-.55f, .82f, .42f};
    scene.sunlight = 2.2f;
    scene.ambient = .58f;
    scene.shadowDistance = 44;
    auto box = [&](std::string name, Vec3 p, Vec3 s, Color c, Color glow = 0x000000) -> Object& {
        auto& o = scene.objects.emplace_back();
        o.name = name;
        o.transform.position = p;
        o.transform.scale = s;
        o.material.color = c;
        o.material.emissive = glow;
        o.material.roughness = .38f;
        o.cast = false;
        return o;
    };
    Color ice{.04f, 2.4f, 3.8f}, pink{3.8f, .04f, .6f}, gold{4, 1.65f, .025f};
    if (theme == 1) {
        scene.horizon = 0xff9949;
        scene.zenith = 0x5c235b;
        ice = {4, .95f, .05f};
        pink = {1, .12f, 3};
    }
    if (theme == 2) {
        scene.horizon = 0x37a6b0;
        scene.zenith = 0x040626;
        ice = {.1f, 3, .8f};
        pink = {.15f, 1, 4};
    }
    if (theme == 3) {
        scene.horizon = 0x9445ff;
        scene.zenith = 0x090021;
        ice = {2.2f, .04f, 4};
        pink = {.08f, 2, 4};
    }
    auto& orb = box("Pilot", {0, .68f, 0}, {1.25f, 1.25f, 1.25f}, 0x19e5ff, {0, .3f, .6f});
    orb.model = "@sphere";
    orb.body = Body::Dynamic;
    orb.role = GameRole::Player;
    orb.material.metallic = .55f;
    orb.friction = .5f;
    orb.bounce = 0;
    orb.cast = true;
    if (theme) {
        orb.driveSpeed = 11 + theme;
        orb.response = 16 + theme;
    }
    box("Runway", {0, -.45f, 41}, {13, .9f, 94}, 0x252444).body = Body::Fixed;
    for (int j = 0; j < 23; ++j) {
        float z = j * 4.f - 4;
        for (int i = -1; i <= 1; ++i) {
            auto& lane =
                box("Lane panel", {4.f * i, .008f, z}, {3.92f, .015f, 3.91f}, (i + j) % 2 ? 0x34375c : 0x303353);
            if (theme)
                lane.material.color = theme == 1 ? 0x482d42 : theme == 2 ? 0x102f41 : 0x241740;
            lane.material.metallic = .3f;
        }
        for (int side : {-1, 1}) {
            float sign = float(side);
            box("Edge light", {sign * 6.28f, 0, z}, {.17f, .12f, 3.76f}, 0xffffff, ice);
            box("Guide", {sign * 2, .021f, z}, {.05f, .02f, 1.25f}, 0x93e2fa, {.05f, .35f, .48f});
            if (j % 2 == 0) {
                box("Bollard", {sign * 6.46f, .48f, z}, {.24f, 1, .4f}, 0x1b1935);
                box("Beacon", {sign * 6.46f, 1, z}, {.26f, .13f, .42f}, 0xffffff, ice);
            }
        }
    }
    const int routes[4][9] = {
        {0, -1, 1, 0, 1, -1}, {1, 0, -1, 0, 1, -1, 0}, {-1, 1, 0, -1, 1, -1, 0, 1}, {0, 1, -1, 1, 0, -1, 1, -1, 0}};
    for (int i = 0; i < 6 + theme; ++i) {
        float x = 4.f * routes[theme][i], z = 9 + 65.f * i / (5 + theme);
        auto& gem = box("Core " + std::to_string(i + 1), {x, 1.05f, z}, {1.07f, 1.07f, 1.07f}, 0xffb400, gold);
        gem.transform.rotation = {.65f, .78f, .72f};
        gem.body = Body::Fixed;
        gem.trigger = true;
        gem.role = GameRole::Pickup;
        Light lamp;
        lamp.position = {x, 1.3f, z};
        lamp.color = 0xff9a0a;
        lamp.intensity = 10;
        lamp.range = 4;
        scene.lights.push_back(lamp);
        for (int lane = -1; lane <= 1; ++lane) {
            if (lane * 4 == x)
                continue;
            float a = 4.f * lane;
            auto& barrier = box("Laser fence", {a, .58f, z}, {3.75f, 1.2f, .52f}, 0xc10a36, {1.45f, .008f, .055f});
            barrier.body = Body::Fixed;
            barrier.trigger = true;
            barrier.role = GameRole::Hazard;
            for (int k = -2; k <= 2; ++k)
                box("Caution", {a + k * .68f, .62f, z - .27f}, {.16f, 1.04f, .035f}, 0x360d29).transform.rotation.z =
                    -.42f;
            box("Hot edge", {a, 1.19f, z}, {3.8f, .07f, .57f}, 0xffffff, pink);
        }
        for (int side : {-1, 1}) {
            box("Gantry", {side * 6.9f, 3, z}, {.45f, 6, .6f}, 0x242444);
            box("Gantry light", {side * 6.9f, 3, z - .32f}, {.1f, 6, .05f}, 0xffffff, pink);
        }
        box("Crossbeam", {0, 6, z}, {14.25f, .36f, .55f}, 0x221836);
        box("Gate marker", {x, 5.96f, z - .32f}, {3.5f, .14f, .08f}, 0xffffff, gold);
    }
    auto& goal = box("Finish gate", {0, 1.5f, 83}, {13, 3, 1}, 0x000000);
    goal.visible = false;
    goal.body = Body::Fixed;
    goal.trigger = true;
    goal.role = GameRole::Finish;
    for (int i = 0; i < 24; i++)
        for (int j = 0; j < 2; j++)
            box("Finish line", {i * .5f - 5.75f, .025f, 82.5f + j * .5f}, {.5f, .025f, .5f},
                (i + j) % 2 ? 0xffffff : 0x101028);
    for (int side : {-1, 1})
        box("Finish tower", {side * 6.3f, 3, 83}, {.4f, 6, .4f}, 0xffffff, ice);
    box("Finish light", {0, 6, 83}, {13, .4f, .4f}, 0xffffff, ice);
    // Stagger the skyline to keep the nearest corners outside the follow camera.
    for (int i = 0; i < 30; i++)
        for (int side : {-1, 1}) {
            float z = i * 5.f - 7;
            float x = side * (15.f + (i * 17 + side * 3 + 13) % 12);
            float h = 2.f + (i * 11 + side * 7 + 19) % 17;
            if (theme == 1) {
                auto& rock = box("Basalt", {x, -1, z}, {5, h + 5, 5}, i % 2 ? 0x933b32 : 0x542639);
                rock.transform.rotation.z = side * .19f;
                box("Magma seam", {x - side * 1.7f, h * .38f, z - 2.52f}, {.18f, h * .62f, .1f}, 0xffffff, ice);
                continue;
            }
            if (theme == 2) {
                auto& shard = box("Glacier", {x, -1, z}, {3, h + 7, 3}, 0x246783, {.015f, .22f, .33f});
                shard.transform.rotation = {.35f, .48f, side * .44f};
                box("Floating light", {x, h * .65f, z}, {1.4f, 1.4f, 1.4f}, 0xffffff, ice).model = "@sphere";
                continue;
            }
            if (theme == 3) {
                for (int k = 0; k < 4; ++k) {
                    auto& block = box("Orbit", {x, h * .32f - 4 + k * 2.35f, z}, {2.5f, .64f, 2.5f}, 0x401171,
                                      k == 3 ? ice : Color{.14f, .02f, .35f});
                    block.transform.rotation = {.12f, .4f * k, .22f};
                }
                continue;
            }
            box("Tower", {x, h * .5f - 4, z}, {4.2f, h + 8, 4.2f}, i % 2 ? 0x1f2046 : 0x302343);
            for (int k = 0; k < 3; ++k)
                box("Skyline", {x, h - 1 - k * .66f, z - 2.11f}, {3.45f, .13f, .05f}, 0xffffff,
                    i % 3 ? Color{.04f, .47f, .88f} : Color{1, .055f, .42f});
        }
    scene.validate();
    return scene;
}
} // namespace engine
