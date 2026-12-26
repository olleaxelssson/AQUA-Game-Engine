    // The whole project: what differs between two versions of the scene, and a check of all levels (checks.hpp).
    bool compareOpen = false, checkOpen = false;
    std::string comparedFile;
    std::optional<Level> compared;
    std::vector<LevelChange> differences;
    std::array<uint64_t, 2> comparedAt{~0ull}; // The scene and its revision.
    void compareWith(const std::string& path) {
        compared = Level::load(path), comparedFile = path, comparedAt = {~0ull}, compareOpen = true;
        findDifferences();
    }
    void findDifferences() { // From the scene to the file.
        const std::array<uint64_t, 2> now{uint64_t(scenes[active].id), revision};
        if (!compared || now == comparedAt)
            return;
        comparedAt = now;
        Level mine = level;
        giveIds(mine);
        differences = compareLevels(mine, *compared);
    }
    int objectOf(uint64_t id) const {
        for (size_t i = 0; i < level.objects.size(); i++)
            if (level.objects[i].id == id)
                return int(i);
        return -1;
    }
    void takeDifference(const LevelChange& c) {
        if (sim)
            throw std::runtime_error("Stop play first");
        Level next = level;
        giveIds(next);
        if (c.kind != LevelChange::Kind::Scene)
            takeObject(next, *compared, c.id);
        else {
            auto objects = std::move(next.objects);
            next = *compared, next.objects = std::move(objects);
        }
        replace(std::move(next), 0);
        if (const int i = objectOf(c.id); i >= 0)
            select(i);
        message = "Took " + c.name + " from " + fs::path(comparedFile).filename().string();
    }
    void joinCompared(const std::string& base) {
        Level mine = level;
        giveIds(mine);
        auto joined = mergeLevels(Level::load(base), mine, *compared);
        replace(std::move(joined.level), 0);
        message = joined.conflicts.empty() ? "Joined both versions" : std::format("Joined, and {} things changed on both sides: yours stay", joined.conflicts.size());
        for (auto& c : joined.conflicts)
            warn("studio", "Both changed {}", c);
    }
    void comparePanel() {
        if (!compareOpen)
            return;
        const float s = scaleFactor();
        openBeside("Inspector");
        ui::SetNextWindowSize({400 * s, 460 * s}, ImGuiCond_FirstUseEver);
        std::function<void()> run;
        if (ui::Begin("Compare scenes", &compareOpen)) {
            if (button("Compare with a file...", "folder", Look::Filled, ui::GetContentRegionAvail().x / s))
                run = [this] {
                    if (auto path = pickFile(levels); !path.empty())
                        compareWith(path);
                };
            check.mark("compare file");
            if (compared) {
                findDifferences();
                hint(std::format("What {} has in place of this scene", fs::path(comparedFile).filename().string()));
                ui::BeginDisabled(sim.has_value());
                for (size_t i = 0; i < differences.size(); i++) {
                    auto& c = differences[i];
                    ui::PushID(int(i));
                    const float take = 58 * s;
                    ui::BeginGroup();
                    const auto a = ui::GetCursorScreenPos();
                    const float wide = ui::GetContentRegionAvail().x;
                    ui::SetNextItemAllowOverlap();
                    if (listRow("##difference", false, 42 * s))
                        if (const int at = objectOf(c.id); at >= 0)
                            run = [this, at] { select(at), focus(); };
                    const auto after = ui::GetCursorScreenPos();
                    using Kind = LevelChange::Kind;
                    const auto [picture, color] = c.kind == Kind::Added ? std::pair{"plus", 0x7fd48au} : c.kind == Kind::Removed ? std::pair{"trash", 0xff7066u} : std::pair{"rotate", 0xffcb76u};
                    std::string what = c.kind == Kind::Added ? "only there" : c.kind == Kind::Removed ? "only here" : "";
                    for (auto& f : c.fields)
                        what += (what.empty() ? "" : ", ") + f;
                    auto* d = ui::GetWindowDrawList();
                    d->PushClipRect(a, {a.x + wide - take - 8 * s, a.y + 42 * s}, true);
                    icon(d, {a.x + 15 * s, a.y + 13 * s}, picture, ui::GetColorU32(rgb(color)), 14 * s);
                    d->AddText({a.x + 30 * s, a.y + 5 * s}, ui::GetColorU32(ImGuiCol_Text), c.name.c_str());
                    d->AddText(nullptr, ui::GetFontSize() * 11 / 13, {a.x + 30 * s, a.y + 23 * s}, ui::GetColorU32(ImGuiCol_TextDisabled), what.c_str());
                    d->PopClipRect();
                    ui::SetItemTooltip("%s", what.c_str());
                    ui::SetCursorScreenPos({a.x + wide - take - 4 * s, a.y + 8 * s});
                    if (ui::Button("Take", {take, 0}))
                        run = [this, c] { takeDifference(c); };
                    check.mark("take " + c.name);
                    ui::SetItemTooltip(c.kind == Kind::Removed ? "Remove it here too" : "Make it here as it is there");
                    ui::SetCursorScreenPos(after);
                    ui::Dummy({});
                    ui::EndGroup();
                    ui::PopID();
                }
                if (differences.empty())
                    hint("Both are the same.");
                else if (ui::Button("Join both..."))
                    run = [this] {
                        if (auto path = pickFile(levels); !path.empty())
                            joinCompared(path);
                    };
                ui::SetItemTooltip("Choose the older file that both began from. Every change of both sides stays");
                ui::EndDisabled();
            }
            ui::Separator();
            if (ui::Button("Let Git join levels"))
                run = [this] {
                    mergeWithGit(projectRoot(), launch::program());
                    message = "Git now joins levels and prefabs of this repository with AQUA";
                };
            check.mark("git joins");
            ui::SetItemTooltip("Writes two lines in .gitattributes, and the path of AQUA in the settings of this repository");
        }
        ui::End();
        attempt(run);
    }
    // The check runs in an AQUA of its own, so that a fault in a script stops only that one.
    HANDLE checking = nullptr;
    std::string checkedReport;
    std::vector<ProjectProblem> projectProblems;
    fs::path checkFile() const { return fs::temp_directory_path() / std::format("AQUA-check-{}.txt", GetCurrentProcessId()); }
    void startCheck() {
        if (!project)
            throw std::runtime_error("Open a project first");
        if (checking)
            throw std::runtime_error("The check still runs");
        if (dirty())
            message = "The check reads files, so it does not see what is not saved";
        checking = launch::startSelf({"--build", project->folder, "--report", checkFile()});
        checkOpen = true;
    }
    void followCheck() { // Each frame.
        if (!checking || WaitForSingleObject(checking, automated ? 60000 : 0) != WAIT_OBJECT_0) // A test has few frames.
            return;
        CloseHandle(std::exchange(checking, nullptr));
        checkedReport = launch::textOf(checkFile());
        std::error_code none;
        fs::remove(checkFile(), none);
        projectProblems = readProblems(checkedReport);
        if (checkedReport.empty())
            projectProblems.push_back({true, "", "", "The check stopped early. A script or a level has a fault that ends the program"});
        const auto bad = std::ranges::count_if(projectProblems, &ProjectProblem::serious);
        message = projectProblems.empty() ? "The project has no problems" : std::format("{} errors and {} warnings", bad, projectProblems.size() - size_t(bad));
        info("studio", "Check of the project: {}", message);
    }
    void openProblem(const ProjectProblem& p) {
        if (p.file.extension() != ".level")
            return;
        guard([this, p] {
            const auto path = project->folder / p.file;
            if (fs::weakly_canonical(fs::absolute(file)) != fs::weakly_canonical(path))
                open(fs::proximate(path).generic_string());
            for (size_t i = 0; i < level.objects.size() && !p.object.empty(); i++)
                if (level.objects[i].name == p.object) {
                    select(int(i)), focus();
                    break;
                }
        });
    }
    void checkPanel() {
        followCheck();
        if (!checkOpen)
            return;
        const float s = scaleFactor();
        openBeside("Inspector");
        ui::SetNextWindowSize({420 * s, 420 * s}, ImGuiCond_FirstUseEver);
        std::function<void()> run;
        if (ui::Begin("Check the project", &checkOpen)) {
            ui::BeginDisabled(checking || !project);
            if (button(checking ? "It loads and plays all levels..." : "Check now", "play", Look::Filled, ui::GetContentRegionAvail().x / s))
                run = [this] { startCheck(); };
            ui::EndDisabled();
            check.mark("check project");
            hint("Files, links by name, exits and scripts of all levels. It also plays one second of each level, and all recorded plays.");
            for (size_t i = 0; i < projectProblems.size(); i++) {
                auto& p = projectProblems[i];
                ui::PushID(int(i));
                const auto a = ui::GetCursorScreenPos();
                if (listRow("##problem", false, 45 * s))
                    run = [this, p] { openProblem(p); };
                check.mark("problem " + std::to_string(i));
                ui::SetItemTooltip("%s", p.text.c_str());
                auto* d = ui::GetWindowDrawList();
                d->PushClipRect(a, ui::GetItemRectMax(), true);
                icon(d, {a.x + 15 * s, a.y + 14 * s}, "warning", ui::GetColorU32(rgb(p.serious ? 0xff7066 : 0xffcb76)), 14 * s);
                d->AddText({a.x + 30 * s, a.y + 6 * s}, ui::GetColorU32(ImGuiCol_Text), p.text.c_str());
                const auto where = p.file.generic_string() + (p.object.empty() ? "" : ", " + p.object);
                d->AddText(nullptr, ui::GetFontSize() * 11 / 13, {a.x + 30 * s, a.y + 25 * s}, ui::GetColorU32(ImGuiCol_TextDisabled), where.c_str());
                d->PopClipRect();
                ui::PopID();
            }
            if (projectProblems.empty() && !checkedReport.empty())
                hint("No problems.");
        }
        ui::End();
        attempt(run);
    }
