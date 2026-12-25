    // The Brain window: what a character decides, a .brain file (engine/brain.hpp). It lays the tree out by itself: what comes
    // first is on top. While the game plays, it shows what the selected character does and knows.
    Edited<Brain> brainFile;
    std::string brainOwner; // The object with the brain.
    GraphView brainView;
    bool brainOpen = false, brainFocused = false, showMinds = false;
    int brainChosen = -1;
    static constexpr float brainWide = 176, brainHigh = 46, brainAcross = 214, brainDown = 58;
    static const Component* brainOf(const Object& o) {
        auto* brain = findComponent(o, "Brain");
        return brain ? brain : findComponent(o, "Rules");
    }
    void brainFollow() { // As the State graph window.
        if (!brainFile.settled())
            return;
        std::string path, owner;
        for (int i = 0; i < int(level.objects.size()); i++)
            if (auto* c = brainOf(level.objects[i]); c && !c->file.empty() && (path.empty() || i == selected || (c->file == brainFile.path && path != brainFile.path))) {
                path = c->file, owner = level.objects[i].name;
                if (i == selected)
                    break;
            }
        brainOwner = owner;
        if (path == brainFile.path)
            return;
        brainFile = {}, brainFile.path = path, brainChosen = -1;
        if (!path.empty())
            brainFile.now = Brain::load(path), brainView.all = true;
    }
    // Gives the selected object this brain, and what it needs. It takes the place of other components that walk.
    void useBrain(const std::string& path) {
        const bool rules = Brain::load(path).rules();
        if (level.objects.empty() || selected < 0)
            throw std::runtime_error("Select an object first");
        auto next = level;
        auto& o = next.objects[size_t(selected)];
        const auto others = rules ? 0 : std::erase_if(o.components, [](auto& c) {
            auto* type = findComponent(c.type);
            return type && type->walks && c.type != "Brain";
        });
        for (const char* type : rules ? std::vector{"Rules"} : std::vector{"Team", "Senses", "Brain"})
            if (!findComponent(o, type)) {
                if (auto problem = componentProblem(o, {type, {}}); !problem.empty())
                    throw std::runtime_error(problem);
                o.components.push_back({type, {}});
            }
        if (o.components.size() > 8)
            throw std::runtime_error("An object can have 8 components. A brain needs three, Team, Senses and Brain, and rules need one");
        for (auto& c : o.components)
            if (c.type == (rules ? "Rules" : "Brain"))
                c.file = fs::absolute(path).lexically_normal().string();
        next.validate();
        replace(std::move(next), selected);
        brainOpen = true;
        const bool maps = std::ranges::any_of(level.objects, [](auto& one) { return findComponent(one, "Navigation") != nullptr; });
        message = rules ? "The rules work when you press Play" : others ? "The brain takes the place of the other component that walked" : maps ? "It thinks now. Press Play" : "It thinks now. Add Navigation to an empty object, so that it finds its way around walls";
    }
    void newBrain(const Brain::Ready& ready) {
        if (level.objects.empty() || selected < 0)
            throw std::runtime_error("Select an object first");
        const auto path = newAsset("Brains", ready.name, ".brain");
        Brain::parse(ready.text).save(path);
        useBrain(path);
    }
    void addCharacter(const Brain::Ready& ready) { // A body that can walk, with a brain.
        add("@bean");
        auto& o = level.objects[size_t(selected)];
        o.name = ready.name, o.body = Body::Fixed;
        o.transform.scale = {.8f, .9f, .8f};
        if (findComponent("HealthComponent"))
            o.components.push_back({"HealthComponent", {{"who", 1.f}}});
        o.transform.position = surfaceBelow(level, level.matrices(), o.transform.position) + Vec3{0, footOf(o), 0};
        newBrain(ready);
        if (std::string_view(ready.name) == "Companion" || std::string_view(ready.name) == "Villager")
            for (auto& c : level.objects[size_t(selected)].components)
                if (c.type == "Team")
                    c.values["team"] = 1;
    }
    static bool brainNamed(const Brain::Node& n) { // Its text is only a name for people. An If and a Score need it only for a number.
        const auto first = [&] { return int(n.values[0]); };
        return n.kind == "if" || n.kind == "when" ? first() != 7 && first() != 8 && first() != 16 : n.kind == "score" ? first() != 3 : !Brain::kind(n.kind).text;
    }
    static std::string brainWords(const Brain::Node& n) { // What it says under its name.
        auto& k = Brain::kind(n.kind);
        auto choice = [](const char* all, int at) {
            while (at-- > 0)
                all += std::strlen(all) + 1;
            return std::string(all);
        };
        std::string out;
        for (size_t f = 0; f < k.fields.size(); f++) {
            auto& field = k.fields[f];
            if (field.name == "not") {
                if (n.values[f] > 0)
                    out = "Not: " + out;
            } else if (field.choices)
                out += (out.empty() ? "" : ", ") + choice(field.choices, int(n.values[f]));
            else if (field.name == "value" && (n.kind == "if" || n.kind == "when")) {
                if (const int what = int(n.values[0]); what > 2 && what != 13 && what != 16)
                    out += std::format(" {:g}", n.values[f]);
            } else if (n.values[f] != field.value || f == 0)
                out += (out.empty() ? "" : ", ") + field.name + std::format(" {:g}", n.values[f]);
        }
        if (!brainNamed(n) && !n.text.empty())
            out = n.text + (out.empty() ? "" : ", " + out);
        return out;
    }
    static std::string brainTitle(const Brain::Node& n) {
        auto& k = Brain::kind(n.kind);
        return !brainNamed(n) || n.text.empty() ? k.title : k.most == 1 ? k.title + (": " + n.text) : n.text;
    }
    void addPart(const std::string& kind) { // Below the chosen one, or beside it.
        auto& b = brainFile.now;
        int to = brainChosen < 0 ? 0 : brainChosen;
        while (to >= 0 && !b.takes(size_t(to)))
            to = b.parent(size_t(to));
        if (to < 0)
            throw std::runtime_error("The first part of this brain can have no more children");
        brainFile.change();
        brainChosen = int(b.add(size_t(to), kind)), brainView.all = true;
    }
    void removePart() {
        if (brainChosen > 0 && brainChosen < int(brainFile.now.nodes.size()))
            brainFile.change(), brainFile.now.remove(size_t(brainChosen)), brainChosen = -1;
    }
    const Minds::Mind* mindOf(int object) const { // While it plays.
        if (!parts || object < 0)
            return nullptr;
        auto& all = parts->minds()->minds;
        auto it = all.find(size_t(object));
        return it == all.end() ? nullptr : &it->second;
    }
    void brainGraph(float wide) {
        ui::BeginChild("brain graph", {wide, 0}, 0, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
        auto& b = brainFile.now;
        auto& v = brainView;
        auto* d = ui::GetWindowDrawList();
        std::vector<ImVec2> places(b.nodes.size());
        float down = 0, right = 0;
        for (size_t i = b.nodes.size(); i-- > 0;) // From below: a parent stands beside the middle of its children.
            right = std::max(right, places[i].x = float(b.nodes[i].depth) * brainAcross);
        for (size_t i = 0; i < b.nodes.size(); i++)
            if (b.end(i) == i + 1)
                places[i].y = down, down += brainDown;
        for (size_t i = b.nodes.size(); i-- > 0;)
            if (const auto below = b.children(i); !below.empty())
                places[i].y = (places[below.front()].y + places[below.back()].y) / 2;
        v.ground(scaleFactor(), {0, 0}, {right + brainWide, down});
        const float z = v.z;
        const auto mouse = v.mouse();
        if (v.over && ui::IsMouseReleased(0) && ui::GetMouseDragDelta(0).x == 0 && ui::GetMouseDragDelta(0).y == 0)
            brainChosen = -1;
        v.grid();
        using Mind = Minds::Mind;
        const auto* mind = mindOf(placeOf(brainOwner));
        const ImU32 quiet = IM_COL32(110, 130, 155, 255), gold = IM_COL32(255, 214, 90, 255), pale = IM_COL32(222, 229, 238, 255), green = IM_COL32(57, 181, 138, 255), red = IM_COL32(214, 92, 84, 255);
        auto result = [&](size_t i) { return mind && mind->nodes.size() == b.nodes.size() ? mind->nodes[i] : Mind::No; };
        for (size_t i = 1; i < b.nodes.size(); i++) {
            const auto from = places[size_t(b.parent(i))], to = places[i];
            const auto one = v.at(from.x + brainWide, from.y + brainHigh / 2), two = v.at(to.x, to.y + brainHigh / 2);
            const float bend = (two.x - one.x) / 2;
            const bool goes = result(i) == Mind::Goes;
            d->AddBezierCubic(one, {one.x + bend, one.y}, {two.x - bend, two.y}, two, goes ? gold : quiet, (goes ? 3.f : 1.8f) * z);
        }
        int under = -1, dropped = -1;
        for (size_t i = 0; i < b.nodes.size(); i++)
            if (const auto p = places[i]; mouse.x >= p.x && mouse.x <= p.x + brainWide && mouse.y >= p.y && mouse.y <= p.y + brainHigh)
                under = int(i);
        for (size_t i = 0; i < b.nodes.size(); i++) {
            auto& n = b.nodes[i];
            const auto p = places[i];
            ui::PushID(int(i));
            ui::SetCursorScreenPos(v.at(p.x, p.y));
            ui::SetNextItemAllowOverlap();
            ui::InvisibleButton("part", {brainWide * z, brainHigh * z});
            check.mark("part " + std::to_string(i));
            if (ui::IsItemActivated())
                brainChosen = int(i);
            const bool pulled = i && ui::IsItemActive() && ui::IsMouseDragging(0, 5);
            if (i && ui::IsItemDeactivated() && ui::GetIO().MouseDragMaxDistanceSqr[0] > 25)
                dropped = int(i);
            ui::SetItemTooltip("%s", Brain::kind(n.kind).help);
            const auto a = v.at(p.x, p.y), c = v.at(p.x + brainWide, p.y + brainHigh);
            const size_t most = Brain::kind(n.kind).most;
            const auto now = result(i);
            const bool target = under == int(i) && brainChosen > 0 && brainChosen != under && ui::IsMouseDragging(0, 5) && b.takes(i);
            d->AddRectFilled(a, c, IM_COL32(36, 44, 56, 255), 6 * z);
            d->AddRectFilled(a, {a.x + 6 * z, c.y}, most == 0 ? green : most == 1 ? IM_COL32(222, 160, 70, 255) : IM_COL32(79, 143, 232, 255), 6 * z, ImDrawFlags_RoundTopLeft | ImDrawFlags_RoundBottomLeft);
            if (now != Mind::No || brainChosen == int(i) || target)
                d->AddRect(a, c, target || now == Mind::Goes ? gold : now == Mind::Works ? green : now == Mind::Fails ? red : IM_COL32(255, 255, 255, 255), 6 * z, (now == Mind::Goes || target ? 3.5f : 2.f) * z);
            v.words(p.x + 14, p.y + 5, 15, brainWide - 22, 19, pale, brainTitle(n), false);
            v.words(p.x + 14, p.y + 25, 12, brainWide - 22, 17, IM_COL32(160, 175, 194, 255), brainWords(n), false);
            if (pulled)
                d->AddLine(v.at(p.x + 8, p.y + brainHigh / 2), ui::GetIO().MousePos, gold, 2 * z);
            ui::PopID();
        }
        d->PopClipRect();
        if (dropped > 0 && under >= 0 && under != dropped && !sim) { // After the loop, because this changes the list.
            brainFile.change();
            brainChosen = int(b.move(size_t(dropped), size_t(under)));
        }
        ui::EndChild();
    }
    void partFields(size_t i) {
        auto& b = brainFile.now;
        auto& n = b.nodes[i];
        auto& k = Brain::kind(n.kind);
        if (headTrash(k.title, i > 0))
            return removePart();
        check.mark("part delete");
        hint(k.help);
        field(brainNamed(n) ? "Name" : "Text");
        char buffer[301];
        snprintf(buffer, sizeof(buffer), "%s", n.text.c_str());
        const bool clip = n.kind == "clip" || n.kind == "attack", object = !brainNamed(n) && (n.kind == "if" || n.kind == "when" ? int(n.values[0]) == 16 || int(n.values[0]) == 14 : std::ranges::count(std::vector<std::string>{"go", "patrol", "use", "show", "move", "copy", "sound", "harm", "bring"}, n.kind) > 0), other = n.kind == "brain";
        if (clip || object || other)
            ui::SetNextItemWidth(ui::GetContentRegionAvail().x - ui::GetFrameHeight() - ui::GetStyle().ItemSpacing.x);
        if (ui::InputText("##text", buffer, sizeof(buffer)))
            brainFile.change(), n.text = buffer;
        check.mark("part text");
        ui::SetItemTooltip("%s", brainNamed(n) ? "Only for you: what this part is for" : k.text);
        if (clip || object || other) {
            ui::SameLine();
            if (ui::BeginCombo("##names", nullptr, ImGuiComboFlags_NoPreview | ImGuiComboFlags_PopupAlignLeft)) {
                std::vector<std::string> names;
                if (clip) {
                    if (auto* clips = clipsBelow(placeOf(brainOwner)))
                        names = *clips;
                } else if (other) {
                    std::error_code none;
                    for (auto& e : fs::directory_iterator(fs::path(brainFile.path).parent_path(), none))
                        if (e.path().extension() == ".brain" && e.path().filename() != fs::path(brainFile.path).filename())
                            names.push_back(e.path().stem().string());
                } else {
                    if (n.kind == "go" || n.kind == "harm")
                        names.push_back("player");
                    for (auto& o : level.objects)
                        if ((n.kind != "use" || findComponent(o, "Spot")) && !std::ranges::count(names, o.name))
                            names.push_back(o.name);
                }
                for (auto& name : names)
                    if (ui::Selectable(name.c_str(), name == n.text)) {
                        brainFile.change();
                        n.text = n.kind == "patrol" && !n.text.empty() ? n.text + ", " + name : name;
                    }
                if (names.empty())
                    ui::TextDisabled("%s", clip ? "The character has no clips" : other ? "There is no other .brain file in this folder" : "Add an object with a Spot first");
                ui::EndCombo();
            }
            check.mark("part names");
        }
        for (size_t f = 0; f < k.fields.size(); f++) {
            auto& one = k.fields[f];
            float& value = n.values[f];
            ui::PushID(int(f));
            auto label = one.name;
            label[0] = char(std::toupper(label[0]));
            if (one.choices) {
                field(label.c_str());
                int at = int(value);
                if (ui::Combo("##choice", &at, one.choices, 14))
                    brainFile.change(), value = float(at);
            } else if (one.whole && one.low == 0 && one.high == 1) {
                bool on = value > 0;
                if (tick(label.c_str(), &on))
                    brainFile.change(), value = on;
            } else {
                field(label.c_str());
                float now = value;
                if (ui::DragFloat("##number", &now, one.whole ? .1f : .03f, one.low, one.high, one.whole ? "%.0f" : "%.2f", ImGuiSliderFlags_AlwaysClamp))
                    brainFile.change(), value = one.whole ? std::round(now) : now;
            }
            check.mark("part " + one.name);
            ui::SetItemTooltip("%s", one.help.c_str());
            ui::PopID();
        }
        if (!i)
            return;
        ui::Spacing();
        const auto beside = b.children(size_t(b.parent(i)));
        for (const int by : {-1, 1}) {
            ui::BeginDisabled(by < 0 ? beside.front() == i : beside.back() == i);
            if (ui::Button(by < 0 ? "Earlier" : "Later"))
                brainFile.change(), brainChosen = int(b.shift(i, by));
            check.mark(by < 0 ? "part earlier" : "part later");
            ui::EndDisabled();
            if (by < 0)
                ui::SameLine();
        }
    }
    void mindFields(const Minds::Mind& m) { // What it knows now.
        ui::PushFont(strong, 0);
        ui::TextUnformatted(brainOwner.c_str());
        ui::PopFont();
        const auto named = [&](size_t who) { return who == player ? std::string("the player") : who < level.objects.size() ? level.objects[who].name : ""; };
        ui::TextWrapped("Foe: %s", m.foe ? named(*m.foe).c_str() : "none");
        for (auto& [who, k] : m.known)
            ui::TextWrapped("%s: %s", named(who).c_str(), k.sight ? k.sure < 1 ? std::format("{:.0f}% sure", k.sure * 100).c_str() : "sees it" : std::format("seen {:.1f} s ago", k.ago).c_str());
        if (m.odd)
            ui::TextWrapped("Something odd, %.1f s ago", m.oddAgo);
        if (m.hurtAgo < 60)
            ui::TextWrapped("Was hurt %.1f s ago", m.hurtAgo);
        for (auto& [name, value] : m.notes)
            ui::TextWrapped("Note %s: %g", name.c_str(), value);
    }
    void readyBrains(bool character, const std::function<void(const Brain::Ready&)>& run) {
        for (auto& one : Brain::ready()) {
            if (character && std::string_view(one.name) == "Rules")
                continue;
            if (ui::MenuItem(one.name))
                run(one);
            check.mark((character ? "+ " : "brain ") + std::string(one.name));
            ui::SetItemTooltip("%s", one.help);
        }
    }
    void brainPanel() {
        brainFocused = false;
        if (!brainOpen)
            return;
        attempt([&] { brainFollow(); });
        const auto kept = brainFile.now;
        const float s = scaleFactor(), bottom = ui::GetMainViewport()->WorkPos.y + ui::GetMainViewport()->WorkSize.y, high = std::max(bottom - vy - vh, 250 * s);
        ui::SetNextWindowPos({vx, bottom - high}, ImGuiCond_FirstUseEver); // As the State graph window.
        ui::SetNextWindowSize({std::min(std::max(760 * s, vw), width - vx), high}, ImGuiCond_FirstUseEver);
        if (ui::Begin("Brain", &brainOpen)) {
            brainFocused = ui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows);
            auto& b = brainFile.now;
            const bool can = !sim && selected >= 0 && !level.objects.empty();
            auto fresh = [&](const char* label) {
                ui::BeginDisabled(!can);
                if (button(label, "plus"))
                    ui::OpenPopup("ready brains");
                check.mark("new brain");
                ui::EndDisabled();
                if (Menu menu("ready brains"); menu)
                    readyBrains(false, [&](auto& one) { attempt([&] { newBrain(one); }); });
            };
            if (brainFile.path.empty()) {
                ui::TextWrapped("A brain decides what a character does: walk around, hunt, hide, search or sit on a bench. Rules decide what happens in the level, without code. %s", can ? "Choose one to begin with, and change it." : "Select an object to give it one.");
                fresh("Brain for the selected object");
            } else if (b.nodes.empty()) // Editing would write over a file that has an error.
                ui::TextWrapped("%s cannot be read. See the Console.", brainFile.path.c_str());
            else {
                if (brainChosen >= int(b.nodes.size()))
                    brainChosen = -1; // After an undo.
                ui::BeginDisabled(sim.has_value()); // Play has read the file already.
                if (button("Part", "plus", Look::Filled))
                    ui::OpenPopup("brain parts");
                check.mark("+ part");
                if (Menu menu("brain parts", Menu::Below, 200); menu) {
                    const char* const heads[]{"Choices", "Conditions", "Tasks"};
                    for (int group = 0; group < 3; group++) {
                        ui::SeparatorText(heads[group]);
                        for (auto& k : Brain::kinds())
                            if ((k.most == 0 ? 2 : k.most == 1 ? 1 : 0) == group) {
                                static const std::set<std::string> walks{"go", "patrol", "wander", "attack", "circle", "cover", "flee", "search", "look", "use"};
                                if (std::string_view(k.name) == "rules" || (b.rules() && walks.contains(k.name)))
                                    continue; // The first part of a file, and what only a character can do.
                                if (ui::MenuItem(k.title))
                                    attempt([&] { addPart(k.name); });
                                check.mark(std::string("+ part ") + k.name);
                                ui::SetItemTooltip("%s", k.help);
                            }
                    }
                }
                travelButtons(brainFile, "brain");
                ui::EndDisabled();
                if (can && !brainOf(level.objects[size_t(selected)])) { // Another object is selected.
                    flow(wideOf("Brain for the selected object", true));
                    fresh("Brain for the selected object");
                }
                flow(tickWide("Show in 3D"));
                tick("Show in 3D", &showMinds);
                check.mark("show minds");
                ui::SetItemTooltip("What each character sees and knows, in the 3D view");
                const auto name = fs::path(brainFile.path).filename().string();
                atRight(ui::CalcTextSize(name.c_str()).x + ui::GetStyle().ItemSpacing.x + wideOf("Show all"));
                ui::AlignTextToFramePadding();
                ui::TextDisabled("%s", name.c_str());
                ui::SameLine();
                if (ui::Button("Show all"))
                    brainView.all = true;
                check.mark("brain show all");
                brainGraph(std::max(ui::GetContentRegionAvail().x - 268 * s - ui::GetStyle().ItemSpacing.x, 100.f));
                ui::SameLine();
                ui::BeginChild("brain fields", {0, 0});
                if (auto* mind = mindOf(placeOf(brainOwner)))
                    mindFields(*mind), ui::Separator();
                ui::BeginDisabled(sim.has_value());
                if (brainChosen >= 0)
                    partFields(size_t(brainChosen));
                else if (!sim)
                    ui::TextWrapped("The parts are tried from the top. Select one to change it. Drag it onto another part to move it there.");
                ui::EndDisabled();
                ui::EndChild();
            }
        }
        ui::End();
        if (sim) // As in the State graph window.
            brainFile.now = kept, brainFile.before.reset();
    }
    // What the characters see and know, and the zones and spots. Of the selected object also when this is off.
    void mindLines(const std::vector<Matrix>& poses) {
        const ImU32 blue = IM_COL32(110, 190, 255, 200), red = IM_COL32(255, 90, 80, 255), amber = IM_COL32(255, 190, 80, 255);
        for (size_t i = 0; i < level.objects.size() && i < poses.size(); i++) {
            if (!showMinds && int(i) != selected)
                continue;
            const auto& m = poses[i].m;
            const Vec3 at{m[12], m[13], m[14]};
            for (auto& c : level.objects[i].components) {
                auto of = [&](const char* name) { // The number that it has, or its default.
                    if (auto it = c.values.find(name); it != c.values.end())
                        return it->second;
                    if (auto* type = findComponent(c.type))
                        for (auto& f : type->fields)
                            if (f.name == name)
                                return f.value;
                    return 0.f;
                };
                if (c.type == "Senses" && level.plane == Plane::None) {
                    const float half = of("angle") * 3.14159265f / 360, reach = of("sees"), turn = std::atan2(m[8], m[10]);
                    const auto edge = [&](float a) { return at + Vec3{std::sin(turn + a), 0, std::cos(turn + a)} * reach; };
                    constexpr int pieces = 24;
                    for (int k = 0; k < pieces; k++)
                        line(edge(mix(-half, half, float(k) / pieces)), edge(mix(-half, half, float(k + 1) / pieces)), blue);
                    if (half < 3.1f)
                        line(at, edge(-half), blue), line(at, edge(half), blue);
                } else if (c.type == "Zone") {
                    const Vec3 h{of("width") / 2, of("height") / 2, of("depth") / 2};
                    for (int k = 0; k < 4; k++) {
                        const float x[]{-h.x, h.x, h.x, -h.x}, zs[]{-h.z, -h.z, h.z, h.z};
                        const int n = (k + 1) % 4;
                        for (const float y : {-h.y, h.y})
                            line(at + Vec3{x[k], y, zs[k]}, at + Vec3{x[n], y, zs[n]}, amber);
                        line(at + Vec3{x[k], -h.y, zs[k]}, at + Vec3{x[k], h.y, zs[k]}, amber);
                    }
                } else if (c.type == "Spot") {
                    const auto ahead = unit(Vec3{m[8], m[9], m[10]});
                    line(at, at + ahead * .8f, amber, 3), note(at, level.objects[i].name, amber);
                }
            }
            if (auto* mind = mindOf(int(i))) {
                for (auto& [who, k] : mind->known)
                    line(at, k.at, mind->foe == who ? red : amber, k.sight ? 3.f : 1.2f);
                if (mind->odd)
                    note(*mind->odd, "?", amber);
                if (auto it = parts->minds()->covers.find(i); it != parts->minds()->covers.end())
                    note(it->second.at, "cover", blue);
            }
        }
    }
