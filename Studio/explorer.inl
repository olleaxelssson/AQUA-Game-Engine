    // Inside the scripts while they play: the values that they show, what each type costs, and stops. See Behaviour::inspect.
    std::vector<Stop> stops;
    bool stopFaults = false;
    std::map<std::string, std::array<float, 120>> liveCurves; // Of the selected object.
    int liveObject = -1, liveFrame = 0;
    float stopLimit = 0;
    bool stopAbove = true;
    std::vector<Components::Cost> costs;
    double costsAt = 0;
    void setStops(std::vector<Stop> next, bool faults) {
        if (parts)
            parts->watch(next, faults); // It throws when nothing has the name.
        stops = std::move(next), stopFaults = faults;
    }
    bool playStopped() { // After a step.
        const auto why = parts ? parts->stopped() : std::string{};
        if (why.empty())
            return false;
        paused = true;
        message = "Stopped: " + why;
        info("studio", "{} in step {}", message, recorder ? recorder->last() : 0);
        for (auto& s : stops)
            if (why.starts_with(s.text()))
                if (const auto all = parts->find(s.object); !all.empty())
                    select(int(all[0]));
        return true;
    }
    void changeValue(size_t slot, const Value& value) {
        if (playRecord || playWatch)
            throw std::runtime_error("Values cannot change in recorded play");
        parts->change(size_t(selected), slot, value);
    }
    void playingComponents() { // While the game plays: what the scripts of the object show.
        liveFrame++;
        const auto& o = level.objects[size_t(selected)];
        for (size_t k = 0; k < o.components.size(); k++)
            if (!parts->values(size_t(selected), k).empty()) {
                ui::PushID(int(k));
                if (section(o.components[k].type.c_str(), true))
                    liveValues(k, o.name);
                ui::PopID();
            }
    }
    void liveValues(size_t slot, const std::string& object) {
        if (liveObject != selected)
            liveObject = selected, liveCurves.clear();
        const auto all = parts->values(size_t(selected), slot);
        for (auto value : all) {
            ui::PushID(value.name.c_str());
            field(value.name.c_str(), .32f);
            if (*value.help)
                ui::SetItemTooltip("%s", value.help);
            bool changed = false;
            const float wide = ui::GetContentRegionAvail().x;
            if (value.kind == Value::Kind::Words && !value.setting)
                ui::TextUnformatted(value.words.c_str());
            else if (value.kind == Value::Kind::Words) {
                char text[1001];
                snprintf(text, sizeof(text), "%s", value.words.c_str());
                ui::SetNextItemWidth(-1);
                changed = ui::InputText("##words", text, sizeof(text)), value.words = text;
            } else if (value.kind == Value::Kind::Object) {
                ui::SetNextItemWidth(-1);
                changed = objectChoice(value.words);
            } else if (value.kind == Value::Kind::Color) {
                ui::SetNextItemWidth(-1);
                changed = ui::ColorEdit3("##color", &value.now.x, ImGuiColorEditFlags_NoInputs);
            } else if (value.choices) {
                int chosen = int(value.now.x);
                ui::SetNextItemWidth(-1);
                changed = ui::Combo("##choice", &chosen, value.choices), value.now.x = float(chosen);
            } else if (value.kind == Value::Kind::Switch) {
                bool on = value.now.x != 0;
                changed = ui::Checkbox("##on", &on), value.now.x = on;
            } else if (value.kind == Value::Kind::Place) {
                ui::SetNextItemWidth(-1);
                changed = ui::DragFloat3("##place", &value.now.x, .02f, 0, 0, "%.2f");
            } else {
                ui::SetNextItemWidth(value.setting ? -1 : wide * .42f);
                if (value.kind == Value::Kind::Whole) {
                    int whole = int(value.now.x);
                    changed = ui::DragInt("##whole", &whole, .1f, int(value.low), int(value.high)), value.now.x = float(whole);
                } else if (value.setting)
                    changed = ui::DragFloat("##number", &value.now.x, value.high - value.low > 1000 ? 1.f : .05f, value.low, value.high, "%.2f");
                else
                    changed = ui::DragFloat("##number", &value.now.x, std::max(.01f, std::abs(value.now.x) * .005f), 0, 0, "%.3g");
            }
            check.mark("live " + value.name);
            if (changed)
                attempt([&] { changeValue(slot, value); });
            if (!value.setting && (value.kind == Value::Kind::Number || value.kind == Value::Kind::Whole)) {
                const auto [it, fresh] = liveCurves.try_emplace(std::to_string(slot) + value.name);
                if (fresh)
                    it->second.fill(value.now.x);
                if (!paused)
                    it->second[size_t(liveFrame) % it->second.size()] = value.now.x;
                ui::SameLine();
                ui::PlotLines("##curve", it->second.data(), int(it->second.size()), (liveFrame + 1) % int(it->second.size()), nullptr, FLT_MAX, FLT_MAX, {-1, ui::GetFrameHeight()});
                ui::SetItemTooltip("Click to stop the time when it passes a limit");
                check.mark("curve " + value.name);
                if (ui::IsItemClicked())
                    stopLimit = value.now.x, ui::OpenPopup("stop at");
                if (ui::BeginPopup("stop at")) {
                    ui::Text("Stop when %s is", value.name.c_str());
                    if (ui::RadioButton("above", stopAbove))
                        stopAbove = true;
                    ui::SameLine();
                    if (ui::RadioButton("below", !stopAbove))
                        stopAbove = false;
                    check.mark("stop below");
                    ui::InputFloat("##limit", &stopLimit, 0, 0, "%.3g");
                    if (button("Add stop", "plus", Look::Filled)) {
                        attempt([&] {
                            auto next = stops;
                            next.push_back({value.name, object, stopAbove ? '>' : '<', stopLimit});
                            setStops(std::move(next), stopFaults);
                        });
                        ui::CloseCurrentPopup();
                    }
                    check.mark("add stop");
                    ui::EndPopup();
                }
            }
            ui::PopID();
        }
    }
    void scriptCosts() { // In the Performance panel.
        if (parts)
            parts->measure(true);
        if (parts && !paused && ui::GetTime() - costsAt > .5)
            costs = parts->costs(), costsAt = ui::GetTime();
        const float s = scaleFactor();
        if (!parts)
            ui::TextDisabled("Play the scene to see it");
        else if (ui::BeginTable("costs", 4, ImGuiTableFlags_RowBg | ImGuiTableFlags_ScrollY, {0, 150 * s})) {
            ui::TableSetupColumn("Component", ImGuiTableColumnFlags_WidthStretch);
            for (auto name : {"Count", "ms", "Worst"})
                ui::TableSetupColumn(name, ImGuiTableColumnFlags_WidthFixed, 50 * s);
            tableHead();
            for (auto& c : costs) {
                ui::TableNextRow();
                ui::TableNextColumn();
                ui::TextUnformatted(c.type.c_str());
                ui::TableNextColumn();
                ui::Text("%zu", c.count);
                ui::TableNextColumn();
                ui::Text("%.3f", c.mean);
                ui::TableNextColumn();
                ui::Text("%.3f", c.worst);
            }
            ui::EndTable();
        }
        bool faults = stopFaults;
        if (ui::Checkbox("Stop when a script throws", &faults))
            attempt([&] { setStops(stops, faults); });
        check.mark("stop faults");
        for (size_t i = 0; i < stops.size(); i++) {
            ui::PushID(int(i));
            const bool gone = ui::SmallButton("Remove");
            check.mark("stop remove");
            ui::SameLine();
            ui::TextWrapped("%s", ("Stop when " + stops[i].text()).c_str());
            ui::PopID();
            if (gone) {
                auto next = stops;
                next.erase(next.begin() + ptrdiff_t(i));
                attempt([&] { setStops(std::move(next), stopFaults); });
                break;
            }
        }
    }
    // Test players, see explore.hpp: other AQUAs that play the scene by themselves and tell what they found.
    bool explorerOpen = false, showExplored = true;
    int explorePlayers = 4;
    float exploreMinutes = 60; // Of the game, for each.
    fs::path exploreFolder;    // While they play.
    std::future<Exploration> exploring;
    std::atomic<bool> exploreStop = false;
    std::optional<Exploration> explored;
    std::string exploredFile; // The scene that it is of.
    void startExploring() {
        if (exploring.valid())
            throw std::runtime_error("The test players still play");
        if (dirty() || !fs::exists(file))
            throw std::runtime_error("Save the scene first: the test players play its file");
        if (Course::in(level))
            throw std::runtime_error("The test players cannot play a time trial");
        if (auto marks = level; !playerStart(marks))
            throw std::runtime_error("The scene needs an object with the name Player start");
        exploreFolder = fs::temp_directory_path() / std::format("AQUA-explore-{}", GetCurrentProcessId());
        std::error_code none;
        fs::remove_all(exploreFolder, none), fs::create_directories(exploreFolder);
        exploredFile = fs::absolute(file).string(), exploreStop = false;
        exploring = std::async(std::launch::async, [this, folder = exploreFolder, root = projectRoot(), scripts = scriptCode ? scriptCopy : fs::path("-"), name = fs::absolute(file).lexically_proximate(projectRoot()).generic_string(), n = explorePlayers, seconds = exploreMinutes * 60] {
            return launch::testPlayers(folder, scripts, root, name, n, seconds, &exploreStop);
        });
        message = "Test players play the scene. You can go on.";
    }
    void followExploring(bool wait = false) { // Each frame.
        if (!exploring.valid() || (!wait && exploring.wait_for(std::chrono::seconds(automated ? 60 : 0)) != std::future_status::ready))
            return;
        attempt([&] {
            explored = exploring.get();
            message = std::format("The test players found {} things in {:.0f} minutes of play", explored->found.size(), explored->seconds / 60);
            info("studio", "{}", message);
            for (auto& f : explored->found)
                info("studio", "Test player: {} {}at {:.1f} {:.1f} {:.1f}. {}", findingNames[size_t(f.kind)], f.object.empty() ? "" : f.object + " ", f.at.x, f.at.y, f.at.z, f.text);
        });
        std::error_code none;
        fs::remove_all(exploreFolder, none);
    }
    void stopExploring() { // When AQUA ends.
        exploreStop = true;
        if (exploring.valid())
            exploring.wait();
        std::error_code none;
        if (!exploreFolder.empty())
            fs::remove_all(exploreFolder, none);
    }
    // Recorded play that one watches: the keys come from it, and at its end the scene stands still.
    std::optional<PlayRecord> playWatch;
    size_t watchAt = 0;
    float watchOff = 0; // The most that the player was away from the recorded way.
    void watchPlay(PlayRecord record) {
        if (sim || course)
            throw std::runtime_error("Stop play first");
        if (fs::weakly_canonical(projectRoot() / record.level) != fs::weakly_canonical(fs::absolute(file)))
            throw std::runtime_error("Open " + record.level + " first: this recording is of that scene");
        playByNumbers(), record.fit(level);
        walk();
        if (!walker)
            return;
        walkStart = record.start, walkYaw = record.yaw;
        walker.reset();
        if (flatWalker)
            flatWalker->enter(walker, *sim, walkStart);
        else
            walker.emplace(*sim, walkStart);
        if (regions)
            followRegions(true);
        playWatch = std::move(record), watchAt = 0, watchOff = 0;
        while (playWatch && watchAt + 8 * PlayRecord::rate < playWatch->moments.size()) // Only the end is of interest.
            walkStep(float(clock.step)), parts->contacts();
        message = "Watching the last seconds of recorded play. Esc stops.";
    }
    static ImU32 findingColor(Finding::Kind kind) {
        constexpr ImU32 colors[]{IM_COL32(255, 120, 60, 255), IM_COL32(255, 70, 90, 255), IM_COL32(255, 210, 70, 255), IM_COL32(230, 60, 60, 255), IM_COL32(170, 130, 255, 255)};
        static_assert(std::size(colors) == size_t(Finding::Kind::Count));
        return colors[size_t(kind)];
    }
    void exploredMarks() { // Called by overlays(), after aim().
        if (!explorerOpen || !showExplored || !explored || exploredFile != fs::absolute(file).string())
            return;
        const float s = scaleFactor();
        auto dot_ = [&](Vec3 at, float r, ImU32 color) {
            if (const auto away = at - lens.eye; dot(away, lens.forward) > .1f)
                canvas()->AddCircleFilled(screenPoint(away), r * s, color, 8);
        };
        const size_t each = 1 + explored->places.size() / 8000;
        for (size_t i = 0; i < explored->places.size(); i += each)
            dot_(explored->places[i], 1.6f, IM_COL32(90, 220, 160, 150));
        for (auto& f : explored->found)
            dot_(f.at, 6, findingColor(f.kind)), note(f.at, findingNames[size_t(f.kind)], findingColor(f.kind));
    }
    void explorerPanel() {
        followExploring();
        if (!explorerOpen)
            return;
        const float s = scaleFactor();
        ui::SetNextWindowPos({vx + 60 * s, vy + 60 * s}, ImGuiCond_FirstUseEver);
        ui::SetNextWindowSize({460 * s, 420 * s}, ImGuiCond_FirstUseEver);
        if (ui::Begin("Test players", &explorerOpen)) {
            ui::TextWrapped("Test players walk and jump everywhere in the scene, from Player start. They tell you where they got stuck, fell out or met an error, and what they did not reach.");
            field("Players", .42f);
            ui::SetNextItemWidth(-1);
            ui::SliderInt("##players", &explorePlayers, 1, 16);
            ui::SetItemTooltip("Each one goes another way");
            field("Minutes of play", .42f);
            ui::SetNextItemWidth(-1);
            ui::SliderFloat("##minutes", &exploreMinutes, 1, 600, "%.0f", ImGuiSliderFlags_Logarithmic | ImGuiSliderFlags_AlwaysClamp);
            ui::SetItemTooltip("For each player, at most. An hour takes some seconds in a small scene. They end when nothing is left to try");
            if (exploring.valid()) {
                if (button("Stop", "stop"))
                    exploreStop = true;
                ui::SameLine();
                ui::TextDisabled("They play...");
            } else {
                ui::BeginDisabled(bool(sim));
                if (button("Look for faults", "play", Look::Filled))
                    attempt([&] { startExploring(); });
                check.mark("explore");
                ui::EndDisabled();
            }
            if (explored && exploredFile == fs::absolute(file).string()) {
                ui::SameLine();
                ui::Checkbox("Show in the view", &showExplored);
                ui::Separator();
                ui::TextDisabled("%s", std::format("{:.0f} minutes of play, {} places. {}", explored->seconds / 60, explored->places.size(), explored->whole ? "Nothing was left to try." : "There was more to try.").c_str());
                if (explored->found.empty())
                    ui::TextUnformatted("No faults found");
                std::optional<PlayRecord> watch;
                for (size_t i = 0; i < explored->found.size(); i++) {
                    auto& f = explored->found[i];
                    ui::PushID(int(i));
                    if (ui::SmallButton("Show"))
                        lookToward(f.at);
                    check.mark("finding show");
                    ui::SameLine();
                    ui::BeginDisabled(!f.how || sim);
                    if (ui::SmallButton("Watch"))
                        watch = f.how;
                    check.mark(std::string("watch ") + findingNames[size_t(f.kind)]);
                    ui::EndDisabled();
                    ui::SameLine();
                    ui::TextColored(ui::ColorConvertU32ToFloat4(findingColor(f.kind)), "%s", findingNames[size_t(f.kind)]);
                    ui::SameLine();
                    ui::TextWrapped("%s%s", f.object.empty() ? "" : (f.object + ". ").c_str(), f.text.c_str());
                    ui::PopID();
                }
                if (watch)
                    attempt([&] { watchPlay(*watch); });
            }
        }
        ui::End();
    }
    void lookToward(Vec3 at) { // The same direction, from near.
        const auto way = camera.target - camera.eye;
        camera.target = at, camera.eye = at - (camera.ortho > 0 ? way : unit(way, {0, -1, 1}) * 8);
    }
