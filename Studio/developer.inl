    // Developer tools: command line, performance, scene report, render views, overlays and walk mode.
    bool commandOpen = false, performanceOpen = false, reportOpen = false;
    int renderView = 0;
    float detailError = 1; // Pixels. See Lighting::detail.
    float textureDistance = 0;
    int textureQuality = normalTextures; // Of textureQualities.
    int textureMemory = 0;               // MB. 0: half of the graphics card.
    GraphicsSettings graphics;
    int plantLimit = int(Terrain::mostPlants);
    GrassSettings grass;
    double windSeconds = 0;
    float timeScale = 1;
    bool showGrid = false, showColliders = false, showJoints = false, showBounds = false, showOutline = true, showLights = false, showNames = false, showAir = false;
    static constexpr const char* viewNames[] = {"Shaded",    "Base color", "Normals", "Roughness", "Metallic",
                                                "Occlusion", "Clay",       "Shadow cascades", "Depth", "Wireframe"};
    static_assert(std::size(viewNames) == size_t(Lighting::View::Count));

    // For actions started inside a window: an error becomes a message and the window still closes properly.
    void attempt(const std::function<void()>& action) {
        try {
            if (action)
                action();
        } catch (const std::exception& e) {
            message = e.what();
            error("studio", "{}", e.what());
        }
    }
    // First use: open a panel as a tab beside another panel. The layout file remembers later moves.
    static void openBeside(const char* panel) {
        if (auto* w = ui::FindWindowByName(panel); w && w->DockId)
            ui::SetNextWindowDockID(w->DockId, ImGuiCond_FirstUseEver);
    }
    // --- Drawing over the 3D view. Lines are drawn on top of the scene, not hidden by it.
    struct Lens { // Camera basis for projecting world points into the viewport.
        Vec3 eye, right, up, forward;
        float k;
        bool flat; // Without perspective.
    } lens{};
    void aim(const Camera& c) {
        lens.eye = c.eye;
        lens.forward = unit(c.target - c.eye);
        lens.right = unit(cross(c.up, lens.forward), {1, 0, 0});
        lens.up = cross(lens.forward, lens.right);
        lens.flat = c.ortho > 0;
        lens.k = lens.flat ? vh / c.ortho : vh * .5f / std::tan(c.fov * .5f * pi / 180);
    }
    static ImDrawList* canvas() { return ui::GetBackgroundDrawList(); }
    void line(Vec3 a, Vec3 b, ImU32 color, float width = 1.5f) {
        constexpr float close = .05f;
        a = a - lens.eye, b = b - lens.eye;
        float da = dot(a, lens.forward), db = dot(b, lens.forward);
        if (da < close && db < close)
            return;
        if (da < close)
            a = mix(a, b, (close - da) / (db - da));
        else if (db < close)
            b = mix(b, a, (close - db) / (da - db));
        canvas()->AddLine(screenPoint(a), screenPoint(b), color, width * scaleFactor());
    }
    ImVec2 screenPoint(Vec3 fromEye) const {
        float d = lens.flat ? 1 : std::max(dot(fromEye, lens.forward), .04f);
        return {vx + vw / 2 + dot(fromEye, lens.right) / d * lens.k, vy + vh / 2 - dot(fromEye, lens.up) / d * lens.k};
    }
    void note(Vec3 at, const std::string& text, ImU32 color) {
        at = at - lens.eye;
        if (dot(at, lens.forward) < .1f)
            return;
        auto p = screenPoint(at);
        canvas()->AddText({p.x + 7, p.y + 1}, IM_COL32(0, 0, 0, 190), text.c_str());
        canvas()->AddText({p.x + 6, p.y}, color, text.c_str());
    }
    void circle(Vec3 centre, Vec3 a, Vec3 b, ImU32 color) { // a and b: perpendicular radii.
        constexpr int n = 32;
        for (int i = 0; i < n; i++) {
            float s = 2 * pi * i / n, t = 2 * pi * (i + 1) / n;
            line(centre + a * std::cos(s) + b * std::sin(s), centre + a * std::cos(t) + b * std::sin(t), color);
        }
    }
    static Vec3 along(const Matrix& m, Vec3 v, float w = 1) {
        return {v.x * m.m[0] + v.y * m.m[4] + v.z * m.m[8] + w * m.m[12],
                v.x * m.m[1] + v.y * m.m[5] + v.z * m.m[9] + w * m.m[13],
                v.x * m.m[2] + v.y * m.m[6] + v.z * m.m[10] + w * m.m[14]};
    }
    void boxLines(const Matrix& m, Vec3 centre, Vec3 half, ImU32 color) {
        auto corner = [&](int i) {
            return along(m, centre + Vec3{i & 1 ? half.x : -half.x, i & 2 ? half.y : -half.y, i & 4 ? half.z : -half.z});
        };
        for (int i = 0; i < 8; i++)
            for (int bit : {1, 2, 4})
                if (!(i & bit))
                    line(corner(i), corner(i | bit), color);
    }
    // Outlines of the real collision shapes, in the object's scaled space. Made once for each model, shape and size.
    struct Outline {
        std::future<std::vector<Vec3>> job;
        std::vector<Vec3> points; // Empty until the job is done.
        std::string error;
        int seen = 0; // Frame.
    };
    static constexpr const char* shapeNames[] = {"auto", "box", "sphere", "capsule", "hull", "mesh", "parts"};
    std::map<std::string, Outline> outlines;
    const Outline& outline(const Object& o, bool wait = false) {
        auto& s = o.transform.scale;
        auto key = std::format("{} {} {} {} {}", int(o.collider), s.x, s.y, s.z, o.model);
        Level own; // With what is below it, for Parts.
        own.objects = {o}, own.objects[0].parent = -1;
        if (o.collider == Collider::Parts) {
            std::map<int, int> place{{int(&o - level.objects.data()), 0}};
            for (int i = place.begin()->first + 1; i < int(level.objects.size()); i++)
                if (auto it = place.find(level.objects[size_t(i)].parent); it != place.end()) {
                    auto& part = level.objects[size_t(i)];
                    place[i] = int(own.objects.size());
                    own.objects.push_back(part), own.objects.back().parent = it->second;
                    const auto m = part.transform.matrix();
                    key += part.model + (part.visible ? "+" : "-");
                    for (float v : m.m)
                        key += std::format(" {:g}", v);
                }
            key += std::format(" {}", partsMade);
        }
        if (auto& p = o.customShape)
            key += std::format(" {} {} {} {} {} {} {} {} {}", p->center.x, p->center.y, p->center.z,
                               p->rotation.x, p->rotation.y, p->rotation.z, p->size.x, p->size.y, p->size.z);
        if (auto* tiles = findComponent(o, "Tiles"))
            key += tiles->text;
        auto it = outlines.find(key);
        const bool fresh = it == outlines.end();
        if (fresh) {
            it = outlines.try_emplace(key).first;
            it->second.job = jobs.run([own] { return colliderEdges(own, 0); });
        }
        auto& out = it->second;
        out.seen = ui::GetFrameCount();
        if (!out.job.valid())
            return out;
        if (wait)
            out.job.wait();
        // Most shapes are ready at once, so the selected one does not blink while its size changes.
        if (out.job.wait_for(std::chrono::milliseconds(fresh && selected >= 0 && &o == &level.objects[selected] ? 4 : 0)) == std::future_status::ready)
            try {
                out.points = out.job.get();
            } catch (const std::exception& e) {
                out.error = e.what();
            }
        return out;
    }
    // The solid trunks of the plants of a terrain, for the Colliders overlay.
    struct Trunks {
        std::shared_ptr<const Terrain> of;
        uint64_t revision = 0;
        std::vector<Trunk> all;
    };
    std::map<int, Trunks> trunks;
    void trunkLines(int i, const Matrix& pose, ImU32 color) {
        auto& o = level.objects[i];
        auto& t = trunks[i];
        if (t.of != o.terrain || t.revision != revision) {
            t = {o.terrain, revision, {}}; // First, so that a missing model gives one message, not one each frame.
            attempt([&] { t.all = solidTrunks(o, level); });
        }
        // shortcut: only near the eye, as each has many lines; use a line mesh to see a whole forest.
        constexpr float reach = 40;
        for (auto& one : t.all) {
            const auto foot = along(pose, one.at);
            if (length(foot - lens.eye) > reach)
                continue;
            const Vec3 up{0, one.half, 0}, middle = foot + Vec3{0, one.middle, 0}, x{one.radius, 0, 0}, z{0, 0, one.radius};
            circle(middle + up, x, z, color), circle(middle - up, x, z, color);
            for (Vec3 side : {x, -x, z, -z})
                line(middle - up + side, middle + up + side, color);
        }
    }
    // What the Region components load, as boxes around each object of those levels.
    bool showRegions = false;
    struct RegionBox {
        Matrix pose; // Before the place of the Region.
        Vec3 center, half;
    };
    struct RegionBoxes {
        fs::file_time_type time{};
        std::future<std::vector<RegionBox>> job;
        std::vector<RegionBox> all;
        std::string error;
    };
    std::map<std::string, RegionBoxes> regionBoxes; // By file.
    static std::vector<RegionBox> boxesOf(const std::string& path) {
        const auto from = Level::load(path);
        const auto poses = from.matrices();
        std::map<std::string, std::pair<Vec3, Vec3>> sizes; // Center and half of a model.
        std::vector<RegionBox> out;
        for (size_t i = 0; i < poses.size(); i++) {
            auto& o = from.objects[i];
            if (o.terrain) {
                auto [lo, hi] = o.terrain->extent();
                out.push_back({poses[i], {0, (lo + hi) / 2, 0}, {o.terrain->size / 2, (hi - lo) / 2, o.terrain->size / 2}});
            } else if (!o.model.empty() && o.visible) {
                auto [it, fresh] = sizes.try_emplace(o.model);
                if (fresh) {
                    Vec3 lo{INFINITY, INFINITY, INFINITY}, hi = -lo;
                    for (auto& v : readModel(o.model))
                        lo = {std::min(lo.x, v.pos.x), std::min(lo.y, v.pos.y), std::min(lo.z, v.pos.z)}, hi = {std::max(hi.x, v.pos.x), std::max(hi.y, v.pos.y), std::max(hi.z, v.pos.z)};
                    it->second = {(lo + hi) * .5f, (hi - lo) * .5f};
                }
                if (std::isfinite(it->second.second.x))
                    out.push_back({poses[i], it->second.first, it->second.second});
            }
        }
        releaseImports();
        // shortcut: at most 500 boxes, the largest; a picture of the region if that shows too little.
        auto size = [](const RegionBox& b) { return length(along(b.pose, b.half, 0)); };
        std::sort(out.begin(), out.end(), [&](auto& a, auto& b) { return size(a) > size(b); });
        out.resize(std::min<size_t>(out.size(), 500));
        return out;
    }
    void regionLines(const std::vector<Matrix>& poses) {
        if (!showRegions || sim)
            return;
        for (size_t i = 0; i < level.objects.size(); i++)
            for (auto& c : level.objects[i].components)
                if (c.type == "Region" && !c.file.empty()) {
                    auto& r = regionBoxes[c.file];
                    std::error_code gone;
                    const auto time = fs::last_write_time(c.file, gone);
                    if (!r.job.valid() && r.time != time)
                        r.time = time, r.job = jobs.run([file = c.file] { return boxesOf(file); });
                    if (r.job.valid() && r.job.wait_for(std::chrono::seconds(0)) == std::future_status::ready) {
                        r.all.clear(), r.error.clear();
                        try {
                            r.all = r.job.get();
                        } catch (const std::exception& e) {
                            r.error = e.what();
                        }
                    }
                    constexpr auto color = IM_COL32(150, 190, 255, 170);
                    const auto at = along(poses[i], {});
                    for (auto& b : r.all) {
                        auto m = b.pose;
                        m.m[12] += at.x, m.m[13] += at.y, m.m[14] += at.z;
                        boxLines(m, b.center, b.half, color);
                    }
                    auto wide = c.values.find("distance");
                    const float reach = wide == c.values.end() ? findComponent(c.type)->fields[0].value : wide->second;
                    circle(at, {reach, 0, 0}, {0, 0, reach}, IM_COL32(150, 190, 255, 255));
                    note(at, fs::path(c.file).stem().string() + (r.error.empty() ? "" : ": " + r.error), IM_COL32(150, 190, 255, 255));
                }
    }
    static constexpr const char* jointNames[] = {"weld", "ball", "hinge", "slider", "rope", "configurable"};
    static void setBody(Object& o, Body body) {
        if (o.terrain && body == Body::Dynamic)
            throw std::runtime_error("Terrain cannot be dynamic");
        o.body = body;
        if (o.model.empty()) // Only what is in a group has a shape.
            o.collider = body == Body::None ? Collider::Auto : Collider::Parts;
        if (body != Body::Fixed)
            o.trigger = false;
        if (body == Body::Dynamic && o.collider == Collider::Mesh)
            o.collider = Collider::Hull; // Moving bodies cannot use the exact mesh.
    }
    bool holdsModel(int group) const {
        const auto all = familyOf(level, group);
        return std::ranges::any_of(all, [&](int i) { return !level.objects[size_t(i)].model.empty(); });
    }
    int partsMade = 0; // Rises when a number of parts changes, so that the outlines come again.
    void cutParts(int object, int most) {
        for (int i : familyOf(level, object))
            if (auto& model = level.objects[size_t(i)].model; !model.empty() && !level.objects[size_t(i)].terrain)
                partsOfModel(model, std::clamp(most, 1, ConvexParts::highest));
        partsMade++;
    }
    void dropJoints() { // After a change of body or trigger.
        if (int n = removeInvalidJoints(level))
            message = std::format("Removed {} joints that need a dynamic object and a solid body", n);
    }
    void setCollider(Object& o, Collider shape) {
        if (shape == Collider::Mesh && (o.body == Body::Dynamic || o.trigger))
            throw std::runtime_error("An exact mesh needs a static body that is not a trigger");
        if (o.terrain && shape != Collider::Auto)
            throw std::runtime_error("Terrain collides with its own surface");
        if (o.model.empty() && shape != Collider::Parts)
            throw std::runtime_error("A group collides with the parts that are in it");
        o.customShape.reset();
        o.collider = shape;
    }
    bool shown(int i) const {
        for (; i >= 0; i = level.objects[i].parent)
            if (!level.objects[i].visible)
                return false;
        return true;
    }
    // Joints of the selection, or all with the overlay on. During simulation the ends come from the physics.
    void jointLines(const std::vector<Matrix>& poses) {
        std::vector<Physics::JointEnds> all;
        if (sim)
            all = sim->joints();
        else
            for (size_t i = 0; i < level.objects.size(); i++)
                for (size_t k = 0; k < level.objects[i].joints.size(); k++) {
                    auto& j = level.objects[i].joints[k];
                    auto at = along(poses[i], j.anchor);
                    all.push_back({i, k, at, j.type == BodyJoint::Type::Rope ? at + j.rope : at});
                }
        const auto color = IM_COL32(255, 240, 90, 255), faint = IM_COL32(255, 240, 90, 120);
        for (auto& e : all) {
            if (e.object >= level.objects.size() || e.joint >= level.objects[e.object].joints.size() ||
                !(showJoints || selection.contains(int(e.object))))
                continue;
            auto& o = level.objects[e.object];
            auto& j = o.joints[e.joint];
            auto& pose = poses[e.object];
            auto& s = o.transform.scale;
            for (Vec3 way : {Vec3{.08f, 0, 0}, {0, .08f, 0}, {0, 0, .08f}})
                line(e.on - way, e.on + way, color, 2.5f);
            line(e.on, along(pose, {}), faint); // To the object that owns the joint.
            if (j.to >= 0)
                line(e.other, along(poses[j.to], {}), faint);
            if (j.type == BodyJoint::Type::Rope)
                line(e.on, e.other, color, 2.5f);
            for (int k = 0; k < 3 && j.type == BodyJoint::Type::Configurable; k++) { // Where it can go. The turns have no lines.
                auto way = unit(along(pose, {k == 0 ? 1.f : 0.f, k == 1 ? 1.f : 0.f, k == 2 ? 1.f : 0.f}, 0));
                if (auto& a = j.axes[k]; a.mode != JointAxis::Mode::Locked)
                    line(e.on + way * (a.mode == JointAxis::Mode::Limited && !sim ? a.low : -.5f), e.on + way * (a.mode == JointAxis::Mode::Limited && !sim ? a.high : .5f), color, 2.5f);
            }
            if (j.type != BodyJoint::Type::Hinge && j.type != BodyJoint::Type::Slider)
                continue;
            auto axis = unit(along(pose, {j.axis.x / s.x, j.axis.y / s.y, j.axis.z / s.z}, 0));
            bool range = j.limited && !sim; // Limits count from the start pose.
            if (j.type == BodyJoint::Type::Slider) {
                line(e.on + axis * (range ? j.low : -.75f), e.on + axis * (range ? j.high : .75f), color, 2.5f);
                continue;
            }
            line(e.on - axis * .5f, e.on + axis * .5f, color, 2.5f);
            if (!range)
                continue;
            auto arm = along(pose, {}) - e.on;
            arm = arm - axis * dot(arm, axis);
            if (length(arm) < .05f)
                arm = unit(cross(axis, std::abs(axis.y) > .9f ? Vec3{1, 0, 0} : Vec3{0, 1, 0})) * .5f;
            auto turned = [&](float angle) { return e.on + arm * std::cos(angle) + cross(axis, arm) * std::sin(angle); };
            line(e.on, turned(j.low), color), line(e.on, turned(j.high), color);
            for (int k = 0; k < 24; k++)
                line(turned(j.low + (j.high - j.low) * k / 24), turned(j.low + (j.high - j.low) * (k + 1) / 24), color);
        }
    }
    // The size of an object's mesh, also of a terrain. No value while it loads.
    std::optional<Lighting::MeshInfo> meshOf(const Object& o) const {
        if (!o.terrain && !o.components.empty() && findComponent(o, "HandShape") && !findComponent(o, "HandShape")->text.empty())
            try {
                Vec3 lo{1e9f, 1e9f, 1e9f}, hi = lo * -1.f;
                const auto shape = HandShape::of(o);
                for (auto& p : shape->points)
                    lo = {std::min(lo.x, p.x), std::min(lo.y, p.y), std::min(lo.z, p.z)}, hi = {std::max(hi.x, p.x), std::max(hi.y, p.y), std::max(hi.z, p.z)};
                return Lighting::MeshInfo{(lo + hi) * .5f, (hi - lo) * .5f, shape->faces.size()};
            } catch (const std::exception&) { // The log says it.
            }
        if (!o.terrain)
            return gpu->mesh(o.model);
        auto& t = *o.terrain;
        auto [lo, hi] = t.extent();
        return Lighting::MeshInfo{{0, (lo + hi) / 2, 0}, {t.size / 2, (hi - lo) / 2, t.size / 2}, size_t(t.cells) * t.cells * 2};
    }
    void overlays(const std::vector<Matrix>& poses, const Camera& view) {
        aim(view);
        canvas()->PushClipRect({vx, vy}, {vx + vw, vy + vh});
        if (level.plane != Plane::None)
            flatOverlay(poses);
        else if (view.ortho > 0) {
            if (flatGrid && !sim)
                planeGrid();
        } else if (showGrid) {
            float x = std::round(view.target.x), z = std::round(view.target.z);
            constexpr float reach = 20;
            for (float i = -reach; i <= reach; i++) {
                auto tint = [](float at) { return IM_COL32(180, 205, 225, std::fmod(at, 5.f) == 0 ? 90 : 38); };
                line({x + i, 0, z - reach}, {x + i, 0, z + reach}, x + i == 0 ? IM_COL32(90, 140, 255, 220) : tint(x + i), 1);
                line({x - reach, 0, z + i}, {x + reach, 0, z + i}, z + i == 0 ? IM_COL32(255, 95, 95, 220) : tint(z + i), 1);
            }
        }
        if (outlines.size() > 256) // Dragging a size makes a new outline each frame.
            std::erase_if(outlines, [](auto& e) { return e.second.seen + 1 < ui::GetFrameCount(); });
        for (int i = 0; i < int(level.objects.size()); i++) {
            auto& o = level.objects[i];
            auto info = (showBounds || showColliders) ? meshOf(o) : std::nullopt;
            if (showBounds && info && shown(i))
                boxLines(poses[i], info->center, info->extent,
                         selection.contains(i) ? IM_COL32(255, 214, 92, 255) : IM_COL32(190, 200, 215, 110));
            if (showColliders && o.body != Body::None && o.terrain) // The ground collides where it is drawn.
                trunkLines(i, poses[i], IM_COL32(90, 235, 205, 255));
            if (showColliders && o.body != Body::None && !o.terrain) {
                auto color = o.trigger ? IM_COL32(240, 110, 240, 255) : o.body == Body::Dynamic ? IM_COL32(255, 165, 70, 255) : IM_COL32(90, 235, 205, 255);
                constexpr auto activeColor = IM_COL32(255, 215, 72, 255);
                int slot = 0;
                for (auto& p : o.colliders) {
                    ++slot;
                    bool highlight = i == shapeOwner && slot == shapeSlot;
                    shapeLines(poses[i], o.transform.scale, p, highlight ? activeColor : p.trigger ? IM_COL32(240, 110, 240, 255) : color);
                }
                if (i == shapeOwner && shapeSlot == 0)
                    color = activeColor;
                if (o.customShape)
                    shapeLines(poses[i], o.transform.scale, *o.customShape, color);
                else if (o.model == "@sphere" && o.collider == Collider::Auto) {
                    Vec3 c = along(poses[i], {}), a = along(poses[i], {.5f, 0, 0}, 0), b = along(poses[i], {0, .5f, 0}, 0),
                         d = along(poses[i], {0, 0, .5f}, 0);
                    circle(c, a, b, color), circle(c, b, d, color), circle(c, a, d, color);
                } else if (o.collider == Collider::Auto) {
                    if (info)
                        boxLines(poses[i], info->center, info->extent, color);
                } else {
                    auto& s = o.transform.scale;
                    auto& points = outline(o).points;
                    // shortcut: draws every nth edge of very detailed shapes, use a line mesh if that looks too thin.
                    size_t step = 1 + points.size() / 2 / 6000;
                    auto at = [&](Vec3 p) { return along(poses[i], {p.x / s.x, p.y / s.y, p.z / s.z}); };
                    for (size_t k = 0; k + 1 < points.size(); k += 2 * step)
                        line(at(points[k]), at(points[k + 1]), color);
                }
            }
            if (check.enabled)
                check.where["scene:" + o.name] = screenPoint(along(poses[i], {}) - lens.eye);
            if (showNames && shown(i))
                note(along(poses[i], {}), o.name, selection.contains(i) ? IM_COL32(255, 214, 92, 255) : IM_COL32(228, 234, 242, 255));
        }
        jointLines(poses);
        walkLines(poses);
        mindLines(poses);
        regionLines(poses);
        exploredMarks();
        if (!sim && selected >= 0 && size_t(selected) < level.objects.size())
            if (auto* c = findComponent(level.objects[size_t(selected)], "Scatter"))
                boxLines(poses[size_t(selected)], {}, Vec3{valueOf(*c, "wide", 20), valueOf(*c, "high", 20), valueOf(*c, "deep", 20)} * .5f, valueOf(*c, "kind", 0) > 0 ? IM_COL32(255, 120, 110, 200) : IM_COL32(120, 230, 140, 200));
        if (showLights) {
            auto toSun = unit(level.sun);
            line(view.target, view.target + toSun * 3, IM_COL32(255, 225, 120, 255), 2.5f);
            note(view.target + toSun * 3, "Sun", IM_COL32(255, 225, 120, 255));
            auto lights = level.lights;
            const auto own = lights.size();
            for (auto& l : parts ? parts->lamps(poses) : lamps(level, poses))
                lights.push_back(l);
            for (size_t i = 0; i < lights.size(); i++) {
                auto& l = lights[i];
                auto color = IM_COL32(int(l.color.r * 255), int(l.color.g * 255), int(l.color.b * 255), 255);
                auto way = unit(l.direction, {0, -1, 0});
                Vec3 side = unit(cross(std::abs(way.y) > .9f ? Vec3{1, 0, 0} : Vec3{0, 1, 0}, way)), over = cross(way, side);
                float reach = l.range > 0 ? l.range : 2;
                if (l.type == Light::Type::Point) {
                    circle(l.position, {reach, 0, 0}, {0, reach, 0}, color);
                    circle(l.position, {reach, 0, 0}, {0, 0, reach}, color);
                    circle(l.position, {0, reach, 0}, {0, 0, reach}, color);
                } else if (l.type == Light::Type::Spot) {
                    float r = std::min(std::tan(l.outer), 20.f) * reach;
                    circle(l.position + way * reach, side * r, over * r, color);
                    for (Vec3 e : {side, -side, over, -over})
                        line(l.position, l.position + way * reach + e * r, color);
                } else if (l.type == Light::Type::Area) {
                    const Vec3 corners[]{l.wide + l.high, l.wide - l.high, -l.wide - l.high, l.high - l.wide};
                    for (int k = 0; k < 4; k++)
                        line(l.position + corners[k], l.position + corners[(k + 1) % 4], color);
                    line(l.position, l.position + way, color);
                } else
                    line(l.position, l.position + way * 2, color, 2.5f);
                note(l.position, i < own ? std::format("Light {}", i + 1) : "Lamp", color);
            }
        }
        cutOverlay();
        animPath3d();
        storyMap(poses);
        if (renderView) // A reminder that this is not the real picture.
            canvas()->AddText({vx + 10, vy + 8}, IM_COL32(255, 203, 118, 255), std::format("View: {}", viewNames[renderView]).c_str());
        canvas()->PopClipRect();
    }

    // --- Playing: the scene's components run on its physics. A time trial has rules of its own and no components.
    std::optional<Recorder> recorder; // Of the level that plays. Before parts, which tell it things.
    std::optional<Components> parts; // Declared after sim, so it is destroyed first.
    std::optional<Sounds> sounds;    // While the scene plays.
    std::optional<Animations> animations{std::in_place};
    std::optional<Sounds> heard;     // Listen in the Inspector.
    // Play goes to other levels through exits. Stop brings back the open scene, as it was.
    struct Home {
        Level level;
        std::vector<Level> undo, redo;
        std::set<int> selection;
        int selected;
        uint64_t revision;
    };
    std::optional<Home> playHome;
    std::vector<Progress> playLeft; // Levels that stay as the player left them, until Stop.
    std::string playFile;           // The level that plays, after an exit.
    size_t playOwn = 0;             // Its objects at the start.
    void backHome() {
        if (!playHome)
            return;
        level = std::move(playHome->level), undo = std::move(playHome->undo), redo = std::move(playHome->redo);
        selection = std::move(playHome->selection), selected = playHome->selected, revision = playHome->revision;
        playHome.reset(), playLeft.clear();
        frameStart = level;
        gpu->request(level, jobs);
    }
    void rememberHome() {
        if (!playHome)
            playHome = Home{level, undo, redo, selection, selected, revision};
    }
    std::optional<Regions> regions; // While a scene with regions plays. Destroyed before the parts, by hand.
    void followRegions(bool wait = false) { // The player, or the camera when nobody walks.
        if (!regions && parts && parts->wishing())
            rememberHome(), regions.emplace(level, *sim, *parts, *sounds, jobs);
        if (regions && regions->update(walker ? walker->feet() : camera.ortho > 0 ? camera.target : camera.eye, wait))
            gpu->request(level, jobs), frameStart = level;
    }
    Air playAir;
    void followAir() { // The sun, the sky and the lamps of this moment. Stop brings back the scene's own.
        if (!parts)
            return;
        Level now = {.sun = level.sun};
        auto air = parts->light(now);
        playAir = air.value_or(Air{});
        if (!air)
            return;
        rememberHome();
        for (auto* l : {&level, &frameStart})
            parts->light(*l);
    }
    void followExit() { // Between steps, when an exit asked for another level.
        if (!parts)
            return;
        auto path = [](const fs::path& p) { return fs::weakly_canonical(fs::absolute(p)); };
        const auto wish = parts->asked();
        if (wish == Components::Ask::Quit) // Ends a recording too.
            return togglePlay();
        if (!parts->leaving() && wish == Components::Ask::None)
            return;
        const bool anew = wish != Components::Ask::None;
        keepPlay();
        auto exit = anew ? Components::Exit{wish == Components::Ask::New || playFile.empty() ? path(file).string() : playFile, playStart, false} : *parts->leaving();
        auto kept = wish == Components::Ask::Again ? playKept : wish == Components::Ask::New ? std::map<std::string, float>{} : parts->kept();
        if (anew && !walker) { // Nobody walks, so there may be no place to begin at.
            togglePlay(), togglePlay();
            return;
        }
        if (exit.game) // From the title screen. AQUA has no saved games, so it begins.
            kept.clear(), playLeft.clear();
        if (wish == Components::Ask::New)
            playLeft.clear(), exit.start = 0;
        auto next = path(exit.level) == path(file) ? (playHome ? playHome->level : level) : Level::load(exit.level);
        auto name = fs::path(exit.level).filename().string();
        auto start = playerStart(next, exit.start);
        if (!start && anew)
            start = PlayerStart{walkStart, walkYaw};
        if (!start)
            throw std::runtime_error(name + " needs an object named Player start" + (exit.start > 1 ? " " + std::to_string(exit.start) : ""));
        const auto here = playFile.empty() ? path(file).string() : playFile, there = path(exit.level).string();
        std::erase_if(playLeft, [&](auto& l) { return l.level == here; });
        if (exit.stay)
            playLeft.push_back(progressOf(here, playOwn, *sim, *parts, regions ? &*regions : nullptr));
        std::optional<Progress> back;
        if (auto it = std::ranges::find(playLeft, there, &Progress::level); it != playLeft.end())
            back = fit(next, std::move(*it)), playLeft.erase(it), addCopies(next, *back);
        walker.reset();
        regions.reset();
        sounds.reset();
        parts.reset();
        rememberHome();
        if (Course::in(next))
            playSource = next, courseKept.reset(), stageIndex = -1, bestScene = there, bestTime = records[there];
        level = std::move(next);
        frameStart = level;
        select(0);
        gpu->request(level, jobs);
        startSim(std::move(kept), start->position, back ? &*back : nullptr);
        playFile = there, playStart = exit.start;
        walkStart = sim->standing(start->position);
        walkVelocity = {}, walkYaw = start->yaw, walkPitch = 0;
        flatWalker.reset();
        if (level.plane != Plane::None)
            flatWalker.emplace(level), flatWalker->enter(walker, *sim, walkStart);
        else
            walker.emplace(*sim, walkStart);
        message = (anew ? "Began again in " : "Entered ") + name;
        info("studio", "{}", message);
    }
    // at: where the player begins, else at the camera.
    std::map<std::string, float> playKept; // When this level began.
    int playStart = 0;                     // Where: for playerStart.
    void startSim(std::map<std::string, float> kept = {}, std::optional<Vec3> at = {}, const Progress* from = nullptr) {
        playFile.clear(), playOwn = level.objects.size(), playKept = kept, playStart = 0;
        windSeconds = 0;
        playAir = {};
        heard.reset();
        animations.emplace(); // Reads the files again.
        course = nullptr;
        sim.emplace(level);
        if (from)
            placeBodies(*sim, level, *from);
        parts.emplace(*sim, std::move(kept), from ? &from->own.memory : nullptr);
        course = parts->course();
        recorder.emplace(), recorder->add(*parts, camera);
        try {
            parts->watch(stops, stopFaults);
        } catch (const std::exception& e) {
            warn("studio", "No stops: {}", e.what());
        }
        sounds.emplace(level, !automated);
        if (hasRegions(level) || parts->wishing() || (from && !from->copies.empty())) {
            rememberHome();
            regions.emplace(level, *sim, *parts, *sounds, jobs);
            if (from)
                regions->restoreCopies(from->copies), regions->restore(from->regions);
            regions->update(at ? *at : camera.ortho > 0 ? camera.target : camera.eye, true);
            gpu->request(level, jobs), frameStart = level;
        }
        clock = {};
        size_t all = 0;
        for (auto& o : level.objects)
            all += o.components.size();
        if (all)
            info("studio", "{} of {} components run", parts->running(), all);
        if (parts->running() < all)
            message = std::format("{} components cannot run. See the console.", all - parts->running());
    }
    void playStep() {
        lookStep.reset();
        windSeconds += clock.step;
        if (walker)
            walkStep(float(clock.step));
        else if (parts)
            parts->step(float(clock.step), nullptr);
        else
            sim->step(float(clock.step));
        if (recorder && parts)
            recorder->add(*parts, walker ? walkCamera() : camera);
        playStopped();
    }

    // --- Walk mode: first person, inside the running simulation.
    std::optional<FlatPlayer> flatWalker; // In a 2D level.
    std::optional<Character> walker; // Declared after sim, so it is destroyed first.
    Vec3 walkVelocity{}, walkStart{};
    float walkYaw = 0, walkPitch = 0;
    bool walkJump = false;
    void stopWalking() {
        if (walker)
            message = "Stopped walking";
        walker.reset();
    }
    Vec3 surfaceBelow(const Level& scene, const std::vector<Matrix>& poses, Vec3 at) {
        if (scene.plane != Plane::None)
            return {at.x, at.y, 0};
        Vec3 from = at + Vec3{0, 2, 0};
        float fall = 0;
        return gpu->pick(scene, poses, from, {0, -1, 0}, &fall) ? from - Vec3{0, fall, 0} : at;
    }
    void walk() {
        if (course || walker)
            return;
        if (level.plane == Plane::None && !hasRegions(level) && std::none_of(level.objects.begin(), level.objects.end(), [](auto& o) { return o.body == Body::Fixed && !o.trigger; }))
            throw std::runtime_error("Nothing to stand on. Set the floor's body to Static first.");
        Vec3 from = surfaceBelow(level, sim ? sim->matrices() : level.matrices(), camera.target); // Where the view points.
        std::optional<float> yaw; // Begins where the game does.
        if (level.plane != Plane::None || needsPlayer())
            if (auto marks = level; auto start = playerStart(marks))
                from = start->position, yaw = start->yaw;
        if (!sim)
            startSim({}, camera.target);
        paused = false;
        walkStart = hasRegions(level) ? sim->standing(camera.target) : level.plane == Plane::None ? from + Vec3{0, .1f, 0} : from;
        walkVelocity = {};
        auto look = camera.target - camera.eye;
        walkYaw = yaw.value_or(yawOf(look)), walkPitch = 0;
        flatWalker.reset();
        if (level.plane != Plane::None) {
            flatWalker.emplace(level), flatWalker->enter(walker, *sim, walkStart);
            message = level.plane == Plane::Side ? "Playing. A and D move, Shift runs, Space jumps, Esc stops." : "Playing. W A S D move, Shift runs, Esc stops.";
            return;
        }
        walker.emplace(*sim, walkStart);
        message = "Walking. W A S D move, right drag looks, Shift runs, Space jumps, E uses, Esc stops.";
    }
    PartnerInput pads; // Of the other players.
    bool walkSkip = false;
    bool clickTaken = false; // The click that closes a menu is not for the world.
    void walkPointer(const Camera& eye) { // Each frame: the mouse in the world, for scripts that show it, as in the exported game.
        const auto& io = ui::GetIO();
        clickTaken = ui::IsMouseDown(0) && (clickTaken || paused || screens.menu());
        parts->point({});
        if (!parts->cursorShows() || paused || playWatch || screens.menu() || parts->film() || io.WantCaptureMouse)
            return;
        auto at = pointAt(eye, 2 * (io.MousePos.x - vx) / vw - 1, 1 - 2 * (io.MousePos.y - vy) / vh, partAspect(&*parts, vw / vh));
        at.held = ui::IsMouseDown(0) && !clickTaken;
        parts->point(at);
    }
    void walkStep(float dt) { // One physics step.
        auto down = [](ImGuiKey key) { return ui::IsKeyDown(key); };
        const bool typing = ui::GetIO().WantTextInput, still = typing || parts->film() || screens.menu(), mouse = !ui::GetIO().WantCaptureMouse;
        PlayMoment m{.yaw = walkYaw, .pitch = walkPitch};
        if (!still)
            m.ahead = float(down(ImGuiKey_W) || (course && down(ImGuiKey_UpArrow))) - float(down(ImGuiKey_S) || (course && down(ImGuiKey_DownArrow))),
            m.side = float(down(ImGuiKey_D) || (course && down(ImGuiKey_RightArrow))) - float(down(ImGuiKey_A) || (course && down(ImGuiKey_LeftArrow)));
        const bool acts[]{down(ImGuiKey_E), mouse && ui::IsMouseDown(0), down(ImGuiKey_Space), down(ImGuiKey_Q), down(ImGuiKey_R), mouse && ui::IsMouseDown(1), down(ImGuiKey_C) && !ui::GetIO().KeyCtrl};
        for (size_t i = 0; i < std::size(acts); i++)
            m.keys |= uint16_t(!still && acts[i]) << i;
        m.keys |= (ui::GetIO().KeyShift ? PlayMoment::Run : 0) | (down(ImGuiKey_Space) ? PlayMoment::Hold : 0) | (std::exchange(walkJump, false) ? PlayMoment::Jump : 0) | (std::exchange(walkSkip, false) ? PlayMoment::Skip : 0);
        if (!still)
            m = led(m, *parts);
        if (const auto others = partnersOf(level))
            parts->partners(still || automated ? Partners{} : pads.poll(others, level.plane != Plane::None));
        std::optional<Pointer> click; // Of the recording.
        if (playWatch) {
            if (watchAt >= playWatch->moments.size()) {
                playWatch.reset(), paused = true;
                message = std::format("The end of the recorded play. The player is {:.2f} m from the recorded way. Esc stops.", watchOff);
                info("studio", "{}", message);
                return;
            }
            const auto turn = playWatch->turn(watchAt++);
            m = turn.who[0], playTouches = turn.touches, click = turn.click, walkYaw = m.yaw, walkPitch = m.pitch;
        }
        const PlayPerson who{*sim, *parts, *walker, flatWalker ? &*flatWalker : nullptr, walkVelocity, walkStart};
        const auto [side, up] = playRecord || playWatch ? playTurn(who, {.who = {m}, .touches = playTouches, .click = click}, dt) : playMoment(who, m, dt);
        walkYaw += side, walkPitch = std::clamp(walkPitch + up, -1.45f, 1.45f);
        if (playWatch) {
            playTouches.clear(), followRegions(true);
            if (watchAt % PlayRecord::rate == 0)
                watchOff = std::max(watchOff, length(walker->feet() - playWatch->places[watchAt / PlayRecord::rate - 1]));
        }
        if (playRecord) {
            if (!playTouches.empty())
                playRecord->touches[playRecord->moments.size()] = std::exchange(playTouches, {});
            const auto& p = parts->pointer();
            if (p && p->held && !std::exchange(playHeld, true))
                playRecord->clicks[playRecord->moments.size()] = *p;
            playHeld = p && p->held;
            playRecord->add(m, walker->feet());
            followRegions(true);
            if (playRecord->moments.size() >= PlayRecord::most)
                keepPlay();
        }
    }
    Camera walkCamera() {
        auto& io = ui::GetIO();
        if (!io.WantCaptureMouse && !screens.menu() && ui::IsMouseDragging(1, 0)) {
            const float speed = .005f * playSetting("setting.mouse", 1);
            walkYaw += io.MouseDelta.x * speed;
            walkPitch = std::clamp(walkPitch - io.MouseDelta.y * speed, -1.45f, 1.45f);
        }
        if (!io.WantTextInput && !screens.menu() && ui::IsKeyPressed(ImGuiKey_Space, false))
            (parts->film() ? walkSkip : walkJump) = true;
        auto c = *parts->view(&*walker, walkYaw, walkPitch, playSetting("setting.view", 70), partAspect(&*parts, vw / vh));
        if (!flatWalker)
            c.farPlane = camera.farPlane;
        return c;
    }

    // --- Arranging objects.
    Level clipboard;
    void copyObjects() {
        if (sim || level.objects.empty())
            return;
        std::vector<int> others;
        for (int i = 0; i < int(level.objects.size()); i++)
            if (!selection.contains(i))
                others.push_back(i);
        clipboard = level;
        removeObjects(clipboard, others);
        message = std::format("Copied {} objects", clipboard.objects.size());
    }
    void pasteObjects() { // Also into another tab.
        if (sim || clipboard.objects.empty())
            return;
        Level next = level;
        int first = appendObjects(next, clipboard.objects);
        replace(std::move(next), first);
        for (int i = first; i < int(level.objects.size()); i++)
            selection.insert(i);
        message = std::format("Pasted {} objects", clipboard.objects.size());
    }
    // Along x, y or z of the world: to the place of the primary object, or with equal steps between the first and the last.
    void align(int axis, bool spread) {
        if (sim || level.objects.empty())
            return;
        auto ids = topmost(level, chosen());
        if (ids.size() < (spread ? 3u : 2u))
            return void(message = spread ? "Select three objects or more" : "Select two objects or more");
        const auto poses = level.matrices();
        auto at = [&](int i) { return poses[i].m[12 + axis]; };
        std::sort(ids.begin(), ids.end(), [&](int a, int b) { return at(a) < at(b); });
        Level next = level;
        for (size_t k = 0; k < ids.size(); k++) {
            const float goal = spread ? mix(at(ids.front()), at(ids.back()), float(k) / (ids.size() - 1)) : at(selected);
            Vec3 move{};
            (&move.x)[axis] = goal - at(ids[k]);
            transformObjects(next, {ids[k]}, Transform{move}.matrix());
        }
        history(level);
        level = std::move(next);
        message = std::format("{} {} objects", spread ? "Spread" : "Aligned", ids.size());
    }
    // The corners of a box around these objects, along the axes of the world. low is above high when none of them has a mesh.
    std::pair<Vec3, Vec3> boxAround(const std::vector<int>& objects, const std::vector<Matrix>& poses) {
        Vec3 lo{INFINITY, INFINITY, INFINITY}, hi = lo * -1;
        for (int i : objects)
            if (auto info = meshOf(level.objects[i]))
                for (int c = 0; c < 8; c++) {
                    auto& e = info->extent;
                    auto p = along(poses[i], info->center + Vec3{c & 1 ? e.x : -e.x, c & 2 ? e.y : -e.y, c & 4 ? e.z : -e.z});
                    lo = {std::min(lo.x, p.x), std::min(lo.y, p.y), std::min(lo.z, p.z)};
                    hi = {std::max(hi.x, p.x), std::max(hi.y, p.y), std::max(hi.z, p.z)};
                }
        return {lo, hi};
    }
    // way: 'l' and 'h' move the selected objects until their low or high sides are where the side of the outermost one is, and 'g'
    // leaves gaps of one size between them, however large each of them is.
    // From Torque 3D, WorldEditor::alignByBounds (gui/worldEditor/worldEditor.cpp), MIT, (c) 2012-2016 GarageGames, LLC.
    // The gaps are from Torque 2D, GuiEditCtrl::justifySelection (gui/editor/guiEditCtrl.cc), MIT, (c) 2012 GarageGames, LLC.
    // See Docs/Borrowed-code.md.
    void alignSides(int axis, char way) {
        if (sim || level.objects.empty())
            return;
        const auto poses = level.matrices();
        struct Side {
            int object;
            float low, high;
        };
        std::vector<Side> sides;
        for (int top : topmost(level, chosen())) {
            std::vector<int> parts;
            for (int i = top; i < int(level.objects.size()); i++)
                for (int p = i; p >= top; p = level.objects[p].parent)
                    if (p == top)
                        parts.push_back(i);
            if (const auto [lo, hi] = boxAround(parts, poses); lo.x <= hi.x)
                sides.push_back({top, (&lo.x)[axis], (&hi.x)[axis]});
        }
        if (sides.size() < (way == 'g' ? 3u : 2u))
            return void(message = way == 'g' ? "Select three objects or more" : "Select two objects or more");
        float least = INFINITY, most = -INFINITY, filled = 0;
        for (auto& [i, low, high] : sides)
            least = std::min(least, low), most = std::max(most, high), filled += high - low;
        std::ranges::stable_sort(sides, {}, &Side::low);
        const float gap = (most - least - filled) / float(sides.size() - 1);
        float place = least;
        Level next = level;
        for (auto& [i, low, high] : sides) {
            Vec3 move{};
            (&move.x)[axis] = way == 'h' ? most - high : way == 'l' ? least - low : place - low;
            place += high - low + gap;
            transformObjects(next, {i}, Transform{move}.matrix());
        }
        history(level);
        level = std::move(next);
        message = way == 'g' ? std::format("Spread {} objects", sides.size()) : std::format("Aligned the {} sides of {} objects", way == 'h' ? "high" : "low", sides.size());
    }
    void selectUsers(const std::string& path) {
        const auto target = fs::absolute(path).lexically_normal();
        std::set<int> users;
        for (int i = 0; i < int(level.objects.size()); i++) {
            Level one;
            one.objects = {level.objects[i]};
            one.objects[0].parts.reset();
            mapFiles(one, [&](const fs::path& p) {
                if (fs::absolute(p).lexically_normal() == target)
                    users.insert(i);
                return p.string();
            });
        }
        const auto name = fs::path(path).filename().string();
        if (users.empty())
            return void(message = "No object in this scene uses " + name);
        select(*users.begin());
        selection = users;
        message = std::format("{} {} {}", users.size(), users.size() == 1 ? "object uses" : "objects use", name);
    }
    int arrayCount = 4;
    Vec3 arrayStep{2, 0, 0};
    void arrayObjects(int copies, Vec3 step) {
        if (sim || level.objects.empty())
            return;
        Level next = level;
        auto all = selection;
        for (int k = 1; k <= copies; k++) {
            auto made = duplicateObjects(next, chosen());
            nameCopies(next, made);
            Matrix move = Transform{step * float(k)}.matrix();
            transformObjects(next, made, move);
            all.insert(made.begin(), made.end());
        }
        int keep = selected;
        replace(std::move(next), keep);
        selection = all;
        message = std::format("Added {} copies", copies);
    }
    // Moves each selected object, with its children, down (or up) onto the surface below its centre.
    void dropToFloor() {
        if (sim || level.objects.empty())
            return;
        auto poses = level.matrices();
        Level next = level, others = level;
        std::map<int, std::vector<int>> groups; // Topmost selected object to its descendants and itself.
        for (int i = 0; i < int(level.objects.size()); i++) {
            int top = -1;
            for (int p = i; p >= 0; p = level.objects[p].parent)
                if (selection.contains(p))
                    top = p;
            if (top >= 0) {
                groups[top].push_back(i);
                others.objects[i].visible = false;
            }
        }
        int moved = 0;
        for (auto& [top, parts] : groups) {
            const auto [lo, hi] = boxAround(parts, poses);
            float distance = 0;
            auto centre = mix(lo, hi, .5f);
            if (lo.x > hi.x || !gpu->pick(others, poses, centre, {0, -1, 0}, &distance))
                continue; // No mesh, or nothing below.
            transformObjects(next, {top}, Transform{{0, centre.y - distance - lo.y, 0}}.matrix());
            moved++;
        }
        if (moved) {
            history(level);
            level = std::move(next);
        }
        message = moved ? std::format("Dropped {} objects", moved) : "Nothing below the selection";
    }
    void arrangeMenu() {
        if (button("Arrange", "layers"))
            ui::OpenPopup("Arrange objects");
        check.mark("arrange");
        std::function<void()> run;
        if (Menu menu("Arrange objects", Menu::Below, 290); menu) {
            if (ui::MenuItem("Copy", keyFor("copy").c_str()))
                run = [this] { copyObjects(); };
            if (ui::MenuItem("Paste", keyFor("paste").c_str(), false, !clipboard.objects.empty()))
                run = [this] { pasteObjects(); };
            if (ui::MenuItem("Drop to floor", keyFor("drop").c_str()))
                run = [this] { dropToFloor(); };
            check.mark("drop to floor");
            if (ui::MenuItem("Group", keyFor("group").c_str()))
                run = [this] { group(); };
            check.mark("group");
            ui::BeginDisabled(topmost(level, chosen()).size() < 2);
            static constexpr struct {
                const char *label, *tip, *mark;
            } ways[]{{"Align", "To the object that you selected last", "align "}, {"Align low sides", "To the object that reaches lowest. Y puts all on one floor", "low "},
                     {"Align high sides", "To the object that reaches highest", "high "}, {"Space evenly", "Equal steps between the first and the last", "spread "},
                     {"Equal gaps", "The same empty space between large and small objects", "gaps "}};
            for (int way = 0; way < 5; way++) {
                ui::PushID(way);
                field(ways[way].label);
                ui::SetItemTooltip("%s", ways[way].tip);
                for (int axis = 0; axis < 3; axis++) {
                    if (axis)
                        ui::SameLine();
                    const char* names[] = {"X", "Y", "Z"};
                    if (ui::Button(names[axis]))
                        run = [this, axis, way] { way % 3 ? alignSides(axis, " lh g"[way]) : align(axis, way == 3); };
                    check.mark(std::string(ways[way].mark) + names[axis]);
                }
                ui::PopID();
            }
            ui::EndDisabled();
            ui::Separator();
            smallText("Repeat the selection");
            ui::PushStyleVar(ImGuiStyleVar_ItemSpacing, {6 * scaleFactor(), 6 * scaleFactor()});
            slider("##copies", &arrayCount, 1, 50, "Copies  %d", ImGuiSliderFlags_AlwaysClamp);
            field("Step (m)");
            ui::DragFloat3("##step", &arrayStep.x, .05f, -1000, 1000, "%.2f", ImGuiSliderFlags_AlwaysClamp);
            if (ui::Button("Repeat", {-1, 0})) {
                run = [this] { arrayObjects(arrayCount, arrayStep); };
                ui::CloseCurrentPopup();
            }
            check.mark("repeat");
            ui::PopStyleVar();
        }
        attempt(run);
    }

    // --- Command line.
    std::vector<std::string> typed; // Newest last.
    int recall = -1;
    std::string begun; // The line before Up.
    char commandText[512]{};
    size_t cleared = 0; // Log lines hidden by "clear".
    bool focusCommand = false, commandTail = false;
    template <class... A> static void print(std::format_string<A...> f, A&&... a) { info("command", f, std::forward<A>(a)...); }
    struct Setting {
        std::function<float()> get;
        std::function<void(float)> set;
        const char* help;
    };
    // Every value the command line can read and change. Level values can be undone.
    std::map<std::string, Setting> settingsTable() {
        std::map<std::string, Setting> out;
        auto stored = [&](const char* name, auto member, const char* help) { // Saved in the level.
            out[name] = {[this, member] { return float(member(level)); },
                         [this, member](float v) {
                             if (sim)
                                 throw std::runtime_error("Stop the simulation before changing the scene");
                             Level next = level;
                             auto& target = member(next);
                             target = std::remove_reference_t<decltype(target)>(v);
                             next.validate();
                             history(level);
                             level = std::move(next);
                         },
                         help};
        };
        stored("exposure", [](Level& l) -> auto& { return l.look.exposure; }, "Scene brightness");
        stored("bloom", [](Level& l) -> auto& { return l.look.bloom; }, "Glow strength, 0 is off");
        stored("threshold", [](Level& l) -> auto& { return l.look.threshold; }, "Brightness where bloom starts");
        stored("fxaa", [](Level& l) -> auto& { return l.look.antialias; }, "Smooth edges, 0 or 1");
        stored("ssao", [](Level& l) -> auto& { return l.look.ssao; }, "Ambient occlusion, 0 or 1");
        stored("ao_radius", [](Level& l) -> auto& { return l.look.aoRadius; }, "Occlusion radius in meters");
        stored("ao_strength", [](Level& l) -> auto& { return l.look.aoStrength; }, "Occlusion strength");
        stored("fog", [](Level& l) -> auto& { return l.look.fog; }, "Fog density for each meter, 0 is off");
        stored("fog_base", [](Level& l) -> auto& { return l.look.fogBase; }, "Height of the densest fog");
        stored("fog_height", [](Level& l) -> auto& { return l.look.fogHeight; }, "Meters until fog thins out");
        stored("fog_start", [](Level& l) -> auto& { return l.look.fogStart; }, "Meters without fog");
        stored("fog_light", [](Level& l) -> auto& { return l.look.fogLight; }, "How much the sun and lamps shine into the fog. 1: as in real air, 0 is off");
        stored("natural_light", [](Level& l) -> auto& { return l.look.natural; }, "Meters around the camera with shade of trees and roofs, light from things, and a sky with a bright side. 32 fits most levels, 0 is off");
        stored("fog_shade", [](Level& l) -> auto& { return l.look.fogShade; }, "How much of the shade of natural light the fog has, 0 to 1");
        stored("exact", [](Level& l) -> auto& { return l.look.exact; }, "Textures keep their light far away, and far bumps turn into roughness, 0 or 1");
        stored("lively", [](Level& l) -> auto& { return l.look.lively; }, "Plants bend in one wind and get up slowly after a walk, 0 or 1");
        stored("contrast", [](Level& l) -> auto& { return l.look.contrast; }, "Contrast of the picture. 1: as it is");
        stored("saturation", [](Level& l) -> auto& { return l.look.saturation; }, "How strong the colors are. 0: gray, 1: as they are");
        stored("vignette", [](Level& l) -> auto& { return l.look.vignette; }, "How dark the corners are, 0 to 1");
        stored("warmth", [](Level& l) -> auto& { return l.look.warmth; }, "White balance: -1 is cold, 1 is warm");
        stored("magenta", [](Level& l) -> auto& { return l.look.magenta; }, "White balance: -1 is green, 1 is magenta");
        stored("adapt", [](Level& l) -> auto& { return l.look.adapt; }, "How much the exposure follows the scene, 0 to 1");
        stored("shafts", [](Level& l) -> auto& { return l.look.shafts; }, "Sunlight that the air shows, 0 is off");
        stored("motion_blur", [](Level& l) -> auto& { return l.look.motion; }, "Blur when the view moves, 0 to 1");
        stored("mirrors", [](Level& l) -> auto& { return l.look.mirrors; }, "Smooth things show the picture, 0 to 1");
        stored("contact", [](Level& l) -> auto& { return l.look.contact; }, "Short shadows of the sun where things touch, 0 to 1");
        stored("ink", [](Level& l) -> auto& { return l.look.ink; }, "Dark lines around things, 0 to 1");
        stored("tones", [](Level& l) -> auto& { return l.look.tones; }, "Steps between dark and light, 0 is smooth");
        stored("grain", [](Level& l) -> auto& { return l.look.grain; }, "Film grain, 0 to 1");
        stored("fringe", [](Level& l) -> auto& { return l.look.fringe; }, "Colors part at the edges, 0 to 1");
        stored("flare", [](Level& l) -> auto& { return l.look.flare; }, "Bright light in the lens, 0 to 1");
        stored("rows", [](Level& l) -> auto& { return l.look.rows; }, "Big pixels from top to bottom, 0 is off");
        stored("screen", [](Level& l) -> auto& { return l.look.screen; }, "Look of an old television, 0 to 1");
        stored("steady", [](Level& l) -> auto& { return l.look.steady; }, "Antialiasing over several pictures, 0 or 1");
        stored("focus", [](Level& l) -> auto& { return l.look.focus; }, "Meters to what is sharp, 0: all is");
        stored("blur", [](Level& l) -> auto& { return l.look.blur; }, "How blurred the rest is, 0 to 1");
        stored("fog_sun", [](Level& l) -> auto& { return l.look.fogSun; }, "Sun glow in fog");
        stored("sun", [](Level& l) -> auto& { return l.sunlight; }, "Sun strength");
        stored("ambient", [](Level& l) -> auto& { return l.ambient; }, "Sky light on objects");
        stored("shadows", [](Level& l) -> auto& { return l.shadows; }, "Sun shadows, 0 or 1");
        stored("shadow_distance", [](Level& l) -> auto& { return l.shadowDistance; }, "Meters covered by shadows");
        auto session = [&](const char* name, auto* value, float lo, float hi, const char* help) {
            out[name] = {[value] { return float(*value); },
                         [value, lo, hi](float v) {
                             if (!(v >= lo && v <= hi))
                                 throw std::runtime_error(std::format("Use a value from {} to {}", lo, hi));
                             *value = std::remove_reference_t<decltype(*value)>(v);
                         },
                         help};
        };
        session("ui_scale", &scalePercent, float(smallest), float(largest), "Interface size in percent");
        out["big_view"] = {[this] { return float(bigView); }, [this](float v) { setBigView(v > 0); }, "Small panels and a big 3D view, 0 or 1"};
        session("fov", &camera.fov, 15, 110, "Editor camera field of view");
        session("time_scale", &timeScale, .05f, 4, "Simulation speed");
        session("theme", &theme, 0, float(std::size(themeNames) - 1), "Colors of the editor: 0 night, 1 black, 2 grey, 3 light, 4 graphite");
        session("accent", &accent, 0, float(std::size(accents) - 1), "Accent color of the editor");
        session("view_cube", &showCube, 0, 1, "Cube of directions over the 3D view");
        session("notices", &showNotices, 0, 1, "Show new messages over the 3D view");
        session("screen_shape", &screenShape, 0, float(std::size(screenShapes) - 1), "Shape of the 3D view: 0 the window, 1 16:9, 2 16:10, 3 21:9, 4 4:3, 5 and 6 a phone");
        session("view", &renderView, 0, float(std::size(viewNames) - 1), "Render view number, 0 is shaded");
        session("detail", &detailError, 0, 100, "Error of far objects in pixels, 0 draws all in full");
        session("textures", &textureQuality, 0, float(std::size(textureQualities) - 1), "Texture quality: 0 low, 1 medium, 2 high, 3 ultra");
        session("headphones", &headphones, 0, 1, "Sounds for headphones, with a head between the ears");
        session("texture_memory", &textureMemory, 0, 65536, "MB that the pictures of materials may take. 0: half of the graphics card");
        for (auto& o : graphicsOptions)
            session((std::string("graphics_") + o.key).c_str(), &(graphics.*o.value), 0, o.highest(), o.help);
        session("horizonCull", &terrainHorizon, 0, 1, "Cull rigid objects behind terrain ridges when occlusion is on");
        session("occlusion", &occlusion, 0, 1, "Leave out objects that are hidden behind others");
        session("plant_limit", &plantLimit, 0, float(Terrain::mostPlants), "Maximum plants per terrain for this view");
        session("grid", &showGrid, 0, 1, "Floor grid overlay");
        session("walkable", &showWalkable, 0, 1, "Walkable floor and routes overlay");
        session("minds", &showMinds, 0, 1, "What characters with Senses see and know, overlay");
        session("colliders", &showColliders, 0, 1, "Collision shapes overlay");
        session("joints", &showJoints, 0, 1, "Joints overlay");
        session("bounds", &showBounds, 0, 1, "Bounding boxes overlay");
        session("outline", &showOutline, 0, 1, "The line around what is selected");
        session("regions", &showRegions, 0, 1, "Regions overlay");
        session("lights", &showLights, 0, 1, "Lights overlay");
        session("names", &showNames, 0, 1, "Object names overlay");
        session("air", &showAir, 0, 1, "The time of Day and the rain of Weather while nothing plays");
        session("cut_preview", &cutPreview, 0, 1, "Look through the cutscene's camera");
        session("cut_time", &cutTime, 0, 3600, "Cutscene playhead in seconds");
        return out;
    }
    struct Command {
        const char *usage, *help;
        size_t least; // Arguments it needs.
        std::function<void(const std::vector<std::string>&)> run;
    };
    static float number(const std::string& s) {
        size_t used = 0;
        float v = 0;
        try {
            v = std::stof(s, &used);
        } catch (const std::exception&) {
        }
        if (!used || used != s.size() || !std::isfinite(v))
            throw std::runtime_error("Not a number: " + s);
        return v;
    }
    int objectNamed(const std::string& name) const {
        auto same = [&](const std::string& other) {
            return std::equal(name.begin(), name.end(), other.begin(), other.end(),
                              [](unsigned char a, unsigned char b) { return std::tolower(a) == std::tolower(b); });
        };
        for (int i = 0; i < int(level.objects.size()); i++)
            if (same(level.objects[i].name))
                return i;
        throw std::runtime_error("No object is named " + name);
    }
    std::map<std::string, Command> commandTable() {
        using Words = const std::vector<std::string>&;
        auto editing = [this] {
            if (sim)
                throw std::runtime_error("Stop the simulation first");
        };
        std::map<std::string, Command> c;
        c["help"] = {"help [name]", "List commands and settings", 0, [this](Words a) {
                         auto commands = commandTable();
                         auto settings = settingsTable();
                         if (a.empty()) {
                             for (auto& [name, x] : commands)
                                 print("{:<24} {}", x.usage, x.help);
                             for (auto& [name, x] : settings)
                                 print("{:<24} {}", name + " [value]", x.help);
                         } else if (auto it = commands.find(a[0]); it != commands.end())
                             print("{}: {}", it->second.usage, it->second.help);
                         else if (auto s = settings.find(a[0]); s != settings.end())
                             print("{} = {}: {}", a[0], s->second.get(), s->second.help);
                         else
                             throw std::runtime_error("Unknown name " + a[0]);
                     }};
        c["clear"] = {"clear", "Empty this window", 0, [this](Words) { cleared = commandLines().size(); }};
        c["select"] = {"select <name|t:component>", "Select an object by name, or all with a component", 1, [this](Words a) {
                           if (a[0].starts_with("t:")) {
                               std::set<int> all;
                               for (int i = 0; i < int(level.objects.size()); i++)
                                   if (fits(level.objects[i], a[0].c_str()))
                                       all.insert(i);
                               if (all.empty())
                                   throw std::runtime_error("No object has a component " + a[0].substr(2));
                               select(*all.begin());
                               selection = all;
                               return print("Selected {} objects", all.size());
                           }
                           select(objectNamed(a[0]));
                           print("Selected {}", level.objects[selected].name);
                       }};
        c["focus"] = {"focus", "Look at the selected object", 0, [this](Words) { focus(); }};
        c["lookfrom"] = {"lookfrom", "Look from the selected object, along its blue axis", 0, [this](Words) {
                             if (level.objects.empty())
                                 throw std::runtime_error("Select an object first");
                             viewFromObject();
                         }};
        c["goto"] = {"goto <x> <y> <z>", "Move the view to a point", 3, [this](Words a) {
                         camera.target = {number(a[0]), number(a[1]), number(a[2])};
                     }};
        c["turn"] = {"turn <degrees>", "Look this way: 0 is +Z, 90 is +X", 1, [this](Words a) {
                         auto look = camera.target - camera.eye;
                         camera.eye = camera.target - heading(number(a[0]) * .01745329f) * length(flat(look)) - Vec3{0, look.y, 0};
                     }};
        c["export"] = {"export <folder> [name]", "Make a game that runs without AQUA", 1, [this](Words a) {
                           exportTo(a[0], a.size() > 1 ? a[1] : gameName());
                           print("{}", message);
                       }};
        c["export_patch"] = {"export_patch <folder of the released game> <file>", "Make a file with what changed since an export", 2, [this](Words a) {
                                 exportPatchTo(a[0], a[1]);
                                 print("{}", message);
                             }};
        c["export_mod"] = {"export_mod <file> <name>", "Make a mod of this level, and of the folder Replace", 2, [this](Words a) {
                               exportModTo(a[0], {a[1]}, true);
                               print("{}", message);
                           }};
        c["package"] = {"package <file>", "Look into an .aqua-pack file, before it goes into the project", 1, [this](Words a) { lookAtPackage(a[0]); }};
        c["workspace"] = {"workspace <name>", "Put the panels and tools as in this workspace", 1, [this](Words a) { useWorkspace(a[0]); }};
        c["workspace_save"] = {"workspace_save <name>", "Keep the panels and tools that show now under a name", 1, [this](Words a) { saveWorkspace(a[0]); }};
        c["key"] = {"key <action> <key>", "Change a shortcut key, such as: key focus Ctrl+F", 2, [this](Words a) {
                        const auto it = std::ranges::find(shortcutKeys, a[0], [](auto& k) { return std::string(k.id); });
                        const auto chord = chordOf(a[1]);
                        if (it == shortcutKeys.end() || (!chord && a[1] != "none"))
                            throw std::runtime_error("Unknown action or key");
                        setKey(size_t(it - shortcutKeys.begin()), chord);
                    }};
        c["guide"] = {"guide <words>", "Open the help at these words", 1, [this](Words a) { openHelp(a[0]); }};
        c["only"] = {"only", "Show only the selection, or all again", 0, [this](Words) { toggleSolo(); }};
        c["brain"] = {"brain <name|file>", "Give the selected object a ready-made brain, such as Guard, or that of a file", 1, [this, editing](Words a) {
                          editing();
                          const auto it = std::ranges::find(Brain::ready(), a[0], [](auto& b) { return std::string(b.name); });
                          it == Brain::ready().end() ? useBrain(a[0]) : newBrain(*it);
                      }};
        c["lesson"] = {"lesson <1 to 6>", "Begin a lesson in the project for lessons", 1, [this](Words a) {
                           const float n = number(a[0]);
                           openLearn();
                           if (!(n >= 1 && n <= float(lessons.size())))
                               throw std::runtime_error("There is no such lesson");
                           beginLesson(int(n) - 1);
                       }};
        c["effect"] = {"effect <name|file>", "Put an effect in the level, such as @Boom, or that of a file", 1, [this, editing](Words a) { editing(), useEffect(a[0]); }};
        c["stl"] = {"stl <file>", "Save the selection as an STL file for a 3D printer, in millimeters", 1, [this](Words a) { saveStl(a[0]), print("{}", message); }};
        c["glb"] = {"glb <file>", "Save the selection as a GLB model for other programs", 1, [this](Words a) { saveGlb(a[0]), print("{}", message); }};
        c["pose"] = {"pose <new|open|time|mirror|copy|paste|rest|remove|done> [name or seconds]", "Make a clip for the selected character: pose new wave, pose time 0.5", 1, [this, editing](Words a) {
                         editing();
                         const auto& what = a[0];
                         if (what == "new" || what == "open") {
                             if (a.size() < 2)
                                 throw std::runtime_error("Give the name of the clip");
                             what == "new" ? newPoses(a[1]) : openPoses(a[1]);
                         } else if (what == "done")
                             finishPosing();
                         else if (!posing)
                             throw std::runtime_error("Use pose new or pose open first");
                         else if (what == "time")
                             posing->time = std::clamp(a.size() > 1 ? number(a[1]) : 0, 0.f, posing->clip.length), posing->key = -1;
                         else if (what == "mirror")
                             poseSet(posing->rig->mirrored(posing->now()));
                         else if (what == "copy")
                             poseCopy();
                         else if (what == "paste")
                             posePaste();
                         else if (what == "rest")
                             poseRest(true);
                         else if (what == "remove")
                             poseRemove();
                         else
                             throw std::runtime_error("There is no such word: " + what);
                         if (posing)
                             print("{}: {} keys, {:.2f} s", posing->clip.name, posing->clip.keys.size(), posing->clip.length);
                     }};
        c["shape"] = {"shape <new|edit|done|corners|edges|faces|pull|inset|bevel|ring|round|bridge|fill|join|delete|smooth|flat|move|material> ...", "Change a HandShape: shape faces 3 chooses, shape edges 0 1 one between two corners, shape faces all, shape pull 0.5, shape move 0 1 0, shape material 1 or new", 1, [this, editing](Words a) {
                          editing();
                          const auto& what = a[0];
                          if (what == "new")
                              addHandShape();
                          else if (what == "edit")
                              startShaping(selected);
                          else if (what == "done")
                              return void(shaping = -1);
                          else if (shaping < 0)
                              throw std::runtime_error("Use shape edit first");
                          else if (what == "corners" || what == "edges" || what == "faces") {
                              const auto shape = HandShape::of(level.objects[size_t(shaping)]);
                              shapeMode = what == "corners" ? 0 : what == "edges" ? 1 : 2, clearShapeChoice();
                              const bool all = a.size() == 2 && a[1] == "all";
                              std::vector<int> n;
                              for (size_t i = 1; i < a.size() && !all; i++)
                                  if (n.push_back(int(number(a[i]))); n.back() < 0 || size_t(n.back()) >= (shapeMode == 2 ? shape->faces.size() : shape->points.size()))
                                      throw std::runtime_error("There is no number " + a[i]);
                              if (all)
                                  for (int i = 0; i < int(shapeMode == 2 ? shape->faces.size() : shape->points.size()); i++)
                                      n.push_back(i);
                              if (shapeMode == 0)
                                  shapeCorners.insert(n.begin(), n.end());
                              else if (shapeMode == 2)
                                  shapeFaces.insert(n.begin(), n.end());
                              else if (all)
                                  shapeEdges = shape->edges();
                              else
                                  for (size_t i = 0; i + 1 < n.size(); i += 2)
                                      if (const auto e = HandShape::edge(n[i], n[i + 1]); shape->edges().contains(e))
                                          shapeEdges.insert(e);
                                      else
                                          throw std::runtime_error("There is no edge between these corners");
                          } else if (what == "move") {
                              if (a.size() != 4)
                                  throw std::runtime_error("Use shape move <x> <y> <z>");
                              Matrix by;
                              by.m[12] = number(a[1]), by.m[13] = number(a[2]), by.m[14] = number(a[3]);
                              useShapeTool([&](auto& s) { s.move(shapeMoves(s), by); });
                          } else if (what == "material")
                              shapeMaterial(a.size() > 1 && a[1] != "new" ? int(number(a[1])) : -1);
                          else
                              shapeTool(what, a.size() > 1 ? number(a[1]) : what == "soften" ? sharpBend : shapeStep);
                          print("{}", shapeNumbers());
                      }};
        c["spawn"] = {"spawn <box|sphere|bean|cylinder|cone|pyramid|ramp|ring|circle|square|sheet|file>", "Add an object at the view target", 1, [this, editing](Words a) {
                          editing();
                          const auto count = level.objects.size();
                          if (findShape("@" + a[0]))
                              add("@" + a[0]);
                          else
                              importModel(a[0]);
                          if (level.objects.size() > count && selected < int(level.objects.size())) {
                              // A file with several parts stays where it was made: its parts belong together.
                              if (std::count_if(level.objects.begin() + count, level.objects.end(), [](auto& o) { return o.parent < 0; }) == 1)
                                  level.objects[selected].transform.position = camera.target;
                              print("Added {}", level.objects[selected].name);
                          }
                      }};
        c["delete"] = {"delete", "Delete the selection", 0, [this, editing](Words) { editing(), remove(); }};
        c["parent"] = {"parent <name|none>", "Put the selection in another object. It stays where it is", 1, [this, editing](Words a) {
                           editing();
                           reparent(chosen(), a[0] == "none" ? -1 : objectNamed(a[0]));
                           print("{}", message);
                       }};
        c["group"] = {"group", "Put the selection in a new group", 0, [this, editing](Words) { editing(), group(), print("{}", message); }};
        for (bool spread : {false, true})
            c[spread ? "spread" : "align"] = {spread ? "spread <x|y|z> [gaps]" : "align <x|y|z> [low|high]", spread ? "Move the selection to equal steps along an axis, or to equal gaps" : "Move the selection to its main object along an axis, or to its lowest or highest side", 1,
                                              [this, editing, spread](Words a) {
                                                  editing();
                                                  const auto axis = std::string("xyz").find(a[0]);
                                                  if (a[0].size() != 1 || axis > 2)
                                                      throw std::runtime_error("Use x, y or z");
                                                  if (a.size() > 1 && (spread ? a[1] != "gaps" : a[1] != "low" && a[1] != "high"))
                                                      throw std::runtime_error(spread ? "Use gaps" : "Use low or high");
                                                  a.size() > 1 ? alignSides(int(axis), a[1][0]) : align(int(axis), spread);
                                                  print("{}", message);
                                              }};
        c["viewpoint"] = {"viewpoint <1-9> [keep]", "Go to a view that you kept, or keep this one", 1, [this](Words a) {
                         const float k = number(a[0]);
                         if (!(k >= 1 && k <= 9))
                             throw std::runtime_error("Use 1 to 9");
                         a.size() > 1 && a[1] == "keep" ? keepView(int(k) - 1) : goToView(int(k) - 1);
                     }};
        c["users"] = {"users <file>", "Select the objects that use a file", 1, [this](Words a) { selectUsers(a[0]), print("{}", message); }};
        c["duplicate"] = {"duplicate", "Copy the selection next to it", 0, [this, editing](Words) { editing(), duplicate(); }};
        c["drop"] = {"drop", "Drop the selection to the floor", 0, [this, editing](Words) {
                         editing(), dropToFloor();
                         print("{}", message);
                     }};
        c["collider"] = {"collider <auto|box|sphere|capsule|hull|mesh|parts> [most parts]", "Set the collision shape of the selected bodies", 1, [this, editing](Words a) {
                             editing();
                             auto it = std::find(std::begin(shapeNames), std::end(shapeNames), a[0]);
                             if (it == std::end(shapeNames))
                                 throw std::runtime_error("Unknown shape " + a[0]);
                             auto next = level;
                             int n = 0;
                             if (a.size() > 1 && a[0] == "parts")
                                 for (int i : selection)
                                     cutParts(i, int(number(a[1])));
                             for (int i : selection)
                                 if (auto& o = next.objects.at(i); o.body != Body::None)
                                     setCollider(o, Collider(it - std::begin(shapeNames))), n++;
                             if (!n)
                                 throw std::runtime_error("Select an object with a body first");
                             history(level);
                             level = std::move(next);
                             print("{} bodies use {}", n, a[0]);
                         }};
        c["physics"] = {"physics <friction> <bounce> [file.physics]", "Set how the selected bodies slide and bounce. With a file, they share it", 2, [this, editing](Words a) {
                            editing();
                            PhysicsMaterial m{number(a[0]), number(a[1])};
                            if (a.size() > 2) {
                                sharePhysics(m, fs::absolute(a[2]).lexically_normal().string());
                                importModel(a[2]);
                                return print("{}", message);
                            }
                            auto next = level;
                            int n = 0;
                            for (int i : selection)
                                if (auto& o = next.objects.at(i); o.body != Body::None)
                                    o.use(m), n++;
                            if (!n)
                                throw std::runtime_error("Select an object with a body first");
                            next.validate();
                            history(level);
                            level = std::move(next);
                            print("{} bodies: friction {}, bounce {}", n, m.friction, m.bounce);
                        }};
        c["lod"] = {"lod <none|percent> [impostor|nothing|mesh|file] [simplified]", "Add a step to the detail group of the selection: how to draw it below this part of the picture's height", 1, [this, editing](Words a) {
                        editing();
                        DetailStep s;
                        if (a[0] != "none") {
                            s.below = number(a[0]) / 100;
                            const std::string show = a.size() > 1 ? a[1] : "mesh";
                            if (show == "impostor" || show == "nothing")
                                s.show = show == "impostor" ? DetailStep::Show::Impostor : DetailStep::Show::Nothing;
                            else if (show != "mesh") {
                                if (!findShape(show) && !fs::is_regular_file(show))
                                    throw std::runtime_error("No model " + show);
                                s.model = findShape(show) ? show : fs::absolute(show).lexically_normal().string();
                            }
                            if (a.size() > 2)
                                s.level = int(number(a[2]));
                        }
                        auto next = level;
                        int n = 0;
                        for (int i : selection)
                            if (auto& o = next.objects.at(i); !o.terrain && !o.model.empty()) {
                                if (a[0] == "none")
                                    o.details.clear();
                                else
                                    o.details.push_back(s);
                                n++;
                            }
                        if (!n)
                            throw std::runtime_error("Select an object with a model first");
                        next.validate();
                        gpu->request(next, jobs);
                        history(level);
                        level = std::move(next);
                        print("{} objects have {} steps", n, level.objects[selected].details.size());
                    }};
        c["impostor"] = {"impostor <0|1|above>", "Draw the selected objects as pictures when they are far away. above: pictures only from above and from the side, closer together", 1, [this, editing](Words a) {
                             editing();
                             if (a[0] != "0" && a[0] != "1" && a[0] != "above")
                                 throw std::runtime_error("Use 0, 1 or above");
                             auto next = level;
                             int n = 0;
                             for (int i : selection)
                                 if (auto& o = next.objects.at(i); !o.terrain && !o.model.empty())
                                     o.impostor = a[0] != "0", o.impostorAbove = a[0] == "above", n++;
                             if (!n)
                                 throw std::runtime_error("Select an object with a model first");
                             history(level);
                             level = std::move(next);
                             print("Impostors {} for {} objects", a[0] == "0" ? "off" : a[0] == "1" ? "on" : "from above on", n);
                         }};
        c["body"] = {"body <none|static|dynamic>", "Set the body of the selected objects", 1, [this, editing](Words a) {
                         editing();
                         auto kind = a[0] == "none" ? Body::None : a[0] == "static" ? Body::Fixed : Body::Dynamic;
                         if (kind == Body::Dynamic && a[0] != "dynamic")
                             throw std::runtime_error("Unknown body " + a[0]);
                         auto next = level;
                         int n = 0;
                         for (int i : selection)
                             if (auto& o = next.objects.at(i); o.parent < 0 && (!o.model.empty() || holdsModel(i)) && o.role == GameRole::None)
                                 setBody(o, kind), n++;
                         if (!n)
                             throw std::runtime_error("Select an object with a model that is not a child or a gameplay object");
                         int lost = removeInvalidJoints(next);
                         next.validate();
                         history(level);
                         level = std::move(next);
                         print("{} objects are {}{}", n, a[0], lost ? std::format(", {} joints removed", lost) : "");
                     }};
        c["joint"] = {"joint <weld|ball|hinge|slider|rope|configurable> [world|name] [x y z]", "Join the selection to a body, at a point of its model", 1,
                      [this, editing](Words a) {
                          editing();
                          auto it = std::find(std::begin(jointNames), std::end(jointNames), a[0]);
                          if (it == std::end(jointNames))
                              throw std::runtime_error("Unknown joint " + a[0]);
                          BodyJoint j;
                          j.type = BodyJoint::Type(it - std::begin(jointNames));
                          if (a.size() > 1 && a[1] != "world")
                              j.to = objectNamed(a[1]);
                          if (a.size() > 2) {
                              if (a.size() != 5)
                                  throw std::runtime_error("The point needs x, y and z");
                              j.anchor = {number(a[2]), number(a[3]), number(a[4])};
                          }
                          auto next = level;
                          int n = 0;
                          for (int i : selection)
                              if (auto& o = next.objects.at(i); o.body == Body::Dynamic && i != j.to)
                                  o.joints.push_back(j), n++;
                          if (!n)
                              throw std::runtime_error("Select a dynamic object first");
                          next.validate();
                          history(level);
                          level = std::move(next);
                          print("Added {} joints", n);
                      }};
        c["axis"] = {"axis <move|turn> <x|y|z> <locked|free|low high> [position|speed] [target] [force] [bounces] [damping]", "Set an axis of the selection's last configurable joint. Meters or degrees.", 3,
                     [this, editing](Words a) {
                         editing();
                         const bool turn = a[0] == "turn";
                         if ((!turn && a[0] != "move") || a[1].size() != 1 || a[1][0] < 'x' || a[1][0] > 'z')
                             throw std::runtime_error("Name the axis: move x or turn z");
                         const float unit = turn ? pi / 180 : 1;
                         JointAxis axis;
                         size_t at = 3;
                         if (a[2] == "free")
                             axis.mode = JointAxis::Mode::Free;
                         else if (a[2] != "locked") {
                             if (a.size() < 4)
                                 throw std::runtime_error("A limit needs low and high");
                             axis.mode = JointAxis::Mode::Limited, axis.low = number(a[2]) * unit, axis.high = number(a[3]) * unit, at = 4;
                         }
                         if (a.size() > at) {
                             if (a[at] != "position" && a[at] != "speed")
                                 throw std::runtime_error("A drive is position or speed");
                             axis.drive = a[at] == "speed" ? JointAxis::Drive::Speed : JointAxis::Drive::Position;
                             float* values[]{&axis.target, &axis.force, &axis.bounces, &axis.damping};
                             for (size_t k = 0; k < 4 && at + 1 + k < a.size(); k++)
                                 *values[k] = number(a[at + 1 + k]);
                             axis.target *= unit;
                         }
                         auto next = level;
                         int n = 0;
                         for (int i : selection)
                             if (auto& j = next.objects.at(i).joints; !j.empty() && j.back().type == BodyJoint::Type::Configurable)
                                 j.back().axes[(turn ? 3 : 0) + a[1][0] - 'x'] = axis, n++;
                         if (!n)
                             throw std::runtime_error("Select an object with a configurable joint first");
                         next.validate();
                         history(level);
                         level = std::move(next);
                         print("Changed {} joints", n);
                     }};
        c["unjoint"] = {"unjoint", "Remove the joints of the selection", 0, [this, editing](Words) {
                            editing();
                            auto old = level;
                            size_t n = 0;
                            for (int i : selection)
                                n += level.objects.at(i).joints.size(), level.objects[i].joints.clear();
                            if (n)
                                history(std::move(old));
                            print("Removed {} joints", n);
                        }};
        c["component"] = {"component <type> [field value ...]", "Give the selection a component, or change its fields", 1,
                          [this, editing](Words a) {
                              editing();
                              auto* type = findComponent(a[0]);
                              if (!type) {
                                  std::string names;
                                  for (auto& t : componentTypes())
                                      names += " " + t.name;
                                  throw std::runtime_error("Use one of:" + names);
                              }
                              if (a.size() % 2 == 0)
                                  throw std::runtime_error("Each field needs a value");
                              auto next = level;
                              int n = 0;
                              for (int i : selection) {
                                  auto& o = next.objects.at(i);
                                  auto it = std::find_if(o.components.begin(), o.components.end(), [&](auto& p) { return p.type == a[0]; });
                                  if (it == o.components.end())
                                      it = o.components.insert(it, Component{a[0], {}}), freeForPlayer(o, type);
                                  for (size_t k = 1; k < a.size(); k += 2) {
                                      if (!type->file.empty() && (a[k] == "file" || a[k] == type->file.substr(1))) { // Exit level Levels/Cave.level
                                          if (!fs::is_regular_file(a[k + 1]))
                                              throw std::runtime_error("No file " + a[k + 1]);
                                          it->file = fs::absolute(a[k + 1]).lexically_normal().string();
                                          continue;
                                      }
                                      if (type->text && a[k] == "text") {
                                          it->text = a[k + 1];
                                          continue;
                                      }
                                      auto f = std::find_if(type->fields.begin(), type->fields.end(), [&](auto& x) { return x.name == a[k]; });
                                      if (f == type->fields.end())
                                          throw std::runtime_error(a[0] + " has no field " + a[k]);
                                      if (f->kind >= ComponentType::Field::Kind::Object) {
                                          it->words[a[k]] = a[k + 1];
                                          continue;
                                      }
                                      float v = number(a[k + 1]);
                                      if (!(v >= f->low && v <= f->high))
                                          throw std::runtime_error(std::format("{} is from {} to {}", f->name, f->low, f->high));
                                      it->values[a[k]] = f->whole ? std::round(v) : v;
                                  }
                                  if (auto problem = componentProblem(o, *it); !problem.empty())
                                      throw std::runtime_error(o.name + ": " + problem);
                                  n++;
                              }
                              if (!n)
                                  throw std::runtime_error("Select an object");
                              removeInvalidJoints(next);
                              next.validate();
                              history(level);
                              level = std::move(next);
                              gpu->request(level, jobs); // It can have a file now.
                              print("{} on {} objects", a[0], n);
                          }};
        c["sound"] = {"sound <file|none> [play|touch|channel|script] [volume] [reach] [loop 0|1] [channel]", "Set the sound of the selection", 1,
                      [this, editing](Words a) {
                          editing();
                          SoundSource s;
                          if (a[0] != "none")
                              s.file = a[0];
                          if (a.size() > 1) {
                              auto it = std::find(std::begin(soundStarts), std::end(soundStarts), a[1]);
                              if (it == std::end(soundStarts))
                                  throw std::runtime_error("Use play, touch, channel or script");
                              s.start = SoundSource::Start(it - std::begin(soundStarts));
                          }
                          if (a.size() > 2)
                              s.volume = number(a[2]);
                          if (a.size() > 3)
                              s.reach = number(a[3]);
                          if (a.size() > 4)
                              s.loop = number(a[4]) > 0;
                          if (a.size() > 5)
                              s.channel = int(number(a[5]));
                          if (!s.file.empty())
                              loadSound(s.file); // Refuses what it cannot play.
                          auto next = level;
                          for (int i : selection)
                              next.objects.at(i).sound = s;
                          next.validate();
                          history(level);
                          level = std::move(next);
                          print("{} on {} objects", s.file.empty() ? "No sound" : "Sound " + fs::path(s.file).filename().string(), selection.size());
                      }};
        c["script"] = {"script <name>", "Make a C++ script and add it to the selection", 1, [this, editing](Words a) {
                           editing();
                           newScript(a[0]);
                           print("{}", message);
                       }};
        c["tool"] = {"tool <name> [button]", "Open one of your own tools, or press a button in it", 1, [this](Words a) { openTool(a[0], a.size() > 1 ? a[1] : ""); }};
        c["new_tool"] = {"new_tool <name>", "Make a C++ file with a tool for AQUA", 1, [this](Words a) { newTool(a[0]), print("{}", message); }};
        c["uncomponent"] = {"uncomponent [type]", "Remove components from the selection", 0, [this, editing](Words a) {
                                editing();
                                auto old = level;
                                size_t n = 0;
                                for (int i : selection)
                                    n += std::erase_if(level.objects.at(i).components, [&](auto& p) { return a.empty() || p.type == a[0]; });
                                if (n)
                                    history(std::move(old));
                                print("Removed {} components", n);
                            }};
        c["edgedecals"] = {"edgedecals [width] [angle] [minimum]", "Create editable strips on the selected mesh", 0,
            [this, editing](Words a) {
                editing();
                if (a.size() > 3) throw std::runtime_error("Expected width, angle and minimum length");
                const auto saved = edgeSettings;
                try {
                    if (!a.empty()) edgeSettings.width = number(a[0]);
                    if (a.size() > 1) edgeSettings.angle = number(a[1]);
                    if (a.size() > 2) edgeSettings.shortest = number(a[2]);
                    addEdgeDecals();
                } catch (...) {
                    edgeSettings = saved;
                    throw;
                }
            }};
        c["terrain"] = {"terrain [cells] [meters]", "Add a flat terrain", 0, [this, editing](Words a) {
                            editing();
                            addTerrain(a.empty() ? 128 : int(number(a[0])), a.size() > 1 ? number(a[1]) : 128);
                            print("Added terrain");
                        }};
        c["sculpt"] = {"sculpt <raise|lower|smooth|flatten|hole|fill|paint> <x> <z> <radius> <amount> [height|layer 1-4]",
                       "Use a terrain brush once, in the terrain's own meters", 5, [this, editing](Words a) {
                           editing();
                           int tool = 0;
                           for (std::string name = a[0]; tool <= int(Tool::Paint); tool++) {
                               std::string known = toolNames[tool];
                               known[0] = char(std::tolower(known[0]));
                               if (known == name)
                                   break;
                           }
                           if (tool > int(Tool::Paint))
                               throw std::runtime_error("Unknown brush " + a[0]);
                           float last = a.size() > 5 ? number(a[5]) : tool == int(Tool::Paint) ? 1 : 0;
                           if (tool == int(Tool::Paint) && !(last >= 1 && last <= 4))
                               throw std::runtime_error("Use layer 1 to 4");
                           auto brush = brushFor(Tool(tool), number(a[1]), number(a[2]), number(a[3]), number(a[4]), last, tool == int(Tool::Paint) ? int(last) - 1 : 0);
                           editTerrain([&](Terrain& t) { t.apply(brush); });
                           print("Terrain height {:.2f}", selectedTerrain()->height(brush.x, brush.z));
                       }};
        c["voxels"] = {"voxels <smooth|blocks> [cell] [x] [y] [z]", "Add ground that can be dug, with a box of this many meters", 1, [this, editing](Words a) {
                           editing();
                           if (a[0] != "smooth" && a[0] != "blocks")
                               throw std::runtime_error("Use smooth or blocks");
                           auto of = [&](size_t i, float otherwise) { return a.size() > i ? number(a[i]) : otherwise; };
                           addVoxels({of(2, 64), of(3, 24), of(4, 64)}, of(1, .5f), a[0] == "blocks");
                           print("Added ground to dig in");
                       }};
        c["dig"] = {"dig <dig|fill|smooth|paint> <x> <y> <z> <radius> [material 1-4]", "Change the selected ground of cells once, at a place in the world. Radius 0: one cell", 5, [this, editing](Words a) {
                        editing();
                        const int at = selectedVoxels();
                        if (at < 0)
                            throw std::runtime_error("Select an object with Voxels first");
                        const auto how = std::ranges::find(digNames, a[0], [](const char* n) { std::string s = n; s[0] = char(std::tolower(s[0])); return s; });
                        const float material = a.size() > 5 ? number(a[5]) : 1;
                        if (how == std::end(digNames) || !(material >= 1 && material <= 4))
                            throw std::runtime_error("Use dig, fill, smooth or paint, and a material of 1 to 4");
                        const auto some = digOnce(at, Voxels::How(how - std::begin(digNames)), {number(a[1]), number(a[2]), number(a[3])}, number(a[4]), int(material) - 1);
                        print("{:.2f} m3 changed", some[0] + some[1] + some[2] + some[3]);
                    }};
        c["place"] = {"place <object> <x> <y> <z> <radius> <tries>", "Put copies of an object on the surfaces below a point. The settings are those of the window Place objects", 6, [this, editing](Words a) {
                          editing();
                          const float tries = number(a[5]);
                          if (!(tries >= 1 && tries <= 10000) || !(number(a[4]) > 0))
                              throw std::runtime_error("Use a radius above 0 and 1 to 10000 tries");
                          choosePlaced(objectNamed(a[0]));
                          auto old = level;
                          const auto count = placeAround({number(a[1]), number(a[2]), number(a[3])}, {0, 1, 0}, number(a[4]), int(tries));
                          if (count)
                              history(std::move(old));
                          print("Placed {}", count);
                      }};
        c["borrow"] = {"borrow <file>", "Give the selected character the clips of another one", 1, [this, editing](Words a) { editing(), borrowFor(selected, a[0]); }};
        c["hills"] = {"hills <seed> <height> <width>", "Replace the heights of the terrain with hills", 3, [this, editing](Words a) {
                          editing();
                          float seed = number(a[0]), top = number(a[1]), width = number(a[2]);
                          if (!(seed >= 0 && seed <= 1e6f))
                              throw std::runtime_error("Use a seed from 0 to 1000000");
                          editTerrain([&](Terrain& t) { t.hills(uint32_t(seed), top, width); });
                          print("Made hills");
                      }};
        c["mountains"] = {"mountains <seed> <height> <width>", "Replace the heights of the terrain with mountains that have ridges, and low land between them", 3, [this, editing](Words a) {
                              editing();
                              const float seed = number(a[0]), top = number(a[1]), width = number(a[2]);
                              if (!(seed >= 0 && seed <= 1e6f))
                                  throw std::runtime_error("Use a seed from 0 to 1000000");
                              editTerrain([&](Terrain& t) { t.mountains(uint32_t(seed), top, width); });
                              print("Made mountains");
                          }};
        c["crash"] = {"crash [abort]", "Stop AQUA by a fault, or as the graphics driver does it, to see that the crash report works. What is not saved is lost", 0, [](Words a) {
                          ENGINE_PROFILE("the command crash");
                          if (!a.empty())
                              std::abort();
                          volatile int* nothing = nullptr;
                          *nothing = 1;
                      }};
        c["heightmap"] = {"heightmap <picture> <height>", "Terrain heights from a gray picture: white is this high", 2, [this, editing](Words a) {
                              editing();
                              editTerrain([&](Terrain& t) { t.fromImage(a[0], number(a[1])); });
                              print("Read {}", a[0]);
                          }};
        c["erode"] = {"erode <drops> [seed]", "Let rain carry the soil of the terrain down", 1, [this, editing](Words a) {
                          editing();
                          const float drops = number(a[0]), seed = a.size() > 1 ? number(a[1]) : 1;
                          if (!(drops >= 0 && drops <= 2e6f && seed >= 0 && seed <= 1e6f))
                              throw std::runtime_error("Use 0 to 2000000 drops and a seed from 0 to 1000000");
                          editTerrain([&](Terrain& t) { t.erode(int(drops), uint32_t(seed)); });
                          print("It rained");
                      }};
        c["slump"] = {"slump <passes> <degrees>", "Let soil slide down slopes of the terrain that are steeper than this", 2, [this, editing](Words a) {
                          editing();
                          const float passes = number(a[0]), degrees = number(a[1]);
                          if (!(passes >= 0 && passes <= 1000))
                              throw std::runtime_error("Use 0 to 1000 passes");
                          editTerrain([&](Terrain& t) { t.slump(int(passes), degrees); });
                          print("The soil slid");
                      }};
        c["level_ground"] = {"level_ground", "Bring the terrain to the height of the selected Road", 0, [this, editing](Words) {
                                 editing();
                                 print("Changed {} terrains", levelRoad());
                             }};
        c["flow_around"] = {"flow_around", "Draw a flow map for the selected Water: around what stands in it", 0, [this, editing](Words) {
                                editing();
                                print("{}", drawFlow());
                            }};
        c["scatter"] = {"scatter", "Place the things of the selected Scatter", 0, [this, editing](Words) {
                            editing();
                            print("{}", scatterNow());
                        }};
        c["slopes"] = {"slopes", "Paint the terrain by slope and height", 0, [this, editing](Words) {
                           editing();
                           editTerrain([](Terrain& t) { t.paintBySlope(); });
                           print("Painted by slope");
                       }};
        c["plants"] = {"plants <object> [spacing] [smallest] [largest] [steepest] [distance] [trunk] [sway]", "Let the terrain have copies of an object as plants", 1,
                       [this, editing](Words a) {
                           editing();
                           Terrain::Kind k{objectNamed(a[0])};
                           float* fields[] = {&k.spacing, &k.smallest, &k.largest, &k.steep, &k.distance, &k.trunk, &k.sway};
                           for (size_t i = 1; i < a.size() && i < 8; i++)
                               *fields[i - 1] = number(a[i]);
                           addKind(k);
                           print("Plant {} is {}", brushKind + 1, a[0]);
                       }};
        c["cover"] = {"cover <plant> <density> [clump] [gather] [shade] [lowest] [highest] [layer 1-4]", "Let a plant cover the ground by rules. Density 0: it is planted again", 2, [this, editing](Words a) {
                          editing();
                          const float n = number(a[0]);
                          if (!(n >= 1 && n <= float(Terrain::mostKinds)))
                              throw std::runtime_error(std::format("Use a plant from 1 to {}", Terrain::mostKinds));
                          editTerrain([&](Terrain& t) {
                              auto& k = t.kinds.at(size_t(n) - 1);
                              float* fields[] = {&k.density, &k.clump, &k.gather, &k.shade, &k.lowest, &k.highest, &k.layers[0], &k.layers[1], &k.layers[2], &k.layers[3]};
                              for (size_t i = 1; i < a.size() && i < 11; i++)
                                  *fields[i - 1] = number(a[i]);
                              t.clear(int(n) - 1, 0, 0, t.size), t.validate();
                          });
                      }};
        c["canopy"] = {"canopy <plant> <meters>", "How far the crown of a plant shades the ground, for what covers it", 2, [this, editing](Words a) {
                           editing();
                           editTerrain([&](Terrain& t) { t.kinds.at(size_t(std::max(number(a[0]), 1.f)) - 1).canopy = number(a[1]), t.validate(); });
                       }};
        c["grow"] = {"grow <x> <z> <radius> <amount>", "More or less of what covers the ground, -1 to 1, in the terrain's own meters", 4, [this, editing](Words a) {
                         editing();
                         editTerrain([&](Terrain& t) { t.apply({.kind = Terrain::Brush::Kind::Grow, .x = number(a[0]), .z = number(a[1]), .radius = number(a[2]), .amount = number(a[3])}); });
                     }};
        c["growth"] = {"growth <plant> <x> <z>", "How much of a plant covers the ground at a place, and why", 3, [this](Words a) {
                           if (!selectedTerrain())
                               throw std::runtime_error("Select a terrain");
                           const float n = number(a[0]);
                           if (!(n >= 1 && n <= float(selectedTerrain()->kinds.size())))
                               throw std::runtime_error("No such plant");
                           const auto [part, says] = Cover(level.objects[selected].terrain).at(int(n) - 1, number(a[1]), number(a[2]));
                           print("{:.0f} %: {}", part * 100, coverSays[size_t(says)]);
                       }};
        c["plant"] = {"plant <number> <x> <z> <radius> [density] [seed]", "Plant in a circle, in the terrain's own meters", 4, [this, editing](Words a) {
                          editing();
                          float seed = a.size() > 5 ? number(a[5]) : 1, n = number(a[0]);
                          if (!(seed >= 0 && seed <= 1e6f) || !(n >= 1 && n <= float(Terrain::mostKinds)))
                              throw std::runtime_error(std::format("Use a plant from 1 to {} and a seed from 0 to 1000000", Terrain::mostKinds));
                          size_t added = 0;
                          editTerrain([&](Terrain& t) {
                              added = t.plant(int(n) - 1, number(a[1]), number(a[2]), number(a[3]), a.size() > 4 ? number(a[4]) : 2, uint32_t(seed));
                          });
                          print("Planted {}", added);
                      }};
        c["unplant"] = {"unplant <number|all> <x> <z> <radius>", "Remove plants in a circle", 4, [this, editing](Words a) {
                            editing();
                            float n = a[0] == "all" ? 0 : number(a[0]);
                            if (a[0] != "all" && !(n >= 1 && n <= float(Terrain::mostKinds)))
                                throw std::runtime_error(std::format("Use a plant from 1 to {}, or all", Terrain::mostKinds));
                            size_t removed = 0;
                            editTerrain([&](Terrain& t) { removed = t.clear(int(n) - 1, number(a[1]), number(a[2]), number(a[3])); });
                            print("Removed {} plants", removed);
                        }};
        c["layer"] = {"layer <1-4> <texture|none> [meters]", "Set the texture of a terrain layer", 2, [this, editing](Words a) {
                          editing();
                          float n = number(a[0]);
                          if (!(n >= 1 && n <= 4))
                              throw std::runtime_error("Use layer 1 to 4");
                          if (a[1] != "none" && !fs::is_regular_file(a[1]))
                              throw std::runtime_error("No file " + a[1]);
                          editTerrain([&](Terrain& t) {
                              auto& l = t.layers[size_t(n) - 1];
                              l.texture = a[1] == "none" ? "" : a[1];
                              if (a.size() > 2)
                                  l.tile = number(a[2]);
                          });
                          gpu->request(level, jobs);
                          print("Layer {} uses {}", int(n), a[1]);
                      }};
        c["layer_maps"] = {"layer_maps <1-4> <normal|none> <surface|none>", "Set the bumps of a terrain layer, and its roughness (green) with shade (red)", 3, [this, editing](Words a) {
                               editing();
                               const float n = number(a[0]);
                               if (!(n >= 1 && n <= 4))
                                   throw std::runtime_error("Use layer 1 to 4");
                               for (size_t k : {1, 2})
                                   if (a[k] != "none" && !fs::is_regular_file(a[k]))
                                       throw std::runtime_error("No file " + a[k]);
                               editTerrain([&](Terrain& t) {
                                   auto& l = t.layers[size_t(n) - 1];
                                   l.normal = a[1] == "none" ? "" : a[1], l.surface = a[2] == "none" ? "" : a[2];
                               });
                               gpu->request(level, jobs);
                               print("Layer {} uses {} and {}", int(n), a[1], a[2]);
                           }};
        c["vary"] = {"vary <1-4> <0|1>", "Hide that the texture of a terrain layer repeats", 2, [this, editing](Words a) {
                         editing();
                         const float n = number(a[0]);
                         if (!(n >= 1 && n <= 4))
                             throw std::runtime_error("Use layer 1 to 4");
                         editTerrain([&](Terrain& t) { t.layers[size_t(n) - 1].vary = number(a[1]) != 0; });
                         print("Layer {} hides its repeats: {}", int(n), a[1]);
                     }};
        c["soft"] = {"soft <1-4> <0|1>", "Let a terrain layer keep the tracks of feet, wheels and things, as mud does", 2, [this, editing](Words a) {
                         editing();
                         const float n = number(a[0]);
                         if (!(n >= 1 && n <= 4))
                             throw std::runtime_error("Use layer 1 to 4");
                         editTerrain([&](Terrain& t) { t.layers[size_t(n) - 1].soft = number(a[1]) != 0; });
                         print("Layer {} keeps tracks: {}", int(n), a[1]);
                     }};
        c["meet"] = {"meet <0-1>", "How much the terrain layers meet by height", 1, [this, editing](Words a) {
                         editing();
                         editTerrain([&](Terrain& t) { t.blend = number(a[0]); });
                         print("Layers meet by height: {}", a[0]);
                     }};
        c["copy"] = {"copy", "Copy the selection", 0, [this, editing](Words) {
                         editing(), copyObjects();
                         print("{}", message);
                     }};
        c["paste"] = {"paste", "Paste the copied objects, also in another tab", 0, [this, editing](Words) {
                          editing(), pasteObjects();
                          print("{} objects", level.objects.size());
                      }};
        c["repeat"] = {"repeat <n> <x> <y> <z>", "Copy the selection n times", 4, [this, editing](Words a) {
                           editing();
                           float n = number(a[0]);
                           if (!(n >= 1 && n <= 1000))
                               throw std::runtime_error("Use 1 to 1000 copies");
                           arrayObjects(int(n), {number(a[1]), number(a[2]), number(a[3])});
                           print("{} objects", level.objects.size());
                       }};
        c["play"] = {"play", "Start the simulation", 0, [this](Words) {
                         if (!sim)
                             togglePlay();
                     }};
        c["stop"] = {"stop [when <value> of <object> > <number> | when fault | list | never]", "Stop the simulation, or hold it when a value of a script passes a limit", 0, [this](Words a) {
                         if (a.empty())
                             return sim ? togglePlay() : void();
                         std::string text;
                         for (size_t i = 1; i < a.size(); i++)
                             text += std::string(a[i]) + " ";
                         if (a[0] == "when" && text == "fault ")
                             setStops(stops, true);
                         else if (a[0] == "when") {
                             auto next = stops;
                             next.push_back(Stop::parse(text));
                             setStops(std::move(next), stopFaults);
                         } else if (a[0] == "never")
                             setStops({}, false);
                         else if (a[0] != "list")
                             throw std::runtime_error("Use when, list or never");
                         for (auto& s : stops)
                             print("Stop when {}", s.text());
                         print("{}", stopFaults ? "Stop when a script throws" : stops.empty() ? "No stops" : "Scripts that throw do not stop the time");
                     }};
        c["values"] = {"values [name] [number]", "The values that the scripts of the selected object show, or change one. A place or a color has three numbers", 0, [this](Words a) {
                           if (!parts || selected < 0)
                               throw std::runtime_error("Play the scene and select an object");
                           for (size_t k = 0; k < level.objects[size_t(selected)].components.size(); k++)
                               for (auto all = parts->values(size_t(selected), k); auto& value : all) {
                                   if (!a.empty() && value.name != a[0])
                                       continue;
                                   if (a.size() > 1) {
                                       if (value.kind >= Value::Kind::Words && value.kind != Value::Kind::Color)
                                           value.words = a[1];
                                       else
                                           value.now.x = number(a[1]);
                                       if (a.size() > 3)
                                           value.now.y = number(a[2]), value.now.z = number(a[3]);
                                       changeValue(k, value);
                                       value = parts->values(size_t(selected), k).at(size_t(&value - all.data()));
                                   }
                                   print("{} {} = {}", level.objects[size_t(selected)].components[k].type, value.name, value.text());
                               }
                       }};
        c["costs"] = {"costs [steps]", "What each type of component costs in one step", 0, [this](Words a) {
                          if (!parts)
                              throw std::runtime_error("Use play first");
                          const int steps = a.empty() ? 120 : int(std::clamp(number(a[0]), 1.f, 10000.f));
                          parts->measure(true), parts->costs();
                          for (int i = 0; i < steps; i++)
                              playStep();
                          for (auto& c : parts->costs())
                              print("{} x {}: {:.3f} ms, worst {:.3f}", c.type, c.count, c.mean, c.worst);
                          parts->measure(performanceOpen);
                      }};
        c["step"] = {"step [n]", "Pause and advance n physics steps", 0, [this](Words a) {
                         if (!sim || (walker && !flatWalker && !needsPlayer()))
                             throw std::runtime_error("Use play first");
                         float n = a.empty() ? 1 : number(a[0]);
                         if (!(n >= 1 && n <= 10000))
                             throw std::runtime_error("Use 1 to 10000 steps");
                         paused = true;
                         paused = false;
                         for (int i = 0; i < int(n) && !paused; i++) // A stop ends it.
                             playStep();
                         paused = true, followAir();
                     }};
        c["poses"] = {"poses <file>", "Write where the objects are", 1, [this](Words a) { writePoses(a[0], level, lookStep ? framePoses : sim ? sim->matrices() : level.matrices()); }};
        c["look_back"] = {"look_back <seconds>", "Show how all was that long ago. 0: now", 1, [this](Words a) {
                              if (!recorder || recorder->empty())
                                  throw std::runtime_error("Play the game first");
                              const float ago = number(a[0]) * 60;
                              if (!(ago >= 0))
                                  throw std::runtime_error("Use 0 seconds or more");
                              lookAt(recorder->last() - std::min(size_t(ago + .5f), recorder->last() - recorder->first()));
                              print("Step {} of {}", lookStep.value_or(recorder->last()), recorder->last());
                          }};
        c["maker"] = {"maker <file>", "Open a sound or a material that was made here, with its sliders", 1, [this](Words a) { openMade(fs::absolute(std::string(a[0])).string()); }};
        c["playtest"] = {"playtest record [name] | stop | check [name]", "Record play, save it, or check that recordings still go the same way", 1, [this](Words a) {
                             if (a[0] == "record") {
                                 if (a.size() > 1)
                                     snprintf(playName, sizeof(playName), "%s", std::string(a[1]).c_str());
                                 recordPlay();
                             } else if (a[0] == "stop") {
                                 if (!playRecord)
                                     throw std::runtime_error("Nothing records");
                                 togglePlay();
                             } else if (a[0] == "check" && a.size() > 1) {
                                 const auto path = projectRoot() / "Playtests" / (std::string(a[1]) + ".play");
                                 checkPlayFile(path); // The console shows what it finds.
                             } else if (a[0] == "check")
                                 checkPlays(), print("{}", message);
                             else
                                 throw std::runtime_error("Use record, stop or check");
                         }};
        c["explore"] = {"explore [players] [minutes]", "Test players look for faults in the scene", 0, [this](Words a) {
                            if (!a.empty())
                                explorePlayers = std::clamp(int(number(a[0])), 1, 16);
                            if (a.size() > 1)
                                exploreMinutes = std::clamp(number(a[1]), 1.f, 600.f);
                            explorerOpen = true, startExploring();
                            print("{}", message);
                        }};
        c["movie"] = {"movie <seconds> [recording] [gif] | movie <file.sequence> [gif]", "Make an MP4 or a GIF of the scene from its start, of a recorded play, or of a cutscene or film", 1, [this](Words given) {
                          auto a = given;
                          movieGif = a.size() > 1 && a.back() == "gif";
                          if (movieGif)
                              a.pop_back();
                          if (const auto name = std::string(a[0]); name.ends_with(".sequence")) {
                              makeMovie(fs::path(name).stem().string(), Sequence::load(name).end, {}, name);
                              return print("{}", message);
                          }
                          makeMovie(a.size() > 1 ? std::string(a[1]) : fs::path(file).stem().string(), std::clamp(number(a[0]), .1f, 3600.f), a.size() > 1 ? projectRoot() / "Playtests" / (std::string(a[1]) + ".play") : fs::path{});
                          print("{}", message);
                      }};
        c["walk"] = {"walk", "Walk through the scene", 0, [this](Words) { walk(); }};
        c["save"] = {"save", "Save the scene", 0, [this, editing](Words) {
                         editing(), save(file);
                         print("{}", message);
                     }};
        c["undo"] = {"undo", "Undo the last change", 0, [this, editing](Words) { editing(), travel(undo, redo); }};
        c["redo"] = {"redo", "Redo", 0, [this, editing](Words) { editing(), travel(redo, undo); }};
        c["check"] = {"check", "Check all levels of the project", 0, [this](Words) {
                          startCheck();
                          print("The check runs");
                      }};
        c["compare"] = {"compare <level file>", "Show what differs between this scene and a file", 1, [this](Words a) {
                            compareWith(a[0]);
                            print("{} differences", differences.size());
                            for (auto& d : differences)
                                print("  {}", d.name);
                        }};
        c["rename"] = {"rename <new name>", "Rename the selected object. Links by name follow", 1, [this, editing](Words a) {
                           editing();
                           auto old = level;
                           level.objects.at(size_t(selected)).name = a[0];
                           tellRenamed(selected, old.objects[size_t(selected)].name);
                           history(std::move(old));
                           print("{}", message);
                       }};
        c["report"] = {"report", "Check the scene for problems", 0, [this](Words) {
                           inspectScene();
                           reportOpen = true;
                           print("{} objects, {} triangles, {} problems", level.objects.size(), report.triangles, report.problems.size());
                           for (auto& p : report.problems)
                               print("{}", p.text);
                       }};
        c["sky"] = {"sky <haze>", "Give the sun and the sky the colors of a real one for where the sun is: 2 for clear air, 10 for thick haze", 1, [this](Words a) {
                        Level next = level;
                        realSky(next, number(a[0]));
                        replace(std::move(next), selected);
                    }};
        c["white"] = {"white <color>", "Set warmth and magenta so that what has this color on the screen now, such as #d8c09a, becomes white or grey", 1, [this](Words a) {
                          const auto rgb = readColor(a[0]);
                          if (!rgb)
                              throw std::runtime_error("Give a color such as #d8c09a");
                          Level next = level;
                          const float cast = balance(next.look, *rgb);
                          replace(std::move(next), selected);
                          print("Warmth {:.2f}, magenta {:.2f}", level.look.warmth, level.look.magenta);
                          if (cast > .05f)
                              print("The color is too strong for the white balance: {:.0f}% of it is left", cast * 100);
                      }};
        c["timeline"] = {"timeline [file]", "Show what each thread did in each frame, or save it for chrome://tracing", 0, [this](Words a) { a.empty() ? void(timelineOpen = true) : saveTimeline(a[0]); }};
        c["memory"] = {"memory [rows]", "What uses the most memory", 0, [this](Words a) {
                           const auto all = memoryNow();
                           for (size_t i = 0; i < std::min(all.size(), a.empty() ? size_t(10) : size_t(std::max(number(a[0]), 1.f))); i++)
                               print("{:9} {:9} {} {}", sizeWords(all[i].bytes), all[i].card ? "card" : "computer", all[i].kind, fs::path(all[i].name).filename().string());
                           print("All of AQUA: {}", sizeWords(processBytes()));
                       }};
        c["performance"] = {"performance", "Show frame timings", 0, [this](Words) { performanceOpen = true; }};
        c["record"] = {"record [frames]", "Write frame timings to a CSV file", 0, [this](Words a) {
                           float n = a.empty() ? 600 : number(a[0]);
                           if (!(n >= 1 && n <= 100000))
                               throw std::runtime_error("Use 1 to 100000 frames");
                           startRecording(int(n));
                       }};
        c["screenshot"] = {"screenshot [name]", "Save the window as a TGA image", 0, [this](Words a) { screenshot(a.empty() ? "" : a[0]); }};
        c["cutscene"] = {"cutscene <file>", "Open a cutscene, or start a new one", 1, [this](Words a) {
                             openCut(a[0]);
                             print("{}", message);
                         }};
        c["run"] = {"run <file>", "Run the commands in a text file", 1, [this](Words a) {
                        static int depth = 0;
                        std::ifstream f(a[0]);
                        if (!f)
                            throw std::runtime_error("Cannot open " + a[0]);
                        if (depth > 4)
                            throw std::runtime_error("Command files nest too deeply");
                        depth++;
                        for (std::string row; std::getline(f, row);)
                            if (!row.empty() && row[0] != '#' && !execute(row))
                                break;
                        depth--;
                    }};
        return c;
    }
    // Runs one line. Prints the result, or an error and returns false.
    bool execute(const std::string& text) {
        std::istringstream in(text);
        std::vector<std::string> words;
        for (std::string w; in >> std::quoted(w);)
            words.push_back(w);
        if (words.empty())
            return true;
        print("> {}", text);
        commandTail = true;
        try {
            auto name = words[0];
            words.erase(words.begin());
            auto commands = commandTable();
            auto settings = settingsTable();
            if (auto it = commands.find(name); it != commands.end()) {
                if (words.size() < it->second.least)
                    throw std::runtime_error(std::string("Usage: ") + it->second.usage);
                it->second.run(words);
            } else if (auto s = settings.find(name); s != settings.end()) {
                if (!words.empty())
                    s->second.set(number(words[0]));
                print("{} = {}", name, s->second.get());
            } else
                throw std::runtime_error("Unknown command " + name + ". Type help.");
            return true;
        } catch (const std::exception& e) {
            error("command", "{}", e.what());
            return false;
        }
    }
    static std::vector<LogEntry> commandLines() {
        auto all = logHistory();
        std::erase_if(all, [](auto& e) { return e.channel != "command"; });
        return all;
    }
    struct Tip {
        std::string text, shown, help; // text: for the last word of the line. Empty: only to read.
    };
    std::vector<Tip> tips;     // For the line that is typed.
    std::string tipsFor;
    bool tipsHeld = false;     // The mouse is over them: a click takes the keyboard from the line.
    bool commandAtEnd = false; // After a click: go on after the text, without a selection.
    // What can follow: the commands and settings with this start, then those with it elsewhere, or the choices of a word that a command takes.
    std::vector<Tip> commandTips(const std::string& line) {
        std::vector<Tip> out;
        size_t start = 0, word = 0; // Of the last word, and which it is.
        bool quoted = false;
        for (size_t i = 0; i < line.size(); i++)
            if (line[i] == '"')
                quoted = !quoted;
            else if (line[i] == ' ' && !quoted) {
                word += i > start, start = i + 1;
            }
        std::string typedNow = line.substr(start);
        std::erase(typedNow, '"');
        const auto commands = commandTable();
        const auto settings = settingsTable();
        auto fits = [&](const std::string& name) { return matches(name, typedNow.c_str()) ? (matches(name.substr(0, typedNow.size()), typedNow.c_str()) ? 1 : 2) : 0; };
        if (!word) {
            if (typedNow.empty())
                return out;
            std::vector<Tip> later;
            for (auto& [name, x] : commands)
                if (int how = fits(name))
                    (how == 1 ? out : later).push_back({name, x.usage, x.help});
            for (auto& [name, x] : settings)
                if (int how = fits(name))
                    (how == 1 ? out : later).push_back({name, std::format("{} = {}", name, x.get()), x.help});
            out.insert(out.end(), later.begin(), later.end());
            return out;
        }
        const auto name = line.substr(0, line.find(' '));
        if (auto s = settings.find(name); s != settings.end())
            return {{"", std::format("{} = {}", name, s->second.get()), s->second.help}};
        const auto c = commands.find(name);
        if (c == commands.end())
            return out;
        out.push_back({"", c->second.usage, c->second.help});
        std::string takes; // This word in the usage: between < and >, or [ and ].
        const std::string usage = c->second.usage;
        size_t at = 0;
        for (size_t k = 0; k < word && at != usage.npos; k++)
            if (at = usage.find_first_of("<[", at); at != usage.npos) {
                const size_t end = usage.find(usage[at] == '<' ? '>' : ']', at);
                takes = usage.substr(at + 1, end - at - 1), at = end;
            }
        if (at == usage.npos || takes.find(' ') != std::string::npos)
            return out;
        std::set<std::string> choices;
        std::istringstream options(takes);
        const bool several = takes.find('|') != std::string::npos;
        for (std::string one; std::getline(options, one, '|');)
            if (one == "object" || (one == "name" && (name == "select" || name == "parent" || name == "joint")))
                for (auto& o : level.objects)
                    choices.insert(o.name);
            else if (one == "type")
                for (auto& t : componentTypes())
                    choices.insert(t.name);
            else if (several && one != "name" && one != "file" && one != "percent" && one != "number" && one.find('-') == std::string::npos && one.find(':') == std::string::npos)
                choices.insert(one);
        for (int how : {1, 2})
            for (auto& one : choices)
                if (one != typedNow && fits(one) == how)
                    out.push_back({(one.find(' ') != std::string::npos) ? '"' + one + '"' : one, one, ""});
        return out;
    }
    void takeTip(const Tip& tip) {
        std::string line = commandText;
        size_t start = 0;
        bool quoted = false;
        for (size_t i = 0; i < line.size(); i++)
            if (line[i] == '"')
                quoted = !quoted;
            else if (line[i] == ' ' && !quoted)
                start = i + 1;
        snprintf(commandText, sizeof(commandText), "%s%s ", line.substr(0, start).c_str(), tip.text.c_str());
        focusCommand = commandAtEnd = true;
    }
    void commandTipList(ImVec2 below, float width) { // Above the line.
        constexpr size_t most = 8;
        const float s = scaleFactor();
        ui::SetNextWindowPos({below.x, below.y - 4 * s}, ImGuiCond_Always, {0, 1});
        ui::SetNextWindowSizeConstraints({width, 0}, {width, FLT_MAX});
        if (ui::Begin("##command tips", nullptr, ImGuiWindowFlags_Tooltip | ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoDocking | ImGuiWindowFlags_AlwaysAutoResize)) {
            auto* d = ui::GetWindowDrawList();
            for (size_t i = 0; i < std::min(tips.size(), most); i++) {
                const auto p = ui::GetCursorScreenPos();
                const float room = ui::GetContentRegionAvail().x;
                ui::PushID(int(i));
                if (tips[i].text.empty())
                    ui::Dummy({room, ui::GetTextLineHeight()});
                else if (ui::Selectable("##tip", false, ImGuiSelectableFlags_SelectOnClick))
                    takeTip(Tip(tips[i]));
                ui::PopID();
                check.mark("tip " + tips[i].text);
                ui::PushFont(host::uiMono(), 14);
                const float wide = ui::CalcTextSize(tips[i].shown.c_str()).x;
                ui::RenderTextEllipsis(d, p, {p.x + room, p.y + ui::GetTextLineHeight()}, p.x + room, tips[i].shown.c_str(), nullptr, nullptr);
                ui::PopFont();
                if (const float left = p.x + std::max(wide + 16 * s, room * .4f); left < p.x + room && !tips[i].help.empty()) {
                    ui::PushStyleColor(ImGuiCol_Text, ui::GetStyleColorVec4(ImGuiCol_TextDisabled));
                    ui::RenderTextEllipsis(d, {left, p.y}, {p.x + room, p.y + ui::GetTextLineHeight()}, p.x + room, tips[i].help.c_str(), nullptr, nullptr);
                    ui::PopStyleColor();
                }
            }
            if (tips.size() > most)
                ui::TextDisabled("%d more", int(tips.size() - most));
            tipsHeld = ui::IsWindowHovered();
        }
        ui::End();
    }
    static int commandEdit(ImGuiInputTextCallbackData* data) {
        auto& s = *static_cast<Studio*>(data->UserData);
        if (data->EventFlag == ImGuiInputTextFlags_CallbackAlways) {
            if (std::exchange(s.commandAtEnd, false))
                data->CursorPos = data->SelectionStart = data->SelectionEnd = data->BufTextLen;
            return 0;
        }
        auto put = [&](const std::string& text) {
            data->DeleteChars(0, data->BufTextLen);
            data->InsertChars(0, text.c_str());
        };
        if (data->EventFlag == ImGuiInputTextFlags_CallbackHistory && !s.typed.empty()) {
            // From ETEngine, DebugConsole::TextCallback, MIT License, Copyright (c) 2020 Leah Lindner. See Docs/Borrowed-code.md.
            const int last = int(s.typed.size()) - 1, before = s.recall;
            if (data->EventKey == ImGuiKey_UpArrow) {
                if (s.recall < 0)
                    s.begun.assign(data->Buf, size_t(data->BufTextLen));
                s.recall = s.recall < 0 ? last : std::max(0, s.recall - 1);
            } else if (s.recall >= 0)
                s.recall = s.recall == last ? -1 : s.recall + 1;
            if (s.recall != before)
                put(s.recall < 0 ? s.begun : s.typed[size_t(s.recall)]);
        } else if (data->EventFlag == ImGuiInputTextFlags_CallbackCompletion) {
            std::string start(data->Buf, data->BufTextLen), common;
            if (start.find(' ') != std::string::npos) { // A word that the command takes. The list shows them.
                const auto all = s.commandTips(start);
                if (const auto first = std::ranges::find_if(all, [](auto& t) { return !t.text.empty(); }); first != all.end()) {
                    snprintf(s.commandText, sizeof(s.commandText), "%s", start.c_str());
                    s.takeTip(*first);
                    put(s.commandText);
                }
                return 0;
            }
            std::vector<std::string> fits;
            for (auto& [name, x] : s.commandTable())
                if (name.starts_with(start))
                    fits.push_back(name);
            for (auto& [name, x] : s.settingsTable())
                if (name.starts_with(start))
                    fits.push_back(name);
            if (fits.empty())
                return 0;
            common = fits[0];
            for (auto& f : fits)
                while (!f.starts_with(common))
                    common.pop_back();
            if (fits.size() == 1)
                common += " ";
            else {
                std::string all;
                for (auto& f : fits)
                    all += f + "  ";
                print("{}", all);
                s.commandTail = true;
            }
            put(common);
        }
        return 0;
    }
    void commandPanel() {
        if (!commandOpen)
            return;
        float s = scaleFactor();
        openBeside("Console");
        ui::SetNextWindowSize({520 * s, 260 * s}, ImGuiCond_FirstUseEver);
        if (ui::Begin("Command line", &commandOpen)) {
            auto lines = commandLines();
            cleared = std::min(cleared, lines.size()); // The log drops its oldest lines.
            ui::BeginChild("Output", {0, -ui::GetFrameHeightWithSpacing()});
            ui::PushFont(host::uiMono(), 14);
            ui::PushTextWrapPos(0);
            if (lines.size() == cleared)
                ui::TextDisabled("Type help and press Enter. Tab completes a word.");
            for (size_t i = cleared; i < lines.size(); i++)
                ui::TextColored(rgb(lines[i].severity == Severity::Error ? 0xff7066 : lines[i].text.starts_with("> ") ? 0xe4eaf2 : 0xa1afbf), "%s", lines[i].text.c_str());
            ui::PopTextWrapPos();
            ui::PopFont();
            if (std::exchange(commandTail, false))
                ui::SetScrollHereY(1);
            ui::EndChild();
            if (std::exchange(focusCommand, false))
                ui::SetKeyboardFocusHere();
            ui::SetNextItemWidth(-1);
            const auto corner = ui::GetCursorScreenPos();
            const float width = ui::GetContentRegionAvail().x;
            if (searchBox("##line", "Command", commandText, sizeof(commandText),
                          ImGuiInputTextFlags_EnterReturnsTrue | ImGuiInputTextFlags_CallbackHistory | ImGuiInputTextFlags_CallbackCompletion | ImGuiInputTextFlags_CallbackAlways, "terminal", commandEdit)) {
                std::string text = commandText;
                commandText[0] = 0;
                recall = -1;
                focusCommand = true;
                if (!text.empty()) {
                    typed.push_back(text);
                    pendingCommand = text; // Runs outside this window, like a menu action.
                }
            }
            check.mark("command line");
            if (tipsFor != commandText)
                tips = commandTips(tipsFor = commandText);
            if (!tips.empty() && (ui::IsItemActive() || focusCommand || std::exchange(tipsHeld, false)))
                commandTipList(corner, width);
        }
        ui::End();
        if (!pendingCommand.empty())
            execute(std::exchange(pendingCommand, {}));
    }
    std::string pendingCommand, startupCommands; // startupCommands: the --run file.
    std::string laterCommands; // The --then file, for tests: runs laterIn frames after --run, and play goes in fixed steps.
    int laterIn = 0;
    void openCommands() {
        commandOpen = focusCommand = true;
    }
    void screenshot(std::string name) {
        if (name.find_first_of("/\\:*?\"<>|") != name.npos)
            throw std::runtime_error("Use a file name without a folder");
        auto folder = engineRoot / "Screenshots";
        fs::create_directories(folder);
        if (name.empty())
            for (int i = 1; fs::exists(folder / ((name = std::format("shot-{:03}", i)) + ".tga")); i++) {
            }
        bgfx::requestScreenShot(BGFX_INVALID_HANDLE, (folder / name).string().c_str()); // Adds .tga.
        message = "Saved Screenshots/" + name + ".tga";
        info("studio", "{}", message);
    }

    // --- Performance.
    std::array<float, 240> frameTimes{}, gpuTimes{}, renderWaits{}, submitWaits{};
    int frameAt = 0;
    std::ofstream recording;
    int recordingLeft = 0;
    void startRecording(int frames) {
        auto path = engineRoot / "Studio.performance.csv";
        recording = std::ofstream(path);
        recording << "frame_ms,gpu_ms,draws,objects,culled,wait_render_ms,wait_submit_ms\n";
        if (!recording)
            throw std::runtime_error("Cannot write " + path.string());
        recordingLeft = frames;
        print("Recording {} frames to {}", frames, path.string());
    }
    void measure() { // Once per frame.
        auto* s = bgfx::getStats();
        float cpu = float(timer.delta() * 1000);
        float gpuMs = s->gpuTimerFreq > 0 && s->gpuTimeEnd > s->gpuTimeBegin ? float(double(s->gpuTimeEnd - s->gpuTimeBegin) * 1000 / double(s->gpuTimerFreq)) : 0;
        frameTimes[frameAt] = cpu;
        gpuTimes[frameAt] = gpuMs;
        const float renderWait = renderWaits[frameAt] = float(double(s->waitRender) * 1000 / double(s->cpuTimerFreq));
        const float submitWait = submitWaits[frameAt] = float(double(s->waitSubmit) * 1000 / double(s->cpuTimerFreq));
        frameAt = (frameAt + 1) % int(frameTimes.size());
        if (recordingLeft > 0) {
            recording << cpu << "," << gpuMs << "," << stats.draws << "," << stats.objects << "," << stats.culled << "," << renderWait << "," << submitWait << "\n";
            if (--recordingLeft == 0) {
                recording.close();
                print("Recording finished");
            }
        }
        uint32_t wanted = performanceOpen || timelineOpen ? debug | BGFX_DEBUG_PROFILER : debug & ~uint32_t(BGFX_DEBUG_PROFILER);
        if (wanted != debug)
            bgfx::setDebug(debug = wanted); // GPU times for each pass cost a little, so only while shown.
    }
    void performancePanel() {
        if (!performanceOpen)
            return;
        float s = scaleFactor();
        openBeside("Inspector");
        ui::SetNextWindowSize({380 * s, 470 * s}, ImGuiCond_FirstUseEver);
        if (ui::Begin("Performance", &performanceOpen)) {
            auto graph = [&](const char* id, const char* name, const std::array<float, 240>& values, unsigned color) {
                float sum = 0, worst = 0;
                int n = 0;
                for (float v : values)
                    if (v > 0)
                        sum += v, worst = std::max(worst, v), n++;
                ui::TextUnformatted(name);
                const auto text = n ? std::format("{:.2f} ms, worst {:.2f}", sum / n, worst) : std::string("not reported");
                atRight(ui::CalcTextSize(text.c_str()).x);
                ui::TextUnformatted(text.c_str());
                ui::PushStyleColor(ImGuiCol_PlotLines, rgb(color));
                ui::PlotLines(id, values.data(), int(values.size()), frameAt, nullptr, 0, std::max(worst, 1.f), {-1, 40 * s});
                ui::PopStyleColor();
            };
            auto* b = bgfx::getStats();
            if (section("Frame", true)) {
                graph("##cpu", "Frame", frameTimes, 0x63e1cf);
                graph("##gpu", "GPU", gpuTimes, 0xffcb76);
                auto mean = [](const std::array<float, 240>& values) { return std::accumulate(values.begin(), values.end(), 0.f) / float(values.size()); };
                hint(std::format("Main thread waits {:.2f} ms, render thread waits {:.2f} ms", mean(renderWaits), mean(submitWaits)));
                ui::SetItemTooltip("Turn VSync off first.\nThe main thread waits and GPU time is near the frame time: the graphics card is the limit.\nThe render thread waits and GPU time is far below the frame time: the CPU is the limit.");
                hint(std::format("{} draws, {} triangles, {} objects, {} culled, {} impostors", b->numDraw, b->numPrims[bgfx::Topology::TriList], stats.objects, stats.culled, stats.impostors));
                if (stats.plants)
                    hint(std::format("The graphics card picks from {} plants", stats.plants));
                hint(std::format("{} passes, {} targets, {} textures, {} buffers", stats.passes, stats.targets, b->numTextures, b->numVertexBuffers));
                if (recordingLeft > 0)
                    ui::TextDisabled("Recording: %d frames left", recordingLeft);
                else if (button("Record 600 frames", "chart", Look::Filled, ui::GetContentRegionAvail().x / s))
                    attempt([this] { startRecording(600); });
                check.mark("record");
            }
            if (section("Level of detail", true)) {
                slider("##detail", &detailError, 0, 100, "LOD error  %.2f px", ImGuiSliderFlags_Logarithmic | ImGuiSliderFlags_AlwaysClamp);
                check.mark("LOD error");
                ui::SetItemTooltip("Drag left for more detail. Higher values simplify meshes sooner.\nCtrl-click to enter a value.");
                slider("##textureQuality", &textureQuality, 0, int(std::size(textureQualities)) - 1, (std::string("Texture quality  ") + textureQualities[textureQuality].name).c_str(), ImGuiSliderFlags_AlwaysClamp);
                ui::SetItemTooltip("The largest size of textures: 512, 1024, 2048 or 4096 pixels.\nFar from the camera, smaller ones are loaded.");
                slider("##textureMemory", &textureMemory, 0, 4096, textureMemory ? "Texture memory  %d MB" : "Texture memory  Automatic", ImGuiSliderFlags_AlwaysClamp);
                check.mark("texture memory");
                ui::SetItemTooltip("The pictures of materials stay below this. Those that show least get smaller first.\nAutomatic: half of the memory of the graphics card.");
                slider("##fullTextures", &textureDistance, 0, 200, textureDistance > 0 ? "Full textures  %.1f m" : "Full textures  Automatic", ImGuiSliderFlags_AlwaysClamp);
                check.mark("full textures");
                ui::SetItemTooltip("Use full-resolution textures within this distance. 0 m = automatic.\nLong distances can cause shimmer. Ctrl-click to type meters.");
                if (ui::Button("Full detail"))
                    detailError = 0;
                ui::SameLine();
                if (flatButton("Back to normal"))
                    detailError = 1, textureDistance = 0, textureQuality = normalTextures, textureMemory = 0;
                check.mark("auto textures");
                ui::SetItemTooltip("LOD error 1 px, automatic textures");
            }
            const bool levelsOpen = section("Graphics levels");
            check.mark("graphics levels");
            if (levelsOpen) { // As the player of a game sees it. Not saved with the level.
                for (auto& o : graphicsOptions) {
                    int& now = graphics.*o.value;
                    slider((std::string("##graphics ") + o.key).c_str(), &now, 0, o.highest(), (std::string(o.label) + "  " + o.levels[now]).c_str(), ImGuiSliderFlags_AlwaysClamp);
                    ui::SetItemTooltip("%s: %s", o.label, o.help);
                }
                if (flatButton("Back to normal##graphics"))
                    graphics = {};
            }
            int maximum = 0;
            for (auto& o : level.objects)
                if (o.terrain)
                    maximum = std::max(maximum, int(o.terrain->plants.size()));
            if (maximum && section("Vegetation", true)) {
                int count = std::min(plantLimit, maximum);
                if (slider("##plantLimit", &count, 0, maximum, "Plants  %d", ImGuiSliderFlags_AlwaysClamp))
                    plantLimit = count == maximum ? int(Terrain::mostPlants) : count;
                check.mark("plant limit");
                ui::SetItemTooltip("The most plants of each terrain, before culling. Ctrl-click to type an exact count. Saved placements stay unchanged.");
            }
            if (gpu->hasGrass() && section("Grass", true)) {
                slider("##density", &grass.density, 0, 100, "Density  %d %%", ImGuiSliderFlags_AlwaysClamp);
                check.mark("grass density");
                slider("##height", &grass.height, .25f, 3, "Height  %.2f x", ImGuiSliderFlags_AlwaysClamp);
                check.mark("grass height");
                slider("##width", &grass.width, .25f, 3, "Width  %.2f x", ImGuiSliderFlags_AlwaysClamp);
                check.mark("grass width");
                if (ui::Button("Reset grass"))
                    grass = {};
                check.mark("reset grass");
            }
            if (b->gpuTimerFreq > 0 && section("GPU passes", true) && ui::BeginTable("passes", 2, ImGuiTableFlags_RowBg)) {
                ui::TableSetupColumn("Pass", ImGuiTableColumnFlags_WidthStretch);
                ui::TableSetupColumn("ms", ImGuiTableColumnFlags_WidthFixed, 60 * s);
                tableHead();
                for (int i = 0; i < b->numViewStats; i++) {
                    auto& v = b->viewStats[i];
                    ui::TableNextRow();
                    ui::TableNextColumn();
                    ui::TextUnformatted(v.name[0] ? v.name : "Unnamed");
                    ui::TableNextColumn();
                    ui::Text("%.3f", double(v.gpuTimeEnd - v.gpuTimeBegin) * 1000 / double(b->gpuTimerFreq));
                }
                ui::EndTable();
            }
            if (section("Scripts in play"))
                scriptCosts();
            else if (parts)
                parts->measure(false);
            check.mark("script costs");
            if (section("CPU sections", true) && ui::BeginTable("sections", 3, ImGuiTableFlags_RowBg)) {
                ui::TableSetupColumn("Section", ImGuiTableColumnFlags_WidthStretch);
                ui::TableSetupColumn("ms", ImGuiTableColumnFlags_WidthFixed, 60 * s);
                ui::TableSetupColumn("Calls", ImGuiTableColumnFlags_WidthFixed, 45 * s);
                tableHead();
                for (auto& sample : profileResults()) {
                    ui::TableNextRow();
                    ui::TableNextColumn();
                    ui::TextUnformatted(sample.name.c_str());
                    ui::TableNextColumn();
                    ui::Text("%.3f", sample.milliseconds);
                    ui::TableNextColumn();
                    ui::Text("%u", sample.calls);
                }
                ui::EndTable();
            }
        }
        ui::End();
    }

    // --- Scene report.
    struct Report {
        struct Row {
            std::string model;
            size_t uses, triangles;
        };
        struct Problem {
            std::string text;
            int object; // -1: not about one object.
        };
        std::vector<Row> rows; // Most triangles in total first.
        std::vector<Problem> problems;
        size_t triangles = 0, textures = 0, bodies = 0;
    } report;
    void inspectScene() {
        report = {};
        std::map<std::string, size_t> uses;
        std::set<std::string> textures;
        std::map<std::string, int> places;
        auto poses = level.matrices();
        auto failed = gpu->failures();
        std::vector<bool> parents(level.objects.size());
        for (auto& o : level.objects)
            if (o.parent >= 0)
                parents[o.parent] = true;
        auto problem = [&](int i, const std::string& what) {
            report.problems.push_back({level.objects[i].name + ": " + what, i});
        };
        for (int i = 0; i < int(level.objects.size()); i++) {
            auto& o = level.objects[i];
            auto& p = poses[i].m;
            report.bodies += o.body != Body::None;
            if (o.model.empty()) {
                if (!parents[i])
                    problem(i, "an empty group");
                continue;
            }
            uses[o.model]++;
            if (o.body != Body::None && o.collider != Collider::Auto)
                if (auto& e = outline(o, true).error; !e.empty())
                    problem(i, e);
            if (failed.contains(o.model))
                problem(i, "the model did not load");
            for (auto* key : {&o.material.texture, &o.material.surface, &o.material.normal, &o.material.occlusion, &o.material.emission})
                if (!key->empty()) {
                    textures.insert(*key);
                    if (failed.contains(*key))
                        problem(i, "a texture did not load");
                }
            if (!o.materialFile.empty() && !fs::exists(o.materialFile))
                problem(i, "the material file is missing");
            if (!o.physicsFile.empty() && !fs::exists(o.physicsFile))
                problem(i, "the physics material file is missing");
            if (!o.prefab.empty() && !fs::exists(o.prefab))
                problem(i, "the prefab file is missing");
            if (p[13] < -500)
                problem(i, "far below the scene");
            auto place = o.model;
            for (int k = 0; k < 16; k++)
                place += std::format(" {:.3f}", p[k]);
            if (auto [it, fresh] = places.try_emplace(place, i); !fresh)
                problem(i, "in the same place as " + level.objects[it->second].name);
        }
        for (size_t i = 0; i < level.lights.size(); i++)
            if (level.lights[i].intensity <= 0)
                report.problems.push_back({std::format("Light {}: has no intensity", i + 1), -1});
        for (auto& [model, n] : uses) {
            auto info = gpu->mesh(model);
            size_t each = info ? info->triangles : 0;
            if (model == "@terrain") { // They can differ in size: the mean.
                for (auto& o : level.objects)
                    each += o.terrain ? meshOf(o)->triangles : 0;
                each /= n;
            }
            report.rows.push_back({model, n, each});
            report.triangles += each * n;
        }
        std::sort(report.rows.begin(), report.rows.end(), [](auto& a, auto& b) { return a.uses * a.triangles > b.uses * b.triangles; });
        report.textures = textures.size();
    }
    static std::string spaced(size_t n) { // 2 100 000
        auto text = std::to_string(n);
        for (int at = int(text.size()) - 3; at > 0; at -= 3)
            text.insert(size_t(at), " ");
        return text;
    }
    void reportPanel() {
        if (!reportOpen)
            return;
        float s = scaleFactor();
        openBeside("Inspector");
        ui::SetNextWindowSize({420 * s, 400 * s}, ImGuiCond_FirstUseEver);
        if (ui::Begin("Scene report", &reportOpen)) {
            if (section("Contents", true)) {
                if (ui::BeginTable("contents", 2, ImGuiTableFlags_RowBg)) {
                    for (auto& [name, value] : {std::pair{"Objects", spaced(level.objects.size())}, {"Triangles", spaced(report.triangles)}, {"Textures", spaced(report.textures)},
                                                {"Bodies", spaced(report.bodies)}, {"Lights", std::format("{} of 128", level.lights.size())}}) {
                        ui::TableNextRow();
                        ui::TableNextColumn();
                        ui::TextUnformatted(name);
                        ui::TableNextColumn();
                        ui::TextUnformatted(value.c_str());
                    }
                    ui::EndTable();
                }
                if (button("Check again", "rotate", Look::Filled, ui::GetContentRegionAvail().x / s))
                    inspectScene();
            }
            if (section(std::format("Problems ({})###Problems", report.problems.size()).c_str(), true)) {
                for (size_t i = 0; i < report.problems.size(); i++) {
                    auto& p = report.problems[i];
                    ui::PushID(int(i));
                    if (listRow("##problem", false, 45 * s) && p.object >= 0 && p.object < int(level.objects.size())) {
                        select(p.object);
                        focus();
                    }
                    ui::SetItemTooltip("%s", p.text.c_str());
                    if (ui::IsItemVisible()) {
                        const auto a = ui::GetItemRectMin(), z = ui::GetItemRectMax();
                        const auto cut = p.text.rfind(": ");
                        const bool bad = p.text.ends_with("did not load") || p.text.ends_with("is missing");
                        auto* d = ui::GetWindowDrawList();
                        d->PushClipRect(a, {z.x - 24 * s, z.y}, true);
                        icon(d, {a.x + 15 * s, a.y + 14 * s}, "warning", ui::GetColorU32(rgb(bad ? 0xff7066 : 0xffcb76)), 14 * s);
                        d->AddText({a.x + 30 * s, a.y + 6 * s}, ui::GetColorU32(ImGuiCol_Text), p.text.c_str(), p.text.c_str() + (cut == std::string::npos ? p.text.size() : cut));
                        if (cut != std::string::npos)
                            d->AddText(nullptr, ui::GetFontSize() * 11 / 13, {a.x + 30 * s, a.y + 25 * s}, ui::GetColorU32(ImGuiCol_TextDisabled), p.text.c_str() + cut + 2);
                        d->PopClipRect();
                        icon(d, {z.x - 13 * s, a.y + 14 * s}, "right", ui::GetColorU32(ImGuiCol_Text), 12 * s);
                    }
                    ui::PopID();
                }
                hint(report.problems.empty() ? "None found." : "Click a problem to select the object.");
            }
            if (section("Models", true) && ui::BeginTable("models", 3, ImGuiTableFlags_RowBg)) {
                ui::TableSetupColumn("Model", ImGuiTableColumnFlags_WidthStretch);
                ui::TableSetupColumn("Uses", ImGuiTableColumnFlags_WidthFixed, 45 * s);
                ui::TableSetupColumn("Triangles", ImGuiTableColumnFlags_WidthFixed, 80 * s);
                tableHead();
                for (auto& row : report.rows) {
                    ui::TableNextRow();
                    ui::TableNextColumn();
                    ui::TextUnformatted(row.model[0] == '@' ? row.model.c_str() + 1 : fs::path(row.model).filename().string().c_str());
                    ui::TableNextColumn();
                    ui::Text("%zu", row.uses);
                    ui::TableNextColumn();
                    ui::TextUnformatted(spaced(row.uses * row.triangles).c_str());
                }
                ui::EndTable();
            }
        }
        ui::End();
    }

    void overlayItems() {
        ui::MenuItem("Floor grid", nullptr, &showGrid);
        ui::MenuItem("Colliders", nullptr, &showColliders);
        ui::MenuItem("Joints", nullptr, &showJoints);
        ui::MenuItem("Outline of the selection", nullptr, &showOutline);
        ui::MenuItem("Bounding boxes", nullptr, &showBounds);
        ui::MenuItem("Walkable floor and routes", nullptr, &showWalkable);
        ui::MenuItem("What characters see and know", nullptr, &showMinds);
        ui::MenuItem("Regions", nullptr, &showRegions);
        check.mark("overlay regions");
        ui::SetItemTooltip("What each Region loads, as boxes, and how near the player must be");
        ui::MenuItem("Lights", nullptr, &showLights);
        ui::MenuItem("Names", nullptr, &showNames);
        ui::MenuItem("Cube of directions", nullptr, &showCube);
        ui::MenuItem("Notices", nullptr, &showNotices);
        ui::SetItemTooltip("Each new message shows for a moment over the view");
        ui::MenuItem("Time and weather", nullptr, &showAir);
        ui::SetItemTooltip("The hour of Day and the rain or snow of Weather, as play begins");
    }
    void developerMenu() {
        if (flatButton("Developer"))
            ui::OpenPopup("Developer menu");
        check.mark("developer");
        std::function<void()> run;
        if (Menu menu("Developer menu"); menu) {
            if (ui::MenuItem("Command line", keyFor("commands").c_str(), commandOpen))
                commandOpen ? void(commandOpen = false) : openCommands();
            check.mark("open command line");
            if (ui::MenuItem("Timeline", nullptr, timelineOpen))
                timelineOpen = !timelineOpen;
            check.mark("timeline");
            if (ui::MenuItem("Performance", keyFor("performance").c_str(), performanceOpen))
                performanceOpen = !performanceOpen;
            check.mark("open performance");
            if (ui::MenuItem("Scene report", nullptr, reportOpen))
                run = [this] {
                    inspectScene();
                    reportOpen = !reportOpen;
                };
            check.mark("open report");
            if (ui::MenuItem("Check the project", nullptr, checkOpen))
                checkOpen = !checkOpen;
            check.mark("open check");
            if (ui::MenuItem("Compare scenes", nullptr, compareOpen))
                compareOpen = !compareOpen;
            check.mark("open compare");
            if (ui::MenuItem("Recorded play", nullptr, playtestOpen))
                playtestOpen = !playtestOpen;
            check.mark("recorded play");
            if (ui::MenuItem("Test players", nullptr, explorerOpen))
                explorerOpen = !explorerOpen;
            check.mark("test players");
            if (ui::MenuItem("Take screenshot"))
                run = [this] { screenshot(""); };
            ui::Separator();
            if (Menu inner("Render view", Menu::Inside); inner) {
                for (int i = 0; i < int(std::size(viewNames)); i++)
                    if (ui::MenuItem(viewNames[i], nullptr, renderView == i))
                        renderView = i;
            }
            if (Menu inner("Overlays", Menu::Inside); inner) {
                overlayItems();
            }
            if (Menu inner("Simulation speed", Menu::Inside); inner) {
                for (float speed : {.1f, .25f, .5f, 1.f, 2.f, 4.f})
                    if (ui::MenuItem(std::format("{}x", speed).c_str(), nullptr, timeScale == speed))
                        timeScale = speed;
            }
            ui::Separator();
            if (ui::MenuItem(walker ? "Stop walking" : "Walk in scene", walker ? "Esc" : nullptr))
                run = [this] { walker ? togglePlay() : walk(); };
            check.mark("walk");
        }
        attempt(run);
    }
    void developerPanels() {
        if (!startupCommands.empty() && (automated || !gpu->pending())) {
            auto path = std::exchange(startupCommands, {});
            attempt([&] {
                gpu->prepare(level, jobs); // Automated runs: the result must not depend on loading time.
                commandTable().at("run").run({path});
            });
        } else if (startupCommands.empty() && !laterCommands.empty() && --laterIn <= 0) {
            auto path = std::exchange(laterCommands, {});
            attempt([&] { commandTable().at("run").run({path}); });
        }
        measure();
        commandPanel();
        performancePanel();
        reportPanel();
    }
