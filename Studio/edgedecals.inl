    EdgeDecalSettings edgeSettings;
    bool bakeBevel = false;
    float bevelRadius = .012f;
    int bevelSteps = 4;
    void addEdgeDecals() {
        if (sim || selected < 0 || size_t(selected) >= level.objects.size())
            throw std::runtime_error("Select a mesh in edit mode first");
        const auto& o = level.objects[selected];
        if (o.model.empty() || o.terrain || (o.model[0]=='@' && !findShape(o.model)) ||
            o.model.find("#pose") != std::string::npos || findComponent(o,"Decal") || findComponent(o,"Water"))
            throw std::runtime_error("Choose a rigid mesh for edge decals");
        bool existing = std::ranges::any_of(level.objects, [&](const auto& child) {
                auto* mark = child.parent == selected ? findComponent(child,"Decal") : nullptr;
                return mark && child.name.starts_with("Edge wear ") && valueOf(*mark,"edge",0) > .5f;
            });
        if (existing && !bakeBevel)
            throw std::runtime_error("This mesh already has edge wear. Edit its children or undo the previous batch.");
        auto mesh = readModel(o.model);
        auto pose = level.matrices()[selected];
        auto marks = existing ? std::vector<Object>{} : edgeDecals(mesh,pose,selected,edgeSettings);
        if (!existing && marks.empty())
            throw std::runtime_error("No shared sharp edges matched. Try a smaller angle or length.");
        if (level.objects.size()+marks.size() > maxObjects)
            throw std::runtime_error("Too many objects for the level");
        Level next = level;
        if (bakeBevel) {
            auto rounded = bevelMesh(mesh,pose,bevelRadius,bevelSteps);
            auto dir = fs::absolute("Content/Bevels");
            fs::create_directories(dir);
            auto path = dir / ("Bevel-" + std::to_string(std::chrono::system_clock::now().time_since_epoch().count()) + ".vpaint");
            savePaint(path,rounded);
            next.objects[selected].model = path.string();
        }
        for (auto& mark : marks)
            next.objects.push_back(std::move(mark));
        next.validate();
        replace(std::move(next),selected);
        message = existing ? "Baked bevel and kept existing wear strips." : std::format("Created {} edge decals. Expand the object to edit the strips.", marks.size());
    }
    bool edgeMenu() {
        if (!ui::BeginMenu("Edge decals", !sim && selected >= 0)) {
            check.mark("edge menu");
            return false;
        }
        ui::PushItemWidth(165*scaleFactor());
        ui::SliderFloat("Width per face (m)", &edgeSettings.width, .001f, 1.f, "%.3f", ImGuiSliderFlags_Logarithmic | ImGuiSliderFlags_AlwaysClamp);
        ui::SliderFloat("Crease angle", &edgeSettings.angle, 1, 179, "%.0f deg", ImGuiSliderFlags_AlwaysClamp);
        ui::DragFloat("Minimum length (m)", &edgeSettings.shortest, .01f, 0, 1000, "%.3f", ImGuiSliderFlags_AlwaysClamp);
        ui::ColorEdit3("Wear color", &edgeSettings.color.r);
        ui::SliderFloat("Opacity", &edgeSettings.opacity, 0, 1);
        ui::SliderFloat("Breakup", &edgeSettings.breakup, 0, 1);
        ui::Checkbox("Bake bevel and weighted normals", &bakeBevel);
        check.mark("bake bevel");
        if (bakeBevel) {
            ui::SliderFloat("Radius (m)", &bevelRadius, .001f, .5f, "%.3f", ImGuiSliderFlags_Logarithmic | ImGuiSliderFlags_AlwaysClamp);
            ui::SliderInt("Segments", &bevelSteps, 1, 12, "%d", ImGuiSliderFlags_AlwaysClamp);
            ui::TextDisabled("All convex edges. Three planes per corner. Keeps existing wear.");
            ui::TextDisabled("Use wear width at least twice the radius.");
        }
        ui::PopItemWidth();
        ui::TextDisabled("One child per sharp edge. Undo removes the batch.");
        bool create = ui::MenuItem("Create edge decals");
        check.mark("create edge decals");
        ui::EndMenu();
        return create;
    }
