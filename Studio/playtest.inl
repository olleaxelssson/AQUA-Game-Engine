    // Recorded play, see playtest.hpp: play once by hand, and check later that the level still goes the same way.
    bool playtestOpen = false;
    std::optional<PlayRecord> playRecord; // While it records.
    std::map<std::string, std::string> playResults; // Of each file, from the last check. Empty: the same.
    char playName[64] = "Play";
    fs::path projectRoot() const { return project ? fs::absolute(project->folder) : fs::absolute(file).parent_path(); }
    std::vector<fs::path> playFiles() const {
        std::vector<fs::path> out;
        std::error_code none;
        for (auto& e : fs::directory_iterator(projectRoot() / "Playtests", none))
            if (e.path().extension() == ".play")
                out.push_back(e.path());
        std::ranges::sort(out);
        return out;
    }
    void recordPlay() {
        if (sim || course)
            throw std::runtime_error("Stop play first");
        if (dirty() || !fs::exists(file))
            throw std::runtime_error("Save the scene first: the check plays its file");
        if (hasRegions(level) || hasPartner(level))
            throw std::runtime_error("A scene with regions or a second player cannot be recorded");
        playByNumbers();
        walk();
        if (!walker)
            return;
        playRecord = PlayRecord{.level = fs::absolute(file).lexically_proximate(projectRoot()).generic_string(), .start = walkStart, .yaw = walkYaw};
        message = "Recording. Play the scene, then press Stop and save.";
    }
    void keepPlay() { // Ends the recording, also when play ends or goes to another level.
        if (!playRecord)
            return;
        auto record = *std::exchange(playRecord, {});
        if (record.moments.empty())
            return;
        for (auto& [name, value] : parts->kept())
            if (!name.starts_with("setting."))
                record.kept[name] = value;
        const auto path = newAsset("Playtests", playName, ".play");
        record.save(path);
        message = std::format("Saved {}, {:.1f} s", fs::path(path).filename().string(), float(record.moments.size()) / PlayRecord::rate);
        info("studio", "{}", message);
    }
    // shortcut: AQUA stands still while it checks, about a second for a minute of play in a small level. A long list needs a job.
    bool checkPlayFile(const fs::path& path) {
        std::string result;
        try {
            const auto record = PlayRecord::load(path);
            result = checkPlay(record, Level::load(projectRoot() / record.level));
        } catch (const std::exception& e) {
            result = e.what();
        }
        playResults[path.string()] = result;
        const auto name = path.stem().string();
        result.empty() ? info("studio", "Recorded play {}: the same", name) : error("studio", "Recorded play {}: {}", name, result);
        return result.empty();
    }
    void checkPlays() {
        const auto all = playFiles();
        const auto good = std::ranges::count_if(all, [&](auto& f) { return checkPlayFile(f); });
        message = std::format("{} of {} recordings go the same way", good, all.size());
    }
    void playtestPanel() {
        if (!playtestOpen)
            return;
        const float s = scaleFactor();
        ui::SetNextWindowPos({vx + 60 * s, vy + 60 * s}, ImGuiCond_FirstUseEver);
        ui::SetNextWindowSize({440 * s, 380 * s}, ImGuiCond_FirstUseEver);
        if (ui::Begin("Recorded play", &playtestOpen)) {
            ui::TextWrapped("Play a scene once from its start. After a change, AQUA plays it again with the same keys and tells you what is different. Clicks in menus are not recorded.");
            if (playRecord) {
                if (button("Stop and save", "stop", Look::Filled))
                    attempt([&] { keepPlay(), togglePlay(); });
                check.mark("playtest stop");
                ui::SameLine();
                ui::Text("%.1f s", double(playRecord->moments.size()) / PlayRecord::rate);
            } else {
                field("Name", .42f);
                ui::SetNextItemWidth(-1);
                ui::InputText("##name", playName, sizeof(playName));
                ui::BeginDisabled(bool(sim));
                if (button("Record", "play", Look::Filled))
                    attempt([&] { recordPlay(); });
                check.mark("playtest record");
                ui::SameLine();
                if (ui::Button("Check all"))
                    attempt([&] { checkPlays(); });
                check.mark("playtest check");
                ui::EndDisabled();
            }
            ui::Separator();
            const auto all = playFiles();
            if (all.empty())
                ui::TextDisabled("No recordings yet");
            fs::path gone;
            for (auto& f : all) {
                ui::PushID(f.string().c_str());
                ui::BeginDisabled(bool(sim));
                if (ui::SmallButton("Check"))
                    checkPlayFile(f);
                ui::SameLine();
                if (ui::SmallButton("Delete"))
                    gone = f;
                ui::EndDisabled();
                ui::SameLine();
                ui::TextUnformatted(f.stem().string().c_str());
                if (auto it = playResults.find(f.string()); it != playResults.end()) {
                    ui::SameLine();
                    if (it->second.empty())
                        ui::TextColored({.35f, .85f, .5f, 1}, "The same");
                    else
                        ui::TextColored({1, .5f, .35f, 1}, "Different"), ui::TextWrapped("%s", it->second.c_str());
                }
                ui::PopID();
            }
            if (!gone.empty())
            { // Asks first.
                deleting = gone.string(), knownUsers.clear();
                users = std::async(std::launch::deferred, [] { return std::vector<fs::path>{}; }), users.wait();
            }
        }
        ui::End();
    }
