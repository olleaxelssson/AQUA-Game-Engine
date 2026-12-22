    std::optional<Course> course;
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
    void createRunWorld(const Course& run) {
        Level initial = run.display;
        for (auto i : run.sweepers)
            initial.objects[i].transform.position = sweepPosition(run.display.objects[i], run.elapsed);
        sim.emplace(initial);
    }
    void restartCourse() {
        bestScene = stageIndex >= 0 ? campaign.stages[stageIndex].path : file;
        bestTime = records[bestScene];
        playSource.validate();
        Course next(playSource);
        createRunWorld(next);
        course = std::move(next);
        paused = false;
        stopCourse = false;
        clock = {};
        contacts.clear();
        hit.reset();
    }
    void continueCourse() {
        if (!course->resume())
            return;
        createRunWorld(*course);
        paused = false;
        clock = {};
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
        const float x = float(ui::IsKeyDown(ImGuiKey_D) || ui::IsKeyDown(ImGuiKey_RightArrow)) -
                        float(ui::IsKeyDown(ImGuiKey_A) || ui::IsKeyDown(ImGuiKey_LeftArrow));
        const float z = float(ui::IsKeyDown(ImGuiKey_W) || ui::IsKeyDown(ImGuiKey_UpArrow)) -
                        float(ui::IsKeyDown(ImGuiKey_S) || ui::IsKeyDown(ImGuiKey_DownArrow));
        if (!menuOpen && !paused && !run.over()) {
            clock.advance((check.course || check.campaign) ? 1. / 60. : bx::toSeconds<double>(timer.getDeltaTime()),
                          [&] {
                              if (run.over())
                                  return;
                              run.step(*sim, x, z, float(clock.step));
                          });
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
                for (auto& obj : run.display.objects)
                    if (obj.role == GameRole::Pickup && obj.transform.position.z + 1.4f > p[14]) {
                        check.targetX = obj.transform.position.x;
                        break;
                    }
            }
        }
        if (run.state == Course::State::Finished && (!bestTime || run.elapsed < bestTime))
            bestTime = records[bestScene] = run.elapsed;
        for (size_t i = 0; i < poses.size(); ++i) {
            auto& o = run.display.objects[i];
            if (o.role == GameRole::Pickup || o.role == GameRole::Shield) {
                auto t = o.transform;
                t.rotation.y += run.elapsed * 2;
                t.position.y += .12f * std::sin(run.elapsed * 4);
                poses[i] = t.matrix();
            }
        }
        auto& paint = run.display.objects[run.player].material;
        paint.emissive = run.shieldLeft > 0  ? Color{.04f, .6f, 3.f}
                         : run.boostLeft > 0 ? Color{.08f, 2, .34f}
                                             : playSource.objects[run.player].material.emissive;
        Camera chase;
        chase.fov = 57;
        chase.eye = {p[12] * .65f, 5.35f, p[14] - 8.25f};
        chase.target = {p[12] * .72f, .55f, p[14] + 4.2f};
        PostSettings effects = run.display.look;
        effects.bloom = .18f;
        gpu->poll();
        gpu->show(Lighting::View::Shaded);
        stats = gpu->render(run.display, poses, chase, uint16_t(width), uint16_t(height), effects, 1);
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
        auto* draw = ui::GetBackgroundDrawList();
        float s = std::clamp(std::min(width / 1152.f, height / 648.f), .65f, 2.f);
        float w = float(width), h = float(height);
        auto ink = IM_COL32(10, 11, 34, 225), white = IM_COL32(246, 249, 255, 255),
             mint = IM_COL32(83, 248, 255, 255), amber = IM_COL32(255, 199, 66, 255),
             red = IM_COL32(255, 73, 118, 255);
        auto label = [&](float x, float y, float size, ImU32 c, const std::string& str, bool center = false) {
            auto* font = ui::GetFont();
            if (center)
                x -= font->CalcTextSizeA(size * s, FLT_MAX, 0, str.c_str()).x / 2;
            draw->AddText(font, size * s, {x, y}, c, str.c_str());
        };
        auto panel = [&](float x, float y, float dx, float dy) {
            draw->AddRectFilled({x, y}, {x + dx * s, y + dy * s}, ink, 10 * s);
        };
        panel(22 * s, 20 * s, 216, 73);
        label(39 * s, 31 * s, 16, mint,
              stageIndex < 0 ? "TIME TRIAL"
                             : std::format("COURSE  {:02} / {:02}", stageIndex + 1, campaign.stages.size()));
        label(38 * s, 49 * s, 31, white, std::format("{:05.2f} s", run.elapsed));
        panel(w - 238 * s, 20 * s, 216, 73);
        label(w - 218 * s, 31 * s, 16, amber, std::format("CORES     {} / {}", run.collected, run.total));
        for (unsigned i = 0; i < std::min(10u, run.total); ++i) {
            float a = w - 210 * s + i * 19 * s, b = 68 * s, r = 7 * s;
            draw->AddQuadFilled({a, b - r}, {a + r, b}, {a, b + r}, {a - r, b},
                                i < run.collected ? amber : IM_COL32(82, 78, 111, 255));
        }
        bool ready = run.state == Course::State::Ready;
        bool won = run.state == Course::State::Finished;
        bool hasNext = stageIndex >= 0 && stageIndex + 1 < int(campaign.stages.size());
        bool lost = run.state == Course::State::Crashed;
        bool canContinue = lost && run.checkpoint.index != SIZE_MAX;
        if (ready && !run.sweepers.empty() && !paused) {
            panel(w * .5f - 213 * s, h - 112 * s, 426, 37);
            label(w * .5f, h - 103 * s, 16, white, "Blue shield     /     Green boost     /     Cyan checkpoint",
                  true);
        }
        if (!ready && !paused && !run.over()) {
            int r = 0;
            auto badge = [&](std::string text, ImU32 colour) {
                float top = (103 + 39 * r++) * s;
                panel(22 * s, top, 216, 34);
                label(36 * s, top + 7 * s, 17, colour, text);
            };
            if (run.checkpoint.index != SIZE_MAX)
                badge("CHECKPOINT  /  SAVED", mint);
            if (run.shieldLeft > 0)
                badge(std::format("SHIELD   {:.1f} s", run.shieldLeft), IM_COL32(105, 176, 255, 255));
            if (run.boostLeft > 0)
                badge(std::format("BOOST   {:.1f} s", run.boostLeft), IM_COL32(98, 255, 153, 255));
            if (run.noticeLeft > 0 && !run.flash) {
                panel(w * .5f - 149 * s, 32 * s, 298, 38);
                label(w * .5f, 39 * s, 20, mint, run.notice, true);
            }
        }
        if (ready || paused || run.over()) {
            float y = ready && !paused ? h * .055f : h * .24f;
            panel(w * .5f - 238 * s, y, 476, 124);
            auto heading = lost              ? "SIGNAL LOST"
                           : run.over()      ? (stageIndex >= 0 && !hasNext ? "CAMPAIGN CLEAR" : "COURSE CLEAR")
                           : paused          ? "PAUSED"
                           : stageIndex >= 0 ? campaign.stages[stageIndex].name.c_str()
                           : project         ? project->name.c_str()
                                             : "Time trial";
            auto fs = std::min(43.f, 430.f / std::max(1.f, ui::GetFont()->CalcTextSizeA(1.f, FLT_MAX, 0, heading).x));
            label(w * .5f, y + 14 * s, fs, lost ? red : mint, heading, true);
            label(w * .5f, y + 69 * s, 18, white,
                  run.over() ? (lost ? "Avoid the red gates and stay on the track."
                                     : std::format("Best this session    {:.2f} s", bestTime))
                  : paused   ? "Press P to resume"
                             : "Collect every gold core. Avoid the red gates.",
                  true);
            label(w * .5f, y + 94 * s, 16, amber,
                  canContinue  ? "C   /   Continue       R   /   Full retry"
                  : run.over() ? "R   /   Retry"
                  : paused     ? ""
                               : "WASD or arrow keys   /   Move to start",
                  true);
        } else if (run.atFinish || run.flash > 0) {
            panel(w * .5f - 150 * s, 32 * s, 300, 38);
            label(w * .5f, 39 * s, 20, amber, run.atFinish ? "Collect the remaining cores" : "+1  CORE", true);
        }
        if (!ready && !run.over() && !paused) {
            auto v = sim->velocity(run.player);
            float speed = std::hypot(v.x, v.z);
            panel(22 * s, h - 76 * s, 176, 54);
            label(37 * s, h - 68 * s, 19, white, std::format("{:.1f} m/s", speed));
            float fraction = std::min(1.f, speed / run.display.objects[run.player].driveSpeed);
            draw->AddRectFilled({37 * s, h - 39 * s}, {183 * s, h - 34 * s}, IM_COL32(57, 62, 93, 255), 2);
            draw->AddRectFilled({37 * s, h - 39 * s}, {(37 + 146 * fraction) * s, h - 34 * s}, mint, 2);
        }
        ui::SetNextWindowPos({w * .5f, h - 14 * s}, ImGuiCond_Always, {.5f, 1});
        ui::PushStyleColor(ImGuiCol_WindowBg, ink);
        ui::Begin("##gameControls", nullptr,
                  ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoDocking |
                      ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoMove);
        if (!menuError.empty())
            label(w * .5f, h - 86 * s, 17, red, menuError, true);
        if (canContinue) {
            if (primary(
                    std::format("Continue  C   +{:.1f}s", run.display.objects[run.checkpoint.index].penalty).c_str()))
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
