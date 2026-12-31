    // Terrain window: adds terrain, sculpts and paints it in the 3D view, and makes hills. Every change stores a new
    // copy in the object, so the undo list keeps the old one.
    bool terrainOpen = false, terrainShown = false, sculpting = true; // Shown: open, and not behind another tab.
    enum class Tool { Raise, Lower, Smooth, Flatten, Hole, Fill, Paint, Plant, Unplant };
    static constexpr const char* toolNames[] = {"Raise", "Lower", "Smooth", "Flatten", "Hole", "Fill", "Paint", "Plant", "Remove"};
    static constexpr const char* layerNames[] = {"1", "2", "3", "4"};
    Tool brushTool = Tool::Raise;
    std::unique_ptr<Cover> coverRules; // Of the selected terrain, for the reason under the brush.
    std::string coverSaid;
    float brushSize = 8, brushForce = .5f, brushLevel = 0;
    int brushLayer = 1, newCells = 128, hillSeed = 1;
    int brushKind = 0;
    uint32_t plantSeed = 1; // Each planting gets another one.
    float newSize = 128, hillTop = 14, hillWidth = 50, pictureTop = 60;
    int rainDrops = 100000;
    float restAngle = 35;
    std::optional<Level> strokeStart; // Set while the button is down on a terrain.
    const Terrain* selectedTerrain() const { return level.objects.empty() ? nullptr : level.objects.at(selected).terrain.get(); }
    void addTerrain(int cells, float size) {
        Object o;
        o.name = "Terrain", o.model = "@terrain", o.body = Body::Fixed;
        o.material.roughness = .95f, o.material.metallic = 0;
        o.terrain = std::make_shared<Terrain>(cells, size);
        Level next = level;
        next.objects.push_back(o);
        replace(std::move(next), int(level.objects.size()));
        camera.target = {};
        elevation = .6f, distance = std::min(150.f, size * .8f);
    }
    // Applies fn to a copy of the selected terrain and stores it as one undo step.
    template <class Fn> void editTerrain(Fn fn) {
        if (!selectedTerrain())
            throw std::runtime_error("Select a terrain first");
        auto next = std::make_shared<Terrain>(*selectedTerrain());
        fn(*next);
        next->validate();
        auto old = level;
        level.objects[selected].terrain = std::move(next);
        history(std::move(old));
    }
    size_t levelRoad() {
        auto old = level;
        const auto count = levelGround(level, size_t(selected));
        if (count)
            history(std::move(old));
        return count;
    }
    void addHole() { // In the wall that is selected.
        auto old = level;
        auto& c = *findComponent(level.objects.at(size_t(selected)), "Cut");
        const auto size = level.objects[size_t(selected)].transform.scale;
        Object hole;
        hole.name = c.text.empty() ? "Hole" : c.text, hole.model = "@box", hole.parent = selected;
        const bool thinX = size.x < size.z; // Through the thin side, and 2 m high from the ground.
        const float tall = std::min(.9f, 2 / size.y), wide = std::min(.5f, 1 / (thinX ? size.z : size.x));
        hole.transform = {{0, tall / 2 - .5f, 0}, {}, {thinX ? 1.2f : wide, tall, thinX ? wide : 1.2f}};
        level.objects.push_back(hole);
        history(std::move(old));
        select(int(level.objects.size()) - 1);
    }
    void addBuildingParts() {
        auto old = level;
        putParts(level, size_t(selected));
        history(std::move(old));
    }
    static void putParts(Level& level, size_t at) { // Of a Building, of Rooms or of Voxels.
        const std::string type = partsOf(level.objects[at])->type;
        using Part = std::tuple<const char*, float, uint32_t>;
        for (auto [name, part, color] : type == "Voxels" ? std::vector<Part>{{"Below the top", 1.f, 0x7a5a3au}, {"Veins", 2.f, 0xc9a23au}, {"By hand", 3.f, 0x8f9296u}} : type == "Rooms" ? std::vector<Part>{{"Floor", 1.f, 0x6f6a62u}, {"Ceiling", 2.f, 0x55504au}} : std::vector<Part>{{"Roof", 1.f, 0x8a3b2au}, {"Glass", 2.f, 0xd5e8eeu}, {"Floors", 3.f, 0x9b7a55u}}) {
            if (std::ranges::any_of(level.objects, [&](auto& o) { return o.parent == int(at) && wholeOf(level, o) && valueOf(*partsOf(o), "part", 0) == part; }))
                continue;
            Object o;
            o.name = name, o.model = "@box", o.parent = int(at), o.material.color = color, o.components.push_back({.type = type, .values = {{"part", part}}});
            if (type == "Building" && part == 2)
                o.components.push_back({.type = "Glass", .values = {{"bend", .02f}}}), o.material.roughness = .05f;
            level.objects.push_back(o);
        }
    }
    // The ground of a Voxels: a stroke changes a copy, and its end writes what changed into the component.
    static constexpr const char* digNames[] = {"Dig", "Fill", "Smooth", "Paint"};
    static constexpr const char* digMaterials[] = {"Top", "Below the top", "Veins", "By hand"};
    int digTool = 0, digMaterial = 0;
    float digSize = 2;
    std::shared_ptr<Voxels> digging;
    int diggingAt = -1;
    double digLast = 0;
    int selectedVoxels() const { // The object with the box, also when one of its materials is selected.
        if (level.objects.empty() || level.objects[size_t(selected)].components.empty() || !findComponent(level.objects[size_t(selected)], "Voxels"))
            return -1;
        return wholeOf(level, level.objects[size_t(selected)]) ? level.objects[size_t(selected)].parent : selected;
    }
    void addVoxels(Vec3 size, float cell, bool blocks) {
        Object o;
        o.name = "Ground", o.model = "@box", o.body = Body::Fixed, o.transform.scale = size;
        o.material.color = 0x5f8a3cu, o.material.roughness = .95f;
        o.components = {{.type = "Voxels", .values = {{"cell", cell}, {"look", float(blocks)}}}};
        Voxels::of(o); // Throws when there are too many.
        auto old = level;
        level.objects.push_back(o);
        putParts(level, level.objects.size() - 1);
        history(std::move(old));
        select(int(level.objects.size()) - 4);
        camera.target = {}, elevation = .6f, distance = std::min(150.f, std::max(size.x, size.z) * .9f);
    }
    static std::string& digText(Object& o) { return std::ranges::find(o.components, "Voxels", &Component::type)->text; }
    void startDigging(int at) {
        digging = std::make_shared<Voxels>(*Voxels::of(level.objects[size_t(at)])), diggingAt = at;
    }
    void endDigging() {
        if (!digging)
            return;
        auto now = std::exchange(digging, nullptr);
        auto next = level;
        auto& o = next.objects.at(size_t(diggingAt));
        auto& text = digText(o);
        text.clear();
        text = Voxels::text(now->changes(*Voxels::of(o)));
        if (text == digText(level.objects[size_t(diggingAt)]))
            return;
        Voxels::keep(o, std::move(now));
        const auto old = std::exchange(level, std::move(next));
        history(old);
    }
    std::array<float, 4> digOnce(int at, Voxels::How how, Vec3 place, float radius, int material) { // place: in the world.
        startDigging(at);
        Matrix back;
        bx::mtxInverse(back.m, Voxels::place(level.matrices()[size_t(at)]).m);
        const auto out = digging->change(along(back, place), radius, how, material);
        digging->refresh();
        endDigging();
        return out;
    }
    bool digBrush(const std::vector<Matrix>& poses) { // As sculpt.
        const int at = selectedVoxels();
        if (sim || !terrainShown || !sculpting || at < 0 || !level.objects[size_t(at)].visible) {
            endDigging();
            return false;
        }
        if (!ui::IsMouseDown(0) || (digging && diggingAt != at))
            endDigging();
        auto ray = mouseRay();
        if (!ray)
            return true;
        std::shared_ptr<const Voxels> now = digging;
        try {
            now = now ? now : Voxels::of(level.objects[size_t(at)]);
        } catch (const std::exception&) { // Too many cells. The Inspector says so.
            return false;
        }
        const auto place = Voxels::place(poses[size_t(at)]);
        Matrix back;
        bx::mtxInverse(back.m, place.m);
        const auto from = along(back, mouseEye()), way = along(back, *ray, 0);
        const auto hit = now->raycast(from, way);
        if (!hit)
            return true;
        const auto spot = from + way * *hit;
        int tool = digTool;
        if (ui::GetIO().KeyShift && tool < 2)
            tool = 1 - tool;
        if (ui::IsMouseClicked(0))
            startDigging(at), digLast = -1;
        if (digging && ui::GetTime() - digLast > .1) {
            digging->change(spot, digSize, Voxels::How(tool), digMaterial), digging->refresh();
            digLast = ui::GetTime();
        }
        aim(camera);
        canvas()->PushClipRect({vx, vy}, {vx + vw, vy + vh});
        const auto color = tool == 0 ? IM_COL32(255, 150, 90, 255) : tool == 3 ? IM_COL32(120, 230, 120, 255) : IM_COL32(120, 200, 255, 255);
        for (int axis = 0; axis < 3; axis++)
            for (int i = 0; i < 48; i++) {
                auto edge = [&](int k) {
                    const float a = std::cos(2 * pi * float(k) / 48) * digSize, b = std::sin(2 * pi * float(k) / 48) * digSize;
                    return along(place, spot + (axis == 0 ? Vec3{0, a, b} : axis == 1 ? Vec3{a, 0, b} : Vec3{a, b, 0}));
                };
                line(edge(i), edge(i + 1), color, 1.5f);
            }
        canvas()->PopClipRect();
        return true;
    }
    void digFields() {
        const auto& o = level.objects[size_t(selectedVoxels())];
        std::shared_ptr<const Voxels> now;
        try {
            now = Voxels::of(o);
        } catch (const std::exception& e) {
            return hint(e.what());
        }
        hint(std::format("{}: {} x {} x {} cells of {:g} m", o.name, now->x, now->y, now->z, now->size));
        tick("Brush in the 3D view", &sculpting);
        for (int i = 0; i < 4; i++) {
            if (i)
                flow(wideOf(digNames[i]));
            if (choice(digNames[i], digTool == i))
                digTool = i, sculpting = true;
            check.mark(std::string("voxels ") + digNames[i]);
        }
        slider("##dig size", &digSize, now->size / 2, 20, "Size  %.1f m", ImGuiSliderFlags_AlwaysClamp | ImGuiSliderFlags_Logarithmic);
        title("Material");
        for (int i = 0; i < 4; i++) {
            if (i)
                flow(wideOf(digMaterials[i]));
            if (choice(digMaterials[i], digMaterial == i))
                digMaterial = i;
            check.mark(std::string("dig material ") + std::to_string(i + 1));
        }
        hint("Shift swaps Dig and Fill. The hills and caves are in the Inspector, at Voxels. What you do by hand stays when you change them.");
        if (!findComponent(o, "Voxels")->text.empty()) {
            if (ui::Button("Take back all by hand"))
                attempt([&] {
                    const auto old = level;
                    digText(level.objects[size_t(selectedVoxels())]).clear();
                    history(old);
                });
            check.mark("clear voxels");
        }
    }
    void addKind(const Terrain::Kind& kind) {
        if (kind.object == selected)
            throw std::runtime_error("A terrain cannot be its own plant");
        editTerrain([&](Terrain& t) { t.kinds.push_back(kind); });
        brushKind = int(selectedTerrain()->kinds.size()) - 1;
        brushTool = Tool::Plant, sculpting = true;
    }
    static Terrain::Brush brushFor(Tool tool, float x, float z, float radius, float amount, float height, int layer) {
        using Kind = Terrain::Brush::Kind;
        auto kind = tool == Tool::Smooth ? Kind::Smooth : tool == Tool::Flatten ? Kind::Flatten : tool == Tool::Paint ? Kind::Paint : tool == Tool::Hole || tool == Tool::Fill ? Kind::Hole : Kind::Raise;
        return {kind, x, z, radius, tool == Tool::Fill ? 0 : tool == Tool::Lower ? -amount : amount, height, layer};
    }
    void endStroke() {
        if (strokeStart)
            history(std::move(*strokeStart));
        strokeStart.reset();
    }
    #include "vertexpaint.inl"
    // The brush in the 3D view. True while it takes the place of picking and the gizmo.
    bool sculpt(const std::vector<Matrix>& poses, float dt) {
        if (paintVertices(poses, dt)) return true;
        auto* t = selectedTerrain();
        if (sim || !terrainShown || !sculpting || !t || !level.objects[selected].visible) {
            endStroke();
            return false;
        }
        if (!ui::IsMouseDown(0))
            endStroke();
        auto ray = mouseRay();
        if (!ray)
            return true;
        Matrix inverse;
        bx::mtxInverse(inverse.m, poses[selected].m);
        auto eye = along(inverse, mouseEye()), way = along(inverse, *ray, 0);
        auto hit = t->raycast(eye, way, true); // Also over a hole, to fill it.
        if (!hit)
            return true;
        auto at = eye + way * *hit;
        if (ui::IsMouseClicked(0)) {
            strokeStart = level;
            brushLevel = at.y;
        }
        auto tool = brushTool;
        if (ui::GetIO().KeyShift && (tool == Tool::Raise || tool == Tool::Lower))
            tool = tool == Tool::Raise ? Tool::Lower : Tool::Raise;
        if (ui::GetIO().KeyShift && (tool == Tool::Hole || tool == Tool::Fill))
            tool = tool == Tool::Hole ? Tool::Fill : Tool::Hole;
        const bool plants = tool == Tool::Plant || tool == Tool::Unplant;
        if (ui::GetIO().KeyShift && plants)
            tool = tool == Tool::Plant ? Tool::Unplant : Tool::Plant;
        const bool grows = plants && brushKind < int(t->kinds.size()) && t->kinds[size_t(brushKind)].density > 0;
        if (grows) {
            if (!coverRules || coverRules->terrain() != level.objects[selected].terrain)
                coverRules = std::make_unique<Cover>(level.objects[selected].terrain);
            const auto [part, says] = coverRules->at(brushKind, at.x, at.z);
            coverSaid = part > .02f ? std::format("Under the brush: {:.0f} % grow", part * 100) : std::format("Under the brush: {}", coverSays[size_t(says)]);
        }
        if (strokeStart && grows) {
            auto next = std::make_shared<Terrain>(*t);
            next->apply({.kind = Terrain::Brush::Kind::Grow, .x = at.x, .z = at.z, .radius = brushSize, .amount = (tool == Tool::Plant ? 1 : -1) * approach(brushForce * 12, dt)});
            level.objects[selected].terrain = std::move(next);
            t = selectedTerrain();
        } else if (strokeStart && plants) {
            if (brushKind < int(t->kinds.size())) {
                auto next = std::make_shared<Terrain>(*t);
                if (tool == Tool::Plant)
                    next->plant(brushKind, at.x, at.z, brushSize, std::clamp(brushForce * 6 * dt, 1e-4f, 1.f), plantSeed++);
                else
                    next->clear(brushKind, at.x, at.z, brushSize);
                if (next->plants.size() != t->plants.size())
                    level.objects[selected].terrain = std::move(next);
                t = selectedTerrain();
            }
        } else if (strokeStart) {
            bool raises = tool == Tool::Raise || tool == Tool::Lower;
            float amount = raises ? brushForce * brushSize * dt : approach(brushForce * 12, dt); // Speed does not depend on the frame rate.
            auto next = std::make_shared<Terrain>(*t);
            next->apply(brushFor(tool, at.x, at.z, brushSize, amount, brushLevel, brushLayer));
            level.objects[selected].terrain = std::move(next);
            t = selectedTerrain();
        }
        auto color = tool == Tool::Lower || tool == Tool::Hole || tool == Tool::Unplant ? IM_COL32(255, 150, 90, 255) : tool == Tool::Paint || tool == Tool::Plant ? IM_COL32(120, 230, 120, 255) : IM_COL32(110, 220, 255, 255);
        aim(camera);
        canvas()->PushClipRect({vx, vy}, {vx + vw, vy + vh});
        for (float r : {brushSize, brushSize * .5f}) {
            constexpr int n = 48;
            auto edge = [&](int i) {
                float a = 2 * pi * i / n, x = at.x + r * std::cos(a), z = at.z + r * std::sin(a);
                return along(poses[selected], {x, t->height(x, z) + .05f, z});
            };
            for (int i = 0; i < n; i++)
                line(edge(i), edge(i + 1), color, r == brushSize ? 2.f : 1.f);
        }
        canvas()->PopClipRect();
        return true;
    }
    void layerFields(const Terrain& t) {
        const float side = ui::GetFrameHeight(), gap = ui::GetStyle().ItemSpacing.x;
        for (int i = 0; i < 4; i++) {
            ui::PushID(i);
            auto layer = t.layers[i];
            auto store = [&] {
                auto next = std::make_shared<Terrain>(*selectedTerrain());
                next->layers[i] = layer;
                level.objects[selected].terrain = std::move(next);
            };
            if (listRow("##layer", brushTool == Tool::Paint && brushLayer == i))
                brushTool = Tool::Paint, brushLayer = i, sculpting = true;
            check.mark("terrain layer " + std::to_string(i + 1));
            ui::SetItemTooltip("Paint with this layer");
            rowItem(0);
            if (ui::ColorEdit3("##color", &layer.color.r, ImGuiColorEditFlags_NoInputs))
                store();
            changed();
            ui::SetItemTooltip("Color. It multiplies the texture.");
            rowItem(side + gap);
            const float tools = 60 * scaleFactor() + (layer.texture.empty() ? 2 : 4) * (side + gap);
            ui::AlignTextToFramePadding();
            const auto name = layer.texture.empty() ? "Layer " + std::string(layerNames[i]) : fs::path(layer.texture).stem().string();
            ui::PushClipRect(ui::GetCursorScreenPos(), {ui::GetCursorScreenPos().x + ui::GetContentRegionAvail().x - tools - 6 * scaleFactor(), ui::GetCursorScreenPos().y + side}, true);
            ui::TextUnformatted(name.c_str());
            ui::PopClipRect();
            rowItem(-tools);
            ui::SetNextItemWidth(60 * scaleFactor());
            if (ui::DragFloat("##tile", &layer.tile, .05f, .05f, 1000, "%.2f m", ImGuiSliderFlags_AlwaysClamp))
                store();
            changed();
            ui::SetItemTooltip("Meters that one copy of the texture covers");
            ui::SameLine();
            if (!layer.texture.empty()) {
                if (button("##vary", "tiles", layer.vary ? Look::On : Look::Flat)) {
                    layer.vary = !layer.vary;
                    editTerrain([&](Terrain& next) { next.layers[i] = layer; });
                }
                ui::SetItemTooltip("Hide that the texture repeats. For grass, earth and sand. Not for bricks or stones with clear edges: they get blurry where two parts join.");
                ui::SameLine();
            }
            if (button("##soft", "person", layer.soft ? Look::On : Look::Flat)) {
                layer.soft = !layer.soft;
                editTerrain([&](Terrain& next) { next.layers[i] = layer; });
            }
            ui::SetItemTooltip("Keep the tracks of feet, wheels and things. For mud, sand and loose earth.");
            ui::SameLine();
            std::optional<std::string> file;
            bool browse = button("##texture", "image");
            ui::SetItemTooltip("%s", layer.texture.empty() ? "Choose a texture, or drag one here" : layer.texture.c_str());
            if (ui::BeginDragDropTarget()) {
                auto tex = droppedAsset(true);
                ui::EndDragDropTarget();
                if (tex && assetKind(extension(*tex)) && std::string(assetKind(extension(*tex))) == "image")
                    file = *tex;
            }
            if (!layer.texture.empty()) {
                ui::SameLine();
                if (button("##no texture", "close"))
                    file = "";
                ui::SetItemTooltip("Remove the texture");
            }
            if (browse)
                if (auto f = pickFile(images); !f.empty())
                    file = f;
            if (file) {
                layer.texture = *file;
                editTerrain([&](Terrain& next) { next.layers[i] = layer; });
                gpu->request(level, jobs);
            }
            ui::PopID();
        }
        // The maps of the selected layer. A button in its row would leave no room for its name.
        auto layer = t.layers[size_t(brushLayer)];
        ui::TextDisabled("Bumps and roughness of layer %d", brushLayer + 1);
        for (auto [label, help, map] : {std::tuple{"Bumps...", "A normal map, OpenGL", &layer.normal}, std::tuple{"Roughness and shade...", "Roughness in green, and shade in red", &layer.surface}}) {
            ui::PushID(label);
            std::optional<std::string> file;
            if (ui::Button(map->empty() ? label : fs::path(*map).filename().string().c_str(), {map->empty() ? -1 : -side - gap, 0}))
                if (auto f = pickFile(images); !f.empty())
                    file = f;
            check.mark(label);
            ui::SetItemTooltip("%s", map->empty() ? help : map->c_str());
            if (ui::BeginDragDropTarget()) {
                auto tex = droppedAsset(true);
                ui::EndDragDropTarget();
                if (tex && assetKind(extension(*tex)) && std::string(assetKind(extension(*tex))) == "image")
                    file = *tex;
            }
            if (!map->empty()) {
                ui::SameLine();
                if (button("##no map", "close"))
                    file = "";
                ui::SetItemTooltip("Remove the map");
            }
            if (file) {
                *map = *file;
                editTerrain([&](Terrain& next) { next.layers[size_t(brushLayer)] = layer; });
                gpu->request(level, jobs);
            }
            ui::PopID();
        }
        float blend = t.blend;
        if (slider("##blend", &blend, 0, 1, "Meet by height  %.2f", ImGuiSliderFlags_AlwaysClamp)) {
            auto next = std::make_shared<Terrain>(*selectedTerrain());
            next->blend = blend;
            level.objects[selected].terrain = std::move(next);
        }
        changed();
        ui::SetItemTooltip("Where two layers meet, the high parts of a texture stick out of the other layer. 0: they fade into each other. The height is the alpha of the texture, or its brightness without alpha.");
    }
    void plantFields(const Terrain& t) {
        if (t.kinds.empty())
            hint("Choose an object. The brush then puts copies of it on the ground.");
        int gone = -1;
        const float s = scaleFactor();
        for (int i = 0; i < int(t.kinds.size()); i++) {
            ui::PushID(i);
            if (listRow("##plant", brushKind == i && (brushTool == Tool::Plant || brushTool == Tool::Unplant))) {
                brushKind = i, sculpting = true;
                if (brushTool != Tool::Unplant)
                    brushTool = Tool::Plant;
            }
            check.mark("plant " + std::to_string(i + 1));
            const auto a = ui::GetItemRectMin(), b = ui::GetItemRectMax();
            const auto size = std::format("{:.1f} to {:.1f}", t.kinds[i].smallest, t.kinds[i].largest);
            auto* d = ui::GetWindowDrawList();
            const float y = a.y + ui::GetStyle().FramePadding.y, right = b.x - ui::GetFrameHeight() - 6 * s - ui::CalcTextSize(size.c_str()).x;
            icon(d, {a.x + 14 * s, (a.y + b.y) / 2}, "tree", ui::GetColorU32(rgb(0x63e1cf)), 14 * s);
            d->PushClipRect(a, {right - 6 * s, b.y}, true);
            d->AddText({a.x + 28 * s, y}, ui::GetColorU32(ImGuiCol_Text), level.objects[t.kinds[i].object].name.c_str());
            d->PopClipRect();
            d->AddText({right, y}, ui::GetColorU32(ImGuiCol_TextDisabled), size.c_str());
            rowItem(-ui::GetFrameHeight());
            if (button("##remove", "trash"))
                gone = i;
            ui::SetItemTooltip("Remove this plant and all its copies");
            ui::PopID();
        }
        if (gone >= 0) {
            int n = 0;
            attempt([&] { editTerrain([&](Terrain& next) { next.remap([&](int k) { return n++ == gone ? -1 : k; }); }); });
            brushKind = std::max(0, brushKind - (gone <= brushKind));
            return; // t is the old terrain.
        }
        if (beginCombo("##add plant", "Add a plant...")) {
            for (int i = 0; i < int(level.objects.size()); i++) {
                auto& o = level.objects[i];
                if (o.terrain)
                    continue;
                ui::PushID(i);
                if (ui::Selectable(o.name.c_str()))
                    attempt([&] { addKind({i}); });
                check.mark("plant object " + std::to_string(i));
                ui::PopID();
            }
            ui::EndCombo();
        }
        check.mark("add plant");
        auto* now = selectedTerrain();
        if (brushKind >= int(now->kinds.size()))
            return;
        auto kind = now->kinds[brushKind];
        auto store = [&] {
            auto next = std::make_shared<Terrain>(*selectedTerrain());
            next->kinds[brushKind] = kind;
            level.objects[selected].terrain = std::move(next);
        };
        auto row = [&](const char* id, float& v, float low, float high, const char* format, const char* help) {
            if (slider(id, &v, low, high, format, ImGuiSliderFlags_AlwaysClamp | ImGuiSliderFlags_Logarithmic))
                store();
            changed();
            ui::SetItemTooltip("%s", help);
        };
        bool covers = kind.density > 0;
        if (tick("Covers the ground by rules", &covers)) {
            kind.density = covers ? 4.f : 0.f, kind.distance = covers ? std::min(kind.distance, 60.f) : kind.distance;
            attempt([&] {
                editTerrain([&](Terrain& next) {
                    next.clear(brushKind, 0, 0, next.size);
                    next.kinds[size_t(brushKind)] = kind;
                });
            });
            return;
        }
        check.mark("plant covers");
        ui::SetItemTooltip("For grass, ferns and reeds: it grows by itself where the rules below permit, around the camera. The level keeps only the rules.\nPlant and Remove then give more or less of it. This takes away the copies that you planted.");
        auto exact = [&](const char* id, float& v, float low, float high, const char* format, const char* help) {
            if (slider(id, &v, low, high, format, ImGuiSliderFlags_AlwaysClamp))
                store();
            changed();
            ui::SetItemTooltip("%s", help);
        };
        if (covers) {
            row("##density", kind.density, .01f, 40, "Plants  %.2f per square meter", "Where nothing holds it back");
            exact("##gather", kind.gather, 0, 1, "Grows in groups  %.2f", "0: everywhere. 1: nothing between the groups.");
            row("##clump", kind.clump, .1f, 1000, "Size of a group  %.1f m", "");
            exact("##shade", kind.shade, -1, 1, "Sun or shade  %.2f", "-1: only in the open. 0: everywhere. 1: only under the trees of this terrain that have a crown, see Shade of the crown.");
            field("On layers");
            if (ui::DragFloat4("##layers", kind.layers.data(), .01f, 0, 1, "%.2f", ImGuiSliderFlags_AlwaysClamp))
                store();
            changed();
            ui::SetItemTooltip("How well it grows on each of the four layers, 0 to 1");
            field("Heights");
            if (ui::DragFloatRange2("##heights", &kind.lowest, &kind.highest, .05f, -4000, 4000, "%.2f m", "to %.2f m", ImGuiSliderFlags_AlwaysClamp))
                store();
            changed();
            ui::SetItemTooltip("Of the ground. For reeds: from a little below the water to a little above it.");
            field("Other places");
            int seed = int(kind.seed);
            if (ui::DragInt("##seed", &seed, .2f, 0, 1000000, "%d", ImGuiSliderFlags_AlwaysClamp))
                kind.seed = uint32_t(seed), store();
            changed();
            if (!coverSaid.empty())
                hint(coverSaid);
        } else {
            row("##spacing", kind.spacing, .1f, 100, "Space between  %.1f m", "The shortest distance between two of these plants. It applies to new ones.");
            exact("##canopy", kind.canopy, 0, 30, kind.canopy > 0 ? "Shade of the crown  %.1f m" : "Its crown gives no shade", "How far the crown reaches, for a plant of size 1. What covers the ground by rules grows more or less there.");
        }
        field("Size");
        if (ui::DragFloatRange2("##sizes", &kind.smallest, &kind.largest, .01f, .05f, 20, "%.2f", "to %.2f", ImGuiSliderFlags_AlwaysClamp))
            store();
        changed();
        ui::SetItemTooltip("Times the size of the object. It applies to new plants.");
        row("##steep", kind.steep, .05f, 10, "Steepest  %.2f", "Height for each meter. 1 is a slope of 45 degrees.");
        row("##far", kind.distance, 5, 10000, "Seen to  %.0f m", "Plants shrink away at this distance");
        slider("##sway", &kind.sway, 0, .5f, kind.sway > 0 ? "Sways in the wind  %.2f" : "Stands still", ImGuiSliderFlags_AlwaysClamp);
        if (ui::IsItemEdited())
            store();
        changed();
        check.mark("plant sway");
        ui::SetItemTooltip("How far the top moves, as a part of the height. It shows while the game plays, and not far away.");
        field("Solid trunk");
        if (ui::DragFloat("##trunk", &kind.trunk, .01f, 0, 50, kind.trunk > 0 ? "%.2f m" : "Not solid", ImGuiSliderFlags_AlwaysClamp))
            store();
        changed();
        ui::SetItemTooltip("Radius of the part that stops players and objects, for a plant of size 1. It is as high as the plant. 0: they go through.");
        if (covers) {
            if (ui::Button("Forget the brush"))
                attempt([&] { editTerrain([&](Terrain& next) { next.cover = {}; }); });
            check.mark("forget cover");
            ui::SetItemTooltip("Everything that covers the ground grows as its rules say again");
            return;
        }
        if (ui::Button("Fill terrain"))
            attempt([&] { editTerrain([&](Terrain& next) { next.plant(brushKind, 0, 0, next.size, 2, plantSeed++); }); });
        check.mark("fill plants");
        ui::SetItemTooltip("Plants everywhere that the spacing and the slope permit");
        ui::SameLine();
        if (ui::Button("Remove all"))
            attempt([&] { editTerrain([&](Terrain& next) { next.clear(brushKind, 0, 0, next.size); }); });
        now = selectedTerrain();
        hint(std::format("{} of these, {} plants in total", std::count_if(now->plants.begin(), now->plants.end(), [&](auto& p) { return p.kind == brushKind; }), now->plants.size()));
    }
    void terrainPanel() {
        terrainShown = false;
        if (!terrainOpen)
            return;
        openBeside("Inspector");
        if (ui::Begin("Terrain", &terrainOpen)) {
            terrainShown = true;
            vertexPanel();
            ui::PushItemWidth(-1);
            auto* t = selectedTerrain();
            if (sim)
                ui::TextWrapped("Stop the simulation to change the terrain.");
            else if (selectedVoxels() >= 0)
                digFields();
            else if (!t) {
                title("No terrain is selected");
                ui::TextWrapped("Add one, then raise hills and plant trees with a brush.");
                field("Cells");
                if (beginCombo("##cells", std::format("{} x {} cells", newCells, newCells).c_str())) {
                    for (int n = 32; n <= Terrain::mostCells; n *= 2)
                        if (ui::Selectable(std::format("{} x {} cells", n, n).c_str(), n == newCells))
                            newCells = n;
                    ui::EndCombo();
                }
                slider("##size", &newSize, 8, 4096, "Each side  %.0f m", ImGuiSliderFlags_AlwaysClamp | ImGuiSliderFlags_Logarithmic);
                hint(std::format("One cell is {:.2f} m", newSize / newCells));
                if (button("Add terrain", "mountain", Look::Primary, ui::GetContentRegionAvail().x / scaleFactor()))
                    addTerrain(newCells, newSize);
                check.mark("add terrain");
                title("Or ground to dig in");
                ui::TextWrapped("Of small cells, with caves and overhangs. Players and scripts can change it.");
                for (bool blocks : {false, true}) {
                    if (blocks)
                        flow(wideOf("Add blocks"));
                    if (ui::Button(blocks ? "Add blocks" : "Add smooth ground"))
                        attempt([&] { addVoxels({64, 24, 64}, blocks ? 1.f : .5f, blocks); });
                    check.mark(blocks ? "add blocks" : "add ground");
                }
            } else {
                hint(std::format("{}: {} x {} cells, {:.0f} m", level.objects[selected].name, t->cells, t->cells, t->size));
                tick("Brush in the 3D view", &sculpting);
                ui::SetItemTooltip("Off: click to select and use the move, rotate and scale tools");
                for (int i = 0; i < int(std::size(toolNames)); i++) {
                    if (i)
                        flow(wideOf(toolNames[i]));
                    if (choice(toolNames[i], int(brushTool) == i))
                        brushTool = Tool(i), sculpting = true;
                    check.mark(std::string("terrain ") + (Tool(i) == Tool::Unplant ? "Unplant" : toolNames[i]));
                }
                slider("##brush", &brushSize, .5f, std::max(20.f, t->size / 4), "Size  %.1f m", ImGuiSliderFlags_AlwaysClamp | ImGuiSliderFlags_Logarithmic);
                slider("##force", &brushForce, .02f, 1, "Strength  %.2f", ImGuiSliderFlags_AlwaysClamp);
                hint(brushTool == Tool::Flatten                                ? "Levels to the height where you press."
                     : brushTool == Tool::Plant || brushTool == Tool::Unplant ? "Shift swaps Plant and Remove."
                     : brushTool == Tool::Hole || brushTool == Tool::Fill     ? "For caves and cellars: things fall through. Shift swaps Hole and Fill."
                                                                              : "Shift swaps Raise and Lower.");
                if (section("Layers", true))
                    layerFields(*t);
                if (section("Plants", true))
                    plantFields(*t);
                if (section("From a picture", false)) {
                    slider("##picture top", &pictureTop, .5f, 1000, "White is  %.1f m", ImGuiSliderFlags_AlwaysClamp | ImGuiSliderFlags_Logarithmic);
                    if (ui::Button("Choose a picture..."))
                        if (auto f = pickFile(images); !f.empty())
                            attempt([&] { editTerrain([&](Terrain& next) { next.fromImage(f, pictureTop); }); });
                    check.mark("terrain picture");
                    ui::SetItemTooltip("Heights from a gray picture: black is 0. A PNG with 16 bits gives smooth ground. Undo brings the old heights back.");
                }
                if (section("Rain", true)) {
                    slider("##drops", &rainDrops, 1000, 1000000, "%d drops", ImGuiSliderFlags_AlwaysClamp | ImGuiSliderFlags_Logarithmic);
                    if (ui::Button("Let it rain"))
                        attempt([&] { editTerrain([&](Terrain& next) { next.erode(rainDrops, plantSeed++); }); });
                    check.mark("terrain rain");
                    ui::SetItemTooltip("Water carries soil down: it cuts valleys and fills flat ground below them. Again: more of it.");
                    slider("##rest", &restAngle, 5, 80, "Steepest  %.0f degrees", ImGuiSliderFlags_AlwaysClamp);
                    if (ui::Button("Let it slide"))
                        attempt([&] { editTerrain([&](Terrain& next) { next.slump(50, restAngle); }); });
                    check.mark("terrain slide");
                    ui::SetItemTooltip("Soil on slopes steeper than this slides down and gathers below. Loose sand rests at about 34 degrees. Again: more of it.");
                }
                if (section("Make hills", true)) {
                    field("Seed");
                    ui::InputInt("##seed", &hillSeed);
                    ui::SetItemTooltip("Each number gives other hills");
                    slider("##top", &hillTop, .5f, 500, "Height  %.1f m", ImGuiSliderFlags_AlwaysClamp | ImGuiSliderFlags_Logarithmic);
                    slider("##width", &hillWidth, 2, 1000, "Width  %.0f m", ImGuiSliderFlags_AlwaysClamp | ImGuiSliderFlags_Logarithmic);
                    if (ui::Button("Make hills"))
                        attempt([&] { editTerrain([&](Terrain& next) { next.hills(uint32_t(hillSeed), hillTop, hillWidth); }); });
                    check.mark("make hills");
                    ui::SetItemTooltip("Replaces the heights. Undo brings them back.");
                    flow(wideOf("Make mountains"));
                    if (ui::Button("Make mountains"))
                        attempt([&] { editTerrain([&](Terrain& next) { next.mountains(uint32_t(hillSeed), hillTop, hillWidth); }); });
                    check.mark("make mountains");
                    ui::SetItemTooltip("Mountains with ridges, and lower land between them. Replaces the heights. Undo brings them back.");
                    flow(wideOf("Paint by slope"));
                    if (ui::Button("Paint by slope"))
                        attempt([&] { editTerrain([](Terrain& next) { next.paintBySlope(); }); });
                    check.mark("paint by slope");
                    ui::SetItemTooltip("Layer 3 on steep ground, layer 2 below it, layer 4 in the lowest places, layer 1 elsewhere");
                }
            }
            ui::PopItemWidth();
        }
        ui::End();
    }
