    // Films of recorded play: a cutscene file with a recording. AQUA plays it once in the memory and keeps each step, so that the
    // preview can show any moment, from any side. The movie plays it for real, see Player --film.
    struct CutTake {
        PlayRecord record;
        std::unique_ptr<PlayWorld> world;
        Recorder steps{512 << 20}; // Step 0 is the start.
        std::vector<TakeWalk> walks;
        TakeFigure figure;
        float yaw = 0;
        TakeStep step(size_t at, std::set<size_t>* hidden) const {
            auto m = steps.at(std::max(at, steps.first()));
            if (hidden) {
                for (size_t i = m.poses.size(); i < world->shown.objects.size(); i++) // They came later.
                    m.hidden.insert(i);
                *hidden = std::move(m.hidden);
            }
            m.poses.resize(world->shown.objects.size());
            return {std::move(m.poses), std::move(m.motions), m.eye, walks[at]};
        }
        void keep() { steps.add(world->parts, world->parts.view(&*world->body, yaw, world->flat || steps.empty() ? 0 : record.moments[walks.size() - 1].pitch, 70, 16 / 9.f).value_or(Camera{})); }
    };
    std::unique_ptr<CutTake> cutTake;
    std::tuple<std::string, std::string, std::string, uint64_t> cutTakeOf; // The recording, the figure, the scene and its revision.
    std::string cutTakeProblem;
    bool cutTakeShown = false; // The fields are those of the recording.
    TakeStep cutStep;          // What the preview shows, also for the cameras that hold on to a thing.
    std::set<size_t> cutHidden;
    std::optional<Sequence::Frame> cutNow; // Of the preview through its camera.
    int shotSeen = -1;
    bool filmed() const { return cut && cutOpen && !sim && cutTake; }
    const Level& cutLevel() const { return cutTake ? cutTake->world->shown : level; }
    int shownShot() const { return parts ? parts->film() ? parts->film()->shot : -1 : cutNow ? cutNow->shot : -1; }
    fs::path cutPlayFile() const { return projectRoot() / cut->play; }
    PlayRecord recordOfScene(const fs::path& f) const {
        auto r = PlayRecord::load(f);
        if (fs::weakly_canonical(projectRoot() / r.level) != fs::weakly_canonical(fs::absolute(file)))
            throw std::runtime_error("Open " + r.level + " first: this recording is of that scene");
        r.fit(level);
        return r;
    }
    void followTake() { // Each frame.
        if (!cut || !cutOpen || sim || cut->play.empty()) {
            if (cutTake || !cutTakeProblem.empty())
                cutTake.reset(), cutTakeOf = {}, cutTakeProblem.clear(), gpu->request(level, jobs);
            return;
        }
        if (std::tuple now{cut->play, cut->figure, file, revision}; now != cutTakeOf && (!ui::IsAnyItemActive() || !cutTake)) {
            cutTakeOf = std::move(now), cutTakeProblem.clear(), cutTake.reset();
            try {
                auto t = std::make_unique<CutTake>();
                t->record = recordOfScene(cutPlayFile());
                playByNumbers();
                auto scene = level;
                playerStart(scene); // Hides the marks.
                TakeFigure(scene, cut->figure, [](size_t) { return std::vector<std::string>{}; }); // It shows.
                t->world = std::make_unique<PlayWorld>(scene, t->record.start);
                t->figure = TakeFigure(t->world->shown, cut->figure, [&](size_t i) { return t->world->parts.clips(i); });
                t->yaw = t->record.yaw;
                t->walks.push_back({t->world->body->feet(), t->yaw});
                t->keep();
                cutTake = std::move(t);
                gpu->request(cutTake->world->shown, jobs);
            } catch (const std::exception& e) {
                cutTakeProblem = e.what();
            }
        }
        if (!cutTake || cutTake->walks.size() > cutTake->record.moments.size())
            return;
        const auto began = std::chrono::steady_clock::now();
        try {
            auto& t = *cutTake;
            const auto things = t.world->shown.objects.size();
            while (t.walks.size() <= t.record.moments.size() && (automated || std::chrono::steady_clock::now() - began < std::chrono::milliseconds(8))) {
                const size_t at = t.walks.size() - 1;
                PlayTurn turn{.who = {t.record.moments[at]}};
                if (auto it = t.record.touches.find(at); it != t.record.touches.end())
                    turn.touches = it->second;
                t.world->step(turn), t.yaw = turn.who[0].yaw;
                t.walks.push_back(t.walks.back().next(t.world->body->feet(), t.yaw, float(FixedClock<>::step)));
                t.keep();
            }
            if (things != t.world->shown.objects.size())
                gpu->request(t.world->shown, jobs);
        } catch (const std::exception& e) {
            cutTake.reset(), cutTakeProblem = std::string("The recording stopped: ") + e.what();
        }
    }
    // The recording at the time of the cutscene, or the scene as it is.
    void stepCut(const std::vector<Matrix>& poses) {
        if (!cutTake) {
            cutStep = {.poses = poses};
            auto marks = level;
            if (auto start = playerStart(marks))
                cutStep.walk.feet = start->position, cutStep.walk.yaw = start->yaw;
            return;
        }
        auto& t = *cutTake;
        constexpr double rate = PlayRecord::rate;
        const double seconds = std::min(cut->played(cutTime), double(t.walks.size() - 1) / rate), at = seconds * rate;
        const auto next = size_t(std::ceil(at - 1e-6));
        cutStep = t.step(next, &cutHidden);
        if (const float part = float(1 - (double(next) - at)); next && part < 1)
            cutStep = between(t.step(next - 1, nullptr), cutStep, part);
        t.figure.put(t.world->shown, cutStep, float(seconds));
    }
    Sequence::View inWorld(Sequence::View v) const { // While the things are where the preview shows them.
        if (v.hold)
            if (const auto at = placesOf(cutLevel(), cutStep)(v.on))
                v.place(*at);
        return v;
    }
    void holdView(Sequence::View& v, Sequence::View::Hold hold, const std::string& on) { // The camera stays where it is.
        auto now = inWorld(v);
        now.hold = on.empty() ? Sequence::View::Free : hold, now.on = on;
        if (now.hold)
            if (const auto at = placesOf(cutLevel(), cutStep)(on))
                now.unplace(*at);
        v = now;
    }
    void toEndOfPlay() { // The length of the film is that of the recording, with its speeds.
        const double all = double(recordOfScene(cutPlayFile()).moments.size()) / PlayRecord::rate;
        double low = lastEntry(), high = 3600;
        if (cut->played(float(high)) < all)
            throw std::runtime_error("The play stands still before its end. Change the last speed first");
        for (int i = 0; i < 40; i++) {
            const double middle = (low + high) / 2;
            (cut->played(float(middle)) < all ? low : high) = middle;
        }
        cut->end = std::max(.5f, std::round(float(high) * 100) / 100);
    }
    void addRecording() {
        const auto all = playFiles();
        if (all.empty())
            throw std::runtime_error("Record some play first: Developer > Recorded play");
        if (!cut->marks.empty() || !cut->cues.empty())
            throw std::runtime_error("A film of recorded play has no marks and events. Make a new cutscene for it");
        // The newest one of this scene.
        std::optional<fs::path> best;
        for (auto& f : all)
            if (std::error_code none; !best || fs::last_write_time(f, none) > fs::last_write_time(*best, none))
                try {
                    recordOfScene(f), best = f;
                } catch (const std::exception&) {
                }
        if (!best)
            throw std::runtime_error("No recording is of this scene");
        const auto old = *cut;
        cut->play = best->lexically_proximate(projectRoot()).generic_string();
        try {
            toEndOfPlay();
        } catch (...) {
            *cut = old;
            throw;
        }
        cutHistory(old);
        cutTakeShown = true, cutKey = {}, cutMore.clear();
    }
    void takeFields(const Sequence& start) {
        const bool gone = headTrash("Recorded play");
        check.mark("cut delete");
        if (gone) {
            cutHistory(*cut);
            cut->play.clear(), cut->figure.clear(), cut->speeds.clear(), cut->from = 0, cutTakeShown = false;
            return;
        }
        if (!cutTakeProblem.empty())
            hint(cutTakeProblem, 0xff8a65);
        else if (cutTake && cutTake->walks.size() <= cutTake->record.moments.size())
            hint(std::format("Plays it once: {:.0f} of {:.0f} s", double(cutTake->walks.size()) / PlayRecord::rate, double(cutTake->record.moments.size()) / PlayRecord::rate));
        field("Recording");
        if (ui::BeginCombo("##Recording", fs::path(cut->play).stem().string().c_str())) {
            for (auto& f : playFiles())
                if (const auto name = f.lexically_proximate(projectRoot()).generic_string(); ui::Selectable(f.stem().string().c_str(), name == cut->play) && name != cut->play)
                    cutHistory(start), cut->play = name;
            ui::EndCombo();
        }
        check.mark("cut recording");
        field("Begins at");
        ui::DragFloat("##from", &cut->from, .02f, 0, 3600, "%.2f s", ImGuiSliderFlags_AlwaysClamp);
        check.mark("cut from");
        ui::SetItemTooltip("The second of the recording that the film begins with");
        cutChanged(start);
        field("Player shows as");
        if (auto name = cut->figure; objectChoice(name))
            cutHistory(start), cut->figure = name;
        check.mark("cut figure");
        ui::SetItemTooltip("An object of the scene that stands where the player is, such as a person with the clips idle, walk and run.\nIt can be hidden in the scene. In the film it shows.");
        if (ui::Button("Film to the end of the play"))
            attempt([&] { const auto old = *cut; toEndOfPlay(), cutHistory(old); });
        check.mark("cut whole");
    }
