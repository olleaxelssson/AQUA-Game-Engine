    // The list of objects: search, and a tree with a picture for each kind of object.
    std::set<int> folded;
    int rowsShown = 0;
    int rowSeen = 0;      // The selected object in the last frame.
    int renamingRow = -1; // Its name is a field now.
    bool renameStarts = false;
    char rowName[192]{};
    void renameObject() {
        if (sim || level.objects.empty())
            return;
        immersive = false;
        renamingRow = selected, renameStarts = true, rowSeen = -1, sceneFilter[0] = 0;
        std::snprintf(rowName, sizeof(rowName), "%s", level.objects[selected].name.c_str());
        ui::SetWindowFocus("Hierarchy");
    }
    static const char* shapeIcon(std::string_view model) { return model == "@box" ? "cube" : model == "@circle" ? "disc" : model == "@square" || model == "@sheet" ? "plane" : model.data() + 1; }
    // The icon of an object, and its color: pink for flat pictures, and grey for the rest.
    static std::pair<std::string_view, unsigned> kindOf(const Object& o) {
        constexpr unsigned thing = 0xa1afbf, flatThing = 0xe58ae0;
        if (auto* c = findPicture(o))
            return {c->type == "Tiles" ? "tiles" : findComponent(o, "Player2D") ? "person" : "sprite", flatThing};
        if (o.terrain)
            return {"mountain", thing};
        if (findShape(o.model))
            return {shapeIcon(o.model), thing};
        if (extension(o.model) == ".png")
            return {"image", flatThing};
        if (!o.model.empty())
            return {isRigModel(o.model) ? "person" : "cube", thing};
        if (o.name.starts_with("Player start"))
            return {"person", thing};
        return !o.sound.file.empty() ? std::pair{"sound", thing} : std::pair{"folder", thing};
    }
    // The search of the list: a part of the name, or t: and a part of a component's type.
    static bool fits(const Object& o, const char* filter) {
        if (!std::string_view(filter).starts_with("t:"))
            return matches(o.name, filter);
        return std::any_of(o.components.begin(), o.components.end(), [&](auto& c) { return matches(c.type, filter + 2); });
    }
    // The items that add an object: below the list, and in the menu of an object, where the new one goes into that object.
    void addItems(std::function<void()>& run, int parent = -1) {
        auto item = [&](const char* name, const char* help, std::function<void()> action) {
            if (ui::MenuItem(name))
                run = std::move(action); // After the list: it changes the scene.
            check.mark(std::string("+ ") + name);
            if (help)
                ui::SetItemTooltip("%s", help);
        };
        auto inside = [&](const char* name, auto items) {
            if (Menu menu(name, Menu::Inside, 160); menu)
                items();
            else
                check.mark(name);
        };
        item("Group", "Holds other objects", [this, parent] { add("", parent); });
        if (level.plane != Plane::None)
            inside("2D object", [&] {
                item("Sprite", "A flat picture", [this, parent] { addFlat("Sprite", {}, parent); });
                item("Tiles", "A map to paint", [this] { addFlat("Tiles"), tilesOpen = true; }); // It has a body, so it cannot have a parent.
                item("Player", "Moves with the keys, and the view follows", [this] { addFlat("Player"); });
            });
        inside("3D object", [&] {
            for (auto& shape : builtInShapes)
                item(shape.name, nullptr, [this, &shape, parent] { add(shape.model, parent); });
            item("Shape by hand", "A box with corners, edges and faces to pull and cut", [this, parent] { addHandShape(parent); });
        });
        if (parent < 0) {
            inside("Effect", [&] {
                for (auto& name : Effect::ready())
                    item(name.c_str(), nullptr, [this, name] { useEffect("@" + name, true); });
            });
            inside("Character with a brain", [&] { readyBrains(true, [&](auto& one) { run = [this, &one] { addCharacter(one); }; }); });
            inside("Game screen", [&] {
                for (auto [name, help] : gameScreens)
                    item(name, help, [this, name] { addScreen(name); });
            });
            ui::Separator();
            item("Import a model...", nullptr, [this] { importDialog(); });
        }
    }
    void hierarchy() {
        const float s = scaleFactor();
        if (!sim) { // The scene, above its objects.
            const auto p = ui::GetCursorScreenPos();
            const float high = ui::GetFrameHeight();
            auto* d = ui::GetWindowDrawList();
            d->AddRectFilled({ui::GetWindowPos().x, p.y}, {ui::GetWindowPos().x + ui::GetWindowWidth(), p.y + high}, ui::GetColorU32(rgb(0x1d2530)));
            icon(d, {p.x + 8 * s, p.y + high / 2}, "layers", ui::GetColorU32(ImGuiCol_Text), 15 * s);
            ui::SetCursorPosX(ui::GetCursorPosX() + 22 * s);
            ui::AlignTextToFramePadding();
            const auto count = std::to_string(level.objects.size());
            const float room = ui::GetContentRegionAvail().x - ui::CalcTextSize(count.c_str()).x - 2 * high - 16 * s;
            ui::PushFont(strong, 0);
            ui::PushClipRect(p, {p.x + 22 * s + std::max(room, 40 * s), p.y + high}, true);
            ui::TextUnformatted((fs::path(file).stem().string() + (dirty() ? "*" : "")).c_str());
            ui::PopClipRect();
            ui::PopFont();
            ui::SameLine(0, 0);
            ui::SetCursorPosX(std::min(ui::GetCursorPosX(), ui::GetCursorStartPos().x + 22 * s + std::max(room, 40 * s)) + 8 * s);
            ui::TextDisabled("%s", count.c_str());
            if (std::ranges::any_of(level.objects, [](auto& o) { return o.parent >= 0; })) {
                atRight(2 * ui::GetFrameHeight() + 4 * s);
                if (button("##close all", "right"))
                    for (auto& o : level.objects)
                        if (o.parent >= 0)
                            folded.insert(o.parent);
                check.mark("close all");
                ui::SetItemTooltip("Close all groups");
                ui::SameLine(0, 4 * s);
                if (button("##open all", "down"))
                    folded.clear();
                check.mark("open all");
                ui::SetItemTooltip("Open all groups");
            }
            if (!solo.empty() && button(std::format("Only {} show. Show all", solo.size()), "eye", Look::On, ui::GetContentRegionAvail().x / s))
                solo.clear();
        }
        ui::SetNextItemWidth(*sceneFilter ? -ui::GetFrameHeight() - ui::GetStyle().ItemSpacing.x : -1.f);
        searchBox("##objects", "Find object...", sceneFilter, sizeof(sceneFilter));
        check.mark("find object");
        ui::SetItemTooltip("A part of the name. t:Lamp shows the objects with a Lamp");
        if (*sceneFilter) {
            ui::SameLine();
            if (button("##clear", "close"))
                sceneFilter[0] = 0;
            check.mark("clear search");
        }
        const float footer = ui::GetFrameHeight() + ui::GetStyle().WindowPadding.y + ui::GetStyle().ItemSpacing.y + 1;
        ui::BeginChild("Objects", {0, std::max(80.f, ui::GetContentRegionAvail().y - footer)});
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
        };
        std::vector<Line> stack{{root, -1}}, rows;
        while (!stack.empty()) {
            auto [i, depth] = stack.back();
            stack.pop_back();
            if (i != root && fits(level.objects[i], sceneFilter))
                rows.push_back({i, depth});
            if (!*sceneFilter && folded.contains(i))
                continue;
            for (auto it = children[i].rbegin(); it != children[i].rend(); ++it)
                stack.push_back({*it, depth + 1});
        }
        // An object that was selected somewhere else comes into view.
        if (std::exchange(rowSeen, selected) != selected && !*sceneFilter && selected < root) {
            bool hidden = false;
            for (int p = level.objects[selected].parent; p >= 0; p = level.objects[p].parent)
                hidden |= folded.erase(p) > 0;
            if (hidden)
                rowSeen = -1; // The rows are there in the next frame.
            else if (const auto at = std::ranges::find(rows, selected, &Line::object); at != rows.end()) {
                const float high = std::floor(24 * s), y = float(at - rows.begin()) * high, page = ui::GetWindowHeight();
                if (y < ui::GetScrollY() || y + high > ui::GetScrollY() + page)
                    ui::SetScrollY(std::max(0.f, y - page * .4f));
            }
        }
        if (const auto mark = check.wanted.find("row:"); check.on() && mark != std::string::npos) // A test or a lesson goes to a row that does not show.
            for (size_t k = 0; k < rows.size(); k++)
                if (const auto to = check.wanted.substr(mark + 4); to == std::to_string(rows[k].object) || to == level.objects[size_t(rows[k].object)].name) {
                    const float high = std::floor(24 * s), y = float(k) * high;
                    if (y < ui::GetScrollY() || y + high > ui::GetScrollY() + ui::GetWindowHeight())
                        ui::SetScrollY(std::max(0.f, y - ui::GetWindowHeight() * .4f));
                    break;
                }
        std::optional<std::pair<int, int>> dropped; // The object and its new parent.
        std::function<void()> run;                  // From the menu of a row, after the list.
        int shown = int(rows.size());
        int anchor = -1;
        for (int k = 0; k < shown; ++k)
            if (rows[k].object == selected)
                anchor = k;
        const float letter = ui::GetTextLineHeight(), high = std::floor(24 * s);
        ui::PushStyleVar(ImGuiStyleVar_ItemSpacing, {4 * s, 0});
        ImGuiListClipper inView;
        inView.Begin(shown, high);
        while (inView.Step())
        for (int k = inView.DisplayStart; k < inView.DisplayEnd; ++k) {
            auto [i, depth] = rows[k];
            auto& o = level.objects[i];
            ui::PushID(i);
            const auto p = ui::GetCursorScreenPos();
            const float width = ui::GetContentRegionAvail().x, step = std::min(18 * s, width * .35f / std::max(depth, 1));
            auto* d = ui::GetWindowDrawList();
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
            if (ui::IsItemFocused() && ui::GetCurrentContext()->NavCursorVisible && !ui::GetIO().WantTextInput) { // The arrow keys walk through the list.
                if (selected != i && (ui::IsKeyPressed(ImGuiKey_UpArrow) || ui::IsKeyPressed(ImGuiKey_DownArrow)))
                    select(i), rowSeen = i;
                if (parent && ui::IsKeyPressed(ImGuiKey_LeftArrow, false))
                    folded.insert(i);
                if (parent && ui::IsKeyPressed(ImGuiKey_RightArrow, false))
                    folded.erase(i);
            }
            if (ui::IsItemHovered() && ui::IsMouseDoubleClicked(0)) {
                select(i);
                focus();
            }
            check.mark("row:" + std::to_string(i));
            check.mark("row:" + level.objects[size_t(i)].name);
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
            ui::OpenPopupOnItemClick("row menu", ImGuiPopupFlags_MouseButtonRight);
            if (Menu menu("row menu", Menu::Mouse); menu) {
                if (ui::IsWindowAppearing() && !chosenRow)
                    select(i);
                if (ui::MenuItem("Focus", keyFor("focus").c_str()))
                    run = [this] { focus(); };
                if (level.plane == Plane::None && ui::MenuItem("Look from here"))
                    run = [this] { viewFromObject(); };
                ui::SetItemTooltip("Along its blue axis, as a camera from a glTF file looks");
                ui::BeginDisabled(sim.has_value());
                if (ui::MenuItem("Rename", keyFor("rename").c_str()))
                    run = [this] { renameObject(); };
                check.mark("rename object");
                if (ui::MenuItem("Clone", keyFor("clone").c_str()))
                    run = [this] { duplicate(); };
                if (ui::MenuItem(solo.empty() ? "Show only this" : "Show all again", keyFor("solo").c_str()))
                    run = [this] { toggleSolo(); };
                check.mark("show only");
                if (!children[i].empty() && ui::MenuItem("Select all in it"))
                    run = [this, i] {
                        for (int k : familyOf(level, i))
                            selection.insert(k);
                    };
                if (ui::MenuItem("Take out of its parent", nullptr, false, o.parent >= 0))
                    run = [this] { reparent(chosen(), -1); };
                ui::Separator();
                ui::TextDisabled("Add inside it");
                addItems(run, i);
                ui::Separator();
                if (dangerItem("Delete", keyFor("delete").c_str()))
                    run = [this] { remove(); };
                ui::EndDisabled();
            } else
                ui::SetItemTooltip("%s   /   Double-click to focus", o.name.c_str());
            const auto after = ui::GetCursorScreenPos();
            if (parent) {
                ui::SetCursorScreenPos({x, p.y});
                if (ui::InvisibleButton("fold", {14 * s, high}))
                    if (!folded.erase(i))
                        folded.insert(i);
                foldArrow(d, {x + 7 * s, middle}, !folded.contains(i), ui::GetColorU32(rgb(ui::IsItemHovered() ? 0xe4eaf2 : 0xa1afbf)), s);
            }
            const auto [picture, color] = kindOf(o);
            icon(d, {x + 22 * s, middle}, picture, ui::GetColorU32(rgb(o.visible ? color : 0x6b7a8c)), 15 * s);
            float right = p.x + width - (eye ? high + 2 * s : 4 * s);
            if (const auto count = o.model.empty() && o.components.empty() ? children[i].size() : o.components.size()) { // How many components it has, or objects in a group.
                auto text = std::to_string(count);
                const float wide = ui::CalcTextSize(text.c_str()).x + 12 * s;
                if (right - wide > x + 90 * s) {
                    d->AddRectFilled({right - wide, p.y + 2 * s}, {right, p.y + high - 2 * s}, ui::GetColorU32(rgb(0x303b4b)), 9 * s);
                    d->AddText({right - wide + 6 * s, middle - letter / 2}, ui::GetColorU32(rgb(0xa1afbf)), text.c_str());
                    right -= wide + 4 * s;
                }
            }
            if (i == renamingRow) {
                ui::SetCursorScreenPos({x + 34 * s, p.y});
                ui::SetNextItemWidth(std::max(60 * s, right - x - 34 * s));
                if (std::exchange(renameStarts, false))
                    ui::SetKeyboardFocusHere();
                ui::PushStyleVar(ImGuiStyleVar_FramePadding, {4 * s, (high - ui::GetTextLineHeight()) / 2});
                const bool enter = ui::InputText("##new name", rowName, sizeof(rowName), ImGuiInputTextFlags_EnterReturnsTrue | ImGuiInputTextFlags_AutoSelectAll);
                ui::PopStyleVar();
                check.mark("row name");
                if (enter || ui::IsItemDeactivated()) {
                    if (*rowName && o.name != rowName && !ui::IsKeyPressed(ImGuiKey_Escape, false))
                        run = [this, i, name = std::string(rowName)] {
                            auto old = level;
                            level.objects.at(size_t(i)).name = name;
                            tellRenamed(i, old.objects[size_t(i)].name);
                            history(std::move(old));
                        };
                    renamingRow = -1;
                }
                right = x + 34 * s; // The old name does not show below it.
            }
            d->PushClipRect(p, {right, p.y + high}, true);
            d->AddText({x + 36 * s, middle - letter / 2}, ui::GetColorU32(rgb(o.visible ? 0xe4eaf2 : 0x6b7a8c)), o.name.c_str());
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
                    icon(d, {p.x + width - high / 2, middle}, o.visible ? "eye" : "eye-off", ui::GetColorU32(rgb(hovered ? 0x63e1cf : 0xa1afbf)), 15 * s);
                }
            }
            ui::SetCursorScreenPos(after);
            ui::PopID();
        }
        ui::PopStyleVar();
        rowsShown = shown;
        // From Garden, HierarchyEditorSystem::preUiRender (source/editor/system/hierarchy.cpp), Apache-2.0, (c) 2022-2026 Nikita
        // Fediuchin. Changed for AQUA. See Docs/Borrowed-code.md.
        if (auto* drag = ui::GetDragDropPayload(); drag && drag->IsDataType("STUDIO_ROW") && ui::IsWindowHovered(ImGuiHoveredFlags_AllowWhenBlockedByActiveItem)) {
            const float y = ui::GetMousePos().y - ui::GetWindowPos().y, zone = 12 * s, step = std::max(1.f, 240 * s * ui::GetIO().DeltaTime);
            if (y < zone)
                ui::SetScrollY(ui::GetScrollY() - step);
            if (ui::GetWindowHeight() - y < zone)
                ui::SetScrollY(ui::GetScrollY() + step);
        }
        if (check.on())
            check.area("rows end", {ui::GetWindowPos().x, ui::GetWindowPos().y + ui::GetWindowHeight() - 12 * s}, {ui::GetWindowPos().x + 100 * s, ui::GetWindowPos().y + ui::GetWindowHeight()});
        if (!shown)
            ui::TextDisabled(*sceneFilter ? "No matches" : sim ? "Empty scene" : "Right-click to add an object");
        if (!sim) { // Below the rows: no parent.
            ui::InvisibleButton("below", {std::max(ui::GetContentRegionAvail().x, 1.f), std::max(high, ui::GetContentRegionAvail().y)});
            check.mark("below the rows");
            ui::OpenPopupOnItemClick("add menu", ImGuiPopupFlags_MouseButtonRight);
            if (Menu menu("add menu", Menu::Mouse); menu)
                addItems(run);
            else
                ui::SetItemTooltip("Right-click to add an object");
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
        const auto line = ui::GetCursorScreenPos();
        ui::GetWindowDrawList()->AddLine({ui::GetWindowPos().x, line.y}, {ui::GetWindowPos().x + ui::GetWindowWidth(), line.y}, ui::GetColorU32(ImGuiCol_Border));
        ui::SetCursorPosY(ui::GetCursorPosY() + ui::GetStyle().WindowPadding.y);
        ui::AlignTextToFramePadding();
        ui::TextDisabled("%zu selected", selection.size());
        const bool some = !level.objects.empty(), edits = some && !sim;
        const float side = ui::GetFrameHeight() + 4 * s;
        ui::SameLine();
        ui::SetCursorPosX(std::max(ui::GetCursorPosX(), ui::GetCursorPosX() + ui::GetContentRegionAvail().x - side * (edits ? 4 : some ? 2 : 1) + 4 * s));
        if (edits) {
            if (button("##clone", "copy"))
                duplicate();
            check.mark("Clone");
            ui::SetItemTooltip("%s", withKey("Clone", "clone").c_str());
            ui::SameLine(0, 4 * s);
            if (button("##delete", "trash"))
                remove();
            ui::SetItemTooltip("%s", withKey("Delete", "delete").c_str());
            ui::SameLine(0, 4 * s);
        }
        if (button("##home", "home"))
            homeView();
        ui::SetItemTooltip("The first view. Right drag to orbit, middle drag to pan, scroll to zoom");
        if (some) {
            ui::SameLine(0, 4 * s);
            if (button("##focus", "focus"))
                focus();
            check.mark("Focus");
            ui::SetItemTooltip("%s", withKey("Focus on the selection", "focus").c_str());
        }
    }
