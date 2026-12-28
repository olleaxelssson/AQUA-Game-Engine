    // Recorded play, see playtest.hpp: play once by hand, and check later that the level still goes the same way.
    bool playtestOpen = false;
    std::optional<PlayRecord> playRecord; // While it records.
    std::vector<ScreenTouch> playTouches; // Clicks in menus, for its next step.
    bool playHeld = false; // The left button, in its last step.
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
        if (partnersOf(level))
            throw std::runtime_error("A scene with a second player cannot be recorded");
        playByNumbers(), playTouches.clear();
        walk();
        if (!walker)
            return;
        playRecord = PlayRecord{.level = fs::absolute(file).lexically_proximate(projectRoot()).generic_string(), .start = walkStart, .yaw = walkYaw}, playRecord->meet(level);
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
        c.process = launch::startSelf({"--check-play", scriptCode ? scriptCopy : fs::path("-"), projectRoot(), c.file, c.result});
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
    // A movie: the scene is exported, and that game plays in steps of 1/60 s and writes each picture. It takes the time that it needs.
    struct Making {
        HANDLE process;
        fs::path folder; // Of the game and the movie. It goes at the end.
        std::string name, type; // .mp4 or .gif.
    };
    std::optional<Making> making;
    float movieSeconds = 10;
    int movieSize = 1;
    bool movieGif = false;
    static constexpr std::array<std::pair<int, int>, 4> movieSizes{{{1280, 720}, {1920, 1080}, {2560, 1440}, {3840, 2160}}};
    void makeMovie(const std::string& name, float seconds, const fs::path& play = {}, const std::string& cutscene = {}) {
        if (making)
            throw std::runtime_error("A movie is being made. Wait for it");
        if (play.empty() && cutscene.empty() && playRecord)
            throw std::runtime_error("Stop the recording first");
        const auto film = cutscene.empty() ? Sequence{} : Sequence::load(cutscene);
        if (!film.play.empty())
            recordOfScene(projectRoot() / film.play); // Throws when it is of another scene.
        const auto folder = fs::temp_directory_path() / std::format("AQUA-movie-{}", GetCurrentProcessId());
        {
            struct Restore { // The cutscene is in the exported scene alone.
                Level& level;
                size_t count;
                ~Restore() { level.objects.resize(count); }
            } restore{level, level.objects.size()};
            if (!cutscene.empty() && film.play.empty()) {
                Object o;
                o.name = "Movie", o.components.push_back({.type = "Cutscene", .file = cutscene});
                level.objects.push_back(o);
            }
            exportTo(folder, "Movie", true);
        }
        const std::string type = movieGif ? ".gif" : ".mp4";
        auto line = std::format(L"\"{}\" --movie Movie{} {} --size {} {}", (folder / "Movie.exe").wstring(), fs::path(type).wstring(), seconds, movieSizes[size_t(movieSize)].first, movieSizes[size_t(movieSize)].second);
        if (!play.empty())
            line += L" --play \"" + fs::absolute(play).wstring() + L"\"";
        if (!film.play.empty())
            line += L" --play \"" + (projectRoot() / film.play).wstring() + L"\" --film \"" + fs::absolute(cutscene).wstring() + L"\"";
        STARTUPINFOW start{sizeof(start)};
        PROCESS_INFORMATION process{};
        if (!CreateProcessW((folder / "Movie.exe").c_str(), line.data(), nullptr, nullptr, FALSE, BELOW_NORMAL_PRIORITY_CLASS, nullptr, folder.c_str(), &start, &process))
            throw std::runtime_error("Cannot start the game of the movie");
        CloseHandle(process.hThread);
        making = Making{process.hProcess, folder, name, type};
        message = "Makes the movie " + name + ". You can go on.";
    }
    void followMovie() { // Each frame.
        if (!making || WaitForSingleObject(making->process, automated ? 60000 : 0) != WAIT_OBJECT_0) // A test has few frames.
            return;
        DWORD code = 0;
        GetExitCodeProcess(making->process, &code), CloseHandle(making->process);
        const auto done = *std::exchange(making, {});
        attempt([&] {
            if (code || !fs::exists(done.folder / ("Movie" + done.type))) {
                const auto why = done.folder / "player-error.txt";
                throw std::runtime_error("The movie is not made. " + (fs::exists(why) ? readFile(why) : std::format("Error {:x}", code)));
            }
            const auto to = newAsset("Movies", done.name, done.type);
            fs::copy_file(done.folder / ("Movie" + done.type), to);
            message = "Made " + to;
            info("studio", "{}", message);
        });
        std::error_code none;
        fs::remove_all(done.folder, none);
    }
    void stopPlayChecks() {
        if (making)
            TerminateProcess(making->process, 1), CloseHandle(making->process), making.reset();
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
        followMovie();
        if (!playtestOpen)
            return;
        const float s = scaleFactor();
        ui::SetNextWindowPos({vx + 60 * s, vy + 60 * s}, ImGuiCond_FirstUseEver);
        ui::SetNextWindowSize({440 * s, 380 * s}, ImGuiCond_FirstUseEver);
        if (ui::Begin("Recorded play", &playtestOpen)) {
            ui::TextWrapped("Play a scene once from its start. After a change, AQUA plays it again with the same keys and tells you what is different.");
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
            ui::SetNextItemWidth(110 * s);
            if (ui::BeginCombo("##size", std::format("{} x {}", movieSizes[size_t(movieSize)].first, movieSizes[size_t(movieSize)].second).c_str())) {
                for (int i = 0; i < int(movieSizes.size()); i++)
                    if (ui::Selectable(std::format("{} x {}", movieSizes[size_t(i)].first, movieSizes[size_t(i)].second).c_str(), i == movieSize))
                        movieSize = i;
                ui::EndCombo();
            }
            check.mark("movie size");
            ui::SetItemTooltip("Pixels of the movies that you make here and in Cutscene");
            ui::SameLine();
            ui::Checkbox("GIF", &movieGif);
            check.mark("movie gif");
            ui::SetItemTooltip("Make a GIF for a web page or a message: at most 640 pixels wide, 20 pictures each second, no sound.\nKeep it below 10 seconds, because the file grows fast.");
            ui::SameLine();
            ui::SetNextItemWidth(90 * s);
            ui::DragFloat("##seconds", &movieSeconds, .1f, .1f, 3600, "%.1f s", ImGuiSliderFlags_AlwaysClamp);
            ui::SameLine();
            ui::BeginDisabled(bool(sim) || making);
            if (ui::Button(making ? "Makes a movie...###movie" : "Movie of the scene###movie"))
                attempt([&] { makeMovie(fs::path(file).stem().string(), movieSeconds); });
            check.mark("movie scene");
            ui::SetItemTooltip("The game from its start, while nobody plays, as an MP4 file in the folder Movies.\nMovie beside a recording shows what you did in it.");
            ui::EndDisabled();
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
                ui::SameLine();
                ui::BeginDisabled(bool(making));
                if (ui::SmallButton("Movie"))
                    attempt([&] {
                        const auto r = recordOfScene(f);
                        makeMovie(f.stem().string(), float(r.moments.size()) / PlayRecord::rate, f);
                    });
                check.mark("movie play");
                ui::EndDisabled();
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
