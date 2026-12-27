    arcade::Campaign campaign, savedCampaign; // savedCampaign: as in the file, to find unsaved edits.
    std::array<arcade::Voice, 3> voices;
    unsigned voiceIndex = 0;
    bool campaignOpen = false, menuOpen = false, muted = false, soundError = false;
    int stageIndex = -1, pendingStage = -1, menuChoice = 0;
    std::map<std::string, float> records;
    std::string campaignStatus, menuError;
    Level playSource;
    void cue(arcade::Event event) {
        if (muted && course)
            return;
        auto samples = arcade::synth(campaign.cues[event], campaign.volume);
        auto count = samples.size();
        bool played = voices[voiceIndex++ % voices.size()].play(std::move(samples));
        if (!played && !soundError)
            warn("studio", "Sound device unavailable");
        soundError = !played;
        if (check.campaign)
            std::ofstream(engineRoot / "effects.log", std::ios::app)
                << arcade::names[event] << " " << count << " " << played << "\n";
    }
    void readCampaign() {
        silence();
        campaign = {};
        campaignOpen = menuOpen = false;
        pendingStage = stageIndex = -1;
        menuChoice = 0;
        records.clear();
        campaignStatus.clear();
        menuError.clear();
        if (!project)
            return;
        campaign.title = project->name;
        campaign.stages.push_back(
            {project->name == "Flux Run" ? "Neon Rise" : fs::path(project->level).stem().string(), project->level});
        try {
            auto next = campaign;
            next.read();
            campaign = std::move(next);
        } catch (const std::exception& e) {
            campaignStatus = e.what();
            error("studio", "{}", campaignStatus);
        }
        savedCampaign = campaign;
    }
    void saveCampaign() {
        campaign.save();
        savedCampaign = campaign;
        campaignStatus = "Saved game.campaign";
    }
    void appendStage(const std::string& path) {
        if (campaign.stages.size() >= 32)
            throw std::runtime_error("The campaign already has 32 stages.");
        auto relative = fs::relative(path, project->folder).generic_string();
        arcade::Campaign::validatePath(relative);
        for (auto& stage : campaign.stages)
            if (stage.path == relative)
                throw std::runtime_error("Stage already listed");
        Course test(Level::load(path));
        campaign.stages.push_back({fs::path(path).stem().string(), relative, int(campaign.stages.size() % 4)});
        campaignStatus = "Stage added. Save the campaign to keep its place.";
    }
    void generateStage(int theme) {
        if (campaign.stages.size() >= 32)
            throw std::runtime_error("Maximum 32 stages");
        std::string name = theme == 1 ? "Solar Rift" : theme == 2 ? "Glacial Drift" : "Violet Orbit";
        fs::path path = fs::path("Levels") / (name + ".level");
        for (int n = 2; fs::exists(path); ++n)
            path = fs::path("Levels") / (name + " " + std::to_string(n) + ".level");
        fluxRun(theme).save(path);
        appendStage(path.string());
    }
    static void editLabel(const char* label, std::string& value) {
        char text[192]{};
        std::snprintf(text, sizeof(text), "%s", value.c_str());
        if (ui::InputText(label, text, sizeof(text)))
            value = text;
    }
    void stagePicture(const std::string& path, ImVec2 a, ImVec2 b) { // A new picture after each save.
        std::error_code none;
        const auto saved = fs::last_write_time(path, none).time_since_epoch().count();
        const auto key = std::format("stage:{}:{}", saved, path);
        if (!previews.contains(key))
            std::erase_if(previews, [&](auto& old) { // Pictures of earlier saves. One that is still loading stays until the next save.
                if (!old.first.starts_with("stage:") || !old.first.ends_with(":" + path) || old.second.job.valid() || old.first == previewing)
                    return false;
                if (bgfx::isValid(old.second.target))
                    bgfx::destroy(old.second.target);
                return true;
            });
        levelPicture(key, [path = fs::absolute(path).string()] { return Level::load(path); }, a, b);
    }
    void campaignEditor() {
        if (!campaignOpen || !project || sim)
            return;
        ui::SetNextWindowSize(
            {std::min(width - 18.f, 640 * scaleFactor()), std::min(height - 24.f, 590 * scaleFactor())},
            ImGuiCond_FirstUseEver);
        if (ui::Begin("Campaign and sound###Campaign", &campaignOpen)) {
            std::function<void()> action;
            if (primary("Save campaign"))
                action = [this] { saveCampaign(); };
            check.mark("campaign save");
            ui::SameLine();
            if (ui::Button("Preview menu"))
                action = [this] { beginCampaign(true); };
            check.mark("preview menu");
            atRight(tickWide("Start with menu"));
            tick("Start with menu", &campaign.menu);
            check.mark("enable menu");
            if (!campaignStatus.empty())
                ui::TextWrapped("%s", campaignStatus.c_str());
            if (ui::BeginTabBar("Campaign pages", ImGuiTabBarFlags_DrawSelectedOverline)) {
                if (ui::BeginTabItem("Levels")) {
                    const float s = scaleFactor(), row = std::floor(52 * s);
                    ui::AlignTextToFramePadding();
                    title("Play order");
                    atRight(wideOf("Add saved level...") + ui::GetStyle().ItemSpacing.x + wideOf("Add this scene"));
                    if (ui::Button("Add saved level..."))
                        action = [this] {
                            auto path = pickFile(levels);
                            if (!path.empty())
                                appendStage(path);
                        };
                    ui::SameLine();
                    if (ui::Button("Add this scene"))
                        action = [this] {
                            if (dirty())
                                throw std::runtime_error("Save the scene first");
                            appendStage(file);
                        };
                    int n = int(campaign.stages.size());
                    for (int i = 0; i < n; ++i) {
                        auto& stage = campaign.stages[i];
                        ui::PushID(i);
                        const auto a = ui::GetCursorScreenPos();
                        const auto at = ui::GetCursorPos();
                        const float wide = ui::GetContentRegionAvail().x, high = ui::GetFrameHeight(), y = at.y + (row - high) / 2, gap = ui::GetStyle().ItemSpacing.x;
                        ui::GetWindowDrawList()->AddRectFilled(a, {a.x + wide, a.y + row}, ui::GetColorU32(rgb(0x10151c)), 3 * s);
                        ui::SetCursorPos({at.x + 8 * s, y});
                        ui::AlignTextToFramePadding();
                        ui::TextDisabled("%02d", i + 1);
                        if (const ImVec2 from{a.x + 38 * s, a.y + 8 * s}, to{from.x + 64 * s, from.y + 36 * s}; ui::IsRectVisible(from, to))
                            stagePicture(stage.path, from, to);
                        ui::SetCursorPos({at.x + 112 * s, y});
                        ui::SetNextItemWidth(std::max(60 * s, wide - 126 * s - 3 * (high + gap)));
                        editLabel("##name", stage.name);
                        ui::SetItemTooltip("%s", stage.path.c_str());
                        ui::SetCursorPos({at.x + wide - 6 * s - 3 * high - 2 * gap, y});
                        if (button("##open", "file"))
                            action = [this, i] {
                                openScene(campaign.stages[i].path);
                                campaignOpen = false;
                            };
                        ui::SetItemTooltip("Open this level in a scene tab");
                        ui::SetCursorPos({at.x + wide - 6 * s - 2 * high - gap, y});
                        if (button("##order", "down"))
                            ui::OpenPopup("order");
                        ui::SetItemTooltip("Change the order");
                        if (Menu menu("order", Menu::Below, 120); menu) {
                            if (ui::MenuItem("Move up", nullptr, false, i > 0))
                                action = [this, i] { std::swap(campaign.stages[i], campaign.stages[i - 1]); };
                            if (ui::MenuItem("Move down", nullptr, false, i + 1 < n))
                                action = [this, i] { std::swap(campaign.stages[i], campaign.stages[i + 1]); };
                        }
                        ui::SetCursorPos({at.x + wide - 6 * s - high, y});
                        if (button("##remove", "trash"))
                            action = [this, i] { campaign.stages.erase(campaign.stages.begin() + i); };
                        ui::SetItemTooltip("Remove from the campaign. The file stays.");
                        ui::SetCursorPos(at);
                        ui::Dummy({wide, row});
                        ui::PopID();
                    }
                    hint("Remove keeps the file.");
                    ui::Spacing();
                    title("Make a new course");
                    for (int i = 1; i <= 3; i++) {
                        const char* name = i == 1 ? "Solar Rift" : i == 2 ? "Glacial Drift" : "Violet Orbit";
                        if (i > 1)
                            flow(wideOf(name, true));
                        if (button(name, "plus", Look::Filled))
                            action = [this, i] { generateStage(i); };
                        check.mark("generate" + std::to_string(i));
                    }
                    ui::EndTabItem();
                }
                const bool menuPage = ui::BeginTabItem("Menu");
                check.mark("menu page");
                if (menuPage) {
                    field("Title", .24f);
                    editLabel("##Title", campaign.title);
                    field("Tagline", .24f);
                    editLabel("##Tagline", campaign.subtitle);
                    field("Accent", .24f);
                    ui::ColorEdit3("##Accent", campaign.accent);
                    hint("The selected level supplies the 3D backdrop. Use Levels to edit the stage names.");
                    if (!campaign.stages.empty()) {
                        const float s = scaleFactor(), wide = std::min(ui::GetContentRegionAvail().x, 460 * s);
                        const auto a = ui::GetCursorScreenPos();
                        const ImVec2 b{a.x + wide, a.y + wide * 150 / 264};
                        stagePicture(campaign.stages[0].path, a, b);
                        auto* d = ui::GetWindowDrawList();
                        d->PushClipRect(a, b, true);
                        d->AddText(strong, ui::GetFontSize() * 2, {a.x + 20 * s, b.y - 74 * s}, ui::GetColorU32(ImVec4{campaign.accent[0], campaign.accent[1], campaign.accent[2], 1}), campaign.title.c_str());
                        d->AddText({a.x + 20 * s, b.y - 38 * s}, ui::GetColorU32(ImGuiCol_Text), campaign.subtitle.c_str());
                        d->PopClipRect();
                        ui::Dummy({b.x - a.x, b.y - a.y});
                    }
                    ui::EndTabItem();
                }
                bool audioPage = ui::BeginTabItem("Sound");
                check.mark("sound page");
                if (audioPage) {
                    slider("##Master", &campaign.volume, 0, 1, "Master  %.2f", ImGuiSliderFlags_AlwaysClamp);
                    if (ui::Button("Export WAVs"))
                        action = [this] {
                            campaignStatus =
                                "Exported active cues to " + arcade::exportAudio(campaign).generic_string();
                        };
                    check.mark("export wav");
                    atRight(ui::CalcTextSize("44.1 kHz, mono, 16 bit").x);
                    ui::AlignTextToFramePadding();
                    ui::TextDisabled("44.1 kHz, mono, 16 bit");
                    if (soundError)
                        ui::TextWrapped("No audio device available.");
                    if (ui::BeginTable("Sound settings", 5, ImGuiTableFlags_RowBg)) {
                        for (auto name : {"Event", "Sound", "Pitch", "Gain"})
                            ui::TableSetupColumn(name);
                        ui::TableSetupColumn("##listen", ImGuiTableColumnFlags_WidthFixed, ui::GetFrameHeight());
                        tableHead();
                        for (int i = 0; i < arcade::Count; i++) {
                            auto& c = campaign.cues[i];
                            ui::PushID(i);
                            ui::TableNextRow();
                            ui::TableNextColumn();
                            ui::AlignTextToFramePadding();
                            ui::TextUnformatted(arcade::names[i]);
                            ui::TableNextColumn();
                            ui::SetNextItemWidth(-1);
                            ui::Combo("##tone", &c.tone, arcade::tones, 9);
                            ui::TableNextColumn();
                            ui::SetNextItemWidth(-1);
                            slider("##pitch", &c.pitch, .5f, 2, "%.2f", ImGuiSliderFlags_AlwaysClamp);
                            ui::TableNextColumn();
                            ui::SetNextItemWidth(-1);
                            slider("##gain", &c.gain, 0, 1, "%.2f", ImGuiSliderFlags_AlwaysClamp);
                            ui::TableNextColumn();
                            if (button("##Listen", "sound"))
                                cue(arcade::Event(i));
                            ui::SetItemTooltip("Listen");
                            if (i == 2)
                                check.mark("hear pickup");
                            ui::PopID();
                        }
                        ui::EndTable();
                    }
                    ui::EndTabItem();
                }
                bool motionTab = ui::BeginTabItem("Course");
                check.mark("course page");
                if (motionTab) {
                    coursePage(action);
                    ui::EndTabItem();
                } else
                    motionPreview = motionPlaying = false;
                bool musicTab = ui::BeginTabItem("Music");
                check.mark("music page");
                if (musicTab) {
                    musicPage();
                    ui::EndTabItem();
                } else if (audition)
                    silence();
                ui::EndTabBar();
            }
            if (action)
                try {
                    action();
                } catch (const std::exception& e) {
                    campaignStatus = e.what();
                }
        }
        ui::End();
    }
    void loadStage(int index, bool menu) {
        if (index < 0 || index >= int(campaign.stages.size()))
            throw std::runtime_error("Add a course first.");
        auto& path = campaign.stages[index].path;
        Level source;
        bool found = false;
        for (int i = 0; i < int(scenes.size()); ++i) {
            auto& current = i == active ? file : scenes[i].file;
            if (fs::absolute(current).lexically_normal() == fs::absolute(path).lexically_normal()) {
                source = i == active ? playHome ? playHome->level : level : scenes[i].level;
                found = true;
                break;
            }
        }
        if (!found)
            source = Level::load(path);
        playFile = fs::weakly_canonical(fs::absolute(path)).string();
        playSource = std::move(source);
        stageIndex = menuChoice = index;
        menuOpen = menu;
        menuError.clear();
        restartCourse();
        if (!menu)
            cue(arcade::Start);
    }
    void beginCampaign(bool preview = false) {
        silence();
        playFile.clear();
        stageIndex = -1;
        menuOpen = false;
        pendingStage = -1;
        if (preview || (campaign.menu && !campaign.stages.empty())) {
            int index = preview ? 0 : -1;
            if (!preview)
                for (int i = 0; i < int(campaign.stages.size()); ++i)
                    if (fs::absolute(file).lexically_normal() ==
                        fs::absolute(campaign.stages[i].path).lexically_normal())
                        index = i;
            if (index >= 0 || !playable())
                loadStage(std::max(0, index), true);
            else {
                playSource = level;
                restartCourse();
            }
        } else {
            playSource = level;
            restartCourse();
        }
    }

    void mainMenu() {
        auto* draw = ui::GetBackgroundDrawList();
        const float w = float(width), h = float(height);
        float s = std::min(w / 1120.f, h / 640.f), x = 64 * s, y = h * .5f - 246 * s;
        auto& a = campaign.accent;
        auto accent = ui::GetColorU32(ImVec4{a[0], a[1], a[2], 1});
        auto white = IM_COL32(247, 248, 255, 255), dim = IM_COL32(186, 187, 220, 255), dark = IM_COL32(7, 8, 26, 249);
        draw->AddRectFilledMultiColor({0, 0}, {w * .74f, h}, dark, 0, 0, dark);
        draw->AddRectFilledMultiColor({0, 0}, {w * .50f, h}, dark, 0, 0, dark);
        auto label = [&](float dx, float dy, float size, ImU32 color, const std::string& str,
                         float maxWidth = 460.f) {
            auto* font = ui::GetFont();
            auto fit = maxWidth / std::max(.01f, font->CalcTextSizeA(1, FLT_MAX, 0, str.c_str()).x);
            draw->AddText(font, s * std::min(size, fit), {x + dx * s, y + dy * s}, color, str.c_str());
        };
        for (int i = 0; i < 3; i++) {
            float l = x + i * 13 * s;
            draw->AddQuadFilled({l, y + 21 * s}, {l + 10 * s, y}, {l + 18 * s, y}, {l + 8 * s, y + 21 * s}, accent);
        }
        label(58, 1, 16, accent, "T I M E   T R I A L");
        label(-4, 30, 89, white, campaign.title);
        label(1, 136, 20, dim, campaign.subtitle);
        label(1, 210, 15, accent, std::format("COURSE   {:02}   /   {:02}", menuChoice + 1, campaign.stages.size()));
        auto& stage = campaign.stages[menuChoice];
        label(1, 242, 35, white, stage.name, 274);
        float best = records[stage.path];
        label(1, 292, 17, dim,
              best ? std::format("Best   {:.2f} s", best)
                   : std::format("{} cores    /    No time yet", course->total));
        if (!menuError.empty())
            label(0, 320, 16, IM_COL32(255, 131, 140, 255), menuError);
        else if (soundError)
            label(0, 320, 16, dim, "Audio device unavailable");
        bool prev = ui::IsKeyPressed(ImGuiKey_LeftArrow), next = ui::IsKeyPressed(ImGuiKey_RightArrow);
        bool start = ui::IsKeyPressed(ImGuiKey_Enter, false);
        ui::SetNextWindowPos({0, 0});
        ui::SetNextWindowSize({w, h});
        ui::Begin("##start", nullptr,
                  ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoMove |
                      ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoDocking);
        auto button = [&](const char* id, float dx, float dy, float bw, float bh, bool highlight = false) {
            ImVec2 p{x + dx * s, y + dy * s};
            ui::SetCursorScreenPos(p);
            bool pressed = ui::InvisibleButton(id, {bw * s, bh * s});
            bool hover = ui::IsItemHovered();
            draw->AddRectFilled(p, {p.x + bw * s, p.y + bh * s},
                                highlight ? (hover ? white : accent)
                                          : (hover ? IM_COL32(71, 73, 114, 252) : IM_COL32(36, 37, 67, 238)),
                                7 * s);
            label(dx + (bw - ui::GetFont()->CalcTextSizeA(18, FLT_MAX, 0, id).x) * .5f, dy + (bh - 18) * .5f, 18,
                  highlight ? IM_COL32(6, 14, 30, 255) : white, id);
            return pressed;
        };
        prev |= button("<", 288, 238, 44, 46);
        check.mark("previous choice");
        next |= button(">", 342, 238, 44, 46);
        check.mark("next choice");
        start |= button("START RUN     /     ENTER", 0, 351, 386, 59, true);
        check.mark("launch run");
        if (button(muted ? "Sound off" : "Sound on", 0, 422, 146, 46)) {
            muted = !muted;
            cue(arcade::Select);
        }
        if (button("Back to editor    F1", 157, 422, 229, 46))
            stopCourse = true;
        label(0, 494, 15, dim, "Left / Right    Select course       WASD    Move");
        ui::End();
        if (prev || next) {
            int n = int(campaign.stages.size());
            pendingStage = (menuChoice + (next ? 1 : n - 1)) % n;
            cue(arcade::Select);
        } else if (start) {
            menuOpen = false;
            cue(arcade::Start);
        }
    }
