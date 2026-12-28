    // The Story window: the graph of a .story file (engine/story.hpp). As in the Animator, each finished change is saved at once.
    Edited<Story> storyFile;
    Story& story = storyFile.now;
    std::string& storyPath = storyFile.path; // Empty: this level has none.
    std::string storyOwner;                  // The object with it.
    bool storyOpen = false, storyFocused = false;
    int storyNode = 0, storyPlayed = 0; // The selected step, and the one that played in the last frame.
    GraphView storyView;
    ImVec2 storyAdd{};        // Where the menu puts a new step, in the graph.
    bool storyReveal = false; // In the next frame: show the selected step.
    std::pair<int, int> storyLink{0, 0}; // A way that the mouse pulls: a step and which of its ways. For the menu also.
    enum class StoryPick { None, Object, Place } storyPick = StoryPick::None; // What the next click in the 3D view chooses.
    static constexpr const char* storyNames[]{"Start", "Say", "Choose", "Goal", "Wait", "Check", "Change", "Object", "Note", "Group"}; // As Story::Kind.
    static constexpr const char* storyHelps[]{"", "Somebody says something", "The player answers, and each answer goes its own way", "The player must go to a place on the map",
                                              "Some time, or a channel of a Switch", "Goes one of two ways: a number such as coins, or a channel",
                                              "Changes a number, or turns a channel on: doors, lifts, lights, cutscenes", "Shows or hides an object, or plays its sound or a clip",
                                              "Words for yourself. The game does not use them",
                                              "A frame with a name. The steps inside move with it"};
    static ImU32 storyColor(Story::Kind kind) {
        static constexpr ImU32 colors[]{0x9aa7b8, 0x4f8fe8, 0x9b6be0, 0x39b58a, 0x7a8798, 0xd9a441, 0xe0705a, 0xc95f9e, 0xe6d27a, 0x5f7f9c};
        const auto c = colors[size_t(kind)];
        return IM_COL32(c >> 16, c >> 8 & 255, c & 255, 255);
    }
    static const Component* storyOf(const Object& o) { return findComponent(o, "Story"); }
    // A 3D level that needs a player: Play then also walks, from the Player start.
    bool needsPlayer() const { return std::any_of(level.objects.begin(), level.objects.end(), [](auto& o) { return storyOf(o) || findComponent(o, "Press") || findComponent(o, "Rules") || findComponent(o, "SecondPlayer") || isPlayer(o); }); }
    void storyChange() { storyFile.change(); }
    // The story of the selected object, else the one that is open, else the first in the level.
    void storyFollow() {
        if (!storyFile.settled())
            return;
        std::string path, owner;
        for (int i = 0; i < int(level.objects.size()); i++)
            if (auto* c = storyOf(level.objects[i]); c && !c->file.empty() && (path.empty() || i == selected || (c->file == storyPath && path != storyPath))) {
                path = c->file, owner = level.objects[i].name;
                if (i == selected)
                    break;
            }
        storyOwner = owner;
        if (path == storyPath)
            return;
        storyFile = {}, storyPath = path, storyNode = 0, storyPick = StoryPick::None;
        storyView.pan = {30 * scaleFactor(), 40 * scaleFactor()}, storyView.zoom = .8f;
        if (!path.empty())
            story = Story::load(path), storyNode = story.nodes[0].id;
    }
    void useStory(const std::string& path) { // On the selected object if it has a Story, else on a new one.
        Story::load(path);
        const auto full = fs::absolute(path).lexically_normal().string();
        auto next = level;
        int at = -1;
        for (int i = 0; i < int(level.objects.size()); i++)
            if (auto* c = storyOf(level.objects[i]); c && (c->file == full || (i == selected && at < 0)))
                at = i;
        if (at < 0) {
            at = int(next.objects.size());
            Object o;
            o.name = "Story", o.model = "";
            o.components.push_back({"Story", {}});
            next.objects.push_back(o);
        }
        for (auto& c : next.objects[at].components)
            if (c.type == "Story")
                c.file = full;
        replace(std::move(next), at);
        storyOpen = true;
    }
    void newStory() {
        auto path = newAsset("Stories", "Story", ".story");
        Story fresh;
        fresh.add(Story::Kind::Start, 0, 0);
        fresh.save(path);
        useStory(path);
        message = "New story " + fs::path(path).filename().string();
    }
    static float storyAcross(const Story::Node& n) { return n.kind == Story::Kind::Group ? n.wide : storyWide; }
    static float storyHigh(const Story::Node& n) { // In the graph.
        if (n.kind == Story::Kind::Group)
            return n.high;
        if (n.kind == Story::Kind::Note) {
            int lines = 1;
            for (size_t i = 0, along = 0; i < n.text.size(); i++)
                if (n.text[i] == '\n' || ++along > 26)
                    lines++, along = 0;
            return 38 + 16 * float(std::clamp(lines, 2, 12));
        }
        return n.kind == Story::Kind::Start ? 26.f : 70.f + (n.ways.size() > 1 ? 22.f * float(n.ways.size()) : 0);
    }
    static constexpr float storyWide = 210;
    static ImVec2 storyPin(const Story::Node& n, int way) { // Where that way begins.
        return {n.x + storyWide, n.y + (n.ways.size() > 1 ? 81 + 22.f * float(way) : 13)};
    }
    static std::string storyWords(const Story::Node& n) {
        const auto name = n.object.empty() ? std::string("...") : n.object;
        const auto number = std::format("{:g}", n.value);
        switch (n.kind) {
        case Story::Kind::Say:
        case Story::Kind::Choose: return (n.object.empty() ? "" : n.object + ": ") + n.text;
        case Story::Kind::Goal: return (n.text.empty() ? "Go to" : n.text) + "\nPlace: " + name + (n.mode ? ", checkpoint" : "");
        case Story::Kind::Wait: return n.mode == 0 ? number + " seconds" : "Until channel " + number + (n.mode == 1 ? " is on" : " is off");
        case Story::Kind::Check: return n.mode == 2 ? "Channel " + number + " is on?" : n.text + (n.mode ? " less than " : " at least ") + number + "?";
        case Story::Kind::Change: return n.mode == 0 ? n.text + " = " + number : n.mode == 1 ? n.text + (n.value < 0 ? " " : " +") + number : "Channel " + number + (n.mode == 2 ? " on" : " off");
        case Story::Kind::Object: return std::string(n.mode == 0 ? "Show " : n.mode == 1 ? "Hide " : n.mode == 2 ? "Play the sound of " : n.mode == 3 ? "Clip " + n.text + " of " : "Go to the level of ") + name;
        case Story::Kind::Note: return n.text;
        default: return "";
        }
    }
    void addStep(Story::Kind kind, float x, float y, std::pair<int, int> from) { // from: the way that goes there.
        storyChange();
        const int id = story.add(kind, std::round(x), std::round(y)).id;
        if (auto* before = story.find(from.first); before && !Story::silent(kind) && from.second < int(before->ways.size())) {
            auto& way = before->ways.at(from.second);
            story.find(id)->ways[0].to = std::exchange(way.to, id); // Between the two, when it had a next step.
            if (kind == Story::Kind::Say && (before->kind == Story::Kind::Say || before->kind == Story::Kind::Choose))
                story.find(id)->object = before->object;
        }
        storyNode = id;
    }
    void stepAfter(Story::Kind kind) { // From the toolbar: after the selected step.
        auto* n = story.find(storyNode);
        if (!n)
            n = &story.nodes[0];
        int way = 0;
        while (way + 1 < int(n->ways.size()) && n->ways[way].to)
            way++;
        if (kind == Story::Kind::Group) // Around the step.
            return addStep(kind, n->x - 30, n->y - 50, {0, 0});
        float y = n->y + (n->ways.size() > 1 ? 130.f * float(way) : 0), x = n->x + storyWide + 60;
        for (bool moved = true; std::exchange(moved, false);) // A free place.
            for (auto& o : story.nodes)
                if (o.kind != Story::Kind::Group && std::abs(o.x - x) < storyWide && y < o.y + storyHigh(o) + 10 && o.y < y + 125)
                    y = o.y + storyHigh(o) + 20, moved = true;
        addStep(kind, x, y, {n->id, way});
        storyReveal = true;
    }
    void storyMenu() {
        Menu menu("story add", Menu::Mouse);
        if (!menu)
            return;
        for (int k = 1; k < int(Story::Kind::Count); k++) {
            if (ui::MenuItem(storyNames[k]))
                addStep(Story::Kind(k), storyAdd.x, storyAdd.y - 13, storyLink);
            ui::SetItemTooltip("%s", storyHelps[k]);
        }
        if (auto* n = story.find(storyLink.first); n && n->ways[storyLink.second].to) {
            ui::Separator();
            if (ui::MenuItem("No next step"))
                storyChange(), n->ways[storyLink.second].to = 0;
        }
    }
    std::vector<int> storyHeld; // The steps that move with the group that the mouse drags.
    void storyFrame(Story::Node& n) {
        auto& v = storyView;
        auto* d = ui::GetWindowDrawList();
        const auto a = v.at(n.x, n.y), b = v.at(n.x + n.wide, n.y + n.high);
        const auto color = storyColor(n.kind);
        d->AddRectFilled(a, b, (color & 0xffffff) | 0x28000000, 8 * v.z);
        d->AddRectFilled(a, {b.x, a.y + 26 * v.z}, (color & 0xffffff) | 0x90000000, 8 * v.z, ImDrawFlags_RoundTopLeft | ImDrawFlags_RoundTopRight);
        d->AddRect(a, b, n.id == storyNode ? IM_COL32(255, 255, 255, 255) : color, 8 * v.z, (n.id == storyNode ? 2.f : 1.f) * v.z);
        v.words(n.x + 14, n.y + 5, 15, n.wide - 28, 18, IM_COL32(236, 242, 250, 255), n.text, false);
        const auto move = ui::GetIO().MouseDelta;
        ui::PushID(n.id);
        ui::SetCursorScreenPos(a);
        ui::SetNextItemAllowOverlap();
        ui::InvisibleButton("group", {n.wide * v.z, 26 * v.z}); // Only its head: the mouse moves the view between the steps.
        check.mark("story step " + std::to_string(n.id));
        if (ui::IsItemActivated()) {
            storyNode = n.id, storyHeld = {n.id};
            for (auto& o : story.nodes)
                if (const float x = o.x + storyAcross(o) / 2, y = o.y + storyHigh(o) / 2; &o != &n && x > n.x && x < n.x + n.wide && y > n.y && y < n.y + n.high)
                    storyHeld.push_back(o.id);
        }
        if (ui::IsItemActive() && ui::IsMouseDragging(0, 3)) {
            storyChange();
            for (int id : storyHeld)
                if (auto* o = story.find(id))
                    o->x += move.x / v.z, o->y += move.y / v.z;
        }
        ui::SetCursorScreenPos({b.x - 16 * v.z, b.y - 16 * v.z});
        ui::SetNextItemAllowOverlap();
        ui::InvisibleButton("size", {16 * v.z, 16 * v.z});
        check.mark("story size " + std::to_string(n.id));
        d->AddTriangleFilled({b.x - 4 * v.z, b.y - 14 * v.z}, {b.x - 4 * v.z, b.y - 4 * v.z}, {b.x - 14 * v.z, b.y - 4 * v.z}, ui::IsItemHovered() || ui::IsItemActive() ? IM_COL32(255, 255, 255, 255) : color);
        if (ui::IsItemActive() && ui::IsMouseDragging(0, 0)) {
            storyChange();
            n.wide = std::max(120.f, n.wide + move.x / v.z), n.high = std::max(80.f, n.high + move.y / v.z);
        }
        ui::PopID();
    }
    void storyGraph(float wide) {
        ui::BeginChild("story graph", {wide, 0}, 0, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
        auto& io = ui::GetIO();
        auto* d = ui::GetWindowDrawList();
        auto& v = storyView;
        ImVec2 low{1e9f, 1e9f}, most{-1e9f, -1e9f};
        for (auto& n : story.nodes)
            low = {std::min(low.x, n.x), std::min(low.y, n.y)}, most = {std::max(most.x, n.x + storyAcross(n)), std::max(most.y, n.y + storyHigh(n))};
        v.ground(scaleFactor(), low, most);
        const float z = v.z;
        const int playing = parts ? int(parts->kept("story " + storyOwner)) : 0; // The step where the story waits now.
        storyReveal |= std::exchange(storyPlayed, playing) != playing;
        if (auto* n = story.find(playing > 0 ? playing : storyNode); std::exchange(storyReveal, false) && n)
            v.pan = {std::clamp(v.pan.x, 20 - n->x * z, std::max(v.area.x - 20 - (n->x + storyWide) * z, 20 - n->x * z)),
                     std::clamp(v.pan.y, 10 - n->y * z, std::max(v.area.y - 10 - (n->y + storyHigh(*n)) * z, 10 - n->y * z))};
        auto at = [&](float x, float y) { return v.at(x, y); };
        const ImVec2 mouseAt = v.mouse();
        if (v.over && ui::IsMouseReleased(1) && ui::GetMouseDragDelta(1).x == 0 && ui::GetMouseDragDelta(1).y == 0)
            storyAdd = mouseAt, storyLink = {0, 0}, ui::OpenPopup("story add");
        v.grid();
        auto curve = [&](ImVec2 a, ImVec2 b, ImU32 color, float width) {
            const float bend = std::max(40 * z, std::abs(b.x - a.x) * .45f);
            d->AddBezierCubic(a, {a.x + bend, a.y}, {b.x - bend, b.y}, b, color, width * z);
        };
        for (auto& n : story.nodes)
            for (int k = 0; k < int(n.ways.size()); k++)
                if (auto* to = story.find(n.ways[k].to)) {
                    auto a = storyPin(n, k);
                    curve(at(a.x, a.y), at(to->x, to->y + 13), n.id == storyNode ? IM_COL32(190, 220, 255, 255) : IM_COL32(110, 130, 155, 255), 2);
                }
        for (auto& n : story.nodes)
            if (n.kind == Story::Kind::Group)
                storyFrame(n);
        int under = 0; // The step under the mouse.
        for (auto& n : story.nodes)
            if (n.kind != Story::Kind::Group && mouseAt.x >= n.x && mouseAt.x <= n.x + storyWide && mouseAt.y >= n.y && mouseAt.y <= n.y + storyHigh(n))
                under = n.id;
        std::pair<int, int> dropped{0, 0};
        for (auto& n : story.nodes) {
            if (n.kind == Story::Kind::Group)
                continue;
            const float high = storyHigh(n);
            const auto a = at(n.x, n.y), b = at(n.x + storyWide, n.y + high);
            ui::PushID(n.id);
            ui::SetCursorScreenPos(a);
            ui::SetNextItemAllowOverlap();
            ui::InvisibleButton("step", {storyWide * z, high * z});
            check.mark("story step " + std::to_string(n.id));
            if (ui::IsItemActivated()) {
                storyNode = n.id;
                if (auto i = placeOf(n.object); i >= 0 && !sim)
                    select(i); // Then the handles move the place in the 3D view.
            }
            if (ui::IsItemActive() && ui::IsMouseDragging(0, 3)) {
                storyChange();
                n.x += io.MouseDelta.x / z, n.y += io.MouseDelta.y / z;
            }
            const auto problem = storyProblem(story, n, level);
            const bool chosen = n.id == storyNode, now = n.id == playing;
            d->AddRectFilled(a, b, IM_COL32(36, 44, 56, 255), 6 * z);
            d->AddRectFilled(a, {b.x, a.y + 26 * z}, storyColor(n.kind), 6 * z, high > 26 ? ImDrawFlags_RoundTopLeft | ImDrawFlags_RoundTopRight : 0);
            const bool note = n.kind == Story::Kind::Note;
            if (chosen || now || !problem.empty())
                d->AddRect(a, b, now ? IM_COL32(255, 214, 90, 255) : chosen ? IM_COL32(255, 255, 255, 255) : IM_COL32(255, 105, 95, 255), 6 * z, (now ? 4.f : 2.f) * z);
            v.words(n.x + 14, n.y + 5, 15, storyWide - 40, 18, IM_COL32(12, 16, 22, 255), storyNames[size_t(n.kind)], false);
            if (high > 26)
                v.words(n.x + 10, n.y + 31, 14, storyWide - 20, note ? high - 34 : 34, problem.empty() ? IM_COL32(222, 229, 238, 255) : IM_COL32(255, 150, 140, 255), problem.empty() ? storyWords(n) : problem, true);
            if (n.kind != Story::Kind::Start && !note)
                d->AddCircleFilled(at(n.x, n.y + 13), 5 * z, IM_COL32(222, 229, 238, 255));
            for (int k = 0; k < int(n.ways.size()); k++) {
                const auto pin = storyPin(n, k);
                if (n.ways.size() > 1)
                    v.words(n.x + 10, pin.y - 8, 14, storyWide - 26, 18, IM_COL32(180, 195, 214, 255), n.kind == Story::Kind::Check ? k ? "No" : "Yes" : "> " + n.ways[k].text, false);
                ui::PushID(k);
                ui::SetCursorScreenPos(at(pin.x - 9, pin.y - 9));
                ui::InvisibleButton("way", {18 * z, 18 * z});
                check.mark(std::format("story way {}.{}", n.id, k));
                d->AddCircleFilled(at(pin.x, pin.y), (ui::IsItemHovered() || ui::IsItemActive() ? 8 : 6) * z, n.ways[k].to ? IM_COL32(222, 229, 238, 255) : IM_COL32(255, 214, 90, 255));
                if (ui::IsItemActive())
                    curve(at(pin.x, pin.y), io.MousePos, IM_COL32(255, 214, 90, 255), 2);
                else
                    ui::SetItemTooltip("Pull it to the next step, or to a free place for a new one");
                if (ui::IsItemDeactivated())
                    dropped = {n.id, k};
                ui::PopID();
            }
            ui::PopID();
        }
        d->PopClipRect();
        if (dropped.first && v.inside) { // After the loop, because this can change the list.
            if (auto* to = story.find(under); to && to->kind != Story::Kind::Start && !Story::silent(to->kind) && under != dropped.first)
                storyChange(), story.find(dropped.first)->ways[dropped.second].to = under;
            else if (!to || under == dropped.first) // A click on the pin opens the menu too.
                storyAdd = under ? ImVec2{mouseAt.x + 60, mouseAt.y} : mouseAt, storyLink = dropped, ui::OpenPopup("story add");
        }
        storyMenu();
        ui::EndChild();
    }
    int placeOf(const std::string& name) const {
        if (!name.empty())
            for (size_t i = 0; i < level.objects.size(); i++)
                if (level.objects[i].name == name)
                    return int(i);
        return -1;
    }
    bool storyText(const char* label, std::string& text, int lines = 1) {
        char buffer[1001];
        snprintf(buffer, sizeof(buffer), "%s", text.c_str());
        if (lines > 1)
            ui::TextDisabled("%s", label);
        else
            field(label);
        ui::PushID(label);
        const bool edited = lines > 1 ? ui::InputTextMultiline("##text", buffer, sizeof(buffer), {-1, float(lines) * ui::GetTextLineHeight() + 2 * ui::GetStyle().FramePadding.y}, ImGuiInputTextFlags_WordWrap)
                                      : ui::InputText("##text", buffer, sizeof(buffer));
        check.mark(std::string("story ") + label);
        if (edited)
            storyChange(), text = buffer;
        ui::PopID();
        return edited;
    }
    void storyObject(const char* label, std::string& name, bool place) { // A list of the names, and the mouse in the 3D view.
        field(label);
        if (ui::BeginCombo("##object", name.empty() ? "Choose..." : name.c_str(), ImGuiComboFlags_HeightLarge)) {
            std::set<std::string> all;
            for (auto& o : level.objects)
                if (!o.name.empty())
                    all.insert(o.name);
            for (auto& one : all)
                if (ui::Selectable(one.c_str(), one == name))
                    storyChange(), name = one;
            ui::EndCombo();
        }
        check.mark("story object");
        ui::BeginDisabled(sim.has_value());
        const auto pick = [&](const char* text, const char* picture, StoryPick what) {
            if (button(text, picture, storyPick == what ? Look::On : Look::Filled))
                storyPick = storyPick == what ? StoryPick::None : what;
            check.mark(std::string("story ") + text);
        };
        pick("Click it on the map", "focus", StoryPick::Object);
        if (place) {
            pick("New place on the map", "plus", StoryPick::Place);
            ui::SetItemTooltip("Click on the ground. This makes an empty object there, which you can move later.");
        }
        ui::EndDisabled();
        if (storyPick != StoryPick::None)
            hint("Now click in the 3D view. Esc: stop.", 0xffcb76);
    }
    void storyNumber(const char* label, float& value, float low, float high, const char* format) {
        field(label);
        ui::PushID(label);
        const bool whole = !std::strncmp(format, "%.0f", 4);
        float v = value;
        if (ui::DragFloat("##number", &v, whole ? .1f : .05f, low, high, format, ImGuiSliderFlags_AlwaysClamp))
            storyChange(), value = whole ? std::round(v) : v;
        check.mark(std::string("story ") + label);
        ui::PopID();
    }
    void storyVoice(Story::Node& n) { // An object with a sound, or a new one from a file.
        field("Voice");
        if (ui::BeginCombo("##voice", n.voice.empty() ? "None" : n.voice.c_str(), ImGuiComboFlags_HeightLarge)) {
            if (ui::IsWindowAppearing())
                findFiles(".wav.ogg.mp3.m4a.flac");
            if (ui::Selectable("None", n.voice.empty()))
                storyChange(), n.voice.clear();
            std::set<std::string> all;
            for (auto& o : level.objects)
                if (!o.name.empty() && !o.sound.file.empty())
                    all.insert(o.name);
            for (auto& one : all)
                if (ui::Selectable(one.c_str(), one == n.voice))
                    storyChange(), n.voice = one;
            if (!fileChoices.empty() && !sim)
                ui::SeparatorText("New, from a sound file");
            for (auto& path : fileChoices) {
                const bool chosen = !sim && ui::Selectable(fs::path(path).lexically_relative(filesBase()).generic_string().c_str());
                check.mark("voice " + fs::path(path).filename().string());
                if (chosen)
                    attempt([&] {
                        loadSound(path); // Refuses what it cannot play.
                        const int speaker = placeOf(n.object);
                        Object o;
                        o.model = "", o.parent = speaker;
                        const auto stem = "Voice " + fs::path(path).stem().string();
                        o.name = stem;
                        for (int k = 2; placeOf(o.name) >= 0; k++)
                            o.name = stem + " " + std::to_string(k);
                        o.sound.file = path, o.sound.start = SoundSource::Start::Script;
                        o.sound.reach = speaker < 0 ? 0.f : 20.f; // Without a place, equally loud everywhere.
                        auto next = level;
                        next.objects.push_back(o);
                        storyChange(), n.voice = o.name;
                        replace(std::move(next), selected);
                    });
            }
            ui::EndCombo();
        }
        check.mark("story voice");
        ui::SetItemTooltip("The sound begins with the words, and stops when the player goes on");
    }
    void storyFields() {
        auto* found = story.find(storyNode);
        if (!found) {
            ui::TextWrapped("Select a step to change it. Add steps with the buttons above, or with the right mouse button.");
            return;
        }
        auto& n = *found;
        using Kind = Story::Kind;
        ui::PushID(n.id);
        const auto dot = ui::GetCursorScreenPos();
        const float s = scaleFactor(), middle = dot.y + ui::GetFrameHeight() / 2;
        ui::GetWindowDrawList()->AddRectFilled({dot.x, middle - 4 * s}, {dot.x + 8 * s, middle + 4 * s}, ui::GetColorU32(storyColor(n.kind)), 2 * s);
        ui::SetCursorPosX(ui::GetCursorPosX() + 14 * s);
        const bool gone = headTrash(storyNames[size_t(n.kind)], n.kind != Kind::Start);
        if (n.kind != Kind::Start)
            check.mark("story delete");
        if (gone) {
            removeStep();
            ui::PopID();
            return; // n is not there any more.
        }
        if (n.kind == Kind::Start) {
            auto i = placeOf(storyOwner);
            const auto* c = i < 0 ? nullptr : storyOf(level.objects[i]);
            const float channel = c ? valueOf(*c, "channel", 0) : 0;
            ui::TextWrapped(channel > 0 ? "The story begins when channel %.0f goes on." : "The story begins when the game starts.", channel);
            ui::TextWrapped("Change this in the Inspector of %s: channel.", storyOwner.c_str());
        }
        if (n.kind == Kind::Say || n.kind == Kind::Choose) {
            storyObject("Who speaks", n.object, false);
            storyText("Or a name", n.object);
            storyText(n.kind == Kind::Say ? "Words" : "Question", n.text, 5);
            hint("{coins} shows the number coins.");
            storyVoice(n);
        }
        if (n.kind == Kind::Note)
            storyText("Note", n.text, 8);
        if (n.kind == Kind::Group)
            storyText("Name", n.text);
        if (n.kind == Kind::Choose) {
            int gone = -1;
            for (int k = 0; k < int(n.ways.size()); k++) {
                ui::PushID(k);
                storyText(("Answer " + std::to_string(k + 1)).c_str(), n.ways[k].text);
                auto& w = n.ways[k];
                int need = w.need + 1;
                field("Is there");
                if (ui::Combo("##need", &need, "Always\0When a number is at least\0When a number is less than\0When a channel is on\0"))
                    storyChange(), w.need = need - 1, w.value = need == 3 ? std::clamp(std::round(w.value), 1.f, 64.f) : w.value;
                check.mark(std::format("story need {}", k + 1));
                if (w.need == 2)
                    storyNumber("Channel", w.value, 1, 64, "%.0f");
                else if (w.need >= 0) {
                    storyText("Number", w.number);
                    ui::SetItemTooltip("Such as trust Mira, or read Letter: NoteComponent sets it when the player reads the object Letter");
                    storyNumber("Value", w.value, -1e6f, 1e6f, "%.2f");
                }
                if (w.need >= 0) {
                    storyText("Else, why not", w.reason);
                    ui::SetItemTooltip("The answer is gray with this reason. Without words it is hidden");
                }
                if (n.ways.size() > 1 && flatButton("Remove"))
                    gone = k;
                ui::PopID();
            }
            if (gone >= 0)
                storyChange(), n.ways.erase(n.ways.begin() + gone);
            if (n.ways.size() < Story::answers) {
                if (button("Answer", "plus", Look::Filled))
                    storyChange(), n.ways.push_back({"Maybe", 0});
                check.mark("story + Answer");
            }
        }
        if (n.kind == Kind::Goal) {
            storyObject("Place", n.object, true);
            storyText("Goal", n.text);
            storyNumber("Within", n.value, .1f, 1000, "%.2f m");
            ui::SetItemTooltip("Meters from the place");
            bool saves = n.mode;
            if (tick("Checkpoint", &saves))
                storyChange(), n.mode = saves;
            check.mark("story checkpoint");
            ui::SetItemTooltip("From here on, a player who falls or gets hurt comes back to this place");
        }
        if (auto* modes = Story::modes(n.kind)) {
            ui::SetNextItemWidth(-1);
            int mode = n.mode;
            if (ui::Combo("##mode", &mode, modes)) {
                storyChange(), n.mode = mode;
                if (Story::channel(n))
                    n.value = std::clamp(std::round(n.value), 1.f, 64.f);
            }
            check.mark("story mode");
        }
        if (n.kind == Kind::Wait)
            storyText("Goal", n.text);
        if (n.kind == Kind::Object) {
            storyObject("Object", n.object, false);
            if (n.mode == 3)
                storyText("Clip", n.text);
        }
        if ((n.kind == Kind::Check || n.kind == Kind::Change) && !Story::channel(n))
            storyText("Name", n.text);
        if (Story::channel(n)) {
            storyNumber("Channel", n.value, 1, 64, "%.0f");
            ui::SetItemTooltip("The same number as in a Switch, Move, Cutscene or Button");
        } else if (n.kind == Kind::Wait)
            storyNumber("Time", n.value, 0, 3600, "%.2f s");
        else if (n.kind == Kind::Check || n.kind == Kind::Change)
            storyNumber("Number", n.value, -1e6f, 1e6f, "%.2f");
        if (auto problem = storyProblem(story, n, level); !problem.empty())
            hint(problem, 0xff7066);
        ui::PopID();
    }
    Story storyKept; // At the start of this frame.
    void removeStep() {
        auto* n = story.find(storyNode);
        if (!n || n->kind == Story::Kind::Start)
            return;
        storyChange();
        const int id = n->id, next = n->ways.empty() || n->ways[0].to == id ? 0 : n->ways[0].to;
        for (auto& o : story.nodes) // The steps before it go on to the one after it.
            for (auto& w : o.ways)
                if (w.to == id)
                    w.to = next;
        story.remove(id);
        storyNode = 0;
    }
    void storyPanel() {
        storyFocused = false;
        if (!storyOpen) {
            storyPick = StoryPick::None;
            return;
        }
        attempt([&] { storyFollow(); });
        storyKept = story;
        const float s = scaleFactor();
        float bottom = ui::GetMainViewport()->WorkPos.y + ui::GetMainViewport()->WorkSize.y, high = std::max(bottom - vy - vh, 250 * s);
        ui::SetNextWindowPos({vx, bottom - high}, ImGuiCond_FirstUseEver); // Over the bottom panels, so that the 3D view stays free.
        ui::SetNextWindowSize({std::min(std::max(760 * s, vw), width - vx), high}, ImGuiCond_FirstUseEver);
        if (ui::Begin("Story", &storyOpen)) {
            storyFocused = ui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows);
            if (storyPath.empty()) {
                ui::TextWrapped("This level has no story. A story is a graph of steps: dialogue, answers, places to go to, and changes in the level.");
                ui::BeginDisabled(sim.has_value());
                if (primary("New story"))
                    attempt([&] { newStory(); });
                check.mark("new story");
                ui::EndDisabled();
                ui::TextDisabled("Or open a .story file from Content.");
            } else if (story.nodes.empty()) // Editing would write over a file that has an error.
                ui::TextWrapped("%s cannot be read. See the Console.", storyPath.c_str());
            else {
                ui::BeginDisabled(sim.has_value()); // Play has read the file already.
                ui::AlignTextToFramePadding();
                ui::TextDisabled("+");
                for (int k = 1; k < int(Story::Kind::Count); k++) {
                    const float wide = wideOf(storyNames[k]) + 14 * s;
                    flow(wide);
                    if (ui::Button((std::string("##") + storyNames[k]).c_str(), {wide, 0}))
                        stepAfter(Story::Kind(k));
                    check.mark(std::string("story + ") + storyNames[k]);
                    ui::SetItemTooltip("%s", storyHelps[k]);
                    const auto a = ui::GetItemRectMin(), b = ui::GetItemRectMax();
                    const float left = a.x + ui::GetStyle().FramePadding.x, middle = (a.y + b.y) / 2;
                    auto* d = ui::GetWindowDrawList();
                    d->AddRectFilled({left, middle - 4 * s}, {left + 8 * s, middle + 4 * s}, ui::GetColorU32(storyColor(Story::Kind(k))), 2 * s);
                    d->AddText({left + 14 * s, a.y + ui::GetStyle().FramePadding.y}, ui::GetColorU32(ImGuiCol_Text), storyNames[k]);
                }
                travelButtons(storyFile, "story");
                ui::EndDisabled();
                const auto name = fs::path(storyPath).filename().string();
                atRight(ui::CalcTextSize(name.c_str()).x + ui::GetStyle().ItemSpacing.x + wideOf("Show all"));
                ui::AlignTextToFramePadding();
                ui::TextDisabled("%s", name.c_str());
                ui::SameLine();
                if (ui::Button("Show all"))
                    storyView.all = true;
                check.mark("story show all");
                const float side = 268 * s;
                storyGraph(std::max(ui::GetContentRegionAvail().x - side - ui::GetStyle().ItemSpacing.x, 100.f));
                ui::SameLine();
                ui::BeginChild("story fields", {0, 0});
                ui::BeginDisabled(sim.has_value());
                storyFields();
                ui::EndDisabled();
                ui::EndChild();
            }
        }
        ui::End();
        if (sim) // The graph can move steps while it plays, but the file does not change.
            story = storyKept, storyFile.before.reset();
    }
    // The next click in the 3D view chooses an object or a place for the selected step. True while it takes the place of picking.
    bool pickForStory(std::vector<Matrix>& poses) {
        auto* n = story.find(storyNode);
        if (storyPick == StoryPick::None || sim || !n || ui::IsKeyPressed(ImGuiKey_Escape, false)) {
            storyPick = StoryPick::None;
            return false;
        }
        message = storyPick == StoryPick::Place ? "Click where the new place is. Esc stops." : "Click the object. Esc stops.";
        auto ray = ui::IsMouseClicked(0) ? mouseRay() : std::nullopt;
        if (!ray)
            return true;
        attempt([&] {
            float away = 0;
            const auto from = mouseEye();
            auto hit = gpu->pick(level, poses, from, *ray, &away);
            if (storyPick == StoryPick::Object) {
                if (!hit)
                    return;
                const auto& name = level.objects[*hit].name;
                if (std::count_if(level.objects.begin(), level.objects.end(), [&](auto& o) { return o.name == name; }) > 1)
                    throw std::runtime_error("More objects are named " + name + ". Give this one its own name first");
                storyChange(), n->object = name;
            } else {
                const bool flat = level.plane != Plane::None;
                const float down = flat ? ray->z : ray->y;
                if (flat || !hit) { // The plane of a 2D level, or height 0.
                    away = !flat && camera.ortho > 0 ? dot(camera.target - from, *ray) : down ? -(flat ? from.z : from.y) / down : -1;
                    if (!(away > 0 && away < 10000))
                        throw std::runtime_error("Click on the ground");
                }
                Object o;
                o.model = "";
                for (int k = 1; placeOf(o.name = "Place " + std::to_string(k)) >= 0; k++)
                    ;
                o.transform.position = from + *ray * away;
                auto next = level;
                next.objects.push_back(o);
                storyChange(), n->object = o.name;
                replace(std::move(next), int(level.objects.size()));
                poses = level.matrices(); // This frame draws the new object too.
            }
            storyPick = StoryPick::None;
            message = "The step uses " + n->object;
        });
        return true;
    }
    void storyMap(const std::vector<Matrix>& poses) { // The places on the map. Called by overlays(), after aim().
        if (!storyOpen)
            return;
        const int playing = parts ? int(parts->kept("story " + storyOwner)) : 0;
        for (auto& n : story.nodes)
            if (auto i = placeOf(n.object); i >= 0 && n.kind == Story::Kind::Goal) {
                const auto& m = poses[i].m;
                const Vec3 at{m[12], m[13], m[14]};
                const auto color = n.id == (sim ? playing : storyNode) ? IM_COL32(255, 214, 90, 255) : IM_COL32(57, 214, 160, 220);
                const bool flat = level.plane != Plane::None;
                circle(at, {n.value, 0, 0}, flat ? Vec3{0, n.value, 0} : Vec3{0, 0, n.value}, color);
                if (!flat)
                    line(at, at + Vec3{0, 1.6f, 0}, color, 2);
                note(at + Vec3{0, flat ? n.value : 1.6f, 0}, (n.text.empty() ? n.object : n.text) + (n.mode ? " (checkpoint)" : ""), color);
            }
    }
