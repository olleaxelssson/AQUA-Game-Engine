    ImGuiStyle originalStyle;
    int scalePercent = 100, appliedScale = 0, normalScale = 100;
    static constexpr int smallest = 30, largest = 150;
    bool bigView = false;                    // Small panels at the edges and nearly the whole window for the 3D view.
    std::string normalLayout, restoreLayout; // Of the panels before the big view, and what to load before the next frame.
    bool worldAxes = false;
    std::string filesLinked;
    bool settingsOpen = false, physicsOpen = false, assetsOpen = false, roadOpen = false;
    bool roadPaused = false, roadLoaded = false;
    std::string roadStatus;
    highland::Scene roadScene;
    highland::Clock roadClock;
    highland::Stream roadStream;
    highland::Renderer roadRenderer;
    highland::Recording replay;
    float scaleFactor() const { return scalePercent * .01f; }
    void applyScale() {
        if (appliedScale == scalePercent)
            return;
        auto& style = ui::GetStyle();
        style = originalStyle;
        style.ScaleAllSizes(scaleFactor());
        style.FontScaleMain = scaleFactor();
        // Panels keep their size in letters, so the 3D view gets the space that small panels leave.
        if (appliedScale && !resetLayout && restoreLayout.empty())
            resizePanels(ui::DockContextFindNodeByID(ui::GetCurrentContext(), dockId), float(scalePercent) / appliedScale);
        appliedScale = scalePercent;
    }
    ImGuiID dockId = 0;
    static void resizePanels(ImGuiDockNode* n, float k) {
        if (!n || !n->IsSplitNode())
            return;
        for (int i : {0, 1}) {
            auto *side = n->ChildNodes[i], *rest = n->ChildNodes[1 - i];
            if (!rest->HasCentralNodeChild && !rest->IsCentralNode())
                continue;
            int axis = n->SplitAxis;
            side->SizeRef[axis] = std::clamp(side->Size[axis] * k, 20.f, std::max(20.f, n->Size[axis] * .45f));
            resizePanels(rest, k);
        }
    }
    void setBigView(bool on) {
        if (on == bigView)
            return;
        bigView = on;
        immersive = false;
        if (on) {
            normalLayout = ui::SaveIniSettingsToMemory();
            normalScale = scalePercent;
            scalePercent = std::min(scalePercent, 60);
            resetLayout = true;
        } else {
            scalePercent = normalScale;
            restoreLayout = std::exchange(normalLayout, {});
            resetLayout = restoreLayout.empty(); // Studio started in the big view.
        }
    }
    void zoomUi(int steps) { scalePercent = std::clamp(scalePercent + steps * 10, smallest, largest); }
    void scaleSettings() {
        if (!settingsOpen)
            return;
        auto* vp = ui::GetMainViewport();
        const float s = scaleFactor(), wide = std::min(vp->Size.x - 16, 440 * s);
        ui::SetNextWindowPos(vp->GetCenter(), ImGuiCond_Always, {.5f, .5f});
        ui::SetNextWindowSizeConstraints({wide, 0}, {wide, vp->Size.y - 32});
        ui::PushStyleVar(ImGuiStyleVar_FramePadding, titlePadding(s));
        ui::PushFont(strong, 0);
        const bool shown = ui::Begin("Editor settings", &settingsOpen,
                                     ImGuiWindowFlags_NoDocking | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_AlwaysAutoResize);
        ui::PopFont();
        ui::PopStyleVar();
        if (shown) {
            auto head = [&](const char* name) {
                ui::Dummy({0, 4 * s});
                ui::PushFont(strong, 0);
                ui::TextUnformatted(name);
                ui::PopFont();
            };
            slider("##scalePercent", &scalePercent, smallest, largest, "Interface size  %d %%", ImGuiSliderFlags_AlwaysClamp);
            ui::SetItemTooltip("Ctrl - and Ctrl +, or Ctrl and the wheel. Ctrl+0: 100 %%");
            const float gap = ui::GetStyle().ItemSpacing.x, each = std::floor((ui::GetContentRegionAvail().x - 5 * gap) / 6);
            for (int n : {40, 60, 80, 100, 125, 150}) {
                if (n != 40)
                    ui::SameLine();
                const bool on = scalePercent == n;
                ui::PushStyleColor(ImGuiCol_Button, rgb(on ? 0x215157 : 0x303b4b));
                ui::PushStyleColor(ImGuiCol_Text, rgb(on ? 0x63e1cf : 0xe4eaf2));
                if (ui::Button(std::format("{} %", n).c_str(), {each, 0}))
                    scalePercent = n;
                ui::PopStyleColor(2);
                check.mark("scale" + std::to_string(n));
            }
            bool big = bigView;
            if (tick("Big 3D view", &big))
                setBigView(big);
            ui::SetItemTooltip("Small panels at the edges, and the 3D view in the rest of the window");
            themeSettings();
            if (button("Shortcut keys...", "settings", Look::Filled, ui::GetContentRegionAvail().x / s))
                keysOpen = true, settingsOpen = false;
            check.mark("shortcut keys");
            head("Camera");
            slider("##fov", &camera.fov, 15, 110, "Field of view  %.0f deg", ImGuiSliderFlags_AlwaysClamp);
            slider("##near", &camera.nearPlane, .01f, 5.f, "Near plane  %.2f m", ImGuiSliderFlags_AlwaysClamp);
            slider("##far", &camera.farPlane, 10, 5000, "Far plane  %.0f m", ImGuiSliderFlags_AlwaysClamp);
            head("Scripts");
            field("Code editor");
            if (beginCombo("##code editor", editorName(codeEditor).c_str())) {
                if (auto program = editorItems(true))
                    setCodeEditor(*program);
                ui::EndCombo();
            }
            check.mark("code editor");
            ui::SetItemTooltip("Opens your scripts. To use another one only once, right-click a script and choose Open with.");
            bool onSave = buildOnSave;
            if (tick("Build when a file is saved", &onSave))
                setBuildOnSave(onSave);
            check.mark("build on save");
            ui::SetItemTooltip("AQUA then builds your scripts by itself after each change in GameScripts.\nDuring Play they build too, and load when you stop.");
            head("Computer");
            bool vsync = (resetFlags & BGFX_RESET_VSYNC) != 0;
            if (tick("VSync", &vsync))
                resetFlags ^= BGFX_RESET_VSYNC; // processEvents applies the new swap chain flags next frame.
            field("Renderer");
            if (combo("##backend", &preferredApi, [](void*, int i) { return graphicsApis[i].first; }, nullptr, int(std::size(graphicsApis))) && !automated)
                std::ofstream(engineRoot / "Studio.renderer") << preferredApi;
            smallText("A new renderer starts the next time AQUA opens.");
            if (button(filesLinked.empty() ? "Open .aqua files with AQUA" : filesLinked, "file", Look::Filled, ui::GetContentRegionAvail().x / s) && !automated)
                try {
                    launch::linkFiles();
                    filesLinked = "Done: double-click an .aqua file";
                } catch (const std::exception& e) {
                    filesLinked = e.what();
                }
            ui::SetItemTooltip("Windows then starts AQUA when you double-click an .aqua or .aqua-proj file.\nAQUA does this by itself unless another program has the link.");
            ui::Spacing();
            if (flatButton("Reset layout")) {
                immersive = false;
                resetLayout = true;
            }
            ui::SameLine(ui::GetCursorPosX() + ui::GetContentRegionAvail().x - ui::CalcTextSize("Done").x - 2 * ui::GetStyle().FramePadding.x);
            if (primary("Done"))
                settingsOpen = false;
            check.mark("settings done");
        }
        ui::End();
    }
    void persistScale() {
        if (!automated || check.enabled) {
            std::ofstream out(engineRoot / "Studio.scale");
            if (!(out << scalePercent << (bigView ? " " + std::to_string(normalScale) : "") << '\n'))
                message = "Could not save Studio.scale";
        }
    }
    ColliderPart fittedPart(const Object& o, Collider kind) const {
        ColliderPart p;
        p.kind = kind;
        auto s = o.transform.scale;
        if (auto info = meshOf(o)) {
            auto c = info->center, e = info->extent;
            p.center = {c.x*s.x, c.y*s.y, c.z*s.z};
            s = {2*e.x*s.x, 2*e.y*s.y, 2*e.z*s.z};
        }
        s = {std::clamp(s.x, .05f, 10000.f), std::clamp(s.y, .05f, 10000.f), std::clamp(s.z, .05f, 10000.f)};
        if (kind == Collider::Sphere)
            s.x = std::max({s.x, s.y, s.z}) * .5f;
        if (kind == Collider::Capsule) {
            if (s.x > s.y && s.x >= s.z)
                std::swap(s.x, s.y), p.rotation.z = 90;
            else if (s.z > s.y)
                std::swap(s.z, s.y), p.rotation.x = 90;
            s.x = std::max(s.x, s.z) * .5f;
        }
        p.size = s;
        return p;
    }
    void partFields(ColliderPart& p) {
        constexpr auto clamp = ImGuiSliderFlags_AlwaysClamp;
        field("Center (m)");
        ui::DragFloat3("##center", &p.center.x, .01f, -10000, 10000, "%.3f", clamp);
        changed();
        if (p.kind != Collider::Sphere) {
            field("Turn (deg)");
            ui::DragFloat3("##turn", &p.rotation.x, .5f, -360, 360, "%.1f", clamp);
            changed();
        }
        if (p.kind == Collider::Box) {
            field("Size (m)");
            ui::DragFloat3("##size", &p.size.x, .01f, .01f, 10000, "%.3f", clamp);
            changed();
        } else {
            drag("##radius", &p.size.x, .01f, .01f, 5000, "Radius  %.3f m", clamp);
            if (p.kind == Collider::Capsule)
                p.size.y = std::max(p.size.y, 2 * p.size.x);
            changed();
            if (p.kind == Collider::Capsule) {
                drag("##height", &p.size.y, .01f, 2 * p.size.x, 10000, "Height  %.3f m", clamp);
                changed();
            }
        }
    }
    void colliderParts(Object& o) {
        tick("Show colliders", &showColliders);
        if (o.customShape) {
            shapeButton(0);
            partFields(*o.customShape);
            if (ui::SmallButton("Restore automatic fit")) {
                history(level);
                o.customShape.reset();
                finishShapeEdit();
            }
        } else if (o.collider <= Collider::Capsule && ui::SmallButton("Edit shape")) {
            editPrimary(o);
        }
        for (size_t i = 0; i < o.colliders.size(); ++i) {
            auto& p = o.colliders[i];
            ui::PushID(int(i));
            bool remove = false;
            if (ui::TreeNode("##part", "%s %d  /  %s", p.trigger ? "Trigger" : "Collider", int(i + 1), shapeNames[int(p.kind)])) {
                shapeButton(int(i + 1));
                int type = int(p.kind) - 1;
                if (combo("##type", &type, "Box\0Sphere\0Capsule\0")) {
                    history(level);
                    p.kind = Collider(type + 1);
                    p.size = fittedPart(o, p.kind).size;
                }
                ui::BeginDisabled(o.trigger);
                tick("Trigger", &p.trigger);
                changed();
                ui::EndDisabled();
                partFields(p);
                remove = ui::SmallButton("Remove shape");
                ui::TreePop();
            }
            ui::PopID();
            if (remove) {
                history(level);
                o.colliders.erase(o.colliders.begin() + i);
                finishShapeEdit();
                break;
            }
        }
        ui::BeginDisabled(o.colliders.size() >= 15);
        if (ui::SmallButton("Add collider")) {
            history(level);
            o.colliders.push_back(fittedPart(o, Collider::Box));
            o.colliders.back().trigger = o.trigger;
            editShape(int(o.colliders.size()));
        }
        ui::SameLine();
        if (ui::SmallButton("Add trigger")) {
            history(level);
            o.colliders.push_back(fittedPart(o, Collider::Sphere));
            o.colliders.back().trigger = true;
            editShape(int(o.colliders.size()));
        }
        check.mark("add trigger");
        ui::EndDisabled();
    }
    // The physics material: values of this object, or of a .physics file that all its users share.
    void physicsFields(Object& o) {
        if (o.physicsFile.empty()) {
            if (ui::SmallButton("Save as physics material..."))
                if (auto path = pickFile(physicsFiles, true, "physics"); !path.empty())
                    attempt([&] {
                        sharePhysics({o.friction, o.bounce}, path);
                        importModel(path); // Links every selected body to the file.
                    });
        } else {
            auto users = std::count_if(level.objects.begin(), level.objects.end(), [&](auto& x) { return x.physicsFile == o.physicsFile; });
            ui::TextDisabled("%s, %d %s", fs::path(o.physicsFile).filename().string().c_str(), int(users), users == 1 ? "object" : "objects");
            ui::SetItemTooltip("Friction and bounce change for all of them. Save writes the file.");
            ui::SameLine();
            if (ui::SmallButton("Detach##physics")) {
                history(level);
                for (int i : chosen())
                    level.objects[i].physicsFile.clear();
            }
            check.mark("detach physics");
        }
    }
    void collisionFields(Object& o) {
        const char* shapes[] = {"Automatic shape", "Box", "Sphere", "Capsule", "Convex hull", "Exact mesh", "Parts"};
        if (!o.terrain)
            field("Shape");
        if (!o.terrain && beginCombo("##collider", shapes[int(o.collider)])) {
            for (int i = 0; i < int(Collider::Count); i++) {
                bool exact = Collider(i) == Collider::Mesh, allowed = (!exact || (o.body == Body::Fixed && !o.trigger)) && (!o.model.empty() || Collider(i) == Collider::Parts);
                if (ui::Selectable(shapes[i], i == int(o.collider), allowed ? 0 : ImGuiSelectableFlags_Disabled) && i != int(o.collider)) {
                    history(level);
                    setCollider(o, Collider(i));
                }
                if (exact)
                    ui::SetItemTooltip("Follows every triangle. Only for static bodies that are not triggers.");
                if (Collider(i) == Collider::Parts)
                    ui::SetItemTooltip("Falls as it looks: a chair, a cup or an arch in convex parts, with all that is below it.");
                check.mark(std::string("shape ") + shapeNames[i]);
            }
            ui::EndCombo();
        }
        if (!o.terrain)
            ui::SetItemTooltip("The shape that collides. Developer > Overlays > Colliders shows it.");
        if (o.collider == Collider::Parts) {
            static int most = ConvexParts::normal;
            field("Most parts");
            ui::SetNextItemWidth(ui::GetContentRegionAvail().x * .55f);
            ui::SliderInt("##parts", &most, 1, ConvexParts::highest);
            ui::SetItemTooltip("More parts follow the shape better, and cost more. The number belongs to the model.");
            ui::SameLine();
            if (ui::Button("Cut"))
                attempt([&] { cutParts(selected, most); });
            check.mark("cut parts");
        }
        if (!o.terrain)
            colliderParts(o);
        Field layers = fieldOf(FIELD(layer));
        layers.low = 0, layers.high = 15;
        shared(std::move(layers));
        int layer = o.layer;
        if (slider("##layer", &layer, 0, 15, "Layer  %d", ImGuiSliderFlags_AlwaysClamp))
            o.layer = uint8_t(layer);
        changed();
        if (o.body == Body::Fixed && !o.terrain) {
            ui::BeginDisabled(std::any_of(o.colliders.begin(), o.colliders.end(), [](auto& p) { return !p.trigger; }));
            shared(FIELD(trigger), fieldNoMenu);
            if (tick("Primary trigger", &o.trigger) && o.collider == Collider::Mesh)
                o.collider = Collider::Hull; // Triggers cannot use the exact mesh.
            if (o.trigger)
                dropJoints();
            changed();
            ui::SetItemTooltip("Make the primary shape passable. Use Add trigger to keep it solid.");
            ui::EndDisabled();
        }
        if (ui::TreeNode("Collision mask")) {
            if (ui::SmallButton("All")) {
                history(level);
                o.collides = 0xffff;
            }
            ui::SameLine();
            if (ui::SmallButton("None")) {
                history(level);
                o.collides = 0;
            }
            for (int i = 0; i < 16; ++i) {
                if (i % 4)
                    ui::SameLine();
                bool yes = (o.collides & (1 << i)) != 0;
                auto label = std::to_string(i);
                if (yes ? primary(label.c_str(), {33 * scaleFactor(), 0})
                        : ui::Button(label.c_str(), {33 * scaleFactor(), 0})) {
                    history(level);
                    o.collides ^= uint16_t(1 << i);
                }
            }
            ui::TreePop();
        }
    }
    void axisFields(BodyJoint& j) { // Of a Configurable joint.
        const char* names[]{"Move x", "Move y", "Move z", "Turn x", "Turn y", "Turn z"};
        for (int k = 0; k < 6; k++) {
            auto& a = j.axes[k];
            const bool turns = k >= 3;
            const float unit = turns ? 180 / pi : 1, most = turns ? 180.f : 100.f;
            ui::PushID(100 + k);
            field(names[k]);
            int mode = int(a.mode);
            if (combo("##mode", &mode, "Locked\0Limited\0Free\0")) {
                history(level);
                a.mode = JointAxis::Mode(mode);
                if (a.mode == JointAxis::Mode::Limited && a.low >= a.high)
                    a.low = turns ? -pi / 4 : -1, a.high = -a.low;
            }
            check.mark(std::string("axis ") + names[k]);
            if (a.mode == JointAxis::Mode::Limited) {
                float range[]{a.low * unit, a.high * unit};
                if (ui::DragFloat2("##limits", range, turns ? 1 : .01f, -most, most, turns ? "%.0f deg" : "%.2f m", ImGuiSliderFlags_AlwaysClamp)) {
                    a.low = std::min(range[0], 0.f) / unit, a.high = std::max(range[1], 0.f) / unit;
                    if (a.high - a.low < .01f)
                        a.high = a.low + .01f > 0 ? a.low + .01f : 0, a.low = a.high - .01f;
                }
                check.mark(std::string("limits ") + names[k]);
                changed();
            }
            if (a.mode != JointAxis::Mode::Locked) {
                int drive = int(a.drive);
                if (combo("##drive", &drive, "No drive\0Pull to a place\0Keep a speed\0")) {
                    history(level);
                    a.drive = JointAxis::Drive(drive);
                }
                if (a.drive != JointAxis::Drive::None) {
                    const bool speed = a.drive == JointAxis::Drive::Speed;
                    float target = a.target * unit;
                    if (drag("##target", &target, turns ? 1 : .01f, -3600, 3600, speed ? turns ? "Speed  %.0f deg/s" : "Speed  %.2f m/s" : turns ? "Place  %.0f deg" : "Place  %.2f m", ImGuiSliderFlags_AlwaysClamp))
                        a.target = target / unit;
                    check.mark(std::string("target ") + names[k]);
                    changed();
                    drag("##force", &a.force, 5, 0, 1e6f, turns ? "At most  %.0f Nm" : "At most  %.0f N", ImGuiSliderFlags_AlwaysClamp);
                    changed();
                    if (!speed) {
                        drag("##bounces", &a.bounces, .02f, .05f, 60, "Swings  %.2f times a second", ImGuiSliderFlags_AlwaysClamp);
                        changed();
                        drag("##damping", &a.damping, .01f, 0, 100, "Damping  %.2f", ImGuiSliderFlags_AlwaysClamp);
                        changed();
                    }
                }
            }
            ui::PopID();
        }
    }
    void jointFields(Object& o) {
        bool jointsShown = ui::TreeNode("##joints", "Joints (%d)", int(o.joints.size()));
        check.mark("joints");
        if (!jointsShown)
            return;
        for (size_t k = 0; k < o.joints.size(); k++) {
            auto& j = o.joints[k];
            using Type = BodyJoint::Type;
            ui::PushID(int(k));
            int type = int(j.type);
            field("Type");
            if (combo("##type", &type, "Weld\0Ball\0Hinge\0Slider\0Rope\0Configurable\0")) {
                history(level);
                j.type = Type(type);
                j.limited = false, j.low = j.high = 0; // Radians and meters do not mix.
            }
            field("Connects to");
            if (beginCombo("##to", j.to < 0 ? "The world" : level.objects[j.to].name.c_str())) {
                for (int i = -1; i < int(level.objects.size()); i++) {
                    if (i == selected || (i >= 0 && (level.objects[i].body == Body::None || level.objects[i].trigger)))
                        continue;
                    ui::PushID(i);
                    if (ui::Selectable(i < 0 ? "The world" : level.objects[i].name.c_str(), i == j.to) && i != j.to) {
                        history(level);
                        j.to = i;
                    }
                    ui::PopID();
                }
                ui::EndCombo();
            }
            field("Anchor (model)");
            ui::DragFloat3("##anchor", &j.anchor.x, .01f, -100, 100, "%.2f", ImGuiSliderFlags_AlwaysClamp);
            changed();
            ui::SetItemTooltip("A box reaches from -0.5 to 0.5.");
            if (j.type == Type::Hinge || j.type == Type::Slider) {
                field("Axis");
                ui::DragFloat3("##axis", &j.axis.x, .01f, -1, 1, "%.2f", ImGuiSliderFlags_AlwaysClamp);
                if (length(j.axis) < .01f)
                    j.axis = {0, 1, 0};
                changed();
                ui::SetItemTooltip("In the object's own directions");
                bool hinge = j.type == Type::Hinge;
                if (tick("Limits", &j.limited) && j.limited && j.low >= j.high)
                    j.low = hinge ? -pi / 2 : -1, j.high = hinge ? pi / 2 : 1;
                changed();
                if (j.limited) {
                    float unit = hinge ? 180 / pi : 1, most = hinge ? 180.f : 100.f, range[] = {j.low * unit, j.high * unit};
                    auto format = hinge ? "%.0f deg" : "%.2f m";
                    if (ui::DragFloat2("##limits", range, hinge ? 1 : .01f, -most, most, format, ImGuiSliderFlags_AlwaysClamp)) {
                        j.low = std::min(range[0], 0.f) / unit, j.high = std::max(range[1], 0.f) / unit;
                        if (j.high - j.low < .01f)
                            j.high = j.low + .01f > 0 ? j.low + .01f : 0, j.low = j.high - .01f;
                    }
                    changed();
                }
            }
            if (j.type == Type::Configurable)
                axisFields(j);
            if (j.type == Type::Rope) {
                field("To its end");
                ui::DragFloat3("##rope", &j.rope.x, .02f, -100, 100, "%.2f m", ImGuiSliderFlags_AlwaysClamp);
                if (length(j.rope) < .02f)
                    j.rope = {0, .02f, 0};
                changed();
                ui::SetItemTooltip("In world directions. This is also the rope's length.");
            }
            bool gone = ui::SmallButton("Remove joint");
            ui::Separator();
            ui::PopID();
            if (gone) {
                history(level);
                o.joints.erase(o.joints.begin() + k);
                break;
            }
        }
        if (o.joints.size() < 8 && ui::SmallButton("Add joint")) {
            history(level);
            o.joints.emplace_back();
        }
        ui::TreePop();
    }
    std::vector<Physics::Contact> contacts;
    std::optional<Physics::Hit> hit;
    Vec3 impulse{1, 5, 0};
    int rayLayer = -1;
    float rayLength = 200;
    void physicsPanel() {
        if (sim) {
            for (auto e : parts ? parts->contacts() : sim->contacts()) {
                if (contacts.size() >= 128)
                    contacts.erase(contacts.begin());
                contacts.push_back(e);
            }
        }
        if (!physicsOpen)
            return;
        openBeside("Inspector");
        ui::SetNextWindowSize({304 * scaleFactor(), 520 * scaleFactor()}, ImGuiCond_FirstUseEver);
        if (ui::Begin("Physics debugger", &physicsOpen)) {
            if (!sim)
                ui::TextWrapped("Press Play to inspect collisions. Set layers and triggers under Body and parent.");
            else {
                if (section("Camera ray", true)) {
                    slider("##Length", &rayLength, 1, 1000, "Length  %.1f m", ImGuiSliderFlags_AlwaysClamp);
                    slider("##Layer", &rayLayer, -1, 15, rayLayer < 0 ? "Layer  All" : "Layer  %d", ImGuiSliderFlags_AlwaysClamp);
                    if (button("Cast and select", "focus", Look::Primary, ui::GetContentRegionAvail().x / scaleFactor())) {
                        Vec3 d{camera.target.x - camera.eye.x, camera.target.y - camera.eye.y,
                               camera.target.z - camera.eye.z};
                        hit = sim->raycast(camera.eye, d, rayLength, rayLayer < 0 ? 0xffff : uint16_t(1 << rayLayer));
                        if (hit)
                            select(int(hit->object));
                    }
                    check.mark("ray");
                    if (hit) {
                        ui::Text("Hit %s at %.2f m", level.objects[hit->object].name.c_str(), hit->distance);
                        hint(std::format("Point {:.2f}, {:.2f}, {:.2f}", hit->point.x, hit->point.y, hit->point.z));
                        hint(std::format("Normal {:.2f}, {:.2f}, {:.2f}", hit->normal.x, hit->normal.y, hit->normal.z));
                    } else
                        ui::TextDisabled("No solid hit");
                }
                if (section("Push", true)) {
                    if (!level.objects.empty() && level.objects[selected].body == Body::Dynamic) {
                        axes("Impulse", &impulse.x, .1f, -1000, 1000, "%.1f");
                        if (ui::Button("Apply impulse"))
                            sim->impulse(selected, impulse);
                    } else
                        hint("Select an object with a dynamic body.");
                }
                if (section("Recent contacts", true)) {
                    ui::AlignTextToFramePadding();
                    ui::TextDisabled("%zu of 128", contacts.size());
                    atRight(wideOf("Clear"));
                    if (flatButton("Clear"))
                        contacts.clear();
                    for (auto it = contacts.rbegin(); it != contacts.rend(); ++it) {
                        smallText(it->begin ? "begin" : "end", it->begin ? 0x63e1cf : 0xa1afbf);
                        ui::SameLine(ui::GetCursorStartPos().x + 52 * scaleFactor());
                        ui::TextWrapped("%s / %s%s", level.objects[it->a].name.c_str(), level.objects[it->b].name.c_str(), it->trigger ? " (trigger)" : "");
                    }
                }
            }
        }
        ui::End();
    }
    std::string inspectAsset;
    std::vector<std::string> dependencies;
    std::vector<int> assetUsers; // The objects of the open level that use it.
    double assetUsersAt = 0;     // When to look for them again: the level and the tab can change.
    void inspect(const std::string& path) {
        assetsOpen = true, inspectAsset = path;
        dependencies.clear(), assetUsersAt = 0;
        try {
            for (auto& d : assetDependencies(path))
                dependencies.push_back(d.string());
        } catch (const std::exception& e) {
            dependencies.push_back(std::string("Cannot read this file: ") + e.what());
        }
    }
    void findAssetUsers() {
        const int n = int(level.objects.size());
        if (ui::GetTime() < assetUsersAt && (assetUsers.empty() || assetUsers.back() < n))
            return;
        assetUsersAt = ui::GetTime() + .5;
        assetUsers.clear();
        Level one;
        for (int i = 0; i < n; i++) {
            one.objects = {level.objects[i]};
            if (levelUses(one, inspectAsset))
                assetUsers.push_back(i);
        }
    }
    void assetPanel() {
        if (!assetsOpen)
            return;
        const float s = scaleFactor();
        openBeside("Inspector");
        ui::SetNextWindowSize({304 * s, 520 * s}, ImGuiCond_FirstUseEver);
        if (ui::Begin("Asset inspector", &assetsOpen)) {
            if (section("Loading", true)) {
                ui::AlignTextToFramePadding();
                ui::Text("%zu wait, %u skipped", gpu->pending(), stats.loading);
                atRight(wideOf("Load changes"));
                if (ui::Button("Load changes"))
                    gpu->reload(level, jobs);
                for (auto& [key, why] : gpu->failures())
                    hint(key + "  " + why, 0xff7066);
            }
            if (inspectAsset.empty()) {
                if (section("Dependencies", true))
                    hint("Right-click a file in Project and select Inspect dependencies.");
            } else {
                const auto name = fs::path(inspectAsset).filename().string();
                if (section((name + "###inspected").c_str(), true)) {
                    const std::string kind = assetKind(extension(name));
                    const bool image = kind == "image" || kind == "environment", rendered = kind == "model" || kind == "prefab" || kind == "material" || kind == "surface";
                    const auto texture = image ? thumbnailFor(inspectAsset) : rendered ? previewFor(inspectAsset) : bgfx::TextureHandle BGFX_INVALID_HANDLE;
                    if (bgfx::isValid(texture)) {
                        const float side = 120 * s;
                        const auto p = ui::GetCursorScreenPos();
                        const bool below = rendered && bgfx::getCaps()->originBottomLeft;
                        ui::GetWindowDrawList()->AddRectFilled(p, {p.x + side, p.y + side}, ui::GetColorU32(ImGuiCol_FrameBg), 3 * s);
                        ui::GetWindowDrawList()->AddImage(host::uiPicture(texture), p, {p.x + side, p.y + side}, {0, below ? 1.f : 0.f}, {1, below ? 0.f : 1.f});
                        ui::Dummy({side, side});
                    }
                    if (const auto [w, h] = kind == "image" ? pictureSize(inspectAsset) : std::pair{0, 0}; w) {
                        field("Size");
                        ui::Text("%d x %d", w, h);
                    }
                    field("Kind");
                    ui::TextUnformatted(kind.c_str());
                }
                if (section("Used by", true)) {
                    findAssetUsers();
                    for (int i : assetUsers) {
                        ui::PushID(i);
                        if (ui::Selectable(level.objects[i].name.c_str(), i == selected))
                            select(i);
                        check.mark("user " + std::to_string(i));
                        ui::PopID();
                    }
                    if (assetUsers.empty())
                        hint("No object of this level uses it.");
                }
                if (section("Uses", true)) {
                    for (auto& d : dependencies)
                        ui::TextWrapped("%s", d.c_str());
                    if (dependencies.empty())
                        hint("This file uses no other file.");
                }
            }
        }
        ui::End();
    }
    bool maps(Material& m) {
        if (section("Surface effects"))
            for (auto& v : materialValues) {
                if (std::string_view(v.key).starts_with("dial"))
                    continue;
                shared([value = v.value](auto& x) -> auto& { return x.material.*value; }, fieldMaterial);
                slider((std::string("##surface ") + v.key).c_str(), &(m.*v.value), v.low, v.high, (std::string(v.label) + "  %.2f").c_str(), ImGuiSliderFlags_AlwaysClamp);
                ui::SetItemTooltip("%s: %s", v.label, v.help);
                changed();
            }
        if (section("Own surface")) {
            field("Surface");
            const std::string now = m.graph.empty() ? "Choose..." : fs::path(m.graph).filename().string();
            std::optional<std::string> next;
            const float room = ui::GetContentRegionAvail().x;
            ui::SetNextItemWidth(m.graph.empty() ? room : room - wideOf("Clear") - ui::GetStyle().ItemSpacing.x);
            if (beginCombo("##own surface", now.c_str())) {
                if (ui::IsWindowAppearing())
                    findFiles(".surface");
                if (ui::Selectable("New surface"))
                    next = "new";
                check.mark("own surface new");
                for (auto& path : fileChoices)
                    if (ui::Selectable(fs::path(path).lexically_relative(filesBase()).generic_string().c_str(), path == m.graph))
                        next = path;
                ui::EndCombo();
            }
            check.mark("own surface");
            if (!m.graph.empty()) {
                ui::SameLine();
                if (flatButton("Clear"))
                    next = "";
                check.mark("own surface clear");
                static constexpr float Material::*dials[]{&Material::dial1, &Material::dial2, &Material::dial3, &Material::dial4};
                const auto names = dialsOf(m.graph);
                for (size_t k = 0; k < names.size(); k++)
                    if (!names[k].empty()) {
                        field(names[k].c_str());
                        ui::PushID(int(k));
                        ui::DragFloat("##dial", &(m.*dials[k]), .01f, -10000, 10000, "%.3g", ImGuiSliderFlags_AlwaysClamp);
                        changed();
                        check.mark(std::format("dial {}", k + 1));
                        ui::PopID();
                    }
                if (ui::Button("Open"))
                    attempt([&] { openSurface(m.graph); });
            }
            if (next) {
                if (next->empty()) {
                    Level copy = level;
                    useSurface(copy.objects[selected].material, "");
                    replace(std::move(copy), selected);
                } else
                    attempt([&] { *next == "new" ? newSurface() : useSurfaceFile(*next); });
                return true;
            }
        }
        if (!section("PBR maps"))
            return false;
        field("Emissive");
        ui::ColorEdit3("##emissive", &m.emissive.r, ImGuiColorEditFlags_Float | ImGuiColorEditFlags_HDR);
        m.emissive.r = std::clamp(m.emissive.r, 0.f, 1000.f);
        m.emissive.g = std::clamp(m.emissive.g, 0.f, 1000.f);
        m.emissive.b = std::clamp(m.emissive.b, 0.f, 1000.f);
        changed();
        slider("##normalStrength", &m.normalScale, 0, 4, "Normal  %.2f", ImGuiSliderFlags_AlwaysClamp);
        changed();
        slider("##aoMap", &m.occlusionStrength, 0, 1, "Occlusion  %.2f", ImGuiSliderFlags_AlwaysClamp);
        changed();
        for (auto [name, slot] : {std::pair{"Normal map", &Material::normal},
                                  {"Metal / rough", &Material::surface},
                                  {"Occlusion", &Material::occlusion},
                                  {"Emission", &Material::emission}}) {
            ui::PushID(name);
            field(name);
            bool browse = ui::Button((m.*slot).empty() ? "Choose..." : fs::path(m.*slot).filename().string().c_str());
            if (!(m.*slot).empty())
                ui::SetItemTooltip("%s", (m.*slot).c_str());
            std::optional<std::string> next;
            if (ui::BeginDragDropTarget()) {
                auto tex = droppedAsset(true);
                ui::EndDragDropTarget();
                if (tex && assetKind(extension(*tex)) && std::string(assetKind(extension(*tex))) == "image")
                    next = *tex;
            }
            if (!(m.*slot).empty()) {
                ui::SameLine();
                if (flatButton("Clear"))
                    next = "";
            }
            ui::PopID();
            if (browse) {
                auto f = pickFile(images);
                if (!f.empty())
                    next = f;
            }
            if (next) {
                Level copy = level;
                copy.objects[selected].material.*slot = *next;
                replace(std::move(copy), selected);
                return true;
            }
        }
        return false;
    }

    void enterRoad() {
        if (!roadRenderer.gpu) {
            try {
                wchar_t exe[32768]{};
                GetModuleFileNameW(nullptr, exe, 32768);
                roadRenderer.gpu.emplace(fs::path(exe).parent_path() / "build/cmake/bgfx/shaders");
            } catch (const std::exception& e) {
                message = e.what();
                return;
            }
        }
        if (!roadLoaded) {
            roadScene = highland::Scene{};
            roadStatus = "New road scene";
            if (fs::exists("Highland.scene"))
                roadStatus =
                    highland::load(roadScene, "Highland.scene") ? "Loaded Highland.scene" : "Invalid Highland.scene";
            replay.begin(roadScene.car);
            roadClock = {};
            roadLoaded = true;
            roadPaused = false;
        }
        roadOpen = true;
    }
    void roadView() {
        ui::DockSpaceOverViewport(ui::GetID("StudioDock"), ui::GetMainViewport(),
                                  ImGuiDockNodeFlags_KeepAliveOnly | ImGuiDockNodeFlags_PassthruCentralNode);
        host::setWindowTitle("Highland - AQUA");
        auto& car = roadScene.car;
        ui::SetNextWindowPos({12, 12}, ImGuiCond_Appearing);
        ui::SetNextWindowSize(
            {std::min(width - 24.f, 320 * scaleFactor()), std::min(height - 24.f, 700 * scaleFactor())},
            ImGuiCond_Appearing);
        if (ui::Begin("Highland", nullptr, ImGuiWindowFlags_NoDocking | ImGuiWindowFlags_NoSavedSettings)) {
            if (primary("Back to AQUA"))
                roadOpen = false;
            check.mark("road back");
            ui::SameLine();
            if (ui::Button(roadPaused ? "Drive" : "Pause"))
                roadPaused = !roadPaused;
            ui::SameLine();
            if (flatButton("Reset")) {
                bool assist = car.assist;
                car = {};
                car.assist = assist;
                replay.begin(car);
                roadPaused = false;
            }
            ui::SameLine();
            if (flatButton("Replay")) {
                replay.replay(car);
                roadPaused = false;
            }
            if (section("Driving", true)) {
                ui::PushFont(strong, ui::GetStyle().FontSizeBase * 16 / 13);
                ui::Text("%.0f km/h", car.motor.speed * 3.6f);
                ui::PopFont();
                const auto text = std::format("{:.1f} m, {:.0f} FPS", car.pos.z, ui::GetIO().Framerate);
                atRight(ui::CalcTextSize(text.c_str()).x);
                ui::TextDisabled("%s", text.c_str());
                if (tick("Driving assist", &car.assist))
                    replay.begin(car);
                hint("W/S drive, A/D steer, Space brake");
                if (replay.playing)
                    ui::Text("Replay  %.1f s", replay.cursor * highland::tick);
            }
            if (section("World", true)) {
                slider("##Daylight", &roadScene.light, 0, 1, "Daylight  %.2f", ImGuiSliderFlags_AlwaysClamp);
                slider("##Forest", &roadScene.density, 0, 1, "Forest  %.2f", ImGuiSliderFlags_AlwaysClamp);
                tick("Contact shadows", &roadScene.shadows);
                field("Paint");
                ui::ColorEdit3("##Paint", roadScene.paint.rgb);
                field("Pines");
                ui::ColorEdit3("##Pines", roadScene.pine.rgb);
                field("Asphalt");
                ui::ColorEdit3("##Asphalt", roadScene.road.rgb);
                if (ui::Button("Save road"))
                    roadStatus = highland::save(roadScene, "Highland.scene") ? "Saved Highland.scene" : "Save failed";
                check.mark("road save");
                ui::SameLine();
                if (ui::Button("Load road")) {
                    if (highland::load(roadScene, "Highland.scene")) {
                        replay.begin(car);
                        roadStatus = "Loaded Highland.scene";
                    } else
                        roadStatus = "Load failed";
                }
                hint(roadStatus);
            }
            if (section("Simulation", true)) {
                ui::TextDisabled("%zu traffic cars, %zu cells", car.traffic.size(), roadStream.cells.size());
                ui::TextDisabled("%u objects, %u draws", roadRenderer.stats.objects, roadRenderer.stats.draws);
                ui::TextDisabled("Steer %+.1f deg, %+.2f g", car.motor.steer * 57.29578f, car.motor.sideG);
                ui::TextDisabled("Accel %+.1f m/s2, %d impacts", car.motor.accel, car.impacts);
                ui::TextDisabled("%s%s", std::abs(car.pos.x) > highland::shoulder ? "Gravel" : "Asphalt",
                                 car.motor.braking ? ", braking"
                                 : car.limiting    ? ", following"
                                                   : "");
            }
            if (section("AI traffic")) {
                for (int i = 0; i < highland::fleetSize; i++) {
                    ui::PushID(i);
                    auto& a = car.traffic[i];
                    if (slider("##speed", &a.speed, 0, 60, std::format("{:02}, {:+.0f} m  %.1f m/s", i, a.z - car.pos.z).c_str(), ImGuiSliderFlags_AlwaysClamp)) {
                        roadPaused = true;
                        replay.begin(car);
                    }
                    ui::PopID();
                }
            }
        }
        ui::End();
        auto down = [](ImGuiKey key) { return int(ui::IsKeyDown(key)); };
        highland::Input u{down(ImGuiKey_W) - down(ImGuiKey_S), down(ImGuiKey_D) - down(ImGuiKey_A),
                          bool(down(ImGuiKey_Space))};
        if (ui::GetIO().WantTextInput)
            u = {};
        if (!roadPaused)
            roadClock.advance(timer.delta(), [&] {
                if (roadPaused)
                    return;
                bool playing = replay.playing;
                replay.run(car, u);
                if (playing && !replay.playing)
                    roadPaused = true;
            });
        roadStream.update(car.pos.z);
        // Studio uses the same view IDs for shadow maps and post-process targets.
        // Highland submits every layer directly to the swap chain.
        for (uint16_t i = 0; i < uint16_t(engine::Layer::Count); ++i)
            bgfx::setViewFrameBuffer(i, BGFX_INVALID_HANDLE);
        highland::compose(roadRenderer, roadScene, roadStream);
        roadRenderer.submit(uint16_t(width), uint16_t(height), car.pos.x, car.pos.z);
    }
    void toolMenu() {
        if (flatButton("Tools"))
            ui::OpenPopup("Tools menu");
        check.mark("tools");
        if (Menu menu("Tools menu"); menu) {
            if (ui::MenuItem("Physics debugger", nullptr, physicsOpen))
                physicsOpen = !physicsOpen;
            check.mark("physics debugger");
            if (ui::MenuItem("Asset inspector", nullptr, assetsOpen))
                assetsOpen = !assetsOpen;
            ui::Separator();
            if (ui::MenuItem("Cutscene editor", nullptr, cutOpen))
                cutOpen = !cutOpen;
            check.mark("cutscene editor");
            if (ui::MenuItem("Story", nullptr, storyOpen))
                storyOpen = !storyOpen;
            check.mark("story");
            if (ui::MenuItem("State graph", nullptr, statesOpen))
                statesOpen = !statesOpen;
            check.mark("state graph");
            if (ui::MenuItem("Surface", nullptr, surfaceOpen))
                surfaceOpen = !surfaceOpen;
            check.mark("surface");
            if (ui::MenuItem("Effect", nullptr, effectOpen))
                effectOpen = !effectOpen;
            check.mark("effect");
            if (ui::MenuItem("Mixer", nullptr, mixerOpen))
                mixerOpen = !mixerOpen;
            check.mark("mixer");
            if (ui::MenuItem("Look back", nullptr, lookOpen))
                lookOpen = !lookOpen;
            if (ui::MenuItem("Brain", nullptr, brainOpen))
                brainOpen = !brainOpen;
            check.mark("brain");
            if (ui::MenuItem("Animator", nullptr, animOpen))
                animOpen = !animOpen;
            check.mark("animator");
            if (ui::MenuItem("Clip maker", nullptr, posesOpen))
                posesOpen = !posesOpen;
            check.mark("clip maker");
            if (ui::MenuItem("Pixel art", nullptr, artOpen))
                artOpen = !artOpen;
            check.mark("pixel art");
            if (ui::MenuItem("Sound maker", nullptr, soundsOpen))
                soundsOpen = !soundsOpen;
            check.mark("sound maker");
            if (ui::MenuItem("Texture maker", nullptr, texturesOpen))
                texturesOpen = !texturesOpen;
            check.mark("texture maker");
            if (ui::MenuItem("Channel packer", nullptr, packerOpen))
                packerOpen = !packerOpen;
            check.mark("channel packer");
            if (ui::MenuItem("Scripts", nullptr, scriptsOpen))
                scriptsOpen = !scriptsOpen;
            check.mark("scripts");
            if (ui::MenuItem("Script collector", nullptr, collectorOpen))
                collectorOpen = !collectorOpen;
            check.mark("script collector");
            if (ui::MenuItem("Packages", nullptr, packagesOpen))
                packagesOpen = !packagesOpen;
            check.mark("packages");
            if (ui::MenuItem("Terrain", nullptr, terrainOpen))
                terrainOpen = !terrainOpen;
            check.mark("terrain");
            if (ui::MenuItem("Place objects", nullptr, placeOpen))
                placeOpen = !placeOpen;
            check.mark("place objects");
            if (ui::MenuItem("Tiles", nullptr, tilesOpen))
                tilesOpen = !tilesOpen;
            check.mark("tiles");
            ui::Separator();
            ownToolMenu();
            if(ui::MenuItem("Campaign and sound",nullptr,campaignOpen,project.has_value()&&!sim))campaignOpen=!campaignOpen;
            check.mark("campaign");
            if(ui::MenuItem("Match Designer",nullptr,matchOpen,project.has_value()&&!sim))matchOpen=!matchOpen;
            check.mark("match tools");
            if (ui::MenuItem("Highland driving", nullptr, false, !sim && !dragging))
                enterRoad();
            check.mark("drive");
            ui::Separator();
            if (ui::MenuItem("Project grid", nullptr, thumbnails))
                thumbnails = !thumbnails;
            if (ui::MenuItem("World axes", nullptr, worldAxes))
                worldAxes = !worldAxes;
            if (ui::MenuItem("Reset layout")) {
                immersive = false;
                resetLayout = true;
            }
        }
    }
