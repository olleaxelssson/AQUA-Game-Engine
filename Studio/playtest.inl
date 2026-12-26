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
        if (hasRegions(level) || partnersOf(level))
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
    struct PlayCheck { // Another AQUA that plays it, see launch::checkPlayAlone.
        fs::path file, result;
        HANDLE process = nullptr; // Null: it waits.
    };
    std::vector<PlayCheck> playChecks;
    size_t playGood = 0, playAll = 0; // Of those since the list was empty.
    bool checksPlay(const fs::path& f) const { return std::ranges::any_of(playChecks, [&](auto& c) { return c.file == f; }); }
    void checkPlayFile(const fs::path& path) {
        if (checksPlay(path))
            return;
        if (playChecks.empty())
            playGood = playAll = 0;
        playResults.erase(path.string());
        playChecks.push_back({path, fs::temp_directory_path() / std::format("AQUA-play-{}-{}.txt", GetCurrentProcessId(), playAll++)});
    }
    void checkPlays() {
        for (auto& f : playFiles())
            checkPlayFile(f);
        message = std::format("Plays {} recordings. You can go on.", playChecks.size());
    }
    void startPlayCheck(PlayCheck& c) {
        const auto exe = launch::program();
        std::wstring line;
        for (auto& word : {exe, fs::path("--check-play"), scriptCode ? scriptCopy : fs::path("-"), projectRoot(), c.file, c.result})
            line += L"\"" + word.wstring() + L"\" ";
        STARTUPINFOW start{sizeof(start)};
        PROCESS_INFORMATION process{};
        if (!CreateProcessW(exe.c_str(), line.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW | BELOW_NORMAL_PRIORITY_CLASS, nullptr, nullptr, &start, &process))
            throw std::runtime_error("Cannot start " + exe.string());
        CloseHandle(process.hThread);
        c.process = process.hProcess;
    }
    void followPlayChecks() { // Each frame.
        const size_t most = std::clamp(std::thread::hardware_concurrency() / 4, 1u, 8u);
        for (size_t i = 0; i < playChecks.size();) {
            auto& c = playChecks[i];
            std::string result;
            try {
                if (!c.process && i < most)
                    startPlayCheck(c);
                if (!c.process || WaitForSingleObject(c.process, automated ? 30000 : 0) != WAIT_OBJECT_0) { // A test has few frames.
                    i++;
                    continue;
                }
                DWORD code = 0;
                GetExitCodeProcess(c.process, &code), CloseHandle(std::exchange(c.process, nullptr));
                result = code ? std::format("The play stopped with error {:x}", code) : readFile(c.result);
            } catch (const std::exception& e) {
                result = e.what();
            }
            std::error_code none;
            fs::remove(c.result, none);
            const auto name = c.file.stem().string();
            result.empty() ? info("studio", "Recorded play {}: the same", name) : error("studio", "Recorded play {}: {}", name, result);
            playGood += result.empty();
            playResults[c.file.string()] = result;
            playChecks.erase(playChecks.begin() + ptrdiff_t(i));
            if (playChecks.empty())
                message = std::format("{} of {} recordings go the same way", playGood, playAll);
        }
    }
    void stopPlayChecks() {
        for (auto& c : playChecks)
            if (c.process) {
                TerminateProcess(c.process, 1), WaitForSingleObject(c.process, 1000), CloseHandle(c.process);
                std::error_code none;
                fs::remove(c.result, none);
            }
        playChecks.clear();
    }
    void playtestPanel() {
        followPlayChecks();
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
                const bool busy = checksPlay(f);
                ui::BeginDisabled(bool(sim) || busy);
                if (ui::SmallButton("Check"))
                    checkPlayFile(f);
                ui::SameLine();
                if (ui::SmallButton("Delete"))
                    gone = f;
                ui::EndDisabled();
                ui::SameLine();
                ui::TextUnformatted(f.stem().string().c_str());
                if (busy)
                    ui::SameLine(), ui::TextDisabled("Plays...");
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
