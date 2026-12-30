// Exercise actual instanced plants with a fixed camera and clock. No other moving objects.
static void checkGrass(const fs::path& home, const fs::path& out, Lighting& light, Jobs& jobs, Target& dst, char set) {
    auto field = Level::load(home / "Levels" / ("Woodland trail" + suffix(set) + ".level"));
    const std::string names[] = {"young meadow grass", "meadow grass", "old meadow grass", "dry meadow grass", "trampled clover grass",
        "young arching grass", "arching grass", "old arching grass", "dry arching grass", "young clover grass",
        "clover grass", "old clover grass", "young verge grass", "verge grass", "old verge grass"};
    for (int step = 0; step < 3; step++) {
        for (int row = 0; row < 3; row++) {
            Terrain t(32, 32);
            for (auto& layer : t.layers)
                layer.color = {.52f, .52f, .5f};
            Level l;
            l.lights.clear();
            l.look.lively = l.look.exact = true;
            l.shadows = false;
            l.sun = {-.35f, .8f, -.3f};
            l.objects.push_back(thing("Ground"));
            l.objects[0].model = "@terrain";
            l.objects[0].material.color = {.31f, .31f, .28f};
            std::vector<std::array<float, 4>> feet;
            for (int i = 0; i < 5; i++) {
                const auto& source = names[row * 5 + i];
                auto& kinds = field.objects[0].terrain->kinds;
                auto it = std::ranges::find_if(kinds, [&](auto& k) { return field.objects[k.object].name == source; });
                CHECK(it != kinds.end() && it->sway > 0);
                auto o = field.objects[it->object];
                if (step)
                    o.model = o.details.at(step - 1).model;
                o.details.clear();
                l.objects.push_back(o);
                t.kinds.push_back({.object = i + 1, .sway = it->sway});
                float x = 1.15f * (i - 2);
                t.plants.push_back({x, 0, 0, 1, i});
                feet.push_back({x - .1f, 0, 0, .52f});
            }
            l.objects[0].terrain = std::make_shared<Terrain>(t);
            light.prepare(l, jobs);
            auto poses = l.matrices();
            Camera cam{.eye = {0, 1.25f, -5}, .target = {0, .39f, 0}, .fov = 35};
            Air air{.seconds = 2, .breeze = 4};
            auto frame = [&] {
                light.air(air);
                light.render(l, poses, cam, dst.width, dst.height, l.look, 0, dst.buffer.idx);
            };
            auto shot = [&] {
                for (int i = 0; i < 4; i++)
                    frame(), bgfx::frame();
                frame();
                return dst.read();
            };
            light.cut();
            for (int i = 0; i < 20; i++)
                frame(), bgfx::frame();
            auto still = shot();
            auto blown = [&] {
                const auto before = air;
                air.seconds += 1.25, air.carried += 10, air.breeze = 12;
                auto p = shot();
                air = before;
                return p;
            }();
            auto again = shot();
            light.push(feet);
            auto folded = shot();
            light.push({});
            auto pressed = shot();
            for (int i = 0; i < 32; i++)
                air.seconds += .5, frame(), bgfx::frame();
            air.seconds = 2;
            auto restored = shot();
            auto diff = [&](const Picture& b, int column = -1) {
                size_t changed = 0;
                for (size_t i = 0; i < b.size(); i += 4)
                    if (column < 0 || int((i / 4 % dst.width) * 5 / dst.width) == column)
                        changed += std::abs(int(still[i + 1]) - int(b[i + 1])) > 8;
                return changed;
            };
            print("BEND", set, step, row, "repeat", diff(again), "wind", diff(blown), "foot", diff(folded), "released", diff(pressed), "recovered", diff(restored));
            CHECK(diff(blown) > diff(again) + 10 && diff(folded) > diff(again) + 10 && diff(pressed) > diff(again) + 10);
            CHECK(diff(restored) < diff(pressed) / 5 + 10);
            for (int i = 0; i < 5; i++) {
                CHECK(diff(blown, i) > diff(again, i));
                CHECK(diff(pressed, i) > diff(again, i));
            }
            if (!row) {
                auto save = [&](Picture pixels, std::string tag) {
                    for (size_t i = 3; i < pixels.size(); i += 4)
                        pixels[i] = 255;
                    savePng({int(dst.width), int(dst.height), pixels}, out / (tag + std::to_string(step) + "-" + set + ".png"));
                };
                save(still, "stand"), save(blown, "wind"), save(pressed, "bent");
            }
        }
    }
}
