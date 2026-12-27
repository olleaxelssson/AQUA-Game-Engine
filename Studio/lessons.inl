    // Learn: lessons beside the editor (lesson.hpp), in a project of their own. A light shows the part to click, and Show me does the step with the mouse.
    bool learnOpen = false, learnMoved = false; // Moved by the user.
    std::vector<Lesson> lessons;
    std::vector<std::string> lessonErrors;
    std::set<int> lessonsDone;
    int lessonNow = -1, lessonStep = 0; // -1: the list.
    std::vector<bool> stepDone;
    LessonState lessonState;
    float lessonAngle = 0, lessonElevation = 0, stepSince = 0; // stepSince: seconds since it was done.
    Vec3 lessonTarget;
    bool stepFresh = false, stepFollow = false, lessonExported = false; // stepFollow: the next step comes by itself.
    fs::path lessonFolder() const { return (automated ? engineRoot / "Projects" : documents() / "Engine Projects") / "AQUA lessons"; }
    fs::path lessonsDoneFile() const { return engineRoot / "Studio.lessons"; }
    bool inLessons() const { // Each frame, so without a look at the disk.
        return project && !hub && project->folder == lessonFolder().lexically_normal();
    }
    void openLearn() {
        learnOpen = true;
        if (!lessons.empty())
            return;
        std::vector<fs::path> files;
        std::error_code ec;
        for (auto& e : fs::directory_iterator(engineRoot / "Runtime/lessons", ec))
            if (e.path().extension() == ".lesson")
                files.push_back(e.path());
        std::ranges::sort(files);
        lessonErrors.clear();
        for (auto& f : files)
            try {
                lessons.push_back(Lesson::load(f));
            } catch (const std::exception& e) {
                lessonErrors.push_back(e.what()), error("studio", "{}", e.what());
            }
        lessonsDone.clear();
        std::ifstream in(lessonsDoneFile());
        for (int n; in >> n;)
            lessonsDone.insert(n);
    }
    void lessonLevels(Project& p) { // The sample to look at, and the empty one that becomes the game.
        starterLevel(p.folder / "Assets/Models", p.folder / "Assets/Textures").save(p.folder / "Levels/Sample.level");
        Level empty;
        Object start;
        start.name = "Player start", start.model = "", start.transform.position = {0, 0, -8};
        empty.objects.push_back(start);
        empty.save(p.folder / p.level);
    }
    void beginLesson(int n) {
        const auto& lesson = lessons.at(size_t(n));
        const auto folder = lessonFolder();
        std::error_code ec;
        if (sim)
            togglePlay();
        if (!inLessons()) {
            if (cutDirty())
                throw std::runtime_error("Save the cutscene first");
            if (project || !hub) {
                showHub(); // Keeps the project open when something is not saved.
                if (!hub)
                    throw std::runtime_error(message);
            }
            if (!fs::exists(folder / "Levels", ec)) {
                auto made = createProject(folder, "My first game", true, engineRoot / "Runtime/assets");
                lessonLevels(made);
            }
            openProject(folder);
        } else if (dirty())
            save(file); // The project belongs to the lessons.
        if (fs::path(file).lexically_normal() != fs::path(lesson.level).lexically_normal())
            open(lesson.level);
        lessonNow = n, stepDone.assign(lesson.steps.size(), false), lessonExported = false;
        lessonState.begin = placesIn(level);
        homeView();
        enterStep(0);
        info("studio", "Lesson {}: {}", n + 1, lesson.name);
    }
    void enterStep(int k) {
        lessonStep = k, stepFresh = true, stepFollow = false, stepSince = 0;
        lessonAngle = angle, lessonElevation = elevation, lessonTarget = camera.target;
        check.stopShow();
    }
    // Makes the two scenes of the lessons new. The files that the user made there stay.
    void resetLessons() {
        for (auto* name : {"Levels/Sample.level", "Levels/Main.level"})
            if (fs::exists(project->folder / name))
                recycle(project->folder / name);
        lessonLevels(*project);
        lessonsDone.clear();
        std::ofstream(lessonsDoneFile()).flush();
        markSaved(file); // What was on the screen is gone.
        open(lessons.at(0).level);
        beginLesson(0);
    }
    void readLesson() {
        auto& now = lessonState.now;
        now.clear();
        lessonState.level = &level;
        if (sim)
            now.insert("playing");
        if (!dirty())
            now.insert("saved");
        if (!level.objects.empty())
            now.insert("selected " + level.objects[size_t(selected)].name);
        if (std::abs(angle - lessonAngle) + std::abs(elevation - lessonElevation) > .2f)
            now.insert("view turned");
        if (length(camera.target - lessonTarget) > 1)
            now.insert("view moved");
        if (lessonExported)
            now.insert("exported");
        if (shaping >= 0)
            now.insert("shaping");
        if (parts) {
            for (size_t i : parts->hidden())
                if (i < level.objects.size())
                    now.insert("gone " + level.objects[i].name);
            for (int c : parts->channels())
                now.insert(std::format("channel {}", c));
        }
    }
    void followLesson() { // Each frame, after the panels.
        if (lessonNow >= 0 && (!inLessons() || !learnOpen))
            lessonNow = -1, check.stopShow();
        check.lesson = lessonNow >= 0;
        if (lessonNow < 0)
            return;
        auto& lesson = lessons[size_t(lessonNow)];
        auto& step = lesson.steps[size_t(lessonStep)];
        readLesson();
        const bool done = !step.checks.empty() && std::ranges::all_of(step.checks, [&](auto& c) { return holds(c, lessonState); });
        const auto place = std::format("Lesson {}, step {}", lessonNow + 1, lessonStep + 1);
        if (std::exchange(stepFresh, false)) {
            info("studio", "{}: {}", place, step.checks.empty() ? "read" : done ? "done before" : "open");
            stepFollow = !done;
        }
        if (done && !stepDone[size_t(lessonStep)])
            stepDone[size_t(lessonStep)] = true, stepSince = 0, info("studio", "{}: done", place);
        if (stepDone[size_t(lessonStep)] && stepFollow && check.showing.empty() && (stepSince += ui::GetIO().DeltaTime) > (automated ? 0 : 1.1f))
            nextStep();
        if (lessonNow >= 0 && check.showing.empty() && !stepDone[size_t(lessonStep)])
            lessonLight(lessons[size_t(lessonNow)].steps[size_t(lessonStep)]);
        if (!check.showing.empty())
            lessonHand();
    }
    void nextStep() {
        if (lessonStep + 1 < int(stepDone.size()))
            return enterStep(lessonStep + 1);
        info("studio", "Lesson {}: done", lessonNow + 1);
        lessonsDone.insert(lessonNow + 1);
        std::ofstream out(lessonsDoneFile());
        for (int n : lessonsDone)
            out << n << ' ';
        lessonNow = -1, check.stopShow();
    }
    // Around the last part of the step that is on the screen: a menu opens one after the other. Of numbers to type, all.
    void lessonLight(const LessonStep& step) {
        for (auto act = step.acts.rbegin(); act != step.acts.rend(); ++act) {
            const auto spot = check.spots.find(EditorCheck::nameIn(*act));
            if (spot == check.spots.end() || spot->second.seen < ui::GetFrameCount() - 1)
                continue;
            const float s = scaleFactor(), beat = .5f + .5f * std::sin(float(ui::GetTime()) * 4), grow = (2 + 3 * beat) * s;
            auto [a, b, seen] = spot->second;
            auto* d = ui::GetForegroundDrawList();
            const auto color = rgb(0xffc85a);
            d->AddRect({a.x - grow, a.y - grow}, {b.x + grow, b.y + grow}, ui::GetColorU32({color.x, color.y, color.z, .35f}), 6 * s, 6 * s);
            d->AddRect({a.x - grow, a.y - grow}, {b.x + grow, b.y + grow}, ui::GetColorU32(color), 6 * s, 2 * s);
            if (!act->starts_with("ctrl:"))
                return;
        }
    }
    void lessonHand() { // The mouse of Show me: an arrow, with a ring while a button is down.
        const float s = scaleFactor() * 1.4f;
        const auto p = check.hand;
        auto* d = ui::GetForegroundDrawList();
        const ImVec2 arrow[]{p, {p.x, p.y + 15 * s}, {p.x + 4 * s, p.y + 11.5f * s}, {p.x + 10.5f * s, p.y + 10.5f * s}};
        if (ui::IsMouseDown(0) || ui::IsMouseDown(1))
            d->AddCircle(p, 13 * s, ui::GetColorU32(rgb(0xffc85a)), 0, 3 * s);
        d->AddConcavePolyFilled(arrow, 4, IM_COL32(255, 200, 90, 255));
        d->AddPolyline(arrow, 4, IM_COL32(20, 24, 30, 255), 1.5f * s, ImDrawFlags_Closed);
    }
    void learnPanel() {
        if (!learnOpen || hub)
            return;
        const float s = scaleFactor();
        const auto* view = ui::GetMainViewport(); // Over the Console, where it hides neither the scene nor the tools. It grows up.
        if (!learnMoved)
            ui::SetNextWindowPos({vx + vw - 12 * s, view->WorkPos.y + view->WorkSize.y - 34 * s}, ImGuiCond_Always, {1, 1});
        ui::SetNextWindowSize({300 * s, 0});
        ui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 1);
        ui::PushStyleColor(ImGuiCol_Border, rgb(0x63e1cf));
        const bool open = ui::Begin("Learn", &learnOpen, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoDocking);
        ui::PopStyleColor(), ui::PopStyleVar();
        if (open) {
            if (!ui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId | ImGuiPopupFlags_AnyPopupLevel))
                ui::BringWindowToDisplayFront(ui::GetCurrentWindow()); // Other windows open over the 3D view during a lesson.
            learnMoved |= ui::GetCurrentContext()->MovingWindow == ui::GetCurrentWindow();
            lessonNow < 0 ? lessonList() : lessonPage();
        }
        ui::End();
    }
    void lessonList() {
        const float s = scaleFactor();
        std::function<void()> run; // After the list: it opens another project.
        ui::TextWrapped("Six short lessons. At the end you have a small game.");
        if (!inLessons())
            hint("They have a project of their own. Yours is closed, and nothing in it changes.");
        ui::Spacing();
        int next = 0;
        while (lessonsDone.contains(next + 1))
            next++;
        for (int i = 0; i < int(lessons.size()); i++) {
            ui::PushID(i);
            if (button(std::format("{}  {}", i + 1, lessons[size_t(i)].name), lessonsDone.contains(i + 1) ? "check" : "play", i == next ? Look::Primary : Look::Filled, ui::GetContentRegionAvail().x / s))
                run = [this, i] { beginLesson(i); };
            check.mark(std::format("lesson {}", i + 1));
            ui::SetItemTooltip("%s", lessons[size_t(i)].about.c_str());
            ui::PopID();
        }
        for (auto& e : lessonErrors)
            hint(e, 0xff7066);
        if (inLessons()) {
            ui::Spacing();
            if (ui::Button("Begin again..."))
                ui::OpenPopup("Begin again");
            check.mark("lessons again");
            if (Dialog dialog("Begin again", strong); dialog) {
                ui::TextWrapped("The two scenes of the lessons become new. The old ones go to the recycle bin.");
                switch (dialog.answers(*this, {{"Cancel", "keep lessons"}, {"Begin again", "reset lessons", Look::Primary}})) {
                case 0:
                    ui::CloseCurrentPopup();
                    break;
                case 1:
                    ui::CloseCurrentPopup();
                    run = [this] { resetLessons(); };
                }
            }
        }
        attempt(run);
    }
    void lessonPage() {
        const auto& lesson = lessons[size_t(lessonNow)];
        const auto& step = lesson.steps[size_t(lessonStep)];
        std::function<void()> run;
        ui::PushFont(strong, 0);
        ui::Text("%d  %s", lessonNow + 1, lesson.name.c_str());
        ui::PopFont();
        const auto count = std::format("{} of {}", lessonStep + 1, lesson.steps.size());
        atRight(ui::CalcTextSize(count.c_str()).x);
        ui::TextDisabled("%s", count.c_str());
        ui::PushStyleColor(ImGuiCol_PlotHistogram, ui::GetStyleColorVec4(ImGuiCol_CheckMark));
        ui::ProgressBar(float(lessonStep + stepDone[size_t(lessonStep)]) / float(lesson.steps.size()), {-1, 4 * scaleFactor()}, "");
        ui::PopStyleColor();
        readLesson();
        auto ready = [&](int n) { return std::ranges::all_of(lessons[size_t(n)].needs, [&](auto& c) { return holds(c, lessonState); }); };
        if (lessonStep == 0 && !ready(lessonNow)) {
            int first = lessonNow - 1; // The earliest that is missing.
            while (first > 0 && !ready(first))
                first--;
            ui::TextWrapped("This lesson goes on with the scene of the ones before. Some of it is not there yet.");
            if (button(std::format("Do lesson {} first", first + 1), "play", Look::Primary))
                run = [this, first] { beginLesson(first); };
            check.mark("lesson before");
            ui::SameLine();
            if (ui::Button("All lessons"))
                run = [this] { lessonNow = -1; };
            check.mark("lesson list");
            return attempt(run);
        }
        ui::PushFont(strong, 0);
        ui::TextWrapped("%s", step.title.c_str());
        ui::PopFont();
        ui::TextWrapped("%s", step.text.c_str());
        ui::Spacing();
        const bool shows = !check.showing.empty(), done = stepDone[size_t(lessonStep)];
        ui::BeginDisabled(shows || !lessonStep);
        if (ui::Button("Back"))
            run = [this] { enterStep(lessonStep - 1); };
        ui::EndDisabled();
        check.mark("lesson back");
        if (!step.acts.empty()) {
            ui::SameLine();
            ui::BeginDisabled(shows || done);
            if (button("Show me", "select", Look::Filled))
                run = [this, acts = step.acts] { check.show(acts); };
            ui::EndDisabled();
            check.mark("lesson show");
            ui::SetItemTooltip("AQUA takes the mouse and does this step for you");
        }
        ui::SameLine();
        const bool last = lessonStep + 1 == int(lesson.steps.size());
        if (done && !step.checks.empty()) {
            if (button(last ? "Finish" : "Done, go on", "check", Look::Primary))
                run = [this] { nextStep(); };
        } else {
            ui::BeginDisabled(shows || !step.checks.empty());
            if (button(last ? "Finish" : "Next", "right", step.checks.empty() ? Look::Primary : Look::Filled))
                run = [this] { nextStep(); };
            ui::EndDisabled();
        }
        check.mark("lesson next");
        if (flatButton("All lessons"))
            run = [this] { lessonNow = -1; };
        check.mark("lesson list");
        attempt(run);
    }
