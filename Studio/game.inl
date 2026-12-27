    Course* course = nullptr; // Of parts, while a time trial plays.
    bool stopCourse = false;
    float bestTime = 0;
    std::string bestScene;
    bool playable() const {
        return std::any_of(level.objects.begin(), level.objects.end(),
                           [](auto& o) { return o.role != GameRole::None; });
    }
    void rolePicker(Object& o) {
        if (o.model.empty() || o.terrain || o.parent >= 0)
            return;
        if (o.customShape || !o.colliders.empty())
            return; // Course roles require the original automatic shape.
        int role = int(o.role);
        field("Gameplay role");
        if (ui::Combo("##gameRole", &role,
                      "None\0Player\0Pickup\0Hazard\0Finish\0Sweeper\0Shield\0Boost\0Checkpoint\0")) {
            history(level);
            o.role = GameRole(role);
            if (role) {
                o.trigger = o.role != GameRole::Player;
                o.body = o.trigger ? Body::Fixed : Body::Dynamic;
                o.visible = true;
                o.collider = Collider::Auto;
                dropJoints();
                o.transform.scale.x = std::max(.05f, o.transform.scale.x);
                o.transform.scale.y = std::max(.05f, o.transform.scale.y);
                o.transform.scale.z = std::max(.05f, o.transform.scale.z);
            }
        }
        ui::SetItemTooltip("One Player rolls through Pickups to the Finish. Hazards end the run.");
        courseFields(o);
        if (o.role == GameRole::Player) {
            if (ui::SmallButton("Cruise")) {
                history(level);
                o.driveSpeed = 8;
                o.response = 9;
            }
            ui::SameLine();
            if (ui::SmallButton("Arcade")) {
                history(level);
                o.driveSpeed = 12;
                o.response = 17;
            }
            check.mark("arcade");
            ui::SameLine();
            if (ui::SmallButton("Pro")) {
                history(level);
                o.driveSpeed = 16;
                o.response = 23;
            }
            slider("##speed", &o.driveSpeed, 1, 30, "Speed  %.1f m/s", ImGuiSliderFlags_AlwaysClamp);
            changed();
            slider("##gain", &o.response, 1, 40, "Response  %.1f", ImGuiSliderFlags_AlwaysClamp);
            changed();
        }
    }
    std::optional<Progress> courseKept; // The level as it was at the last checkpoint.
    // The level itself plays, as in all play, and Stop brings back the open scene.
    void startCourse(Level next, const Progress* from = nullptr) {
        const auto start = playerStart(next); // Hides the marks.
        const auto playing = playFile;
        walker.reset(), regions.reset(), sounds.reset(), parts.reset();
        rememberHome();
        level = std::move(next), frameStart = level;
        gpu->request(level, jobs);
        startSim(from ? from->kept : std::map<std::string, float>{}, start->position, from);
        playFile = playing;
        flatWalker.reset(), walker.emplace(*sim, walkStart = start->position), walkVelocity = {};
        paused = stopCourse = false;
        contacts.clear();
        hit.reset();
    }
    void restartCourse() {
        playSource.validate();
        (void)Course(playSource); // Says what is missing.
        bestScene = stageIndex >= 0 ? campaign.stages[stageIndex].path : playFile.empty() ? file : playFile;
        bestTime = records[bestScene];
        courseKept.reset();
        startCourse(playSource);
    }
    void continueCourse() {
        if (!course->canResume() || !courseKept)
            return;
        const Course run = *course;
        Level next = playSource;
        addCopies(next, *courseKept);
        startCourse(std::move(next), &*courseKept);
        *course = run, course->resume(level, *sim);
        cue(arcade::Retry);
    }
    void courseFrame() {
        if (pendingStage >= 0) {
            int index = std::exchange(pendingStage, -1);
            try {
                loadStage(index, menuOpen);
            } catch (const std::exception& e) {
                menuError = e.what();
            }
        }
        if (!menuOpen && ui::IsKeyPressed(ImGuiKey_C, false))
            continueCourse();
        if (!menuOpen && ui::IsKeyPressed(ImGuiKey_R, false)) {
            restartCourse();
            cue(arcade::Retry);
        }
        auto& run = *course;
        vx = vy = 0, vw = float(width), vh = float(height);
        if (!menuOpen && ui::IsKeyPressed(ImGuiKey_P, false) && !run.over()) {
            paused = !paused;
            cue(arcade::Pause);
        }
        if (ui::IsKeyPressed(ImGuiKey_F1, false))
            stopCourse = true;
        if (!menuOpen && stageIndex >= 0 && ui::IsKeyPressed(ImGuiKey_M, false)) {
            menuOpen = true;
            pendingStage = stageIndex;
            cue(arcade::Select);
        }
        syncMusic();
        unsigned beforeEvents = run.events;
        auto beforeState = run.state;
        auto beforeCount = run.collected;
        screenFrame();
        if (!menuOpen && !paused && !run.over()) {
            walkYaw = walkPitch = 0; // Forward is along the course.
            clock.advance((check.course || check.campaign) ? 1. / 60. : timer.delta() * parts->slowed(), [&] {
                if (run.over() || paused)
                    return;
                playStep();
                if (std::exchange(run.saves, false))
                    courseKept = progressOf(playFile.empty() ? file : playFile, playOwn, *sim, *parts, regions ? &*regions : nullptr), courseKept->kept = parts->kept();
            });
            followExit();
            if (course != &run) // Another level, or the end.
                return;
            followRegions();
            followAir();
        }
        auto poses = sim->matrices();
        auto& p = poses[run.player].m;
        if (check.campaign && (run.events != beforeEvents || beforeState != run.state || check.frame % 10 == 0))
            std::ofstream(engineRoot / "playback.log", std::ios::app)
                << check.frame << " " << stageIndex << " " << int(run.state) << " " << run.collected << " " << p[14]
                << " " << run.elapsed << " " << run.shieldLeft << " " << run.boostLeft << " " << run.notice << "\n";
        if (run.events != beforeEvents)
            cue(arcade::Select);
        if (!menuOpen) {
            if (run.collected > beforeCount)
                cue(arcade::Core);
            if (beforeState != run.state) {
                if (run.state == Course::State::Running && stageIndex < 0)
                    cue(arcade::Start);
                if (run.state == Course::State::Crashed)
                    cue(arcade::Crash);
                if (run.state == Course::State::Finished)
                    cue(stageIndex >= 0 && stageIndex + 1 == int(campaign.stages.size()) ? arcade::Complete
                                                                                         : arcade::Clear);
            }
        }
        if (check.course || check.campaign) {
            check.marbleX = p[12];
            check.marbleZ = p[14];
            if (check.campaign) {
                check.stage = stageIndex;
                check.won = run.state == Course::State::Finished;
                // Steer only via keyboard input. Read the next lane from the course's actual geometry.
                for (auto& obj : level.objects)
                    if (obj.role == GameRole::Pickup && obj.transform.position.z + 1.4f > p[14]) {
                        check.targetX = obj.transform.position.x;
                        break;
                    }
            }
        }
        if (run.state == Course::State::Finished && (!bestTime || run.elapsed < bestTime))
            bestTime = records[bestScene] = run.elapsed;
        const auto chase = *parts->view(&*walker, 0, 0, 57, vw / vh);
        run.pose(level, poses), lookPoses(poses);
        gpu->poll();
        gpu->sky(level, jobs);
        gpu->show(Lighting::View::Shaded);
        gpu->mark({}), gpu->forceDetail({});
        gpu->air(playAir);
        gpu->grass(grass, float(windSeconds), true);
        showParticles(poses);
        sounds->headphones(headphones), sounds->update(*parts, poses, chase, paused || menuOpen || run.over());
        const auto shown = animations->shown(*gpu, level, parts->motions(), parts->hidden(), parts->tints());
        gpu->sprites(parts->pictures(poses, chase, vw / vh));
        gpu->lamps(parts->lamps(poses));
        gpu->push(parts->pushing(chase.eye));
        gpu->voxels(parts->voxels());
        gpu->meshes(parts->meshes());
        stats = renderAll(*gpu, &*parts, shown ? *shown : level, poses, chase, uint16_t(width), uint16_t(height), parts->mood(level.look), 1);
        if (parts->film())
            drawFilm(*canvas(), *parts->film(), vx, vy, vw, vh, "Skip: Space");
        if (check.campaign && check.frame % 10 == 0)
            std::ofstream(engineRoot / "campaign.log", std::ios::app)
                << check.frame << " " << stageIndex << " " << menuOpen << " " << int(run.state) << " "
                << run.collected << " " << p[12] << " " << p[14] << "\n";
        if (menuOpen)
            mainMenu();
        else
            gameHud(run);
        if (check.course && check.frame % 10 == 0)
            std::ofstream(engineRoot / "course.log", std::ios::app)
                << check.frame << " " << int(run.state) << " " << run.collected << " " << p[12] << " " << p[13] << " "
                << p[14] << "\n";
    }
    void gameHud(Course& run) {
        const float s = std::clamp(std::min(width / 1152.f, height / 648.f), .65f, 2.f), w = float(width), h = float(height);
        const bool won = run.state == Course::State::Finished, stage = stageIndex >= 0, hasNext = stage && stageIndex + 1 < int(campaign.stages.size()), canContinue = run.canResume() && courseKept;
        drawCourse(ui::GetBackgroundDrawList(), run, level,
                   {stage ? std::format("COURSE  {:02} / {:02}", stageIndex + 1, campaign.stages.size()) : "TIME TRIAL",
                    stage     ? campaign.stages[stageIndex].name
                    : project ? project->name
                              : "Time trial",
                    "R", "C", "WASD or arrow keys", "Press P to resume", bestTime, paused, stage && !hasNext},
                   length(flat(sim->velocity(run.player))), w, h, s);
        ui::SetNextWindowPos({w * .5f, h - 14 * s}, ImGuiCond_Always, {.5f, 1});
        ui::PushStyleColor(ImGuiCol_WindowBg, IM_COL32(10, 11, 34, 225));
        ui::Begin("##gameControls", nullptr,
                  ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoDocking |
                      ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoMove);
        if (!menuError.empty())
            ui::TextColored(rgb(0xff4976), "%s", menuError.c_str());
        if (canContinue) {
            if (primary(
                    std::format("Continue  C   +{:.1f}s", level.objects[run.checkpoint.index].penalty).c_str()))
                continueCourse();
            ui::SameLine();
        }
        if (won && hasNext) {
            if (primary("Next course   Enter") || ui::IsKeyPressed(ImGuiKey_Enter, false))
                pendingStage = stageIndex + 1;
            check.mark("next course");
            ui::SameLine();
        }
        if (stageIndex >= 0) {
            if (ui::Button("Menu  M")) {
                menuOpen = true;
                pendingStage = stageIndex;
                cue(arcade::Select);
            }
            ui::SameLine();
        }
        ui::BeginDisabled(run.over());
        if (ui::Button(paused ? "Resume  P" : "Pause  P")) {
            paused = !paused;
            cue(arcade::Pause);
        }
        ui::EndDisabled();
        ui::SameLine();
        if (ui::Button("Retry  R")) {
            restartCourse();
            cue(arcade::Retry);
        }
        ui::SameLine();
        if (ui::Button("Stop  F1"))
            stopCourse = true;
        check.mark("game stop");
        ui::End();
        ui::PopStyleColor();
    }
