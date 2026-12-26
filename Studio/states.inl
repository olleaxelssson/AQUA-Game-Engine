    // The State graph window: which clip a character plays, a .states file (engine/states.hpp).
    Edited<StateGraph> statesFile;
    std::string statesOwner; // The object with the graph.
    GraphView statesView;
    bool statesOpen = false, statesFocused = false;
    int stateChosen = -1, stateWay = -1; // The selected state (0: any), or the selected way in the list. -1: none.
    std::string stateInner, stateInnerOwner; // The graph inside a state that shows in place of the object's own.
    std::optional<StateGraph> stateFlat;     // What play runs.
    int statePulls = -1;                 // The state whose new way the mouse pulls.
    static constexpr float stateWide = 170, stateHigh = 50;
    static constexpr const char* stateWhens = "Faster than\0Slower than\0In the air\0On the ground\0Goes up\0Falls\0Channel is on\0Channel is off\0Number is at least\0Number is less than\0"; // As StateGraph::When.
    static const Component* statesOf(const Object& o) { return findComponent(o, "StateGraph"); }
    int statesAt() const { return placeOf(statesOwner); }
    std::vector<std::string> stateClips() {
        auto* clips = clipsBelow(statesAt());
        return clips ? *clips : std::vector<std::string>{};
    }
    void statesFollow() { // The graph of the selected object, else the one that is open, else the first in the level.
        if (!statesFile.settled())
            return;
        std::string path, owner;
        for (int i = 0; i < int(level.objects.size()); i++)
            if (auto* c = statesOf(level.objects[i]); c && !c->file.empty() && (path.empty() || i == selected || ((c->file == statesFile.path || (!stateInner.empty() && level.objects[i].name == stateInnerOwner)) && path != statesFile.path))) {
                path = c->file, owner = level.objects[i].name;
                if (i == selected)
                    break;
            }
        statesOwner = owner;
        if (owner != stateInnerOwner)
            stateInner.clear();
        if (!stateInner.empty())
            path = stateInner;
        if (path == statesFile.path)
            return;
        statesFile = {}, statesFile.path = path, stateChosen = stateWay = statePulls = -1;
        if (!path.empty())
            statesFile.now = StateGraph::load(path), statesView.all = true;
    }
    int withClips() { // The selected object, or the one above it that has clips.
        for (int i = level.objects.empty() ? -1 : selected; i >= 0; i = level.objects[i].parent)
            if (auto* clips = clipsBelow(i); clips && !clips->empty() && !isRigModel(level.objects[i].model))
                return i;
        return -1;
    }
    void useStates(const std::string& path) {
        StateGraph::load(path);
        const int at = withClips();
        if (at < 0)
            throw std::runtime_error("Select a character with clips first");
        auto next = level;
        auto& list = next.objects[at].components;
        const auto others = std::erase_if(list, [](auto& c) { return c.type == "Walk" || c.type == "Animate"; });
        if (!statesOf(next.objects[at]))
            list.push_back({"StateGraph", {}});
        for (auto& c : list)
            if (c.type == "StateGraph")
                c.file = fs::absolute(path).lexically_normal().string();
        replace(std::move(next), at);
        statesOpen = true;
        message = others ? "The state graph takes the place of Walk or Animate" : "The character uses " + fs::path(path).filename().string();
    }
    void newStates() { // With the clips of the Walk that it replaces, so that the character still moves.
        const int at = withClips();
        if (at < 0)
            throw std::runtime_error("Select a character with clips first");
        const auto clips = *clipsBelow(at);
        const auto* walk = findComponent(level.objects[at], "Walk");
        const auto* one = findComponent(level.objects[at], "Animate");
        auto named = [&](float k) { return k >= 0 && k < float(clips.size()) ? clips[size_t(k)] : std::string(); };
        using When = StateGraph::When;
        StateGraph g;
        const auto start = named(walk ? valueOf(*walk, "stand", 0) : one ? valueOf(*one, "clip", 0) : 0);
        g.add(start.empty() ? clips[0] : start, 0, 0).name = walk ? "Stand" : "Start";
        if (walk) {
            const float pace = valueOf(*walk, "pace", 1.5f), sprint = valueOf(*walk, "sprint", 4), fade = valueOf(*walk, "fade", .25f), middle = (pace + sprint) / 2;
            auto way = [&](int from, int to, When when, float value) { g.ways.push_back({from, to, fade, false, {{when, value, ""}}}); };
            if (auto clip = named(valueOf(*walk, "walk", 1)); !clip.empty()) {
                auto& s = g.add(clip, 280, 0);
                s.name = "Walk", s.pace = pace;
                way(1, 2, When::Faster, pace * .15f), way(2, 1, When::Slower, pace * .08f);
                if (auto run = named(valueOf(*walk, "run", -1)); !run.empty()) {
                    auto& fast = g.add(run, 560, 0);
                    fast.name = "Run", fast.pace = sprint;
                    way(2, 3, When::Faster, middle * 1.1f), way(3, 2, When::Slower, middle * .9f);
                }
            }
            if (auto jump = named(valueOf(*walk, "jump", -1)); !jump.empty()) {
                auto& s = g.add(jump, 280, 200);
                s.name = "Jump", s.loop = false;
                const int id = s.id;
                way(0, id, When::Air, 0), way(id, 1, When::Ground, 0);
            }
        }
        const auto path = newAsset("Animations", level.objects[at].name, ".states");
        g.save(path);
        useStates(path);
    }
    std::string stateName(int id) const {
        auto* s = statesFile.now.find(id);
        return s ? s->name.empty() ? "No name" : s->name : "Any state";
    }
    static std::string stateReason(const StateGraph::Way& w) {
        std::string out;
        for (auto& c : w.conditions) {
            const char* name = stateWhens;
            for (int k = 0; k < int(c.when); k++)
                name += std::strlen(name) + 1;
            out += (out.empty() ? "" : ", ") + (StateGraph::number(c.when) ? c.name + (c.when == StateGraph::When::Least ? " at least" : " less than") : std::string(name));
            if (StateGraph::number(c.when) || StateGraph::speed(c.when))
                out += std::format(" {:g}", c.value) + (StateGraph::speed(c.when) ? " m/s" : "");
            else if (StateGraph::channel(c.when))
                out = out.substr(0, out.size() - std::strlen(name)) + std::format("Channel {:g} is {}", c.value, c.when == StateGraph::When::On ? "on" : "off");
        }
        return out + (w.end ? out.empty() ? "At the end of the clip" : ", at the end" : out.empty() ? "At once" : "");
    }
    std::string freeClip() { // One that the graph has not yet.
        const auto clips = stateClips();
        for (auto& clip : clips)
            if (std::ranges::none_of(statesFile.now.states, [&](auto& s) { return s.clip == clip || std::ranges::count(s.mixes, clip, &StateGraph::State::Mix::clip); }))
                return clip;
        return clips.empty() ? "" : clips[0];
    }
    int addState(float x, float y) {
        auto& g = statesFile.now;
        const auto clip = freeClip();
        statesFile.change();
        stateWay = -1;
        return stateChosen = g.add(clip, std::round(x), std::round(y)).id;
    }
    void addWay(int from, int to) { // Something that is useful at once: when the clip ends.
        statesFile.change();
        statesFile.now.ways.push_back({from, to, .2f, from != 0, {}});
        if (!from)
            statesFile.now.ways.back().conditions.push_back({StateGraph::When::On, 1, ""});
        stateChosen = -1, stateWay = int(statesFile.now.ways.size()) - 1;
    }
    void removeState() { // Or the selected way.
        auto& g = statesFile.now;
        if (stateWay >= 0 && stateWay < int(g.ways.size()))
            statesFile.change(), g.ways.erase(g.ways.begin() + stateWay), stateWay = -1;
        else if (stateChosen > 0 && g.states.size() > 1)
            statesFile.change(), g.remove(stateChosen), stateChosen = -1;
    }
    void statesGraph(float wide) {
        ui::BeginChild("states graph", {wide, 0}, 0, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
        auto& g = statesFile.now;
        auto& v = statesView;
        auto* d = ui::GetWindowDrawList();
        ImVec2 low{g.x, g.y}, high{g.x, g.y};
        for (auto& s : g.states)
            low = {std::min(low.x, s.x), std::min(low.y, s.y)}, high = {std::max(high.x, s.x), std::max(high.y, s.y)};
        v.ground(scaleFactor(), low, {high.x + stateWide, high.y + stateHigh});
        const float z = v.z;
        const auto mouse = v.mouse();
        if (v.over && ui::IsMouseReleased(0) && ui::GetMouseDragDelta(0).x == 0 && ui::GetMouseDragDelta(0).y == 0)
            stateChosen = stateWay = -1;
        v.grid();
        auto middle = [&](int id) {
            auto* s = g.find(id);
            return s ? ImVec2{s->x + stateWide / 2, s->y + stateHigh / 2} : ImVec2{g.x + stateWide / 2, g.y + stateHigh / 2};
        };
        const ImU32 quiet = IM_COL32(110, 130, 155, 255), gold = IM_COL32(255, 214, 90, 255), pale = IM_COL32(222, 229, 238, 255);
        struct Arrow {
            ImVec2 at, along;
        };
        std::vector<Arrow> arrows; // In the middle of each way. Both directions keep to their own side, and more ways go one after the other.
        std::map<std::pair<int, int>, int> many;
        for (int k = 0; k < int(g.ways.size()); k++) {
            const auto a = middle(g.ways[k].from), b = middle(g.ways[k].to);
            const float apart = std::max(std::hypot(b.x - a.x, b.y - a.y), 1.f);
            const ImVec2 along{(b.x - a.x) / apart, (b.y - a.y) / apart}, side{-along.y * 11, along.x * 11};
            const float on = apart / 2 + 24.f * float(many[{g.ways[k].from, g.ways[k].to}]++);
            arrows.push_back({{a.x + side.x + along.x * on, a.y + side.y + along.y * on}, along});
            d->AddLine(v.at(a.x + side.x, a.y + side.y), v.at(b.x + side.x, b.y + side.y), k == stateWay ? gold : quiet, (k == stateWay ? 3.f : 2.f) * z);
        }
        int playing = -1;
        if (const int at = statesAt(); parts && at >= 0) {
            const auto& list = level.objects[at].components;
            const auto saved = parts->memory({size_t(at)}).saved; // The first value of a StateGraph is its state.
            if (!stateFlat)
                stateFlat = StateGraph::load(statesOf(level.objects[at])->file).flat(statesOf(level.objects[at])->file);
            if (auto& mine = saved.at(statesOf(level.objects[at]) - list.data()); !mine.empty() && stateInner.empty())
                if (auto* one = stateFlat->find(int(mine[0])))
                    playing = one->top ? one->top : one->id;
        } else
            stateFlat.reset();
        const auto clips = stateClips();
        int under = -1, dropped = -1;
        auto box = [&](int id, float& x, float& y, const std::string& title, const std::string& text, ImU32 color, bool wrong) {
            if (mouse.x >= x && mouse.x <= x + stateWide && mouse.y >= y && mouse.y <= y + stateHigh)
                under = id;
            ui::PushID(id);
            ui::SetCursorScreenPos(v.at(x, y));
            ui::SetNextItemAllowOverlap();
            ui::InvisibleButton("state", {stateWide * z, stateHigh * z});
            check.mark("state " + std::to_string(id));
            if (ui::IsItemActivated())
                stateChosen = id, stateWay = -1;
            if (ui::IsItemActive() && ui::IsMouseDragging(0, 3)) {
                statesFile.change();
                x += ui::GetIO().MouseDelta.x / z, y += ui::GetIO().MouseDelta.y / z;
            }
            const auto a = v.at(x, y), b = v.at(x + stateWide, y + stateHigh);
            const bool now = id == playing;
            d->AddRectFilled(a, b, IM_COL32(36, 44, 56, 255), 6 * z);
            d->AddRectFilled(a, {a.x + 6 * z, b.y}, color, 6 * z, ImDrawFlags_RoundTopLeft | ImDrawFlags_RoundBottomLeft);
            if (now || wrong || stateChosen == id)
                d->AddRect(a, b, now ? gold : stateChosen == id ? IM_COL32(255, 255, 255, 255) : IM_COL32(255, 105, 95, 255), 6 * z, (now ? 4.f : 2.f) * z);
            v.words(x + 16, y + 7, 16, stateWide - 40, 20, pale, title, false);
            v.words(x + 16, y + 27, 13, stateWide - 40, 18, wrong ? IM_COL32(255, 150, 140, 255) : IM_COL32(160, 175, 194, 255), text, false);
            ui::SetCursorScreenPos(v.at(x + stateWide - 9, y + stateHigh / 2 - 9));
            ui::InvisibleButton("pull", {18 * z, 18 * z});
            check.mark("state pull " + std::to_string(id));
            d->AddCircleFilled(v.at(x + stateWide, y + stateHigh / 2), (ui::IsItemHovered() || ui::IsItemActive() ? 8 : 6) * z, pale);
            if (ui::IsItemActive())
                d->AddLine(v.at(x + stateWide, y + stateHigh / 2), ui::GetIO().MousePos, gold, 2 * z);
            else
                ui::SetItemTooltip("Pull it to another state for a way to it, or to a free place for a new state");
            if (ui::IsItemDeactivated() && ui::GetIO().MouseDragMaxDistanceSqr[0] > 25) // Not after a click.
                dropped = id;
            ui::PopID();
        };
        box(0, g.x, g.y, "Any state", "Its ways can always go", IM_COL32(122, 135, 152, 255), false);
        for (auto& s : g.states) {
            bool gone = s.graph() ? !fs::exists(fs::path(statesFile.path).parent_path() / s.clip) : !std::ranges::count(clips, s.clip);
            auto all = s.graph() ? "Graph " + fs::path(s.clip).stem().string() : s.clip;
            for (auto& m : s.mixes)
                gone |= !std::ranges::count(clips, m.clip), all += " + " + m.clip;
            const bool first = &s == &g.states[0];
            box(s.id, s.x, s.y, stateName(s.id), gone ? "Choose a clip" : std::string(first ? "Start: " : "") + all + (s.graph() ? "" : !s.mixes.empty() ? (s.sideways() ? ", by direction" : ", by speed") : s.pace > 0 ? ", as fast as it goes" : s.loop ? "" : ", one time"),
                first ? IM_COL32(57, 181, 138, 255) : IM_COL32(79, 143, 232, 255), gone);
        }
        for (int k = 0; k < int(arrows.size()); k++) {
            const auto& [m, u] = arrows[k];
            ui::PushID(1'000'001 + k);
            ui::SetCursorScreenPos(v.at(m.x - 11, m.y - 11));
            ui::InvisibleButton("way", {22 * z, 22 * z});
            check.mark(std::format("state way {}", k + 1));
            if (ui::IsItemActivated())
                stateWay = k, stateChosen = -1;
            const float size = ui::IsItemHovered() ? 11.f : 9.f;
            d->AddTriangleFilled(v.at(m.x + u.x * size, m.y + u.y * size), v.at(m.x - u.x * size - u.y * size, m.y - u.y * size + u.x * size), v.at(m.x - u.x * size + u.y * size, m.y - u.y * size - u.x * size),
                                 k == stateWay ? gold : pale);
            ui::SetItemTooltip("%s to %s: %s", stateName(g.ways[k].from).c_str(), stateName(g.ways[k].to).c_str(), stateReason(g.ways[k]).c_str());
            ui::PopID();
        }
        d->PopClipRect();
        if (dropped >= 0 && v.inside && !sim && dropped != under) { // After the loop, because this changes the list.
            if (under < 0)
                under = addState(mouse.x, mouse.y - stateHigh / 2);
            if (under > 0)
                addWay(dropped, under);
        }
        ui::EndChild();
    }
    void statesNumber(const char* label, float& value, float least, float most, const char* format) {
        field(label);
        ui::PushID(label);
        const bool whole = !std::strncmp(format, "%.0f", 4);
        float n = value;
        if (ui::DragFloat("##number", &n, whole ? .1f : .02f, least, most, format, ImGuiSliderFlags_AlwaysClamp))
            statesFile.change(), value = whole ? std::round(n) : n;
        check.mark(std::string("state ") + label);
        ui::PopID();
    }
    void clipField(std::string& value, bool graphs = false) {
        field("Clip");
        if (ui::BeginCombo("##clip", value.empty() ? "Choose..." : value.c_str())) {
            for (auto& clip : stateClips())
                if (ui::Selectable(clip.c_str(), clip == value))
                    statesFile.change(), value = clip;
            if (graphs) { // Another file in place of a clip.
                if (ui::IsWindowAppearing())
                    findFiles(".states");
                ui::SeparatorText("Another graph runs in this state");
                const auto own = statesOwner.empty() ? std::string() : statesOf(level.objects[size_t(statesAt())])->file;
                for (auto& path : fileChoices)
                    if (path != statesFile.path && path != own)
                        if (const auto name = fs::path(path).lexically_proximate(fs::path(statesFile.path).parent_path()).generic_string(); ui::Selectable(name.c_str(), name == value))
                            statesFile.change(), value = name;
            }
            ui::EndCombo();
        }
    }
    void stateFields(StateGraph::State& s) {
        auto& g = statesFile.now;
        if (headTrash(stateName(s.id).c_str(), g.states.size() > 1))
            return removeState();
        field("Name");
        char buffer[101];
        snprintf(buffer, sizeof(buffer), "%s", s.name.c_str());
        if (ui::InputText("##name", buffer, sizeof(buffer)))
            statesFile.change(), s.name = buffer;
        check.mark("state name");
        clipField(s.clip, s.mixes.empty());
        check.mark("state clip");
        if (s.graph()) {
            if (primary("Open this graph"))
                stateInner = (fs::path(statesFile.path).parent_path() / s.clip).lexically_normal().string(), stateInnerOwner = statesOwner;
            check.mark("state open");
            hint("Ways to this state go to the first state of that graph. Ways from here go from all its states, before their own ways.");
            const int id = s.id;
            stateStart(s);
            return stateWays(id);
        }
        if (!s.mixes.empty())
            statesNumber("For", s.pace, 0, 100, "%.2f m/s");
        constexpr auto directions = "Meters per second, where the object looks. Below 0: back or to the left.\nAs soon as one clip has a direction, the state mixes those around the way that the character goes, and it does not turn by itself.";
        int out = -1;
        for (int k = 0; k < int(s.mixes.size()); k++) {
            ui::PushID(k);
            ui::Separator();
            clipField(s.mixes[k].clip);
            check.mark("state mix " + std::to_string(k + 1));
            statesNumber("For", s.mixes[k].pace, -100, 100, "%.2f m/s");
            ui::SetItemTooltip("%s", directions);
            statesNumber("To the right", s.mixes[k].side, -100, 100, "%.2f m/s");
            ui::SetItemTooltip("%s", directions);
            if (flatButton("Remove"))
                out = k;
            ui::PopID();
        }
        if (out >= 0)
            statesFile.change(), s.mixes.erase(s.mixes.begin() + out);
        if (button("Clip for another speed", "plus")) {
            float most = s.pace;
            for (auto& m : s.mixes)
                most = std::max(most, m.pace);
            const auto clip = freeClip();
            statesFile.change(), s.mixes.push_back({std::min(most + 1.5f, 100.f), clip});
        }
        check.mark("state + mix");
        ui::SetItemTooltip("This state then mixes its clips by the speed of the character, for example stand, walk and run, or by its direction, for example to the left and back.\n0 m/s is for standing. Use the speed that fits the steps of the clip.");
        if (!s.mixes.empty())
            ui::Separator();
        statesNumber("Speed", s.speed, .1f, 10, "%.2f x");
        bool on = s.loop;
        if (tick("Again and again", &on))
            statesFile.change(), s.loop = on;
        check.mark("state loop");
        if (s.mixes.empty()) {
            on = s.pace > 0;
            if (tick("As fast as it moves", &on))
                statesFile.change(), s.pace = on ? 1.5f : 0;
            check.mark("state follow");
            ui::SetItemTooltip("For walking and running, so that the feet stay on the ground");
            if (s.pace > 0)
                statesNumber("Fits", s.pace, .1f, 100, "%.2f m/s");
        }
        const int id = s.id;
        stateStart(s);
        stateWays(id);
    }
    void stateStart(StateGraph::State& s) { // After it, s can be another state.
        auto& g = statesFile.now;
        if (s.id == g.states[0].id)
            return;
        const bool start = ui::Button("Start here");
        check.mark("state start");
        if (start) {
            statesFile.change();
            std::rotate(g.states.begin(), g.states.begin() + (&s - g.states.data()), g.states.begin() + (&s - g.states.data()) + 1);
        }
    }
    void stateWays(int from) {
        auto& g = statesFile.now;
        ui::TextDisabled("Ways from here. The first that can go wins.");
        for (int k = 0; k < int(g.ways.size()); k++)
            if (g.ways[k].from == from) {
                ui::PushID(k);
                if (ui::Selectable(std::format("To {}: {}", stateName(g.ways[k].to), stateReason(g.ways[k])).c_str()))
                    stateWay = k, stateChosen = -1;
                ui::PopID();
            }
    }
    void wayFields(StateGraph::Way& w) {
        auto& g = statesFile.now;
        if (headTrash((stateName(w.from) + " to " + stateName(w.to)).c_str()))
            return removeState();
        check.mark("state way delete");
        statesNumber("Blend", w.fade, 0, 10, "%.2f s");
        bool end = w.end;
        if (tick("Only at the end of the clip", &end))
            statesFile.change(), w.end = end;
        check.mark("state end");
        int gone = -1;
        for (int k = 0; k < int(w.conditions.size()); k++) {
            auto& c = w.conditions[k];
            ui::PushID(k);
            ui::Separator();
            int when = int(c.when);
            ui::SetNextItemWidth(-1);
            if (ui::Combo("##when", &when, stateWhens)) {
                statesFile.change();
                const bool was = StateGraph::channel(c.when);
                c.when = StateGraph::When(when);
                if (was != StateGraph::channel(c.when))
                    c.value = 1;
                if (StateGraph::number(c.when) && c.name.empty())
                    c.name = "coins";
            }
            check.mark("state when " + std::to_string(k + 1));
            if (StateGraph::number(c.when)) {
                field("Name");
                char buffer[101];
                snprintf(buffer, sizeof(buffer), "%s", c.name.c_str());
                if (ui::InputText("##name", buffer, sizeof(buffer)))
                    statesFile.change(), c.name = buffer;
                statesNumber("Number", c.value, -1e6f, 1e6f, "%.2f");
            } else if (StateGraph::channel(c.when)) {
                statesNumber("Channel", c.value, 1, 64, "%.0f");
                ui::SetItemTooltip("The same number as in a Press, Switch or Button");
            } else if (StateGraph::speed(c.when))
                statesNumber("Speed", c.value, 0, 100, "%.2f m/s");
            if (flatButton("Remove"))
                gone = k;
            ui::PopID();
        }
        if (gone >= 0)
            statesFile.change(), w.conditions.erase(w.conditions.begin() + gone);
        if (button("Condition", "plus", Look::Filled))
            statesFile.change(), w.conditions.push_back({});
        check.mark("state + Condition");
        if (w.conditions.size() > 1)
            hint("All of them must be true. For one or the other, make a second way.");
        if (w.conditions.empty() && !w.end)
            hint("It goes at once. Add a condition, or let it wait for the end of the clip.", 0xffcb76);
        auto before = std::find_if(g.ways.begin(), g.ways.begin() + stateWay, [&](auto& o) { return o.from == w.from; });
        if (before != g.ways.begin() + stateWay) {
            if (ui::Button("Try this way first")) {
                statesFile.change();
                std::rotate(before, g.ways.begin() + stateWay, g.ways.begin() + stateWay + 1);
                stateWay = int(before - g.ways.begin());
            }
            check.mark("state first");
        }
    }
    void statesPanel() {
        statesFocused = false;
        if (!statesOpen)
            return;
        attempt([&] { statesFollow(); });
        const auto kept = statesFile.now;
        const float s = scaleFactor(), bottom = ui::GetMainViewport()->WorkPos.y + ui::GetMainViewport()->WorkSize.y, high = std::max(bottom - vy - vh, 250 * s);
        ui::SetNextWindowPos({vx, bottom - high}, ImGuiCond_FirstUseEver); // As the Story window.
        ui::SetNextWindowSize({std::min(std::max(760 * s, vw), width - vx), high}, ImGuiCond_FirstUseEver);
        if (ui::Begin("State graph", &statesOpen)) {
            statesFocused = ui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows);
            auto& g = statesFile.now;
            const bool can = withClips() >= 0;
            if (statesFile.path.empty()) {
                ui::TextWrapped("A state graph chooses the clip of a character: stand, run, jump, land. %s", can ? "" : "Select a character with clips to make one.");
                ui::BeginDisabled(sim.has_value() || !can);
                if (primary("New state graph"))
                    attempt([&] { newStates(); });
                check.mark("new states");
                ui::EndDisabled();
            } else if (g.states.empty()) // Editing would write over a file that has an error.
                ui::TextWrapped("%s cannot be read. See the Console.", statesFile.path.c_str());
            else {
                ui::BeginDisabled(sim.has_value()); // Play has read the file already.
                if (button("State", "plus", Look::Filled)) {
                    float right = g.x;
                    for (auto& one : g.states)
                        right = std::max(right, one.x);
                    addState(right + stateWide + 110, g.states[0].y);
                    statesView.all = true;
                }
                check.mark("state + State");
                if (const int at = withClips(); at >= 0 && !statesOf(level.objects[at])) { // Another character is selected.
                    flow(wideOf("New for the selected character"));
                    if (ui::Button("New for the selected character"))
                        attempt([&] { newStates(); });
                    check.mark("new states");
                }
                travelButtons(statesFile, "state");
                if (!stateInner.empty()) {
                    flow(wideOf("Back to the outer graph"));
                    if (ui::Button("Back to the outer graph"))
                        stateInner.clear();
                    check.mark("state back");
                }
                ui::EndDisabled();
                const auto name = fs::path(statesFile.path).filename().string();
                atRight(ui::CalcTextSize(name.c_str()).x + ui::GetStyle().ItemSpacing.x + wideOf("Show all"));
                ui::AlignTextToFramePadding();
                ui::TextDisabled("%s", name.c_str());
                ui::SameLine();
                if (ui::Button("Show all"))
                    statesView.all = true;
                check.mark("state show all");
                if (stateWay >= int(g.ways.size()))
                    stateWay = -1; // After an undo.
                statesGraph(std::max(ui::GetContentRegionAvail().x - 268 * s - ui::GetStyle().ItemSpacing.x, 100.f));
                ui::SameLine();
                ui::BeginChild("states fields", {0, 0});
                ui::BeginDisabled(sim.has_value());
                if (stateWay >= 0)
                    wayFields(g.ways[stateWay]);
                else if (auto* one = g.find(stateChosen))
                    stateFields(*one);
                else if (stateChosen == 0)
                    ui::TextUnformatted("Any state"), stateWays(0);
                else
                    ui::TextWrapped("Select a state or an arrow to change it. Pull the dot of a state to another one to make a way.");
                ui::EndDisabled();
                ui::EndChild();
            }
        }
        ui::End();
        if (sim) // The mouse can move states while it plays, but the file does not change.
            statesFile.now = kept, statesFile.before.reset();
    }
