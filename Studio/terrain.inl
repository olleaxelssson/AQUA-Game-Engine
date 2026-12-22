    // Terrain window: adds terrain, sculpts and paints it in the 3D view, and makes hills. Every change stores a new
    // copy in the object, so the undo list keeps the old one.
    bool terrainOpen = false, terrainShown = false, sculpting = true; // Shown: open, and not behind another tab.
    enum class Tool { Raise, Lower, Smooth, Flatten, Paint, Plant, Unplant };
    static constexpr const char* toolNames[] = {"Raise", "Lower", "Smooth", "Flatten", "Paint", "Plant", "Remove"};
    static constexpr const char* layerNames[] = {"1", "2", "3", "4"};
    Tool brushTool = Tool::Raise;
    float brushSize = 8, brushForce = .5f, brushLevel = 0;
    int brushLayer = 1, newCells = 128, hillSeed = 1;
    int brushKind = 0;
    uint32_t plantSeed = 1; // Each planting gets another one.
    float newSize = 128, hillTop = 14, hillWidth = 50;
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
    void addKind(const Terrain::Kind& kind) {
        if (kind.object == selected)
            throw std::runtime_error("A terrain cannot be its own plant");
        editTerrain([&](Terrain& t) { t.kinds.push_back(kind); });
        brushKind = int(selectedTerrain()->kinds.size()) - 1;
        brushTool = Tool::Plant, sculpting = true;
    }
    static Terrain::Brush brushFor(Tool tool, float x, float z, float radius, float amount, float height, int layer) {
        using Kind = Terrain::Brush::Kind;
        auto kind = tool == Tool::Smooth ? Kind::Smooth : tool == Tool::Flatten ? Kind::Flatten : tool == Tool::Paint ? Kind::Paint : Kind::Raise;
        return {kind, x, z, radius, tool == Tool::Lower ? -amount : amount, height, layer};
    }
    void endStroke() {
        if (strokeStart)
            history(std::move(*strokeStart));
        strokeStart.reset();
    }
    // The brush in the 3D view. True while it takes the place of picking and the gizmo.
    bool sculpt(const std::vector<Matrix>& poses, float dt) {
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
        auto eye = along(inverse, camera.eye), way = along(inverse, *ray, 0);
        auto hit = t->raycast(eye, way);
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
        const bool plants = tool == Tool::Plant || tool == Tool::Unplant;
        if (ui::GetIO().KeyShift && plants)
            tool = tool == Tool::Plant ? Tool::Unplant : Tool::Plant;
        if (strokeStart && plants) {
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
        auto color = tool == Tool::Lower || tool == Tool::Unplant ? IM_COL32(255, 150, 90, 255) : tool == Tool::Paint || tool == Tool::Plant ? IM_COL32(120, 230, 120, 255) : IM_COL32(110, 220, 255, 255);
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
        for (int i = 0; i < 4; i++) {
            ui::PushID(i);
            auto layer = t.layers[i];
            auto store = [&] {
                auto next = std::make_shared<Terrain>(*selectedTerrain());
                next->layers[i] = layer;
                level.objects[selected].terrain = std::move(next);
            };
            if (ui::RadioButton(layerNames[i], brushTool == Tool::Paint && brushLayer == i))
                brushTool = Tool::Paint, brushLayer = i, sculpting = true;
            check.mark("terrain layer " + std::to_string(i + 1));
            ui::SetItemTooltip("Paint with this layer");
            ui::SameLine();
            if (ui::ColorEdit3("##color", &layer.color.r, ImGuiColorEditFlags_NoInputs))
                store();
            changed();
            ui::SetItemTooltip("Color. It multiplies the texture.");
            ui::SameLine();
            ui::SetNextItemWidth(72 * scaleFactor());
            if (ui::DragFloat("##tile", &layer.tile, .05f, .05f, 1000, "%.2f m", ImGuiSliderFlags_AlwaysClamp))
                store();
            changed();
            ui::SetItemTooltip("Meters that one copy of the texture covers");
            ui::SameLine();
            std::optional<std::string> file;
            bool browse = ui::Button(layer.texture.empty() ? "Texture..." : fs::path(layer.texture).filename().string().c_str(),
                                     {layer.texture.empty() ? -1.f : -24 * scaleFactor(), 0}); // Room for the x.
            if (ui::BeginDragDropTarget()) {
                auto tex = droppedAsset(true);
                ui::EndDragDropTarget();
                if (tex && assetKind(extension(*tex)) && std::string(assetKind(extension(*tex))) == "image")
                    file = *tex;
            }
            if (!layer.texture.empty()) {
                ui::SameLine();
                if (ui::SmallButton("x"))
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
    }
    void plantFields(const Terrain& t) {
        if (t.kinds.empty())
            ui::TextWrapped("Choose an object. The brush then puts copies of it on the ground.");
        int gone = -1;
        const float right = ui::GetCursorPosX() + ui::GetContentRegionAvail().x - 20 * scaleFactor();
        for (int i = 0; i < int(t.kinds.size()); i++) {
            ui::PushID(i);
            if (ui::RadioButton(level.objects[t.kinds[i].object].name.c_str(), brushKind == i && (brushTool == Tool::Plant || brushTool == Tool::Unplant))) {
                brushKind = i, sculpting = true;
                if (brushTool != Tool::Unplant)
                    brushTool = Tool::Plant;
            }
            check.mark("plant " + std::to_string(i + 1));
            ui::SameLine(right);
            if (ui::SmallButton("x"))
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
        if (ui::BeginCombo("##add plant", "Add a plant...")) {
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
        auto field = [&](const char* id, float& v, float low, float high, const char* format, const char* help) {
            if (ui::SliderFloat(id, &v, low, high, format, ImGuiSliderFlags_AlwaysClamp | ImGuiSliderFlags_Logarithmic))
                store();
            changed();
            ui::SetItemTooltip("%s", help);
        };
        if (ui::RadioButton("Plant", brushTool == Tool::Plant))
            brushTool = Tool::Plant, sculpting = true;
        ui::SameLine(110 * scaleFactor());
        if (ui::RadioButton("Remove", brushTool == Tool::Unplant))
            brushTool = Tool::Unplant, sculpting = true;
        check.mark("terrain Unplant");
        field("##spacing", kind.spacing, .1f, 100, "Spacing  %.1f m", "The shortest distance between two of these plants. It applies to new ones.");
        if (ui::DragFloatRange2("##sizes", &kind.smallest, &kind.largest, .01f, .05f, 20, "Size from %.2f", "to %.2f", ImGuiSliderFlags_AlwaysClamp))
            store();
        changed();
        ui::SetItemTooltip("Times the size of the object. It applies to new plants.");
        field("##steep", kind.steep, .05f, 10, "Steepest ground  %.2f", "Height for each meter. 1 is a slope of 45 degrees.");
        field("##far", kind.distance, 5, 10000, "Drawn to  %.0f m", "Plants shrink away at this distance");
        if (ui::DragFloat("##trunk", &kind.trunk, .01f, 0, 50, kind.trunk > 0 ? "Solid trunk  %.2f m" : "Not solid", ImGuiSliderFlags_AlwaysClamp))
            store();
        changed();
        ui::SetItemTooltip("Radius of the part that stops players and objects, for a plant of size 1. It is as high as the plant. 0: they go through.");
        if (ui::Button("Fill terrain"))
            attempt([&] { editTerrain([&](Terrain& next) { next.plant(brushKind, 0, 0, next.size, 2, plantSeed++); }); });
        check.mark("fill plants");
        ui::SetItemTooltip("Plants everywhere that the spacing and the slope permit");
        ui::SameLine();
        if (ui::Button("Remove all"))
            attempt([&] { editTerrain([&](Terrain& next) { next.clear(brushKind, 0, 0, next.size); }); });
        now = selectedTerrain();
        ui::TextDisabled("%d of these, %d plants in total", int(std::count_if(now->plants.begin(), now->plants.end(), [&](auto& p) { return p.kind == brushKind; })),
                         int(now->plants.size()));
    }
    void terrainPanel() {
        terrainShown = false;
        if (!terrainOpen)
            return;
        openBeside("Inspector");
        if (ui::Begin("Terrain", &terrainOpen)) {
            terrainShown = true;
            ui::PushItemWidth(-1);
            auto* t = selectedTerrain();
            if (sim)
                ui::TextWrapped("Stop the simulation to change the terrain.");
            else if (!t) {
                ui::TextWrapped("Select a terrain, or add one.");
                if (ui::BeginCombo("##cells", std::format("{} x {} cells", newCells, newCells).c_str())) {
                    for (int n : {32, 64, 128, 256})
                        if (ui::Selectable(std::format("{} x {} cells", n, n).c_str(), n == newCells))
                            newCells = n;
                    ui::EndCombo();
                }
                ui::SliderFloat("##size", &newSize, 8, 4096, "%.0f m on each side", ImGuiSliderFlags_AlwaysClamp | ImGuiSliderFlags_Logarithmic);
                ui::TextDisabled("One cell is %.2f m", newSize / newCells);
                if (primary("Add terrain"))
                    addTerrain(newCells, newSize);
                check.mark("add terrain");
            } else {
                ui::TextDisabled("%s   %d x %d cells, %.0f m", level.objects[selected].name.c_str(), t->cells, t->cells, t->size);
                ui::Checkbox("Brush in the 3D view", &sculpting);
                ui::SetItemTooltip("Off: click to select and use the move, rotate and scale tools");
                for (int i = 0; i < int(Tool::Paint); i++) {
                    if (i % 2)
                        ui::SameLine(110 * scaleFactor());
                    if (ui::RadioButton(toolNames[i], int(brushTool) == i))
                        brushTool = Tool(i), sculpting = true;
                    check.mark(std::string("terrain ") + toolNames[i]);
                }
                ui::SliderFloat("##brush", &brushSize, .5f, std::max(20.f, t->size / 4), "Size  %.1f m", ImGuiSliderFlags_AlwaysClamp | ImGuiSliderFlags_Logarithmic);
                ui::SliderFloat("##force", &brushForce, .02f, 1, "Strength  %.2f", ImGuiSliderFlags_AlwaysClamp);
                ui::TextDisabled("%s", brushTool == Tool::Flatten                                  ? "Levels to the height where you press"
                                       : brushTool == Tool::Plant || brushTool == Tool::Unplant ? "Shift swaps Plant and Remove"
                                                                                                : "Shift swaps Raise and Lower");
                title("LAYERS");
                layerFields(*t);
                title("PLANTS");
                plantFields(*t);
                title("GENERATE");
                ui::InputInt("##seed", &hillSeed);
                ui::SetItemTooltip("Seed: each number gives other hills");
                ui::SliderFloat("##top", &hillTop, .5f, 500, "Height  %.1f m", ImGuiSliderFlags_AlwaysClamp | ImGuiSliderFlags_Logarithmic);
                ui::SliderFloat("##width", &hillWidth, 2, 1000, "Hill width  %.0f m", ImGuiSliderFlags_AlwaysClamp | ImGuiSliderFlags_Logarithmic);
                if (ui::Button("Make hills"))
                    attempt([&] { editTerrain([&](Terrain& next) { next.hills(uint32_t(hillSeed), hillTop, hillWidth); }); });
                check.mark("make hills");
                ui::SetItemTooltip("Replaces the heights. Undo brings them back.");
                ui::SameLine();
                if (ui::Button("Paint by slope"))
                    attempt([&] { editTerrain([](Terrain& next) { next.paintBySlope(); }); });
                check.mark("paint by slope");
                ui::SetItemTooltip("Layer 3 on steep ground, layer 2 below it, layer 4 in the lowest places, layer 1 elsewhere");
            }
            ui::PopItemWidth();
        }
        ui::End();
    }
