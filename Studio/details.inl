    // The detail group in the Inspector: how to draw the object when it is small on the screen.
    int shownDetail = -1; // The step that the 3D view shows of the selected object. -1: the one that fits the size.
    void addDetail(Object& o) {
        history(level);
        const float below = o.details.empty() ? .25f : o.details.back().below / 2;
        o.details.push_back({o.details.empty() ? DetailStep::Show::Mesh : DetailStep::Show::Impostor, below, o.details.empty() ? 1 : 0});
    }
    void detailFields(Object& o) {
        if (o.terrain || o.model.empty()) {
            shownDetail = -1;
            return;
        }
        const bool open = section("Detail group", !o.details.empty());
        check.mark("detail group");
        if (!open || o.details.empty())
            shownDetail = -1;
        if (!open)
            return;
        ui::PushID("details");
        auto info = gpu->mesh(o.model);
        if (o.details.empty())
            ui::TextWrapped("Without steps, AQUA simplifies the mesh by itself.");
        else {
            auto now = gpu->detailOf(selected);
            ui::TextWrapped("Now %.1f %% of the picture's height: %s", now.size * 100, now.step ? std::format("step {}", now.step).c_str() : "the object itself");
            auto show = [&](int step) {
                bool on = shownDetail == step;
                if (tick("Show", &on))
                    shownDetail = on ? step : -1;
                check.mark("show detail " + std::to_string(step));
                ui::SetItemTooltip("Draw this in the 3D view at any distance");
            };
            auto triangles = [](const Lighting::MeshInfo& mesh, int least) {
                return mesh.levels.empty() ? unsigned(mesh.triangles) : mesh.levels[std::min(size_t(least), mesh.levels.size() - 1)].triangles;
            };
            ui::PushID(-1);
            show(0);
            ui::PopID();
            ui::SameLine();
            ui::Text("The object itself%s", info ? std::format(", {} triangles", info->triangles).c_str() : "");
            for (size_t k = 0; k < o.details.size(); k++) {
                auto& s = o.details[k];
                ui::PushID(int(k));
                ui::Separator();
                show(int(k) + 1);
                ui::SameLine();
                ui::Text("Step %d", int(k) + 1);
                ui::SameLine();
                bool remove = ui::SmallButton("Remove");
                float percent = s.below * 100;
                const float most = k ? o.details[k - 1].below * 99.9f : 1000, least = k + 1 < o.details.size() ? o.details[k + 1].below * 100.1f : .01f;
                if (drag("##below", &percent, std::max(.01f, percent * .01f), least, most, "Below  %.2f %% of the height", ImGuiSliderFlags_AlwaysClamp))
                    s.below = percent / 100;
                check.mark("detail below " + std::to_string(k + 1));
                changed();
                int kind = int(s.show);
                field("Draws");
                if (ui::Combo("##show", &kind, "Mesh\0Impostor\0Nothing\0")) {
                    history(level);
                    s.show = DetailStep::Show(kind);
                    if (s.show != DetailStep::Show::Mesh)
                        s.model.clear(), s.level = 0;
                }
                if (s.show == DetailStep::Show::Impostor)
                    ui::TextDisabled("Pictures of the object, 2 triangles. About 23 MB.");
                if (s.show == DetailStep::Show::Mesh) {
                    std::string model = s.model;
                    field("Mesh");
                    if (ui::BeginCombo("##model", model.empty() ? "Own mesh" : fs::path(model).filename().string().c_str())) {
                        if (ui::Selectable("Own mesh", model.empty()))
                            model.clear();
                        for (auto& shape : builtInShapes)
                            if (ui::Selectable(shape.name, model == shape.model))
                                model = shape.model;
                        std::set<std::string> used; // The models of this scene.
                        for (auto& other : level.objects)
                            if (!other.model.empty() && other.model[0] != '@' && extension(other.model) != ".png" && used.insert(other.model).second &&
                                ui::Selectable(fs::path(other.model).filename().string().c_str(), model == other.model))
                                model = other.model;
                        if (ui::Selectable("Choose a file..."))
                            if (auto file = pickFile("Model\0*.obj;*.stl\0"); !file.empty())
                                model = file;
                        ui::EndCombo();
                    }
                    ui::SetItemTooltip("Or drop an .obj or .stl file from Content here");
                    if (ui::BeginDragDropTarget()) {
                        if (auto asset = droppedAsset(true); asset && (extension(*asset) == ".obj" || extension(*asset) == ".stl"))
                            model = *asset;
                        ui::EndDragDropTarget();
                    }
                    if (model != s.model) {
                        history(level);
                        s.model = model;
                        gpu->request(level, jobs);
                    }
                    if (auto mesh = s.model.empty() ? info : gpu->mesh(s.model)) {
                        if (mesh->levels.size() > 1) {
                            slider("##level", &s.level, 0, int(mesh->levels.size()) - 1, s.level ? "At least simplified  %d" : "Simplified by itself", ImGuiSliderFlags_AlwaysClamp);
                            changed();
                        }
                        ui::TextDisabled("Up to %u triangles", triangles(*mesh, s.level));
                    }
                }
                ui::PopID();
                if (remove) {
                    history(level);
                    o.details.erase(o.details.begin() + k);
                    shownDetail = -1;
                    break;
                }
            }
            ui::Separator();
            float band = o.detailBand * 100;
            if (slider("##band", &band, 0, 50, "Soft change  %.0f %%", ImGuiSliderFlags_AlwaysClamp))
                o.detailBand = band / 100;
            changed();
            ui::SetItemTooltip("How far around each limit both steps are drawn together. 0: the object changes at once.");
        }
        ui::BeginDisabled(o.details.size() >= 7);
        if (ui::Button("Add step"))
            addDetail(o);
        check.mark("add detail step");
        ui::EndDisabled();
        ui::PopID();
    }
