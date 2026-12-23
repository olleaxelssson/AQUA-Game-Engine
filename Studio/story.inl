    // The Story window: the graph of a .story file (engine/story.hpp). As in the Animator, each finished change is saved at once.
    Story story;
    std::string storyPath, storyOwner; // The file in story, and the object with it. Empty: this level has none.
    std::vector<Story> storyUndo, storyRedo;
    std::optional<Story> storyBefore; // While a change goes on.
    bool storyOpen = false, storyFocused = false;
    int storyNode = 0, storyPlayed = 0; // The selected step, and the one that played in the last frame.
    ImVec2 storyPan{40, 60}, storyAdd{}; // storyAdd: where the menu puts a new step, in the graph.
    float storyZoom = .8f;
    bool storyAll = false, storyReveal = false; // In the next frame: show all steps, or the selected one.
    std::pair<int, int> storyLink{0, 0}; // A way that the mouse pulls: a step and which of its ways. For the menu also.
    enum class StoryPick { None, Object, Place } storyPick = StoryPick::None; // What the next click in the 3D view chooses.
    static constexpr const char* storyNames[]{"Start", "Say", "Choose", "Goal", "Wait", "Check", "Change", "Object"}; // As Story::Kind.
    static constexpr const char* storyHelps[]{"", "Somebody says something", "The player answers, and each answer goes its own way", "The player must go to a place on the map",
                                              "Some time, or a channel of a Switch", "Goes one of two ways: a number such as coins, or a channel",
                                              "Changes a number, or turns a channel on: doors, lifts, lights, cutscenes", "Shows or hides an object, or plays its sound or a clip"};
    static ImU32 storyColor(Story::Kind kind) {
        static constexpr ImU32 colors[]{0x9aa7b8, 0x4f8fe8, 0x9b6be0, 0x39b58a, 0x7a8798, 0xd9a441, 0xe0705a, 0xc95f9e};
        const auto c = colors[size_t(kind)];
        return IM_COL32(c >> 16, c >> 8 & 255, c & 255, 255);
    }
    static const Component* storyOf(const Object& o) { return findComponent(o, "Story"); }
    // A 3D level that needs a player: Play then also walks, from the Player start.
    bool needsPlayer() const { return std::any_of(level.objects.begin(), level.objects.end(), [](auto& o) { return storyOf(o) || findComponent(o, "Press"); }); }
    void storyChange() { // Before each change.
        if (!storyBefore)
            storyBefore = story;
    }
    void storyTravel(std::vector<Story>& from, std::vector<Story>& to) {
        if (from.empty() || storyBefore)
            return;
        to.push_back(story);
        story = std::move(from.back());
        from.pop_back();
        story.save(storyPath);
    }
    // The story of the selected object, else the one that is open, else the first in the level. And the end of a change.
    void storyFollow() {
        if (storyBefore && (ui::IsMouseClicked(0) || (!ui::IsMouseDown(0) && !ui::IsAnyItemActive()))) { // A click after typing begins another change.
            auto old = std::move(*storyBefore);
            storyBefore.reset();
            if (old.text() != story.text()) {
                storyUndo.push_back(std::move(old));
                if (storyUndo.size() > 80)
                    storyUndo.erase(storyUndo.begin());
                storyRedo.clear();
                story.save(storyPath);
            }
        }
        if (storyBefore)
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
        storyPath = path;
        story = {}, storyUndo.clear(), storyRedo.clear(), storyNode = 0, storyPick = StoryPick::None;
        storyPan = {30 * scaleFactor(), 40 * scaleFactor()}, storyZoom = .8f;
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
    static float storyHigh(const Story::Node& n) { // In the graph. The width is storyWide.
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
        case Story::Kind::Object: return std::string(n.mode == 0 ? "Show " : n.mode == 1 ? "Hide " : n.mode == 2 ? "Play the sound of " : "Clip " + n.text + " of ") + name;
        default: return "";
        }
    }
    void addStep(Story::Kind kind, float x, float y, std::pair<int, int> from) { // from: the way that goes there.
        storyChange();
        const int id = story.add(kind, std::round(x), std::round(y)).id;
        if (auto* before = story.find(from.first)) {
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
        float y = n->y + (n->ways.size() > 1 ? 130.f * float(way) : 0), x = n->x + storyWide + 60;
        for (bool moved = true; std::exchange(moved, false);) // A free place.
            for (auto& o : story.nodes)
                if (std::abs(o.x - x) < storyWide && y < o.y + storyHigh(o) + 10 && o.y < y + 125)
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
    void storyGraph(float wide) {
        ui::BeginChild("story graph", {wide, 0}, 0, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
        auto& io = ui::GetIO();
        const auto p = ui::GetCursorScreenPos(), room = ui::GetContentRegionAvail();
        const ImVec2 area{std::max(room.x, 1.f), std::max(room.y, 1.f)};
        auto* d = ui::GetWindowDrawList();
        d->AddRectFilled(p, {p.x + area.x, p.y + area.y}, IM_COL32(16, 21, 28, 255));
        ui::SetNextItemAllowOverlap();
        ui::InvisibleButton("ground", area, ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonRight | ImGuiButtonFlags_MouseButtonMiddle);
        const bool over = ui::IsItemHovered(), inside = ui::IsWindowHovered(ImGuiHoveredFlags_AllowWhenBlockedByActiveItem);
        if (ui::IsItemActive() && (ui::IsMouseDragging(0) || ui::IsMouseDragging(1) || ui::IsMouseDragging(2)))
            storyPan = {storyPan.x + io.MouseDelta.x, storyPan.y + io.MouseDelta.y};
        const float base = scaleFactor();
        if (inside && io.MouseWheel != 0 && !io.KeyCtrl) { // The point under the mouse stays there.
            const float next = std::clamp(storyZoom * std::exp(io.MouseWheel * .12f), .1f, 2.f), by = next / storyZoom;
            storyPan = {io.MousePos.x - p.x - (io.MousePos.x - p.x - storyPan.x) * by, io.MousePos.y - p.y - (io.MousePos.y - p.y - storyPan.y) * by};
            storyZoom = next;
        }
        if (std::exchange(storyAll, false)) {
            ImVec2 low{1e9f, 1e9f}, high{-1e9f, -1e9f};
            for (auto& n : story.nodes)
                low = {std::min(low.x, n.x), std::min(low.y, n.y)}, high = {std::max(high.x, n.x + storyWide), std::max(high.y, n.y + storyHigh(n))};
            storyZoom = std::clamp(std::min(area.x / (high.x - low.x + 60), area.y / (high.y - low.y + 60)) / base, .1f, 1.f);
            storyPan = {area.x / 2 - (low.x + high.x) / 2 * storyZoom * base, area.y / 2 - (low.y + high.y) / 2 * storyZoom * base};
        }
        const float z = storyZoom * base;
        const int playing = parts ? int(parts->kept("story " + storyOwner)) : 0; // The step where the story waits now.
        storyReveal |= std::exchange(storyPlayed, playing) != playing;
        if (auto* n = story.find(playing > 0 ? playing : storyNode); std::exchange(storyReveal, false) && n)
            storyPan = {std::clamp(storyPan.x, 20 - n->x * z, std::max(area.x - 20 - (n->x + storyWide) * z, 20 - n->x * z)),
                        std::clamp(storyPan.y, 10 - n->y * z, std::max(area.y - 10 - (n->y + storyHigh(*n)) * z, 10 - n->y * z))};
        auto at = [&](float x, float y) { return ImVec2{p.x + storyPan.x + x * z, p.y + storyPan.y + y * z}; };
        const ImVec2 mouseAt{(io.MousePos.x - p.x - storyPan.x) / z, (io.MousePos.y - p.y - storyPan.y) / z};
        if (over && ui::IsMouseReleased(1) && ui::GetMouseDragDelta(1).x == 0 && ui::GetMouseDragDelta(1).y == 0)
            storyAdd = mouseAt, storyLink = {0, 0}, ui::OpenPopup("story add");
        d->PushClipRect(p, {p.x + area.x, p.y + area.y}, true);
        for (float s = 40 * z, x = std::fmod(storyPan.x, s); s > 8 && x < area.x; x += s)
            for (float y = std::fmod(storyPan.y, s); y < area.y; y += s)
                d->AddRectFilled({p.x + x, p.y + y}, {p.x + x + 1.5f, p.y + y + 1.5f}, IM_COL32(255, 255, 255, 28));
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
        auto* font = ui::GetFont();
        auto words = [&](float x, float y, float size, float width, float high, ImU32 color, const std::string& text, bool wrap) {
            const auto a = at(x, y), b = at(x + width, y + high);
            const ImVec4 clip{a.x, a.y, b.x, b.y};
            d->AddText(font, size * z, a, color, text.c_str(), nullptr, wrap ? width * z : 0, &clip);
        };
        int under = 0; // The step under the mouse.
        for (auto& n : story.nodes)
            if (mouseAt.x >= n.x && mouseAt.x <= n.x + storyWide && mouseAt.y >= n.y && mouseAt.y <= n.y + storyHigh(n))
                under = n.id;
        std::pair<int, int> dropped{0, 0};
        for (auto& n : story.nodes) {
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
            if (chosen || now || !problem.empty())
                d->AddRect(a, b, now ? IM_COL32(255, 214, 90, 255) : chosen ? IM_COL32(255, 255, 255, 255) : IM_COL32(255, 105, 95, 255), 6 * z, (now ? 4.f : 2.f) * z);
            words(n.x + 14, n.y + 5, 15, storyWide - 40, 18, IM_COL32(12, 16, 22, 255), storyNames[size_t(n.kind)], false);
            if (high > 26)
                words(n.x + 10, n.y + 31, 14, storyWide - 20, 34, problem.empty() ? IM_COL32(222, 229, 238, 255) : IM_COL32(255, 150, 140, 255), problem.empty() ? storyWords(n) : problem, true);
            if (n.kind != Story::Kind::Start)
                d->AddCircleFilled(at(n.x, n.y + 13), 5 * z, IM_COL32(222, 229, 238, 255));
            for (int k = 0; k < int(n.ways.size()); k++) {
                const auto pin = storyPin(n, k);
                if (n.ways.size() > 1)
                    words(n.x + 10, pin.y - 8, 14, storyWide - 26, 18, IM_COL32(180, 195, 214, 255), n.kind == Story::Kind::Check ? k ? "No" : "Yes" : "> " + n.ways[k].text, false);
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
        if (dropped.first && inside) { // After the loop, because this can change the list.
            if (auto* to = story.find(under); to && to->kind != Story::Kind::Start && under != dropped.first)
                storyChange(), story.find(dropped.first)->ways[dropped.second].to = under;
            else if (!under || under == dropped.first) // A click on the pin opens the menu too.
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
        }
        if (n.kind == Kind::Choose) {
            int gone = -1;
            for (int k = 0; k < int(n.ways.size()); k++) {
                ui::PushID(k);
                storyText(("Answer " + std::to_string(k + 1)).c_str(), n.ways[k].text);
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
        const int id = n->id, next = n->ways[0].to == id ? 0 : n->ways[0].to;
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
                flow(2 * ui::GetFrameHeight() + 6 * s);
                ui::BeginDisabled(storyUndo.empty());
                if (button("##Undo", "undo"))
                    attempt([&] { storyTravel(storyUndo, storyRedo); });
                check.mark("story undo");
                ui::SetItemTooltip("Undo");
                ui::EndDisabled();
                ui::SameLine();
                ui::BeginDisabled(storyRedo.empty());
                if (button("##Redo", "redo"))
                    attempt([&] { storyTravel(storyRedo, storyUndo); });
                check.mark("story redo");
                ui::SetItemTooltip("Redo");
                ui::EndDisabled();
                ui::EndDisabled();
                const auto name = fs::path(storyPath).filename().string();
                atRight(ui::CalcTextSize(name.c_str()).x + ui::GetStyle().ItemSpacing.x + wideOf("Show all"));
                ui::AlignTextToFramePadding();
                ui::TextDisabled("%s", name.c_str());
                ui::SameLine();
                if (ui::Button("Show all"))
                    storyAll = true;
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
            story = storyKept, storyBefore.reset();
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
            auto hit = gpu->pick(level, poses, camera.eye, *ray, &away);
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
                    away = down ? -(flat ? camera.eye.z : camera.eye.y) / down : -1;
                    if (!(away > 0 && away < 10000))
                        throw std::runtime_error("Click on the ground");
                }
                Object o;
                o.model = "";
                for (int k = 1; placeOf(o.name = "Place " + std::to_string(k)) >= 0; k++)
                    ;
                o.transform.position = camera.eye + *ray * away;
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
