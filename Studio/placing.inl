    // Place objects window: a brush that puts copies of an object on any surface in the 3D view, such as stones on a cliff
    // or lamps on a wall. Trees on a terrain are better as its plants: thousands of those cost little.
    bool placeOpen = false, placeShown = false, placing = true, placeLeans = true, placeTurns = true;
    int placeFrom = -1;      // The object to copy, in the level.
    std::string placeName; // Its name: another one means that the list changed.
    float placeSize = 3, placeSpace = 1.5f, placeSmall = .8f, placeLarge = 1.2f, placeDeep = 0;
    std::mt19937 placeDice{1};
    bool placeReady() const { return placeFrom >= 0 && placeFrom < int(level.objects.size()) && level.objects[size_t(placeFrom)].name == placeName; }
    void choosePlaced(int object) {
        auto& o = level.objects.at(size_t(object));
        if (o.terrain || o.parent >= 0)
            throw std::runtime_error("Choose an object that is not a terrain and not in another object");
        placeFrom = object, placeName = o.name, placing = true;
    }
    bool placedCopy(const Object& o) const { return o.parent < 0 && o.name == placeName + " copy"; }
    std::vector<int> placeFamily(int root) const { // With all that is in it.
        std::vector<int> out{root};
        for (int i = 0; i < int(level.objects.size()); i++)
            for (int k = level.objects[size_t(i)].parent; k >= 0; k = level.objects[size_t(k)].parent)
                if (k == root) {
                    out.push_back(i);
                    break;
                }
        return out;
    }
    // Tries this many places in a circle on the surface. Returns how many copies there are now.
    size_t placeAround(Vec3 middle, Vec3 up, float radius, int tries) {
        if (!placeReady())
            throw std::runtime_error("Choose the object to place first");
        gpu->prepare(level, jobs); // What was added in this frame has no triangles yet.
        const auto family = placeFamily(placeFrom);
        auto poses = level.matrices();
        const auto& home = poses[size_t(placeFrom)];
        float low = 0; // The lowest point, seen from its middle.
        for (int i : family)
            if (auto mesh = gpu->mesh(level.objects[size_t(i)].model))
                for (int k = 0; k < 8; k++)
                    low = std::min(low, along(poses[size_t(i)], mesh->center + Vec3{k & 1 ? mesh->extent.x : -mesh->extent.x, k & 2 ? mesh->extent.y : -mesh->extent.y, k & 4 ? mesh->extent.z : -mesh->extent.z}).y - home.m[13]);
        const Vec3 side = unit(cross(up, std::abs(up.y) < .9f ? Vec3{0, 1, 0} : Vec3{1, 0, 0})), ahead = cross(side, up);
        auto dice = [&](float from, float to) { return std::uniform_real_distribution<float>(from, to)(placeDice); };
        size_t made = 0;
        while (tries-- > 0) {
            const float turn = dice(0, 2 * pi), far_ = radius * std::sqrt(dice(0, 1)), high = std::max(radius, .5f);
            const Vec3 from = middle + side * (std::cos(turn) * far_) + ahead * (std::sin(turn) * far_) + up * high;
            float distance_ = 0;
            Vec3 normal{0, 1, 0};
            const auto hit = gpu->pick(level, poses, from, up * -1.f, &distance_, &normal);
            if (!hit || distance_ > 2.5f * high)
                continue;
            int root = int(*hit);
            while (level.objects[size_t(root)].parent >= 0)
                root = level.objects[size_t(root)].parent;
            const Vec3 at = from - up * distance_;
            if (root == placeFrom || placedCopy(level.objects[size_t(root)]) || // Not on each other.
                std::ranges::any_of(level.objects, [&](auto& o) { return placedCopy(o) && length(o.transform.position - at) < placeSpace; }))
                continue;
            const int copy = duplicateObjects(level, family)[0]; // Its parts come after it.
            auto& t = level.objects[size_t(copy)].transform;
            const Vec3 stands = placeLeans ? normal : Vec3{0, 1, 0};
            const float size = dice(placeSmall, placeLarge);
            auto way = Quat::between({0, 1, 0}, stands);
            if (placeTurns)
                way = way * Quat::axis({0, 1, 0}, dice(0, 2 * pi));
            t = decompose(engine::pose(at - stands * (low * size + placeDeep), unit(way * Quat::euler(t.rotation)), t.scale * size));
            // shortcut: every copy measures all places again, 5 ms at 2,000 objects. Add only the new ones when that is slow.
            poses = level.matrices();
            made++;
        }
        return made;
    }
    size_t unplaceAround(Vec3 middle, float radius) {
        std::vector<int> gone;
        for (int i = 0; i < int(level.objects.size()); i++)
            if (placedCopy(level.objects[size_t(i)]) && length(level.objects[size_t(i)].transform.position - middle) < radius)
                for (int k : placeFamily(i))
                    gone.push_back(k);
        if (gone.empty())
            return 0;
        removeObjects(level, gone);
        select(0);
        placeFrom = -1; // Its number can be another one now.
        for (int i = 0; i < int(level.objects.size()) && placeFrom < 0; i++)
            if (level.objects[size_t(i)].name == placeName)
                placeFrom = i;
        return gone.size();
    }
    // The brush in the 3D view. True while it takes the place of picking and the gizmo.
    bool placeBrush(std::vector<Matrix>& poses) {
        if (sim || !placeShown || !placing || !placeReady())
            return false;
        if (!ui::IsMouseDown(0))
            endStroke();
        auto ray = mouseRay();
        if (!ray)
            return true;
        float distance_ = 0;
        Vec3 up{0, 1, 0};
        if (!gpu->pick(level, poses, mouseEye(), *ray, &distance_, &up))
            return true;
        const Vec3 at = mouseEye() + *ray * distance_;
        if (ui::IsMouseClicked(0))
            strokeStart = level;
        const bool removes = ui::GetIO().KeyShift;
        if (strokeStart) {
            removes ? unplaceAround(at, placeSize) : placeAround(at, up, placeSize, 3);
            placeObjects(level.objects, poses); // This frame shows them.
        }
        aim(camera);
        canvas()->PushClipRect({vx, vy}, {vx + vw, vy + vh});
        const Vec3 side = unit(cross(up, std::abs(up.y) < .9f ? Vec3{0, 1, 0} : Vec3{1, 0, 0})), ahead = cross(side, up);
        auto edge = [&](int i) { return at + (side * std::cos(2 * pi * float(i) / 48) + ahead * std::sin(2 * pi * float(i) / 48)) * placeSize + up * .05f; };
        for (int i = 0; i < 48; i++)
            line(edge(i), edge(i + 1), removes ? IM_COL32(255, 150, 90, 255) : IM_COL32(120, 230, 120, 255), 2);
        line(at, at + up * std::min(placeSize, 1.f), IM_COL32(120, 230, 120, 255), 2);
        canvas()->PopClipRect();
        return true;
    }
    void placePanel() {
        placeShown = false;
        if (!placeOpen)
            return;
        openBeside("Inspector");
        if (ui::Begin("Place objects", &placeOpen)) {
            placeShown = true;
            ui::PushItemWidth(-1);
            if (sim)
                ui::TextWrapped("Stop the simulation to place objects.");
            else {
                hint("Puts copies of an object on the ground, on walls and on other objects.");
                field("Object");
                if (ui::BeginCombo("##placed", placeReady() ? placeName.c_str() : "Choose...")) {
                    for (int i = 0; i < int(level.objects.size()); i++) {
                        auto& o = level.objects[size_t(i)];
                        if (o.terrain || o.parent >= 0 || o.name.ends_with(" copy"))
                            continue;
                        ui::PushID(i);
                        if (ui::Selectable(o.name.c_str(), i == placeFrom))
                            attempt([&] { choosePlaced(i); });
                        check.mark("place object " + std::to_string(i));
                        ui::PopID();
                    }
                    ui::EndCombo();
                }
                check.mark("place choose");
                tick("Brush in the 3D view", &placing);
                slider("##size", &placeSize, .1f, 50, "Size  %.1f m", ImGuiSliderFlags_AlwaysClamp | ImGuiSliderFlags_Logarithmic);
                slider("##space", &placeSpace, .05f, 50, "Space between  %.2f m", ImGuiSliderFlags_AlwaysClamp | ImGuiSliderFlags_Logarithmic);
                field("Size of each");
                ui::DragFloatRange2("##sizes", &placeSmall, &placeLarge, .01f, .05f, 20, "%.2f", "to %.2f", ImGuiSliderFlags_AlwaysClamp);
                slider("##deep", &placeDeep, -2, 2, "Into the surface  %.2f m", ImGuiSliderFlags_AlwaysClamp);
                tick("Lean with the surface", &placeLeans);
                tick("Turn each another way", &placeTurns);
                hint("Hold Shift to remove copies. A stroke is one step for Undo.");
                if (placeReady())
                    hint(std::format("{} copies in the scene", std::ranges::count_if(level.objects, [&](auto& o) { return placedCopy(o); })));
            }
            ui::PopItemWidth();
        }
        ui::End();
    }
