    bool motionPreview = false, motionPlaying = false;
    float previewTime = 0;
    int scoreIndex = 0, liveTrack = -1;
    arcade::Score lastScore;
    float lastGain = -1;
    int failedTrack = -1;
    arcade::Voice music;
    bool audition = false, musicPaused = false;
    std::string musicStatus;
    void silence() {
        if (liveTrack >= 0)
            music.release();
        liveTrack = -1;
        musicPaused = false;
        audition = false;
        failedTrack = -1;
        musicStatus.clear();
    }
    void playMusic(int index, bool preview = false) {
        silence();
        if (index < 0 || index >= 4 || !campaign.musicEnabled || campaign.musicVolume <= 0)
            return;
        auto pcm = arcade::compose(campaign.scores[index], campaign.musicVolume);
        if (music.play(std::move(pcm), true)) {
            lastScore = campaign.scores[index];
            lastGain = campaign.musicVolume;
            liveTrack = index;
            audition = preview;
            musicStatus = std::string("Playing ") + arcade::tracks[index];
        } else {
            failedTrack = index;
            musicStatus = "Audio device unavailable";
        }
        if (check.campaign || check.director)
            std::ofstream(engineRoot / "music.log", std::ios::app)
                << index << " " << liveTrack << " " << music.samples.size() << "\n";
    }
    void syncMusic() {
        int track = stageIndex >= 0 ? campaign.stages[stageIndex].track : 0;
        if (muted || !campaign.musicEnabled || campaign.musicVolume <= 0)
            track = -1;
        if (track < 0)
            failedTrack = -1;
        if (audition || (track != liveTrack && (track < 0 || track != failedTrack)))
            playMusic(track);
        bool hold = !menuOpen && paused;
        if (liveTrack >= 0 && hold != musicPaused) {
            if (hold)
                waveOutPause(music.device);
            else
                waveOutRestart(music.device);
            musicPaused = hold;
        }
    }
    void musicPage() {
        ui::Checkbox("Background music", &campaign.musicEnabled);
        check.mark("enable music");
        ui::SameLine();
        ui::SetNextItemWidth(-1);
        ui::SliderFloat("##level", &campaign.musicVolume, 0, 1, "Volume  %.2f", ImGuiSliderFlags_AlwaysClamp);
        if (!campaign.musicEnabled && audition)
            silence();
        ui::SetNextItemWidth(154 * scaleFactor());
        if (ui::Combo("##score", &scoreIndex, arcade::tracks, 4))
            silence();
        ui::SameLine();
        if (primary(audition ? "Stop" : "Listen")) {
            if (audition)
                silence();
            else
                playMusic(scoreIndex, true);
        }
        check.mark("audition");
        ui::SameLine();
        if (ui::Button("Export loop")) {
            try {
                fs::create_directories("Assets/Audio");
                auto name = std::string("Assets/Audio/") + arcade::tracks[scoreIndex];
                std::string path = name + ".wav";
                for (int n = 2; fs::exists(path); n++)
                    path = name + " " + std::to_string(n) + ".wav";
                arcade::writeWave(path, arcade::compose(campaign.scores[scoreIndex], campaign.musicVolume));
                musicStatus = "Saved " + path;
            } catch (const std::exception& e) {
                musicStatus = e.what();
            }
        }
        check.mark("export loop");
        ui::SameLine();
        if (ui::Button("Reset track"))
            campaign.scores[scoreIndex] = arcade::preset(scoreIndex);
        if (ui::Button("Export soundtrack")) {
            try {
                fs::path folder = "Assets/Audio/Soundtrack";
                for (int n = 2; fs::exists(folder); ++n)
                    folder = fs::path("Assets/Audio") / ("Soundtrack " + std::to_string(n));
                fs::create_directories(folder);
                for (int i = 0; i < 4; i++)
                    arcade::writeWave(folder / (std::string(arcade::tracks[i]) + ".wav"),
                                      arcade::compose(campaign.scores[i], campaign.musicVolume));
                musicStatus = "Saved " + folder.generic_string();
            } catch (const std::exception& e) {
                musicStatus = e.what();
            }
        }
        check.mark("export soundtrack");
        ui::SameLine();
        ui::TextDisabled("%.1f s   /   4 bars", 960.f / campaign.scores[scoreIndex].bpm);
        auto& score = campaign.scores[scoreIndex];

        ui::SetNextItemWidth(ui::GetContentRegionAvail().x * .47f);
        ui::SliderInt("##tempo", &score.bpm, 80, 180, "%d BPM", ImGuiSliderFlags_AlwaysClamp);
        ui::SameLine();
        ui::SetNextItemWidth(-1);
        ui::SliderInt("##key", &score.key, -12, 12, "Key  %+d st", ImGuiSliderFlags_AlwaysClamp);
        title("MELODY    /    16 STEPS");
        auto origin = ui::GetCursorScreenPos();
        auto* draw = ui::GetWindowDrawList();
        float dx = std::max(5.f, (ui::GetContentRegionAvail().x - 32) / 16), dy = 20 * scaleFactor();
        MMTIME time{};
        time.wType = TIME_SAMPLES;
        int cursor = -1;
        if (audition && waveOutGetPosition(music.device, &time, sizeof(time)) == 0 && time.wType == TIME_SAMPLES)
            cursor = int(time.u.sample / (music.samples.size() / 64) % 16);
        const char* labels[] = {"", "1", "b3", "4", "5", "b7", "8"};
        for (int row = 0; row < 6; row++) {
            draw->AddText({origin.x, origin.y + dy * row}, ui::GetColorU32(ImGuiCol_TextDisabled), labels[6 - row]);
            for (int col = 0; col < 16; col++) {
                ImVec2 a{origin.x + 32 + dx * col, origin.y + dy * row}, b{a.x + dx - 3, a.y + dy - 3};
                ui::SetCursorScreenPos(a);
                ui::PushID(row * 16 + col);
                bool on = score.pattern[col] == 6 - row;
                if (ui::InvisibleButton("note", {dx - 3, dy - 3}))
                    score.pattern[col] = on ? 0 : 6 - row;
                draw->AddRectFilled(a, b,
                                    ui::GetColorU32(rgb(on              ? 0x5de4cb
                                                        : col == cursor ? 0x427882
                                                        : col % 4 == 0  ? 0x374554
                                                                        : 0x273342)),
                                    3);
                if (ui::IsItemHovered())
                    draw->AddRect(a, b, IM_COL32_WHITE, 3);
                ui::PopID();
            }
        }
        ui::SetCursorScreenPos({origin.x, origin.y + 6 * dy});
        float w = ui::GetContentRegionAvail().x / 3 - 6;
        ui::SetNextItemWidth(w);
        ui::SliderFloat("##lead", &score.lead, 0, 1, "Lead %.2f", ImGuiSliderFlags_AlwaysClamp);
        ui::SameLine();
        ui::SetNextItemWidth(w);
        ui::SliderFloat("##bass", &score.bass, 0, 1, "Bass %.2f", ImGuiSliderFlags_AlwaysClamp);
        ui::SameLine();
        ui::SetNextItemWidth(w);
        ui::SliderFloat("##drums", &score.drums, 0, 1, "Drums %.2f", ImGuiSliderFlags_AlwaysClamp);
        if (audition && (lastScore != score || lastGain != campaign.musicVolume) && !ui::IsMouseDown(0))
            playMusic(scoreIndex, true);
        title("COURSE SOUNDTRACK");
        for (int i = 0; i < int(campaign.stages.size()); i++) {
            auto& stage = campaign.stages[i];
            ui::PushID(i);
            ui::SetNextItemWidth(185 * scaleFactor());
            if (ui::BeginCombo("##assignment", stage.track < 0 ? "Off" : arcade::tracks[stage.track])) {
                for (int j = -1; j < 4; j++)
                    if (ui::Selectable(j < 0 ? "Off" : arcade::tracks[j], j == stage.track))
                        stage.track = j;
                ui::EndCombo();
            }
            ui::SameLine();
            ui::TextUnformatted(stage.name.c_str());
            ui::PopID();
        }
        ui::TextDisabled("%s", musicStatus.c_str());
    }
    static Object courseObject(GameRole role, Vec3 p) {
        Object o;
        o.body = Body::Fixed;
        o.trigger = true;
        o.cast = false;
        o.role = role;
        o.transform.position = p;
        o.material.color = 0xffffff;
        if (role == GameRole::Sweeper) {
            o.name = "Sweeper";
            o.transform.scale = {2.25f, 1.24f, .62f};
            o.material.color = 0xff0030;
            o.material.emissive = {3.3f, .005f, .06f};
        } else if (role == GameRole::Shield) {
            o.name = "Shield";
            o.model = "@sphere";
            o.transform.scale = {1.18f, 1.18f, 1.18f};
            o.material.color = 0x218eff;
            o.material.emissive = {0, .75f, 4};
            o.duration = 3;
        } else if (role == GameRole::Boost) {
            o.name = "Boost";
            o.transform.scale = {2.6f, .14f, 1.3f};
            o.duration = 1.65f;
            o.material.emissive = {.04f, 3.8f, .14f};
        } else {
            o.name = "Checkpoint";
            o.transform.scale = {12.5f, .14f, .45f};
            o.material.emissive = {.12f, 2.4f, 3.1f};
        }
        return o;
    }
    void courseFields(Object& o) {
        if (o.role == GameRole::Sweeper) {
            ui::SliderFloat("##travel", &o.travel, 0, 12, "Travel +/- %.1f m", ImGuiSliderFlags_AlwaysClamp);
            changed();
            ui::SliderFloat("##period", &o.period, .5f, 15, "Period %.2f s", ImGuiSliderFlags_AlwaysClamp);
            changed();
            ui::SliderFloat("##phase", &o.phase, 0, 1, "Phase %.2f", ImGuiSliderFlags_AlwaysClamp);
            changed();
        } else if (o.role == GameRole::Boost || o.role == GameRole::Shield) {
            ui::SliderFloat("##duration", &o.duration, .25f, 20, "Duration %.2f s", ImGuiSliderFlags_AlwaysClamp);
            changed();
            if (o.role == GameRole::Boost) {
                ui::SliderFloat("##boost", &o.boost, 1, 3, "Speed %.2fx", ImGuiSliderFlags_AlwaysClamp);
                changed();
            }
        } else if (o.role == GameRole::Checkpoint) {
            ui::SliderFloat("##penalty", &o.penalty, 0, 30, "Penalty %.1f s", ImGuiSliderFlags_AlwaysClamp);
            changed();
        }
    }
    void coursePage(std::function<void()>& action) {
        ui::TextDisabled("Active scene    %s%s", fs::path(file).filename().string().c_str(), dirty() ? "   *" : "");
        for (int i = 0; i < int(campaign.stages.size()); i++) {
            if (i % 4)
                ui::SameLine();
            auto& stage = campaign.stages[i];
            ui::PushID(i);
            bool current = fs::absolute(file).lexically_normal() == fs::absolute(stage.path).lexically_normal();
            if (current ? primary(stage.name.c_str()) : ui::Button(stage.name.c_str()))
                action = [this, i] {
                    openScene(campaign.stages[i].path);
                    motionPreview = motionPlaying = false;
                    previewTime = 0;
                };
            check.mark("edit" + std::to_string(i));
            ui::PopID();
        }
        title("PLACE AT CAMERA TARGET");
        for (auto role : {GameRole::Sweeper, GameRole::Shield, GameRole::Boost, GameRole::Checkpoint}) {
            if (role != GameRole::Sweeper)
                ui::SameLine();
            auto obj = courseObject(role, camera.target);
            if (ui::Button(("+ " + obj.name).c_str()))
                action = [this, obj] {
                    Level next = level;
                    next.objects.push_back(obj);
                    replace(std::move(next), int(level.objects.size()));
                };
        }
        std::vector<Vec3> cores;
        std::vector<int> special;
        for (int i = 0; i < int(level.objects.size()); i++) {
            auto& o = level.objects[i];
            if (o.role == GameRole::Pickup)
                cores.push_back(o.transform.position);
            if (o.role >= GameRole::Sweeper)
                special.push_back(i);
        }
        ui::BeginDisabled(!special.empty() || cores.size() < 6);
        if (ui::Button("Populate from gates"))
            action = [this, cores] {
                Level next = level;
                addCourseKit(next, cores);
                replace(std::move(next), int(level.objects.size()));
            };
        check.mark("populate");
        ui::SetItemTooltip("Add a starter layout to an unmodified six-gate or longer Flux Run course");
        ui::EndDisabled();
        ui::SameLine();
        if (primary("Save level"))
            action = [this] {
                save(file);
                campaignStatus = "Saved " + fs::path(file).filename().string();
            };
        check.mark("save active");
        title("MOTION PREVIEW");
        if (ui::Button(motionPlaying ? "Pause" : "Animate")) {
            motionPreview = true;
            motionPlaying = !motionPlaying;
        }
        ui::SameLine();
        check.mark("animate");
        if (ui::Button("Reset")) {
            motionPreview = motionPlaying = false;
            previewTime = 0;
        }
        ui::SameLine();
        ui::SetNextItemWidth(-1);
        if (ui::SliderFloat("##time", &previewTime, 0, 12, "%.2f seconds", ImGuiSliderFlags_AlwaysClamp)) {
            motionPreview = true;
            motionPlaying = false;
        }
        if (motionPlaying)
            previewTime = std::fmod(previewTime + ui::GetIO().DeltaTime, 12.f);
        ui::TextDisabled("Select a component to tune it in the Inspector.");
        ui::BeginChild("components");
        for (int i : special) {
            auto& o = level.objects[i];
            ui::PushID(i);
            float position = o.role == GameRole::Sweeper ? sweepPosition(o, previewTime).x : o.transform.position.x;
            if (ui::Selectable(std::format("{}    /    Z {:.1f}", o.name, o.transform.position.z).c_str(),
                               i == selected, {}, {0, 23})) {
                select(i);
                focus();
                angle = 0;
                elevation = .45f;
                distance = 13;
            }
            if (o.role == GameRole::Sweeper)
                check.mark("inspect sweep");
            auto a = ui::GetItemRectMin(), b = ui::GetItemRectMax();
            float left = a.x + (b.x - a.x) * .46f, mid = (b.y + a.y) / 2;
            auto px = [&](float x) { return left + (b.x - left - 10) * std::clamp(.5f + x / 14, 0.f, 1.f); };
            auto* d = ui::GetWindowDrawList();
            d->AddLine({left, mid}, {b.x - 10, mid}, IM_COL32(84, 98, 120, 255), 2);
            if (o.role == GameRole::Sweeper)
                d->AddLine({px(o.transform.position.x - o.travel), mid}, {px(o.transform.position.x + o.travel), mid},
                           IM_COL32(255, 60, 106, 210), 4);
            d->AddCircleFilled({px(position), mid}, 6,
                               ui::GetColorU32(rgb(o.role == GameRole::Boost     ? 0x48ff8a
                                                   : o.role == GameRole::Sweeper ? 0xff5476
                                                   : o.role == GameRole::Shield  ? 0x638dff
                                                                                 : 0x55efff)));
            ui::PopID();
        }
        ui::EndChild();
    }

    static void addCourseKit(Level& scene, std::vector<Vec3> gates) {
        std::sort(gates.begin(), gates.end(), [](auto a, auto b) { return a.z < b.z; });
        float difficulty = std::min(3.f, float(gates.size() - 6));
        for (int i : {0, 3}) {
            auto p = gates[i];
            auto shield = courseObject(GameRole::Shield, {p.x, .74f, p.z - 2.65f});
            shield.duration = 2.2f;
            scene.objects.push_back(shield);
            auto sweep = courseObject(GameRole::Sweeper, {0, .7f, p.z + 4.25f});
            sweep.travel = 4.85f;
            sweep.period = 3.45f - difficulty * .35f;
            sweep.phase = i == 0 ? .23f : .71f;
            int parent = int(scene.objects.size());
            scene.objects.push_back(sweep);
            Object rail;
            rail.name = "Sweeper track";
            rail.transform.position = {0, .028f, sweep.transform.position.z};
            rail.transform.scale = {11.9f, .024f, .12f};
            rail.cast = false;
            rail.material.emissive = {1.4f, .02f, .06f};
            scene.objects.push_back(rail);
            for (int j = -2; j <= 2; j++) {
                Object stripe;
                stripe.name = "Sweep stripe";
                stripe.parent = parent;
                stripe.material.color = 0x290a24;
                stripe.transform.position = {j * .18f, 0, -.52f};
                stripe.transform.rotation.z = -.42f;
                stripe.transform.scale = {.064f, .78f, .04f};
                scene.objects.push_back(stripe);
            }
            auto pad = gates[i + 1];
            auto boost = courseObject(GameRole::Boost, {pad.x, .09f, pad.z + 1.12f});
            boost.boost = 1.3f + difficulty * .04f;
            boost.duration = 1.18f;
            int padIndex = int(scene.objects.size());
            scene.objects.push_back(boost);
            for (float sign : {-1.f, 1.f}) {
                Object arrow;
                arrow.name = "Boost chevron";
                arrow.parent = padIndex;
                arrow.cast = false;
                arrow.transform.position = {sign * .15f, .6f, 0};
                arrow.transform.rotation.y = sign * .83f;
                arrow.transform.scale = {.43f, .12f, .1f};
                arrow.material.color = 0x043332;
                scene.objects.push_back(arrow);
            }
            auto cp = courseObject(GameRole::Checkpoint, {0, .08f, pad.z + 3.1f});
            scene.objects.push_back(cp);
            for (float side : {-1.f, 1.f}) {
                Object pole;
                pole.name = "Checkpoint beacon";
                pole.transform.position = {side * 6.05f, 1.4f, cp.transform.position.z};
                pole.transform.scale = {.18f, 2.8f, .18f};
                pole.material.emissive = {.12f, 2.4f, 3.1f};
                scene.objects.push_back(pole);
            }
        }
    }
