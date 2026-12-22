    // The list of objects: a palette that adds shapes, search, and a tree with a picture for each kind of object.
    std::set<int> folded;
    int rowsShown = 0;
    static std::string kindOf(const Object& o) {
        if (auto* c = findPicture(o))
            return c->type == "Tiles" ? "tiles" : findComponent(o, "Player2D") ? "start" : "picture";
        if (o.terrain)
            return "terrain";
        if (findShape(o.model))
            return o.model;
        if (extension(o.model) == ".png")
            return "picture";
        if (!o.model.empty())
            return isRigModel(o.model) ? "person" : "mesh";
        return o.name.starts_with("Player start") ? "start" : !o.sound.file.empty() ? "sound" : "group";
    }
    // A small picture around the point c, as large as r in each direction.
    static void kindIcon(ImDrawList* d, ImVec2 c, float r, const std::string& kind, float alpha = 1) {
        auto tint = [&](unsigned color, float k = 1) {
            auto v = rgb(color);
            return ui::GetColorU32({v.x * k, v.y * k, v.z * k, alpha});
        };
        auto at = [&](float x, float y) { return ImVec2{c.x + x * r, c.y + y * r}; };
        constexpr unsigned shape = 0x63e1cf;
        if (kind == "@box") {
            d->AddQuadFilled(at(-.9f, -.45f), at(0, -.95f), at(.9f, -.45f), at(0, .05f), tint(0xa3ffeb));
            d->AddQuadFilled(at(-.9f, -.45f), at(0, .05f), at(0, 1), at(-.9f, .5f), tint(shape, .8f));
            d->AddQuadFilled(at(0, .05f), at(.9f, -.45f), at(.9f, .5f), at(0, 1), tint(shape, .5f));
        } else if (kind == "@sphere") {
            d->AddCircleFilled(c, r * .9f, tint(shape, .75f));
            d->AddCircleFilled(at(-.25f, -.3f), r * .38f, tint(0xa3ffeb));
        } else if (kind == "@bean") {
            d->AddRectFilled(at(-.5f, -1), at(.5f, 1), tint(shape, .75f), r * .5f);
            d->AddCircleFilled(at(-.12f, -.5f), r * .24f, tint(0xa3ffeb));
        } else if (kind == "@cylinder") {
            d->AddEllipseFilled(at(0, .65f), {r * .7f, r * .3f}, tint(shape, .7f));
            d->AddRectFilled(at(-.7f, -.6f), at(.7f, .65f), tint(shape, .7f));
            d->AddEllipseFilled(at(0, -.6f), {r * .7f, r * .3f}, tint(0xa3ffeb));
        } else if (kind == "@cone") {
            d->AddEllipseFilled(at(0, .65f), {r * .8f, r * .3f}, tint(shape, .7f));
            d->AddTriangleFilled(at(0, -1), at(.8f, .65f), at(-.8f, .65f), tint(shape, .7f));
            d->AddTriangleFilled(at(0, -1), at(-.1f, .92f), at(-.8f, .65f), tint(0xa3ffeb));
        } else if (kind == "@pyramid") {
            d->AddTriangleFilled(at(0, -.95f), at(.25f, .95f), at(-.95f, .5f), tint(0xa3ffeb));
            d->AddTriangleFilled(at(0, -.95f), at(.95f, .4f), at(.25f, .95f), tint(shape, .6f));
        } else if (kind == "@ramp") {
            d->AddTriangleFilled(at(-.95f, .8f), at(.95f, -.7f), at(.95f, .8f), tint(shape, .75f));
            d->AddLine(at(-.95f, .8f), at(.95f, -.7f), tint(0xa3ffeb), r * .25f);
        } else if (kind == "@ring") {
            d->AddEllipse(c, {r * .7f, r * .48f}, tint(shape, .75f), 0, 0, r * .5f);
            d->AddEllipse(at(0, -.08f), {r * .72f, r * .46f}, tint(0xa3ffeb), 0, 0, r * .16f);
        } else if (kind == "@circle") {
            d->AddCircleFilled(c, r * .8f, tint(shape, .35f));
            d->AddCircle(c, r * .8f, tint(0xa3ffeb), 0, r * .2f);
        } else if (kind == "@square") {
            d->AddRectFilled(at(-.75f, -.75f), at(.75f, .75f), tint(shape, .35f));
            d->AddRect(at(-.75f, -.75f), at(.75f, .75f), tint(0xa3ffeb), 0, r * .2f);
        } else if (kind == "tiles") {
            for (int i = 0; i < 4; i++)
                d->AddRectFilled(at(i % 2 ? .06f : -.9f, i / 2 ? .06f : -.9f), at(i % 2 ? .9f : -.06f, i / 2 ? .9f : -.06f), tint(i % 3 ? 0x63e1cf : 0xa3ffeb, i % 3 ? .7f : 1), r * .12f);
        } else if (kind == "group") {
            d->AddRectFilled(at(-.9f, -.7f), at(0, 0), tint(0xe0b85c, .75f), r * .2f);
            d->AddRectFilled(at(-.9f, -.4f), at(.9f, .75f), tint(0xe0b85c), r * .2f);
        } else if (kind == "person") {
            d->AddCircleFilled(at(0, -.5f), r * .42f, tint(0xffb47a));
            d->AddRectFilled(at(-.7f, .1f), at(.7f, .95f), tint(0xffb47a, .85f), r * .5f, ImDrawFlags_RoundTop);
        } else if (kind == "sound") {
            d->AddRectFilled(at(-.9f, -.3f), at(-.4f, .3f), tint(0xc8aaff));
            d->AddQuadFilled(at(-.5f, -.3f), at(.05f, -.8f), at(.05f, .8f), at(-.5f, .3f), tint(0xc8aaff));
            for (float k : {.4f, .75f}) {
                d->PathArcTo(at(.05f, 0), r * k, -.9f, .9f);
                d->PathStroke(tint(0xc8aaff), r * .16f);
            }
        } else if (kind == "terrain") {
            d->AddTriangleFilled(at(-1, .75f), at(-.35f, -.5f), at(.3f, .75f), tint(0x82ddb1, .65f));
            d->AddTriangleFilled(at(-.4f, .75f), at(.35f, -.8f), at(1, .75f), tint(0x82ddb1));
        } else if (kind == "start") {
            d->AddLine(at(-.55f, -.95f), at(-.55f, .95f), tint(0xe4eaf2), r * .2f);
            d->AddTriangleFilled(at(-.45f, -.95f), at(.85f, -.4f), at(-.45f, .15f), tint(0xff8296));
        } else if (kind == "picture") {
            for (int i = 0; i < 9; i++)
                if (i != 2 && i != 6)
                    d->AddRectFilled(at(-.9f + i % 3 * .6f, -.9f + i / 3 * .6f), at(-.3f + i % 3 * .6f, -.3f + i / 3 * .6f), tint(i % 2 ? 0xff9ecf : 0xc77dff));
        } else if (kind == "import") {
            d->AddLine(at(0, -.9f), at(0, .3f), tint(0xe4eaf2), r * .22f);
            d->AddTriangleFilled(at(-.5f, -.1f), at(.5f, -.1f), at(0, .5f), tint(0xe4eaf2));
            d->AddLine(at(-.8f, .85f), at(.8f, .85f), tint(0xe4eaf2), r * .22f);
        } else { // A model from a file.
            d->AddQuadFilled(at(-.9f, 0), at(0, -.95f), at(.15f, .1f), at(0, .95f), tint(0x87beff));
            d->AddQuadFilled(at(.9f, 0), at(0, .95f), at(.15f, .1f), at(0, -.95f), tint(0x87beff, .6f));
        }
    }
    void palette() {
        constexpr int columns = 6;
        const float gap = 3 * scaleFactor(), high = 26 * scaleFactor(), wide = std::floor((ui::GetContentRegionAvail().x - gap * (columns - 1)) / columns);
        std::function<void()> run; // After the row: it changes the scene.
        int n = 0;
        auto cell = [&](const std::string& name, const std::string& kind, const char* help, std::function<void()> action) {
            if (n++ % columns)
                ui::SameLine();
            if (ui::InvisibleButton(name.c_str(), {std::max(wide, 8.f), high}))
                run = std::move(action);
            check.mark("+ " + name);
            auto a = ui::GetItemRectMin(), b = ui::GetItemRectMax();
            auto* d = ui::GetWindowDrawList();
            d->AddRectFilled(a, b, ui::GetColorU32(rgb(ui::IsItemActive() ? 0x21696d : ui::IsItemHovered() ? 0x385566 : 0x232c38)), 4 * scaleFactor());
            kindIcon(d, {(a.x + b.x) / 2, (a.y + b.y) / 2}, high * .31f, kind);
            ui::SetItemTooltip("%s", help);
        };
        ui::PushStyleVar(ImGuiStyleVar_ItemSpacing, {gap, gap});
        if (level.plane != Plane::None) {
            cell("Sprite", "picture", "Sprite: a flat picture", [this] { addFlat("Sprite"); });
            cell("Tiles", "tiles", "Tiles: a map to paint", [this] { addFlat("Tiles"), tilesOpen = true; });
            cell("Player", "start", "Player: moves with the keys, and the view follows", [this] { addFlat("Player"); });
            n = columns; // The shapes begin a new row.
        }
        for (auto& s : builtInShapes)
            cell(s.name, s.model, s.name, [this, &s] { add(s.model); });
        cell("Group", "group", "Group: holds other objects", [this] { add(""); });
        cell("Import", "import", "Import a model from a file...", [this] { importDialog(); });
        ui::PopStyleVar();
        attempt(run);
    }
    void hierarchy() {
        const float s = scaleFactor();
        ui::TextColored(rgb(0x75ecda), "HIERARCHY");
        ui::SameLine();
        ui::TextDisabled("%zu", level.objects.size());
        if (!sim)
            palette();
        ui::SetNextItemWidth(*sceneFilter ? -34.f : -1.f);
        ui::InputTextWithHint("##objects", "Find object...", sceneFilter, sizeof(sceneFilter));
        check.mark("find object");
        if (*sceneFilter) {
            ui::SameLine();
            if (ui::Button("X##clear"))
                sceneFilter[0] = 0;
            check.mark("clear search");
        }
        float room = ui::GetContentRegionAvail().y - 2 * ui::GetFrameHeightWithSpacing() - 4;
        ui::PushStyleVar(ImGuiStyleVar_WindowPadding, {3 * s, 3 * s});
        ui::PushStyleColor(ImGuiCol_ChildBg, rgb(0x141a22));
        ui::BeginChild("Objects", {0, std::max(80.f, room)}, ImGuiChildFlags_Borders);
        ui::PopStyleColor();
        ui::PopStyleVar();
        // A parent always precedes its children in a validated Level. Display depth-first
        // without changing any indices used by physics, prefabs or the Inspector.
        const int root = int(level.objects.size());
        std::vector<std::vector<int>> children(root + 1);
        for (int i = 0; i < root; ++i) {
            int p = level.objects[i].parent;
            children[p < 0 ? root : p].push_back(i);
        }
        struct Line {
            int object, depth;
            uint64_t more; // Bit k: the line of level k goes on below this row.
        };
        std::vector<Line> stack{{root, -1, 0}}, rows;
        while (!stack.empty()) {
            auto [i, depth, more] = stack.back();
            stack.pop_back();
            if (i != root && matches(level.objects[i].name, sceneFilter))
                rows.push_back({i, depth, more});
            if (!*sceneFilter && folded.contains(i))
                continue;
            for (auto it = children[i].rbegin(); it != children[i].rend(); ++it)
                stack.push_back({*it, depth + 1, it == children[i].rbegin() || depth > 62 ? more : more | 1ull << (depth + 1)});
        }
        std::optional<std::pair<int, int>> dropped; // The object and its new parent.
        std::function<void()> run;                  // From the menu of a row, after the list.
        int shown = int(rows.size());
        int anchor = -1;
        for (int k = 0; k < shown; ++k)
            if (rows[k].object == selected)
                anchor = k;
        const float letter = ui::GetTextLineHeight(), high = std::floor(letter + 7 * s);
        const auto guide = ui::GetColorU32(rgb(0x3b4858));
        ui::PushStyleVar(ImGuiStyleVar_ItemSpacing, {4 * s, 0});
        ImGuiListClipper inView;
        inView.Begin(shown, high);
        while (inView.Step())
        for (int k = inView.DisplayStart; k < inView.DisplayEnd; ++k) {
            auto [i, depth, more] = rows[k];
            auto& o = level.objects[i];
            ui::PushID(i);
            const auto p = ui::GetCursorScreenPos();
            const float width = ui::GetContentRegionAvail().x, step = std::min(15 * s, width * .35f / std::max(depth, 1));
            auto* d = ui::GetWindowDrawList();
            if (k % 2)
                d->AddRectFilled(p, {p.x + width, p.y + high}, IM_COL32(255, 255, 255, 7));
            const bool parent = !children[i].empty() && !*sceneFilter, chosenRow = selection.contains(i);
            const float x = p.x + (*sceneFilter ? 0 : depth * step), middle = p.y + high / 2;
            const bool eye = width > high * 5 && !sim && !o.model.empty();
            ui::SetNextItemAllowOverlap();
            if (ui::Selectable("###object", chosenRow, 0, {width, high})) {
                if (ui::GetIO().KeyShift && anchor >= 0 && !*sceneFilter) {
                    for (int t = std::min(anchor, k); t <= std::max(anchor, k); ++t)
                        selection.insert(rows[t].object);
                    selected = i;
                } else
                    select(i, ui::GetIO().KeyCtrl, false);
            }
            const bool over = ui::IsItemHovered(ImGuiHoveredFlags_AllowWhenOverlappedByItem);
            if (ui::IsItemHovered() && ui::IsMouseDoubleClicked(0)) {
                select(i);
                focus();
            }
            check.mark("row:" + std::to_string(i));
            if (!sim && ui::BeginDragDropSource()) {
                ui::SetDragDropPayload("STUDIO_ROW", &i, sizeof i);
                ui::Text("%s", o.name.c_str());
                ui::EndDragDropSource();
            }
            if (ui::BeginDragDropTarget()) {
                if (auto* drop = ui::AcceptDragDropPayload("STUDIO_ROW"))
                    dropped = {*static_cast<const int*>(drop->Data), i};
                if (auto script = droppedScript(true))
                    run = [this, i, script] { addScript(i, *script); };
                ui::EndDragDropTarget();
            }
            if (ui::BeginPopupContextItem("row menu")) {
                if (ui::IsWindowAppearing() && !chosenRow)
                    select(i);
                if (ui::MenuItem("Focus", "F"))
                    run = [this] { focus(); };
                ui::BeginDisabled(sim.has_value());
                if (ui::MenuItem("Clone", "Ctrl+D"))
                    run = [this] { duplicate(); };
                if (ui::MenuItem("Take out of its parent", nullptr, false, o.parent >= 0))
                    run = [this] { reparent(chosen(), -1); };
                if (ui::MenuItem("Delete", "Del"))
                    run = [this] { remove(); };
                ui::EndDisabled();
                ui::EndPopup();
            } else
                ui::SetItemTooltip("%s   /   Double-click to focus", o.name.c_str());
            const auto after = ui::GetCursorScreenPos();
            if (!*sceneFilter)
                for (int t = 1; t <= depth; t++) { // Lines from the parent to its children.
                    const float g = std::floor(p.x + (t - 1) * step + 7 * s);
                    const bool on = t < 64 && more >> t & 1;
                    if (on || t == depth)
                        d->AddLine({g, p.y}, {g, on ? p.y + high : middle}, guide);
                    if (t == depth)
                        d->AddLine({g, middle}, {g + step * (parent ? .45f : .8f), middle}, guide);
                }
            if (chosenRow)
                d->AddRectFilled(p, {p.x + 2 * s, p.y + high}, ui::GetColorU32(rgb(0x63e1cf)));
            if (parent) {
                ui::SetCursorScreenPos({x, p.y});
                if (ui::InvisibleButton("fold", {14 * s, high}))
                    if (!folded.erase(i))
                        folded.insert(i);
                const float r = 3.4f * s, cx = x + 7 * s;
                auto c = ui::GetColorU32(rgb(ui::IsItemHovered() ? 0x75ecda : 0xa1afbf));
                folded.contains(i) ? d->AddTriangleFilled({cx - r * .7f, middle - r}, {cx + r, middle}, {cx - r * .7f, middle + r}, c)
                                   : d->AddTriangleFilled({cx - r, middle - r * .7f}, {cx + r, middle - r * .7f}, {cx, middle + r}, c);
            }
            kindIcon(d, {x + 23 * s, middle}, letter * .46f, kindOf(o), o.visible ? 1 : .35f);
            float right = p.x + width - (eye ? high + 2 * s : 4 * s);
            if (!o.components.empty()) { // How many components it has.
                auto text = std::to_string(o.components.size());
                const float wide = ui::CalcTextSize(text.c_str()).x + 8 * s;
                if (right - wide > x + 90 * s) {
                    d->AddRectFilled({right - wide, p.y + 2 * s}, {right, p.y + high - 2 * s}, ui::GetColorU32(rgb(0x2d3a57)), 7 * s);
                    d->AddText({right - wide + 4 * s, middle - letter / 2}, ui::GetColorU32(rgb(0x9db8ff)), text.c_str());
                    right -= wide + 4 * s;
                }
            }
            d->PushClipRect(p, {right, p.y + high}, true);
            d->AddText({x + 36 * s, middle - letter / 2}, ui::GetColorU32(rgb(!o.visible ? 0x6d7b8b : o.model.empty() ? 0xf0d9a0 : 0xe4eaf2)), o.name.c_str());
            d->PopClipRect();
            if (eye) {
                ui::SetCursorScreenPos({p.x + width - high, p.y});
                if (ui::InvisibleButton("visibility", {high, high})) {
                    history(level);
                    o.visible = !o.visible;
                }
                const bool hovered = ui::IsItemHovered();
                ui::SetItemTooltip(o.visible ? "Hide object" : "Show object");
                if (over || hovered || !o.visible) { // Quiet until it is of use.
                    const ImVec2 c{p.x + width - high / 2, middle};
                    auto color = ui::GetColorU32(rgb(hovered ? 0x75ecda : 0x94a9bb));
                    d->AddEllipse(c, {letter * .44f, letter * .26f}, color);
                    if (o.visible)
                        d->AddCircleFilled(c, letter * .13f, color);
                    else
                        d->AddLine({c.x - letter * .4f, c.y + letter * .35f}, {c.x + letter * .4f, c.y - letter * .35f}, color, 1.5f);
                }
            }
            ui::SetCursorScreenPos(after);
            ui::PopID();
        }
        ui::PopStyleVar();
        rowsShown = shown;
        if (!shown)
            ui::TextDisabled(*sceneFilter ? "No matches" : "Empty scene");
        if (ui::GetDragDropPayload() && ui::GetDragDropPayload()->IsDataType("STUDIO_ROW")) { // Below the rows: no parent.
            ui::Dummy({ui::GetContentRegionAvail().x, std::max(ui::GetTextLineHeight(), ui::GetContentRegionAvail().y)});
            check.mark("no parent");
            if (ui::BeginDragDropTarget()) {
                if (auto* p = ui::AcceptDragDropPayload("STUDIO_ROW"))
                    dropped = {*static_cast<const int*>(p->Data), -1};
                ui::EndDragDropTarget();
            }
        }
        ui::EndChild();
        if (dropped)
            reparent(selection.contains(dropped->first) ? chosen() : std::vector{dropped->first}, dropped->second);
        attempt(run);
        ui::TextDisabled("%d shown    %zu selected", shown, selection.size());
        if (!sim && !level.objects.empty()) {
            if (ui::Button("Clone"))
                duplicate();
            check.mark("Clone");
            ui::SameLine();
            if (ui::Button("Delete"))
                remove();
            ui::SameLine();
        }
        if (ui::Button("Home"))
            homeView();
        ui::SetItemTooltip("Right drag to orbit, middle drag to pan, scroll to zoom");
        if (!level.objects.empty()) {
            ui::SameLine();
            if (ui::Button("Focus"))
                focus();
            check.mark("Focus");
        }
    }
