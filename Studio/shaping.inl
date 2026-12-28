    // The component HandShape in the 3D view: choose corners, edges or faces, move them with the gizmo, and use tools on them.
    int shaping = -1;     // The object. -1: nothing.
    int shapeMode = 2;    // Corners, edges, faces.
    float shapeStep = .5f; // Meters, for the tools.
    std::set<int> shapeCorners, shapeFaces;
    std::set<HandShape::Edge> shapeEdges;
    std::string shapeSeen; // The text that the choice is for.
    HandShape shapeStart; // Of a drag, with its gizmo then and now.
    Matrix shapeFrom, shapeNow;
    std::optional<ImVec2> shapeBox;
    std::set<int> shapeCornersWere, shapeFacesWere; // With Ctrl or Shift, what a box adds to.
    std::set<HandShape::Edge> shapeEdgesWere;
    static Component* handShapeOf(Object& o) {
        const auto it = std::ranges::find(o.components, "HandShape", &Component::type);
        return it == o.components.end() ? nullptr : &*it;
    }
    void clearShapeChoice() { shapeCorners.clear(), shapeEdges.clear(), shapeFaces.clear(); }
    void startShaping(int object) {
        auto& o = level.objects.at(size_t(object));
        if (!handShapeOf(o) || HandShape::part(o) > 0)
            throw std::runtime_error("Select an object with a HandShape first");
        HandShape::of(o); // Throws when the model cannot be changed.
        finishShapeEdit();
        clearShapeChoice();
        shaping = object, shapeSeen = handShapeOf(o)->text;
        tool = 1;
    }
    void addHandShape(int parent = -1) {
        add("@box", parent);
        auto& o = level.objects[size_t(selected)];
        o.name = "Shape";
        if (parent < 0)
            o.body = Body::Fixed;
        o.components.push_back({.type = "HandShape", .values = {{"part", 0.f}, {"tile", 1.f}}});
        startShaping(selected);
    }
    static Vec3 sizeOf(const Matrix& m) {
        auto of = [&](int k) { return std::max(length(Vec3{m.m[4 * k], m.m[4 * k + 1], m.m[4 * k + 2]}), 1e-6f); };
        return {of(0), of(1), of(2)};
    }
    void keepShape(const HandShape& shape) { handShapeOf(level.objects[size_t(shaping)])->text = shapeSeen = shape.text(); }
    template <typename Tool> void useShapeTool(Tool use) { // In meters. Throws, and changes nothing, when it does not fit.
        const auto size = sizeOf(level.matrices()[size_t(shaping)]);
        auto shape = HandShape::of(level.objects[size_t(shaping)])->scaled(size);
        use(shape);
        auto old = level;
        keepShape(shape.scaled({1 / size.x, 1 / size.y, 1 / size.z}));
        history(std::move(old));
    }
    std::set<int> shapeMoves(const HandShape& shape) const { // The corners that go with the choice.
        if (shapeMode == 0)
            return shapeCorners;
        if (shapeMode == 2)
            return shape.cornersOf(shapeFaces);
        std::set<int> out;
        for (auto& e : shapeEdges)
            out.insert(e.first), out.insert(e.second);
        return out;
    }
    static constexpr float sharpBend = 40; // Degrees. Edges with more keep their place when a shape gets softer.
    void shapeTool(const std::string& name, float amount) {
        if (shaping < 0)
            throw std::runtime_error("Edit a shape first");
        const auto corners = shapeCorners, faces = shapeFaces;
        const auto edges = shapeEdges;
        if (name == "pull")
            return useShapeTool([&](auto& s) { s.pullOut(faces, amount); });
        if (name == "inset")
            return useShapeTool([&](auto& s) { s.inset(faces, amount); });
        if (name == "smooth" || name == "flat")
            return useShapeTool([&](auto& s) {
                for (int f : faces)
                    s.faces.at(size_t(f)).smooth = name == "smooth";
            });
        if (name == "ring") {
            if (edges.empty())
                throw std::runtime_error("Choose an edge first");
            std::set<HandShape::Edge> made;
            useShapeTool([&](auto& s) { made = s.cutRing(*edges.begin()); });
            clearShapeChoice(), shapeEdges = made;
            return;
        }
        if (name == "bevel")
            useShapeTool([&](auto& s) { s.bevel(edges, amount); });
        else if (name == "round")
            useShapeTool([](auto& s) { s.subdivide(); });
        else if (name == "soften")
            useShapeTool([&](auto& s) { s.subdivide(amount); });
        else if (name == "fill")
            useShapeTool([&](auto& s) { s.fill(edges); });
        else if (name == "join")
            useShapeTool([&](auto& s) { s.join(shapeMoves(s)); });
        else if (name == "bridge")
            useShapeTool([&](auto& s) {
                if (shapeMode == 2 && faces.size() == 2)
                    s.bridge(*faces.begin(), *faces.rbegin());
                else if (shapeMode == 1 && edges.size() == 2)
                    s.bridge(*edges.begin(), *edges.rbegin());
                else
                    throw std::runtime_error("Choose two faces, or two edges at holes");
            });
        else if (name == "delete")
            useShapeTool([&](auto& s) { shapeMode == 0 ? s.removePoints(corners) : shapeMode == 1 ? s.removeEdges(edges) : s.remove(faces); });
        else
            throw std::runtime_error("There is no such tool: " + name);
        clearShapeChoice(); // The numbers are others now.
    }
    void shapeMaterial(int part) { // -1: a new one.
        if (shapeFaces.empty())
            throw std::runtime_error("Choose a face first");
        auto old = level;
        if (part < 0) {
            part = 1;
            for (auto& o : level.objects)
                if (o.parent == shaping)
                    part = std::max(part, HandShape::part(o) + 1);
            Object o;
            o.name = std::format("Material {}", part), o.model = "@box", o.parent = shaping, o.material = level.objects[size_t(shaping)].material;
            o.components = {{.type = "HandShape", .values = {{"part", float(part)}}}};
            o.material.color = std::array{0xc9704au, 0x5a86c9u, 0x6fae5cu, 0xd0b04cu}[size_t(part - 1) % 4];
            level.objects.push_back(std::move(o));
        }
        auto shape = *HandShape::of(level.objects[size_t(shaping)]);
        for (int f : shapeFaces)
            shape.faces.at(size_t(f)).part = part;
        keepShape(shape);
        history(std::move(old));
    }
    std::string shapeNumbers() const {
        auto& o = level.objects[size_t(shaping)];
        const auto shape = HandShape::of(o)->scaled(sizeOf(level.matrices()[size_t(shaping)]));
        return std::format("{} corners, {} edges, {} faces, {}", shape.points.size(), shape.edges().size(), shape.faces.size(), shape.closed() ? std::format("{:.2f} m3", shape.volume()) : "open");
    }
    void shapeWindow(const HandShape& shape) {
        const float s = scaleFactor();
        ui::SetNextWindowPos({vx + 9, vy + 9});
        ui::SetNextWindowBgAlpha(.94f);
        ui::SetNextWindowSize({236 * s, 0});
        std::function<void()> run;
        if (ui::Begin("##shaping", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoDocking | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoFocusOnAppearing)) {
            static constexpr const char* modes[]{"Corners", "Edges", "Faces"};
            for (int i = 0; i < 3; i++) {
                if (i)
                    ui::SameLine();
                if (choice(modes[i], shapeMode == i))
                    shapeMode = i, clearShapeChoice();
                check.mark(std::string("shape ") + modes[i]);
            }
            const size_t count = shapeMode == 0 ? shapeCorners.size() : shapeMode == 1 ? shapeEdges.size() : shapeFaces.size();
            bool first = true;
            auto button = [&](const char* label, const char* name, const char* help, bool on) {
                if (!std::exchange(first, false))
                    flow(wideOf(label));
                ui::BeginDisabled(!on);
                if (ui::Button(label))
                    run = [this, name] { shapeTool(name, name == "soften" ? sharpBend : shapeStep); };
                ui::EndDisabled();
                check.mark(std::string("shape ") + label);
                if (ui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled | ImGuiHoveredFlags_ForTooltip))
                    ui::SetTooltip("%s", help);
            };
            if (shapeMode == 2) {
                button("Pull out", "pull", "The faces go out, and new ones come around them. With Shift, the gizmo does this too", count);
                button("Inset", "inset", "Smaller faces in the chosen ones", count);
                button("Bridge", "bridge", "From one face to another with as many corners. Through a shape it is a tunnel", count == 2);
                button("Smooth", "smooth", "Light as on a round surface", count);
                button("Flat", "flat", "Each face has its own light", count);
            } else if (shapeMode == 1) {
                button("Bevel", "bevel", "Cuts the edges off", count);
                button("Cut ring", "ring", "New edges around the shape, across all faces with four corners", count == 1);
                button("Bridge", "bridge", "A face between two edges at holes", count == 2);
                button("Fill", "fill", "Closes the hole at an edge", count);
            }
            if (shapeMode < 2)
                button("Join", "join", "All chosen corners become one, in their middle", shapeMode == 0 ? count > 1 : count);
            button("Delete", "delete", shapeMode == 2 ? "This leaves a hole" : "The faces around become one", count);
            button("Round", "round", "The whole shape gets rounder, with four times as many faces. Its corners go too: Soften keeps them", true);
            button("Soften", "soften", "As Round, but edges with a bend of more than 40 degrees stay sharp: a cylinder gets rounder and keeps its flat ends. The command shape soften 60 takes other degrees", true);
            if (ui::Button("All")) {
                if (shapeMode == 0)
                    for (int i = 0; i < int(shape.points.size()); i++)
                        shapeCorners.insert(i);
                else if (shapeMode == 1)
                    shapeEdges = shape.edges();
                else
                    for (int i = 0; i < int(shape.faces.size()); i++)
                        shapeFaces.insert(i);
            }
            check.mark("shape All");
            ui::SameLine();
            ui::SetNextItemWidth(-1);
            drag("##step", &shapeStep, .01f, -1000, 1000, "Step %.3f m", ImGuiSliderFlags_AlwaysClamp);
            check.mark("shape step");
            ui::SetItemTooltip("For Pull out, Inset and Bevel. Below 0, Pull out pushes in. Ctrl+click to type");
            if (shapeMode == 2) {
                auto name = [&](int part) {
                    for (auto& o : level.objects)
                        if (part > 0 && o.parent == shaping && HandShape::part(o) == part && !o.components.empty())
                            return o.name;
                    return part ? std::format("Material {}", part) : level.objects[size_t(shaping)].name;
                };
                ui::BeginDisabled(!count);
                ui::SetNextItemWidth(-1);
                const int now = count ? shape.faces[size_t(*shapeFaces.begin())].part : 0;
                if (ui::BeginCombo("##material", ("Material: " + (count ? name(now) : "")).c_str())) {
                    std::set<int> parts{0};
                    for (auto& o : level.objects)
                        if (o.parent == shaping && HandShape::part(o) > 0)
                            parts.insert(HandShape::part(o));
                    for (int p : parts)
                        if (ui::Selectable(std::format("{}##{}", name(p), p).c_str(), p == now))
                            run = [this, p] { shapeMaterial(p); };
                    if (ui::Selectable("New material"))
                        run = [this] { shapeMaterial(-1); };
                    check.mark("shape new material");
                    ui::EndCombo();
                } else
                    check.mark("shape material");
                ui::EndDisabled();
            }
            hint(count ? std::format("{} chosen. W E R move, turn, scale", count) : "Click, Ctrl+click or draw a box");
            if (ui::Button("Done"))
                run = [this] { shaping = -1; };
            check.mark("shape Done");
        }
        ui::End();
        attempt(run);
    }
    // True while it takes the place of picking and the gizmo.
    bool shapeByHand(std::vector<Matrix>& poses) {
        if (shaping < 0)
            return false;
        if (sim || shaping != selected || size_t(shaping) >= level.objects.size() || !handShapeOf(level.objects[size_t(shaping)]) || level.plane != Plane::None) {
            shaping = -1;
            return false;
        }
        auto& o = level.objects[size_t(shaping)];
        std::shared_ptr<const HandShape> now;
        try {
            now = HandShape::of(o);
        } catch (const std::exception&) {
            shaping = -1;
            return false;
        }
        if (handShapeOf(o)->text != shapeSeen) // Undo, or a command.
            clearShapeChoice(), shapeSeen = handShapeOf(o)->text;
        shapeWindow(*now);
        if (poses.size() != level.objects.size()) // A new material is a new object.
            level.matrices(poses);
        if (shaping < 0)
            return true;
        now = HandShape::of(level.objects[size_t(shaping)]); // A button may have changed it.
        const auto& shape = *now;
        const auto& pose = poses[size_t(shaping)];
        Matrix back;
        bx::mtxInverse(back.m, pose.m);
        std::vector<Vec3> at;
        for (auto& p : shape.points)
            at.push_back(along(pose, p));
        const auto moves = shapeMoves(shape);
        // The gizmo stands in the middle of the choice.
        bool held = false;
        if (tool > 0 && !moves.empty()) {
            Matrix view, projection;
            const auto &e = camera.eye, &c = camera.target;
            bx::mtxLookAt(view.m, {e.x, e.y, e.z}, {c.x, c.y, c.z}, {camera.up.x, camera.up.y, camera.up.z});
            engine::lens(projection.m, camera, vw / vh, bgfx::getCaps()->homogeneousDepth);
            ImGuizmo::SetRect(vx, vy, vw, vh);
            ImGuizmo::SetOrthographic(camera.ortho > 0);
            const bool mine = dragging && shapeDragging;
            Vec3 middle{};
            for (int p : moves)
                middle += at[size_t(p)] * (1.f / float(moves.size()));
            Matrix place = shapeNow;
            if (!mine) {
                const auto size = sizeOf(pose);
                place = pose;
                for (int k = 0; k < 3; k++)
                    for (int r = 0; r < 3; r++)
                        place.m[4 * k + r] /= (&size.x)[k];
                place.m[12] = middle.x, place.m[13] = middle.y, place.m[14] = middle.z;
            }
            const auto start = place;
            if (check.on() && !mine) { // The arrow that points up, and a place 1.5 m higher.
                aim(camera);
                const float half = vw / 40 / lens.k * (lens.flat ? 1 : dot(middle - camera.eye, lens.forward));
                check.where["shape up"] = screenPoint(middle + Vec3{0, half, 0} - camera.eye), check.where["shape higher"] = screenPoint(middle + Vec3{0, half + 1.5f, 0} - camera.eye);
            }
            float step = tool == 1 ? snapMove : tool == 2 ? snapAngle : snapScale, all[3] = {step, step, step};
            const auto operation = tool == 1 ? ImGuizmo::TRANSLATE : tool == 2 ? ImGuizmo::ROTATE : ImGuizmo::SCALE;
            if (ImGuizmo::Manipulate(view.m, projection.m, operation, worldAxes && tool != 3 ? ImGuizmo::WORLD : ImGuizmo::LOCAL, place.m, nullptr, snap != ui::GetIO().KeyCtrl ? all : nullptr)) {
                if (!mine) {
                    dragStart = level, dragging = shapeDragging = true;
                    shapeStart = shape, shapeFrom = start;
                    if (shapeMode == 2 && ui::GetIO().KeyShift)
                        attempt([&] { shapeStart.pullOut(shapeFaces, 0); });
                }
                shapeNow = place;
                Matrix from, delta, a, b;
                bx::mtxInverse(from.m, shapeFrom.m);
                bx::mtxMul(delta.m, from.m, shapeNow.m); // In the world, and then in the object.
                bx::mtxMul(a.m, pose.m, delta.m), bx::mtxMul(b.m, a.m, back.m);
                auto next = shapeStart;
                attempt([&] {
                    next.move(shapeMoves(next), b);
                    keepShape(next);
                });
            }
            held = ImGuizmo::IsOver() || ImGuizmo::IsUsing();
        }
        if (shapeDragging && !ui::IsMouseDown(0)) {
            if (dragging)
                history(std::move(dragStart));
            dragging = shapeDragging = false;
        }
        // What is under the mouse.
        aim(camera);
        const float s = scaleFactor();
        auto hit = [&](Vec3 from, Vec3 way) { // The face, and how far in lengths of way.
            std::pair<int, float> best{-1, INFINITY};
            from = along(back, from), way = along(back, way, 0);
            for (size_t f = 0; f < shape.faces.size(); f++)
                for (auto& t : shape.triangles(f)) {
                    const Vec3 a = shape.points[size_t(t[0])], ab = shape.points[size_t(t[1])] - a, ac = shape.points[size_t(t[2])] - a, k = cross(way, ac);
                    const float det = dot(ab, k);
                    if (std::abs(det) < 1e-12f)
                        continue;
                    const Vec3 to = from - a, q = cross(to, ab);
                    const float u = dot(to, k) / det, v = dot(way, q) / det, d = dot(ac, q) / det;
                    if (u >= 0 && v >= 0 && u + v <= 1 && d > 1e-4f && d < best.second)
                        best = {int(f), d};
                }
            return best;
        };
        auto screen = [&](Vec3 p) { return screenPoint(p - camera.eye); };
        auto ahead = [&](Vec3 p) { return lens.flat || dot(p - camera.eye, lens.forward) > .05f; };
        auto shows = [&](Vec3 p) { // Nothing of the shape is before it.
            const Vec3 eye = lens.flat ? p - lens.forward * 1000.f : camera.eye;
            return hit(eye, p - eye).second > .998f;
        };
        const ImVec2 mouseAt = ui::GetIO().MousePos;
        const auto ray = held || shapeDragging ? std::nullopt : mouseRay();
        int overCorner = -1, overFace = -1;
        std::optional<HandShape::Edge> overEdge;
        const auto edges = shape.edges();
        if (ray && shapeMode == 2)
            overFace = hit(mouseEye(), *ray).first;
        else if (ray) {
            float near_ = 9 * s;
            auto closer = [&](ImVec2 p, Vec3 place) {
                const float d = std::hypot(p.x - mouseAt.x, p.y - mouseAt.y);
                return d < near_ && ahead(place) && shows(place) ? near_ = d, true : false;
            };
            if (shapeMode == 0)
                for (size_t i = 0; i < at.size(); i++)
                    overCorner = closer(screen(at[i]), at[i]) ? int(i) : overCorner;
            else
                for (auto& [a, b] : edges) {
                    const auto p = at[size_t(a)], q = at[size_t(b)];
                    if (!ahead(p) || !ahead(q))
                        continue;
                    const auto x = screen(p), y = screen(q);
                    const float wide = (y.x - x.x) * (y.x - x.x) + (y.y - x.y) * (y.y - x.y);
                    const float t = std::clamp(((mouseAt.x - x.x) * (y.x - x.x) + (mouseAt.y - x.y) * (y.y - x.y)) / std::max(wide, 1e-4f), 0.f, 1.f);
                    if (closer({x.x + (y.x - x.x) * t, x.y + (y.y - x.y) * t}, mix(p, q, t)))
                        overEdge = {a, b};
                }
        }
        if (ray && ui::IsMouseClicked(0)) {
            const bool more = ui::GetIO().KeyCtrl || ui::GetIO().KeyShift;
            if (!more)
                clearShapeChoice();
            shapeCornersWere = shapeCorners, shapeEdgesWere = shapeEdges, shapeFacesWere = shapeFaces;
            auto flip = [](auto& set, auto what) {
                if (!set.erase(what))
                    set.insert(what);
            };
            if (overCorner >= 0)
                flip(shapeCorners, overCorner);
            if (overEdge)
                flip(shapeEdges, *overEdge);
            if (overFace >= 0)
                flip(shapeFaces, overFace);
            shapeBox = mouseAt;
        }
        auto* d = canvas();
        d->PushClipRect({vx, vy}, {vx + vw, vy + vh});
        if (shapeBox && !ui::IsMouseDown(0))
            shapeBox.reset();
        if (shapeBox && ui::IsMouseDragPastThreshold(0, 5)) {
            const ImVec2 low{std::min(shapeBox->x, mouseAt.x), std::min(shapeBox->y, mouseAt.y)}, high{std::max(shapeBox->x, mouseAt.x), std::max(shapeBox->y, mouseAt.y)};
            auto in = [&](int p) {
                const auto q = screen(at[size_t(p)]);
                return ahead(at[size_t(p)]) && q.x >= low.x && q.x <= high.x && q.y >= low.y && q.y <= high.y;
            };
            shapeCorners = shapeCornersWere, shapeEdges = shapeEdgesWere, shapeFaces = shapeFacesWere;
            if (shapeMode == 0) {
                for (int i = 0; i < int(at.size()); i++)
                    if (in(i))
                        shapeCorners.insert(i);
            } else if (shapeMode == 1) {
                for (auto& e : edges)
                    if (in(e.first) && in(e.second))
                        shapeEdges.insert(e);
            } else
                for (int f = 0; f < int(shape.faces.size()); f++)
                    if (std::ranges::all_of(shape.faces[size_t(f)].corners, in))
                        shapeFaces.insert(f);
            const auto edge = ui::GetColorU32(plain(accents[accent].second));
            d->AddRectFilled(low, high, (edge & 0xffffff) | 0x26000000);
            d->AddRect(low, high, edge, 0, 1.5f);
        }
        // Edges of faces that look away are faint.
        std::set<HandShape::Edge> front;
        for (size_t f = 0; f < shape.faces.size(); f++) {
            auto& c = shape.faces[f].corners;
            Vec3 middle{}, n{};
            for (size_t i = 0; i < c.size(); i++)
                middle += at[size_t(c[i])] * (1.f / float(c.size())), n += cross(at[size_t(c[i])] - at[size_t(c[0])], at[size_t(c[(i + 1) % c.size()])] - at[size_t(c[0])]);
            if (dot(n, lens.flat ? lens.forward * -1.f : camera.eye - middle) > 0)
                for (size_t i = 0; i < c.size(); i++)
                    front.insert(HandShape::edge(c[i], c[(i + 1) % c.size()]));
            const bool chosen = shapeMode == 2 && shapeFaces.contains(int(f));
            if (check.on() && ahead(middle))
                check.where[std::format("face {}", f)] = screen(middle);
            if (chosen || overFace == int(f))
                for (auto& t : shape.triangles(f))
                    if (ahead(at[size_t(t[0])]) && ahead(at[size_t(t[1])]) && ahead(at[size_t(t[2])]))
                        d->AddTriangleFilled(screen(at[size_t(t[0])]), screen(at[size_t(t[1])]), screen(at[size_t(t[2])]), chosen ? IM_COL32(255, 170, 60, 90) : IM_COL32(255, 255, 255, 40));
        }
        for (auto& e : edges) {
            const bool chosen = shapeMode == 1 && shapeEdges.contains(e), over = overEdge == e;
            line(at[size_t(e.first)], at[size_t(e.second)], chosen ? IM_COL32(255, 170, 60, 255) : over ? IM_COL32(255, 255, 255, 255) : front.contains(e) ? IM_COL32(110, 230, 215, 220) : IM_COL32(110, 230, 215, 50), chosen || over ? 3.f : 1.5f);
            if (check.enabled && ahead(at[size_t(e.first)]) && ahead(at[size_t(e.second)]))
                check.where[std::format("edge {}-{}", e.first, e.second)] = screen(mix(at[size_t(e.first)], at[size_t(e.second)], .3f));
        }
        if (shapeMode == 0)
            for (size_t i = 0; i < at.size(); i++) {
                if (!ahead(at[i]))
                    continue;
                const auto p = screen(at[i]);
                const bool chosen = shapeCorners.contains(int(i));
                const float r = (chosen || overCorner == int(i) ? 5 : 3.5f) * s;
                d->AddRectFilled({p.x - r - 1, p.y - r - 1}, {p.x + r + 1, p.y + r + 1}, IM_COL32(0, 0, 0, 160));
                d->AddRectFilled({p.x - r, p.y - r}, {p.x + r, p.y + r}, chosen ? IM_COL32(255, 170, 60, 255) : IM_COL32(110, 230, 215, 255));
                check.where[std::format("point {}", i)] = p;
            }
        d->PopClipRect();
        return true;
    }
    bool shapeDragging = false;
