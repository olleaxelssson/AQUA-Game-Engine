    // The mouse in the 3D view: the cube of directions, a box that selects, and the menu of the right button.
    bool showCube = true;
    std::optional<std::pair<float, float>> turnTo; // The angle and elevation that the view turns to.
    void viewCube() {
        if (turnTo) {
            const float part = 1 - std::exp(-14 * std::min(ui::GetIO().DeltaTime, .1f)), way = std::remainder(turnTo->first - angle, 2 * pi);
            angle += way * part, elevation += (turnTo->second - elevation) * part;
            if (std::abs(way) + std::abs(turnTo->second - elevation) < .003f)
                angle = turnTo->first, elevation = turnTo->second, turnTo.reset();
            if (ui::IsMouseDown(1) || ui::IsMouseDown(2))
                turnTo.reset();
        }
        check.area("view", {vx, vy}, {vx + vw, vy + vh});
        const float s = scaleFactor(), side = 92 * s, reach = 31 * s, r = 9.5f * s;
        if (!showCube || walker || level.plane != Plane::None || vw < 3 * side || vh < 2 * side)
            return;
        ui::SetNextWindowPos({vx + 8 * s, vy + vh - side - 8 * s});
        ui::SetNextWindowSize({side, side});
        ui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2{});
        ui::Begin("##cube", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoDocking | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoNav |
                                         ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoBringToFrontOnFocus);
        ui::PopStyleVar();
        const bool clicked = ui::InvisibleButton("##turn", {side, side}), over = ui::IsItemHovered(), held = ui::IsItemActive() && ui::IsMouseDragging(0, 3);
        const auto a = ui::GetItemRectMin();
        const ImVec2 middle{a.x + side / 2, a.y + side / 2}, at = ui::GetIO().MousePos;
        if (held) {
            angle -= ui::GetIO().MouseDelta.x * .012f;
            elevation = std::clamp(elevation + ui::GetIO().MouseDelta.y * .012f, -1.47f, 1.47f);
            turnTo.reset();
        }
        const float c = std::cos(elevation);
        const Vec3 ahead{-std::sin(angle) * c, -std::sin(elevation), std::cos(angle) * c}, right{std::cos(angle), 0, std::sin(angle)}, up = cross(ahead, right);
        struct Ball {
            ImVec2 p;
            float depth;
            int axis; // 0 to 2 for +X, +Y and +Z, 3 to 5 for the other sides.
        };
        std::array<Ball, 6> balls;
        for (int i = 0; i < 6; i++) {
            const Vec3 d = Vec3{float(i % 3 == 0), float(i % 3 == 1), float(i % 3 == 2)} * (i < 3 ? 1.f : -1.f);
            balls[size_t(i)] = {{middle.x + dot(d, right) * reach, middle.y - dot(d, up) * reach}, dot(d, ahead), i};
        }
        std::ranges::sort(balls, std::greater{}, &Ball::depth);
        int under = -1;
        for (auto& b : balls)
            if (over && std::hypot(at.x - b.p.x, at.y - b.p.y) < r * 1.2f)
                under = b.axis; // The nearest to the eye comes last.
        auto* d = ui::GetWindowDrawList();
        if (over)
            d->AddCircleFilled(middle, side / 2 - 1, IM_COL32(255, 255, 255, 26));
        static constexpr unsigned colors[]{0xff8080, 0x7fd8a6, 0x7fb6ff};
        static constexpr const char *names[]{"X", "Y", "Z"}, *sides[]{"From the right (+X)", "From above (+Y)", "From behind (+Z)", "From the left (-X)", "From below (-Y)", "From the front (-Z)"};
        for (auto& b : balls) {
            const ImU32 color = ui::GetColorU32(plain(colors[b.axis % 3])), ink = IM_COL32(12, 17, 24, 255);
            if (b.axis < 3) {
                d->AddLine(middle, b.p, color, 2 * s);
                d->AddCircleFilled(b.p, r, color);
                const auto size = ui::CalcTextSize(names[b.axis]);
                d->AddText({std::floor(b.p.x - size.x / 2), std::floor(b.p.y - size.y / 2)}, ink, names[b.axis]);
            } else
                d->AddCircleFilled(b.p, r * .75f, (color & 0xffffff) | 0x66000000);
            if (under == b.axis)
                d->AddCircle(b.p, r, IM_COL32_WHITE, 0, 1.5f * s);
            check.where[std::string("cube ") + (b.axis < 3 ? "+" : "-") + names[b.axis % 3]] = b.p;
        }
        if (under >= 0 && !held)
            ui::SetTooltip("%s", sides[under]);
        if (clicked && under >= 0 && !ui::IsMouseDragPastThreshold(0, 3)) {
            static constexpr float turns[]{pi / 2, 0, pi, -pi / 2, 0, 0};
            turnTo = {under % 3 == 1 ? angle : turns[under], under == 1 ? 1.47f : under == 4 ? -1.47f : 0.f};
        }
        ui::End();
    }
    // --- Tools beside the 3D view. The menu Tools has them all.
    std::optional<ImVec2> stripAt;
    float stripWide() const { return std::floor(34 * scaleFactor()); }
    void toolStrip() {
        if (!stripAt)
            return;
        const float s = scaleFactor(), wide = stripWide(), inset = std::floor((wide - ui::GetFrameHeight()) / 2);
        ui::SetNextWindowPos(*stripAt);
        ui::SetNextWindowSize({wide, vh});
        ui::PushStyleVar(ImGuiStyleVar_WindowPadding, {inset, 6 * s});
        ui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0);
        ui::PushStyleColor(ImGuiCol_WindowBg, rgb(0x10151c));
        ui::Begin("##strip", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoDocking | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoMove |
                                          ImGuiWindowFlags_NoBringToFrontOnFocus);
        ui::PopStyleColor();
        ui::PopStyleVar(2);
        ui::BeginDisabled(sim.has_value());
        const std::tuple<const char*, const char*, bool*> tools[]{{"Place objects", "tree", &placeOpen}, {"Terrain", "mountain", &terrainOpen}, {"Tiles", "tiles", &tilesOpen}, {"Surface", "layers", &surfaceOpen},
                                                                  {"Effect", "star", &effectOpen}, {"Texture maker", "image", &texturesOpen}, {"Pixel art", "brush", &artOpen}, {"Sound maker", "sound", &soundsOpen},
                                                                  {"Cutscene editor", "camera", &cutOpen}, {"Animator", "person", &animOpen}, {"Story", "list", &storyOpen}, {"Scripts", "script", &scriptsOpen}};
        for (auto [name, picture, open] : tools) {
            if (button(std::string("##") + name, picture, *open ? Look::On : Look::Flat))
                *open = !*open;
            check.mark(std::string("strip ") + name);
            ui::SetItemTooltip("%s", name);
        }
        ui::EndDisabled();
        ui::End();
    }
    // --- A box that selects: everything that is completely in it.
    std::optional<ImVec2> boxFrom;
    std::set<int> boxBefore; // What stays selected, with Ctrl or Shift.
    bool boxSelect(const std::vector<Matrix>& poses) { // True while the box is there.
        if (!boxFrom)
            return false;
        const auto a = *boxFrom, b = ui::GetIO().MousePos;
        if (sim || !ui::IsMouseDown(0)) {
            boxFrom.reset();
            return false;
        }
        if (!ui::IsMouseDragPastThreshold(0, 5))
            return false;
        const ImVec2 low{std::max(std::min(a.x, b.x), vx), std::max(std::min(a.y, b.y), vy)}, high{std::min(std::max(a.x, b.x), vx + vw), std::min(std::max(a.y, b.y), vy + vh)};
        aim(camera);
        auto next = boxBefore;
        for (int i = 0; i < int(level.objects.size()); i++) {
            const auto info = level.objects[i].visible && !level.objects[i].terrain && (solo.empty() || solo.contains(i)) ? meshOf(level.objects[i]) : std::nullopt;
            bool in = info.has_value();
            for (int k = 0; k < 8 && in; k++) {
                const auto &c = info->center, &e = info->extent;
                const auto p = along(poses[i], {c.x + (k & 1 ? e.x : -e.x), c.y + (k & 2 ? e.y : -e.y), c.z + (k & 4 ? e.z : -e.z)}) - lens.eye;
                const auto q = screenPoint(p);
                in = dot(p, lens.forward) > .05f && q.x >= low.x && q.x <= high.x && q.y >= low.y && q.y <= high.y;
            }
            if (in)
                next.insert(i);
        }
        if (!next.empty())
            selection = next, selected = next.contains(selected) ? selected : *next.begin();
        const auto edge = ui::GetColorU32(plain(accents[accent].second));
        canvas()->AddRectFilled(low, high, (edge & 0xffffff) | 0x26000000);
        canvas()->AddRect(low, high, edge, 0, 1.5f);
        return true;
    }
    // --- Only some objects show, while one works on them. The scene keeps its own "visible".
    std::set<int> solo;
    size_t soloCount = 0; // Of the objects then: another number means other indices.
    void toggleSolo() {
        if (level.objects.empty())
            return;
        if (!solo.empty())
            return solo.clear();
        for (int i : chosen())
            for (int k : familyOf(level, i))
                solo.insert(k);
        soloCount = level.objects.size();
        message = "Only the selection shows. " + keyFor("solo") + " shows all again";
    }
    struct Soloed { // While it lives, the others are not visible.
        Level& level;
        std::vector<size_t> hidden;
        Soloed(Level& l, const std::set<int>& solo) : level(l) {
            for (size_t i = 0; !solo.empty() && i < level.objects.size(); i++)
                if (level.objects[i].visible && !solo.contains(int(i)))
                    level.objects[i].visible = false, hidden.push_back(i);
        }
        Soloed(const Soloed&) = delete;
        ~Soloed() {
            for (size_t i : hidden)
                level.objects[i].visible = true;
        }
    };
    void hideSelection() {
        if (sim || level.objects.empty())
            return;
        history(level);
        const bool on = !level.objects[selected].visible;
        for (int i : chosen())
            level.objects[i].visible = on;
    }
    void selectAll() {
        if (level.objects.empty())
            return;
        for (int i = 0; i < int(level.objects.size()); i++)
            selection.insert(i);
        message = std::format("Selected {} objects", selection.size());
    }
    void pick(const std::vector<Matrix>& poses) {
        Soloed only(level, solo);
        auto under = [&]() -> std::optional<size_t> {
            auto ray = mouseRay();
            return ray ? gpu->pick(level, poses, mouseEye(), *ray) : std::nullopt;
        };
        if (ui::IsMouseClicked(0) && mouseRay()) {
            const bool more = ui::GetIO().KeyCtrl || ui::GetIO().KeyShift;
            boxFrom = ui::GetIO().MousePos, boxBefore = more ? selection : std::set<int>{};
            if (auto hit = under())
                select(int(*hit), ui::GetIO().KeyCtrl);
        }
        // Right button: down and up on one place. A drag turns the view.
        if (sim || !ui::IsMouseReleased(1) || ui::IsMouseDragPastThreshold(1, 4) || ui::GetIO().MouseDownDurationPrev[1] > .4f)
            return;
        auto ray = mouseRay();
        if (!ray)
            return;
        viewSpot.reset(), viewHit = false;
        if (auto hit = under()) {
            viewHit = true;
            if (!selection.contains(int(*hit)))
                select(int(*hit));
        }
        if (level.plane == Plane::None) // Where new things go: straight below the mouse on the level of the view's middle, and then on what is there.
            if (const auto eye = mouseEye(); std::abs(ray->y) > 1e-3f)
                if (const float t = (camera.target.y - eye.y) / ray->y; t > 0 && t < 300)
                    viewSpot = eye + *ray * t;
        ui::OpenPopup("View menu");
    }
    std::optional<Vec3> viewSpot;
    bool viewHit = false;
    void viewMenu() {
        std::function<void()> run;
        if (Menu menu("View menu", Menu::Mouse); menu) {
            if (viewHit && !level.objects.empty()) {
                smallText(selection.size() > 1 ? std::format("{} objects", selection.size()).c_str() : level.objects[selected].name.c_str());
                auto item = [&](const char* name, const char* key, std::function<void()> action) {
                    if (ui::MenuItem(name, *key ? keyFor(key).c_str() : nullptr))
                        run = std::move(action);
                    check.mark(std::string("view ") + name);
                };
                item("Focus", "focus", [this] { focus(); });
                item("Rename", "rename", [this] { renameObject(); });
                item("Clone", "clone", [this] { duplicate(); });
                item("Copy", "copy", [this] { copyObjects(); });
                item("Group", "group", [this] { group(); });
                item("Drop to floor", "drop", [this] { dropToFloor(); });
                item(solo.empty() ? "Show only this" : "Show all again", "solo", [this] { toggleSolo(); });
                item("Hide", "hide", [this] { hideSelection(); });
                if (dangerItem("Delete", keyFor("delete").c_str()))
                    run = [this] { remove(); };
                ui::Separator();
            }
            if (ui::MenuItem("Paste", keyFor("paste").c_str(), false, !clipboard.objects.empty()))
                run = [this] { pasteObjects(); };
            smallText("Add here");
            std::function<void()> adds;
            addItems(adds);
            if (adds)
                run = [this, adds] { // It adds where the view looks, so the view looks there for a moment.
                    const auto kept = std::exchange(camera.target, viewSpot.value_or(camera.target));
                    try {
                        adds();
                    } catch (...) {
                        camera.target = kept;
                        throw;
                    }
                    camera.target = kept;
                };
        }
        attempt(run);
    }
    // --- The shape of the player's screen, to see how a game fits on it.
    int screenShape = 0;
    static constexpr std::pair<const char*, float> screenShapes[]{{"As the window", 0}, {"16 : 9", 16 / 9.f}, {"16 : 10", 1.6f}, {"21 : 9, wide", 21 / 9.f}, {"4 : 3", 4 / 3.f}, {"Phone, lying", 19.5f / 9}, {"Phone, standing", 9 / 19.5f}};
    void fitShape() { // Makes the 3D view smaller, in the middle of its place.
        const float wanted = screenShapes[screenShape].second;
        if (wanted <= 0)
            return;
        const float w = std::max(16.f, std::floor(std::min(vw, vh * wanted))), h = std::max(16.f, std::floor(std::min(vh, vw / wanted)));
        vx += std::floor((vw - w) / 2), vy += std::floor((vh - h) / 2), vw = w, vh = h;
    }
