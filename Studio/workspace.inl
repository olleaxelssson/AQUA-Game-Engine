    // Global controls live outside the dock tree so panel arrangements survive focus mode.
    bool immersive = false, requestCommands = false;
    char sceneFilter[128]{}, projectFilter[128]{}, query[128]{};
    int commandIndex = 0;
    void workspaceStyle() {
        auto& s = ui::GetStyle();
        s.WindowPadding = {10, 9};
        s.FramePadding = {8, 5.4f};
        s.ItemSpacing = {6, 5};
        s.FontSizeBase = 15.2f; // Letters of 13 pixels. The size of ImGui counts the space above and below them.
        s.WindowMenuButtonPosition = ImGuiDir_None;
        s.DockingSeparatorSize = 4;
        s.GrabMinSize = 3;
        s.FrameRounding = s.GrabRounding = s.TabRounding = 3;
        s.PopupRounding = s.WindowRounding = 6;
        s.ScrollbarSize = 10;
        auto* c = s.Colors;
        c[ImGuiCol_Text] = rgb(0xe4eaf2);
        c[ImGuiCol_ScrollbarBg] = {};
        c[ImGuiCol_ModalWindowDimBg] = {.04f, .05f, .07f, .65f};
        c[ImGuiCol_NavCursor] = rgb(0x63e1cf);
        c[ImGuiCol_ScrollbarGrab] = rgb(0x385566);
        c[ImGuiCol_ScrollbarGrabHovered] = c[ImGuiCol_ScrollbarGrabActive] = rgb(0x6b7a8c);
        c[ImGuiCol_TextDisabled] = rgb(0xa1afbf);
        c[ImGuiCol_WindowBg] = rgb(0x191f28);
        c[ImGuiCol_PopupBg] = rgb(0x222b37);
        c[ImGuiCol_Border] = c[ImGuiCol_Separator] = rgb(0x34404e);
        c[ImGuiCol_FrameBg] = rgb(0x10151c);
        c[ImGuiCol_DockingEmptyBg] = c[ImGuiCol_TitleBg] = c[ImGuiCol_TitleBgActive] = c[ImGuiCol_Tab] = c[ImGuiCol_TabDimmed] = rgb(0x0f141b);
        c[ImGuiCol_TabSelected] = c[ImGuiCol_TabDimmedSelected] = rgb(0x191f28); // As the panel below it.
        c[ImGuiCol_UnsavedMarker] = rgb(0xffcb76);
        c[ImGuiCol_Button] = c[ImGuiCol_TableHeaderBg] = rgb(0x303b4b);
        c[ImGuiCol_Header] = c[ImGuiCol_ResizeGrip] = rgb(0x215157);
        c[ImGuiCol_ResizeGripHovered] = rgb(0x385566), c[ImGuiCol_ResizeGripActive] = rgb(0x21696d);
        c[ImGuiCol_ButtonHovered] = c[ImGuiCol_HeaderHovered] = c[ImGuiCol_TabHovered] = c[ImGuiCol_FrameBgHovered] =
            rgb(0x385566);
        c[ImGuiCol_ButtonActive] = c[ImGuiCol_HeaderActive] = c[ImGuiCol_FrameBgActive] = rgb(0x21696d);
        c[ImGuiCol_TabDimmedSelectedOverline] = {}; // Only the panel in use has the line.
        c[ImGuiCol_TabSelectedOverline] = c[ImGuiCol_CheckboxSelectedBg] = c[ImGuiCol_SliderGrab] = c[ImGuiCol_CheckMark] =
            c[ImGuiCol_SeparatorHovered] = rgb(0x63e1cf);
        c[ImGuiCol_SliderGrabActive] = rgb(0xb2fff1);
    }
    static bool primary(const char* label, ImVec2 size = {}) {
        ui::PushStyleColor(ImGuiCol_Button, rgb(0x63e1cf));
        ui::PushStyleColor(ImGuiCol_ButtonHovered, rgb(0x94f4e3));
        ui::PushStyleColor(ImGuiCol_ButtonActive, rgb(0x48bfaf));
        ui::PushStyleColor(ImGuiCol_Text, rgb(0x092527));
        bool hit = ui::Button(label, size);
        ui::PopStyleColor(4);
        return hit;
    }
    static void cube(ImDrawList* d, float x, float y, float r) {
        ImVec2 l{x - r, y - r * .48f}, t{x, y - r}, h{x + r, y - r * .48f}, m{x, y}, b{x, y + r};
        d->AddQuadFilled(l, t, h, m, IM_COL32(163, 255, 235, 255));
        d->AddQuadFilled(l, m, b, {x - r, y + r * .52f}, IM_COL32(65, 201, 181, 255));
        d->AddQuadFilled(m, h, {x + r, y + r * .52f}, b, IM_COL32(26, 139, 145, 255));
    }
    void togglePlay() {
        if(tactical&&!sim){startMatch();return;}
        hit.reset();
        contacts.clear();
        if (sim) {
            attempt([&] { keepPlay(); });
            playWatch.reset();
            stopWalking();
            regions.reset();
            sounds.reset();
            parts.reset();
            sim.reset(), recorder.reset(), lookStep.reset();
            backHome();
            silence();
            if(course){
                course=nullptr;
                playSource={};
                courseKept.reset();
                pendingStage=stageIndex=-1;
                menuOpen=false;
                gpu->request(level,jobs);
            }
            stopCourse=false;
            paused = false;
        } else if(playable() || campaign.menu){
            beginCampaign();
        } else {
            startSim();
            if (level.plane == Plane::None ? needsPlayer() : std::any_of(level.objects.begin(), level.objects.end(), [](auto& o) { return findComponent(o, "Player2D"); }))
                attempt([&] { walk(); });
        }
    }
    void homeView() {
        camera.target = {0, level.plane == Plane::None ? 1.f : 0.f, 0};
        angle = .32f;
        elevation = .38f;
        distance = 10;
    }
    static bool matches(const std::string& value, const char* filter) {
        return !*filter || std::search(value.begin(), value.end(), filter, filter + std::strlen(filter),
                                       [](unsigned char a, unsigned char b) {
                                           return std::tolower(a) == std::tolower(b);
                                       }) != value.end();
    }
    std::vector<std::string> recentCommands; // The newest first.
    std::future<std::vector<std::string>> scanning;
    std::vector<std::string> projectFiles; // For the search, from the last time that it opened.
    void scanProject() {
        if (!scanning.valid())
            scanning = std::async(std::launch::async, [root = fs::current_path()] {
                std::vector<std::string> out;
                std::error_code ec;
                for (auto it = fs::recursive_directory_iterator(root, fs::directory_options::skip_permission_denied, ec); !ec && it != decltype(it)() && out.size() < 20000; it.increment(ec)) {
                    std::error_code unread;
                    if (it->path().filename().string().starts_with("."))
                        it.disable_recursion_pending();
                    else if (assetKind(extension(it->path().string())) && !it->is_directory(unread))
                        out.push_back(it->path().lexically_proximate(root).generic_string());
                }
                return out;
            });
    }
    std::string searchedFor;
    std::vector<size_t> foundObjects, foundFiles;
    template <class F> std::vector<size_t> bestOf(size_t count, F nameOf) { // The numbers of the 25 that fit the search best.
        std::vector<std::pair<int, size_t>> all;
        for (size_t i = 0; i < count; i++)
            if (const auto score = searchScore(query, nameOf(i)))
                all.push_back({-*score, i});
        const size_t most = std::min<size_t>(all.size(), 25);
        std::ranges::partial_sort(all, all.begin() + std::ptrdiff_t(most));
        std::vector<size_t> out;
        for (size_t k = 0; k < most; k++)
            out.push_back(all[k].second);
        return out;
    }
    void commands() {
        if (scanning.valid() && scanning.wait_for(std::chrono::seconds(0)) == std::future_status::ready)
            projectFiles = scanning.get();
        if (requestCommands) {
            scanProject();
            ui::OpenPopup("Commands");
            requestCommands = false;
            query[0] = 0;
            commandIndex = 0;
        }
        auto* vp = ui::GetMainViewport();
        ui::SetNextWindowPos({vp->GetCenter().x, vp->Pos.y + vp->Size.y * .14f}, ImGuiCond_Appearing, {.5f, 0});
        ui::SetNextWindowSize({std::min(480.f * scaleFactor(), vp->Size.x - 16), 0});
        if (!ui::BeginPopup("Commands", ImGuiWindowFlags_AlwaysAutoResize))
            return;
        if (ui::IsWindowAppearing())
            ui::SetKeyboardFocusHere();
        ui::SetNextItemWidth(-1);
        if (searchBox("##command", "Find a command, an object, a file or a guide", query, sizeof(query)))
            commandIndex = 0;
        struct Action {
            std::string label, key;
            const char* picture;
            std::function<void()> run;
            int score;
        };
        std::vector<Action> actions;
        auto addCommand = [&](const std::string& label, const std::string& key, const char* picture, std::function<void()> run) {
            if (const auto score = searchScore(query, label))
                actions.push_back({label, key, picture, std::move(run), *score});
        };
        addCommand(immersive ? "Restore panels" : "Maximize viewport", keyFor("maximize"), "maximize",
                   [this] { immersive = !immersive; });
        addCommand(bigView ? "Normal view" : "Big view", "", "panels", [this] { setBigView(!bigView); });
        addCommand("Smaller interface", "Ctrl -", "search", [this] { zoomUi(-1); });
        addCommand("Larger interface", "Ctrl +", "search", [this] { zoomUi(1); });
        if (!sim)
            addCommand("Build scripts", "", "play", [this] { buildScripts(); });
        addCommand("Editor settings", "", "settings", [this] { settingsOpen = true; });
        addCommand("Physics debugger", "", "magnet", [this] { physicsOpen = true; });
        if(project && !sim)addCommand("Campaign and sound", "", "sound",[this]{campaignOpen=true;});
        addCommand("Asset inspector", "", "file", [this] { assetsOpen = true; });
        addCommand("Command line", keyFor("commands"), "list", [this] { openCommands(); });
        addCommand("Performance", keyFor("performance"), "list", [this] { performanceOpen = true; });
        addCommand("Scene report", "", "list", [this] {
            inspectScene();
            reportOpen = true;
        });
        addCommand("Compare scenes", "", "list", [this] { compareOpen = true; });
        addCommand("Check the project", "", "list", [this] { checkOpen = true; });
        addCommand("Take screenshot", "", "camera", [this] { screenshot(""); });
        addCommand("Cutscene editor", "", "camera", [this] { cutOpen = true; });
        addCommand("Animator", "", "rotate", [this] { animOpen = true; });
        addCommand("Clip maker", "", "rotate", [this] { posesOpen = true; });
        addCommand("Story", "", "list", [this] { storyOpen = true; });
        addCommand("State graph", "", "rotate", [this] { statesOpen = true; });
        addCommand("Timeline", "", "chart", [this] { timelineOpen = true; });
        addCommand("Look back", "", "undo", [this] { lookOpen = true; });
        addCommand("Mixer", "", "sound", [this] { mixerOpen = true; });
        addCommand("Surface", "", "layers", [this] { surfaceOpen = true; });
        addCommand("Effect", "", "star", [this] { effectOpen = true; });
        for (auto& t : toolTypes())
            addCommand(t.name, "", "wrench", [this, name = t.name] { openTool(name); });
        addCommand("Brain", "", "rotate", [this] { brainOpen = true; });
        addCommand("Pixel art", "", "image", [this] { artOpen = true; });
        addCommand("Sound maker", "", "play", [this] { soundsOpen = true; });
        addCommand("Test players", "", "play", [this] { explorerOpen = true; });
        addCommand("Recorded play", "", "play", [this] { playtestOpen = true; });
        addCommand("Texture maker", "", "image", [this] { texturesOpen = true; });
        addCommand("Scripts", "", "file", [this] { scriptsOpen = true; });
        addCommand("Script collector", "", "file", [this] { collectorOpen = true; });
        addCommand("Packages", "", "layers", [this] { packagesOpen = true; });
        if (!course && !walker)
            addCommand("Terrain", "", "mountain", [this] { terrainOpen = true; });
        addCommand("Place objects", "", "tree", [this] { placeOpen = true; });
            addCommand("Tiles", "", "tiles", [this] { tilesOpen = true; });
        addCommand("Walk in scene", "", "person", [this] { walk(); });
        if (!sim) {
            addCommand("Highland driving", "", "mountain", [this] { enterRoad(); });
            addCommand("Create group", "", "folder", [this] { add(""); });
        }
        addCommand("Reset layout", "", "panels", [this] {
            immersive = false;
            resetLayout = true;
        });
        if (level.plane == Plane::None)
            addCommand(flatLook ? "3D view" : "2D view", "", "plane", [this] { flatLook = !flatLook; });
        addCommand("Home view", "", "home", [this] { homeView(); });
        if (!level.objects.empty())
            addCommand("Focus selection", keyFor("focus"), "focus", [this] { focus(); });
        addCommand(sim ? "Stop simulation" : "Play simulation", keyFor("play"), "play", [this] { togglePlay(); });
        if (!sim) {
            addCommand("Save scene", keyFor("save"), "save", [this] { save(file); });
            addCommand("Open scene", "", "folder", [this] { openDialog(); });
            addCommand("Import model", "", "import", [this] { importDialog(); });
            addCommand("Projects", "", "layers", [this] { showHub(); });
            addCommand("Copy objects", keyFor("copy"), "copy", [this] { copyObjects(); });
            addCommand("Paste objects", keyFor("paste"), "copy", [this] { pasteObjects(); });
            addCommand("Group selection", keyFor("group"), "folder", [this] { group(); });
            addCommand("Repeat selection", "", "tiles", [this] { arrayObjects(arrayCount, arrayStep); });
            addCommand("Drop to floor", keyFor("drop"), "import", [this] { dropToFloor(); });
            addCommand("Toggle snapping", "", "magnet", [this] { snap = !snap; });
            addCommand("Select tool", keyFor("select"), "select", [this] { tool = 0; });
            addCommand("Move tool", keyFor("move"), "move", [this] { tool = 1; });
            addCommand("Rotate tool", keyFor("rotate"), "rotate", [this] { tool = 2; });
            addCommand("Scale tool", keyFor("scale"), "scale", [this] { tool = 3; });
        }
        addCommand("Select all", keyFor("all"), "select", [this] { selectAll(); });
        addCommand(solo.empty() ? "Show only the selection" : "Show all objects again", keyFor("solo"), "eye", [this] { toggleSolo(); });
        addCommand("History", keyFor("history"), "undo", [this] { historyOpen = true; });
        addCommand("Shortcut keys", "", "settings", [this] { keysOpen = true; });
        addCommand("Help", keyFor("help"), "file", [this] { helpOpen = true; });
        addCommand("Learn", "", "play", [this] { openLearn(); });
        for (auto [name, tools] : readyWorkspaces)
            addCommand(std::string("Workspace: ") + name, "", "panels", [this, name] { useWorkspace(name); });
        if (std::strlen(query) > 1) { // Then also what is in the scene, the project and the guides.
            // There can be thousands of objects and files, so the search only runs again after a change.
            if (auto now = std::format("{}|{}|{}", query, level.objects.size(), projectFiles.size()); searchedFor != now) {
                searchedFor = std::move(now);
                foundObjects = bestOf(level.objects.size(), [&](size_t i) -> auto& { return level.objects[i].name; });
                foundFiles = bestOf(projectFiles.size(), [&](size_t i) -> auto& { return projectFiles[i]; });
            }
            for (size_t i : foundObjects)
                addCommand(level.objects[i].name, "Object", kindOf(level.objects[i]).first.data(), [this, i] { select(int(i)), focus(); });
            if (!sim)
                for (size_t i : foundFiles)
                    addCommand(projectFiles[i], "File", "file", [this, file = projectFiles[i]] { importModel(file); });
            if (!sim && !level.objects.empty())
                for (auto& t : componentTypes())
                    addCommand("Add " + std::string(t.name), "Component", "plus", [this, name = std::string(t.name)] { addComponent(name); });
            loadHelp();
            for (auto& page : helpPages)
                for (auto& b : page.blocks)
                    if (b.kind == HelpBlock::Head) {
                        const std::string words = b.plain.substr(1), file = page.file;
                        addCommand(words, "Help", "file", [this, words, file] { openHelp(words, file); });
                    }
        } else if (!*query)
            std::ranges::stable_sort(actions, {}, [&](auto& a) { return std::ranges::find(recentCommands, a.label) - recentCommands.begin(); });
        if (*query) { // The best first. At most 25 of each kind.
            std::vector<int> scores;
            for (auto& a : actions)
                scores.push_back(a.score);
            std::erase_if(actions, [cut = searchCut(scores)](auto& a) { return a.score < cut; });
            std::ranges::stable_sort(actions, {}, [](auto& a) { return std::pair(-a.score, a.label.size()); });
            std::map<std::string, int> kinds;
            std::erase_if(actions, [&](auto& a) { return (a.key == "Object" || a.key == "File" || a.key == "Component" || a.key == "Help") && ++kinds[a.key] > 25; });
        }
        int count = int(actions.size()), chosen = -1;
        if (ui::IsKeyPressed(ImGuiKey_UpArrow))
            --commandIndex;
        if (ui::IsKeyPressed(ImGuiKey_DownArrow))
            ++commandIndex;
        if (!count)
            ui::TextDisabled("No matching commands");
        else {
            commandIndex = (commandIndex + count) % count;
            if (ui::IsKeyPressed(ImGuiKey_Enter, false))
                chosen = commandIndex;
        }
        const float s = scaleFactor(), high = std::floor(26 * s);
        ui::BeginChild("Results", {0, std::min(vp->Size.y * .5f, high * 10)});
        ui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2());
        for (int i = 0; i < count; ++i) {
            auto& action = actions[i];
            const auto p = ui::GetCursorScreenPos();
            ui::PushStyleColor(ImGuiCol_Header, rgb(0x385566));
            if (ui::Selectable(std::format("##{} {}", i, action.label).c_str(), i == commandIndex, 0, {0, high}))
                chosen = i;
            ui::PopStyleColor();
            const float right = ui::GetItemRectMax().x - 8 * s, fine = ui::GetFontSize() * 11 / 13;
            auto* d = ui::GetWindowDrawList();
            icon(d, {p.x + 16 * s, p.y + high / 2}, action.picture, ui::GetColorU32(rgb(0xa1afbf)), 15 * s);
            d->AddText({p.x + 32 * s, std::floor(p.y + (high - ui::GetTextLineHeight()) / 2)}, ui::GetColorU32(ImGuiCol_Text), action.label.c_str());
            d->AddText(nullptr, fine, {right - ui::CalcTextSize(action.key.c_str()).x * 11 / 13, std::floor(p.y + (high - fine) / 2)}, ui::GetColorU32(ImGuiCol_TextDisabled), action.key.c_str());
            check.mark(std::string("command:") + action.label);
            if (i == commandIndex && (ui::IsKeyPressed(ImGuiKey_UpArrow) || ui::IsKeyPressed(ImGuiKey_DownArrow)))
                ui::SetScrollHereY();
        }
        ui::PopStyleVar();
        ui::EndChild();
        ui::Separator();
        for (auto [key, does] : {std::pair{"Up / Down", "Choose"}, {"Enter", "Run"}, {"Esc", "Close"}}) {
            const auto p = ui::GetCursorScreenPos();
            const float fine = ui::GetFontSize() * 11 / 13, wide = ui::CalcTextSize(key).x * 11 / 13 + 12 * s;
            ui::GetWindowDrawList()->AddRectFilled(p, {p.x + wide, p.y + fine + 4 * s}, ui::GetColorU32(ImGuiCol_Button), 3 * s);
            ui::GetWindowDrawList()->AddText(nullptr, fine, {p.x + 6 * s, p.y + 2 * s}, ui::GetColorU32(ImGuiCol_TextDisabled), key);
            ui::GetWindowDrawList()->AddText(nullptr, fine, {p.x + wide + 6 * s, p.y + 2 * s}, ui::GetColorU32(ImGuiCol_TextDisabled), does);
            ui::Dummy({wide + ui::CalcTextSize(does).x + 10 * s, fine + 4 * s});
            ui::SameLine();
        }
        ui::NewLine();
        if (chosen >= 0)
            ui::CloseCurrentPopup();
        ui::EndPopup();
        if (chosen >= 0) {
            if (!*query || actions[chosen].key != "Object") {
                std::erase(recentCommands, actions[chosen].label);
                recentCommands.insert(recentCommands.begin(), actions[chosen].label);
                recentCommands.resize(std::min<size_t>(recentCommands.size(), 5));
            }
            actions[chosen].run();
        }
    }
    void openDialog() {
        guard([this] {
            auto path = pickFile(levels);
            if (!path.empty())
                open(path);
        });
    }
    void importDialog() {
        auto path = pickFile(models);
        if (!path.empty())
            importModel(path);
    }
    void workspaceBars() {
        auto vp = ui::GetMainViewport();
        auto flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoDocking;
        const float s = scaleFactor();
        ui::PushStyleVar(ImGuiStyleVar_WindowPadding, {12 * s, 3 * s});
        ui::PushStyleColor(ImGuiCol_WindowBg, rgb(0x0d1117));
        const bool narrow = vp->Size.x < 740 * s; // Then the second row has the buttons that have no room in the first.
        if (ui::BeginViewportSideBar("##workspace", vp, ImGuiDir_Up,
                                     2 * ui::GetFrameHeight() + ui::GetStyle().ItemSpacing.y + 7 * s,
                                     flags)) {
            bool compact = vp->Size.x < 1180 * s;
            auto p = ui::GetCursorScreenPos();
            cube(ui::GetWindowDrawList(), p.x + 10 * s, p.y + ui::GetFrameHeight() / 2, 9 * s);
            ui::Dummy({20 * s, 1});
            ui::SameLine();
            if (!compact) {
                ui::AlignTextToFramePadding();
                ui::PushFont(strong, 0);
                ui::TextColored(rgb(0x63e1cf), "AQUA");
                ui::PopFont();
                ui::SameLine(0, 16 * s);
            }
            try {
                ui::BeginDisabled(dragging);
                ui::BeginDisabled(sim.has_value());
                if (flatButton("File"))
                    ui::OpenPopup("File actions");
                check.mark("file menu");
                std::function<void()> pending;
                if (Menu menu("File actions"); menu) {
                    if (ui::MenuItem("New scene"))
                        pending = [this] {
                            guard([this] {
                                replace(newScene(), 0);
                                markSaved(freeName("Untitled", 0, true));
                            });
                        };
                    if (ui::MenuItem("Starter scene"))
                        pending = [this] {
                            guard([this] {
                                replace(starterLevel(engineRoot / "Runtime/assets"), 2);
                                markSaved(freeName("Untitled", 0, true));
                            });
                        };
                    if (ui::MenuItem("Open scene..."))
                        pending = [this] { openDialog(); };
                    if (ui::MenuItem("Save as..."))
                        pending = [this] {
                            auto path = pickFile(levels, true);
                            if (!path.empty())
                                save(path);
                        };
                    if (project && ui::MenuItem("Set as startup scene", nullptr, false, !dirty() && !file.empty())) {
                        pending = [this] {
                            if (!fs::is_regular_file(file))
                                throw std::runtime_error("Save the level before setting it as the startup scene.");
                            auto relative = fs::relative(file, project->folder);
                            if (relative.empty() || relative.is_absolute() ||
                                relative.generic_string().find("..") != std::string::npos)
                                throw std::runtime_error("Save the scene inside the project first.");
                            auto next = *project;
                            next.level = relative.generic_string();
                            next.save();
                            project = next;
                            message = "Startup scene: " + next.level;
                        };
                    }
                    if (project) {
                        if (ui::MenuItem("Project settings..."))
                            projectEdit = project;
                        check.mark("project settings");
                        if (ui::MenuItem("Save as template..."))
                            templateAsked = true, std::snprintf(newTitle, sizeof(newTitle), "%s", project->name.c_str());
                        check.mark("save template");
                        ui::SetItemTooltip("New projects can begin as a copy of this one");
                    }
                    ui::Separator();
                    if (ui::MenuItem("Export game..."))
                        pending = [this] {
                            const bool shows = !check.showing.empty(); // Show me of a lesson cannot click in a window of Windows.
                            if (auto folder = shows ? (project->folder / "Exports").string() : pickFolder(L"Choose where to put the game's folder"); !folder.empty()) {
                                auto to = fs::path(folder) / gameName();
                                for (int n = 2; shows && fs::exists(to); n++)
                                    to = fs::path(folder) / std::format("{} {}", gameName(), n);
                                exportTo(to, gameName());
                                if (!automated)
                                    ShellExecuteW(nullptr, L"open", to.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
                            }
                        };
                    check.mark("export game");
                    ui::SetItemTooltip("Make a program that runs without AQUA. In a project, it begins in the startup scene.");
                    if (ui::MenuItem("Export a patch..."))
                        pending = [this] { patchDialog(); };
                    check.mark("export patch");
                    ui::SetItemTooltip("A small file with what changed since an export that players already have. They put it beside the game.");
                    if (ui::MenuItem("Export a mod..."))
                        modAsked = true;
                    check.mark("export mod");
                    ui::SetItemTooltip("This level, or new pictures and sounds, for somebody else's game made with AQUA");
                    if (partnersOf(level)) {
                        if (ui::MenuItem("Play in two windows"))
                            pending = [this] { playMatch(); };
                        check.mark("play match");
                        ui::SetItemTooltip("Exports the game and starts it twice: one window has the match, and the other joins it over the network.");
                    }
                    if (ui::MenuItem("Import model..."))
                        pending = [this] { importDialog(); };
                }
                ui::SameLine();
                if (flatButton("Projects"))
                    pending = [this] { showHub(); };
                check.mark("projects");
                ui::EndDisabled();
                ui::SameLine();
                toolMenu();
                ui::SameLine();
                windowMenu();
                ui::SameLine();
                developerMenu();
                barLine();
                ui::BeginDisabled(sim.has_value());
                if (button("##save", "save"))
                    pending = [this] { save(file); };
                check.mark("Save");
                ui::SetItemTooltip("%s", withKey("Save", "save").c_str());
                barLine();
                ui::BeginDisabled(undo.empty());
                if (button("##undo", "undo"))
                    pending = [this] { travel(undo, redo); };
                check.mark("Undo");
                ui::SetItemTooltip("%s", withKey("Undo", "undo").c_str());
                ui::EndDisabled();
                ui::SameLine();
                ui::BeginDisabled(redo.empty());
                if (button("##redo", "redo"))
                    pending = [this] { travel(redo, undo); };
                check.mark("Redo");
                ui::SetItemTooltip("%s", withKey("Redo", "redo").c_str());
                ui::EndDisabled();
                ui::EndDisabled();
                const float side = ui::GetFrameHeight() + ui::GetStyle().ItemSpacing.x;
                if (!narrow) // In the middle.
                    ui::SameLine(std::max(ui::GetItemRectMax().x - vp->Pos.x + 12 * s, std::floor((vp->Size.x - 3 * side) / 2)));
                if (button("##play", sim ? "stop" : "play", sim ? Look::On : Look::Flat))
                    pending = [this] { togglePlay(); };
                check.mark("Play");
                ui::SetItemTooltip("%s", withKey(sim ? "Stop" : "Play", "play").c_str());
                ui::SameLine();
                ui::BeginDisabled(!sim);
                if (button("##pause", paused ? "play" : "pause", paused ? Look::On : Look::Flat))
                    paused = !paused;
                ui::SetItemTooltip(paused ? "Continue" : "Pause");
                ui::SameLine();
                if (button("##step", "step"))
                    pending = [this] {
                        paused = true;
                        playStep(), followAir();
                    };
                ui::SetItemTooltip("One step");
                ui::EndDisabled();
                if (sim) {
                    ui::SameLine();
                    if (button("##look", "undo", lookOpen ? Look::On : Look::Flat))
                        lookOpen = !lookOpen;
                    check.mark("look back");
                    ui::SetItemTooltip("Look back in time");
                }
                ui::SameLine(std::max(ui::GetItemRectMax().x - vp->Pos.x + 12 * s, vp->Size.x - 12 * s - 3 * side - (compact ? ui::GetFrameHeight() : 190 * s)));
                if (compact ? button("##find", "search") : searchCommand())
                    requestCommands = true;
                check.mark("commands");
                ui::SetItemTooltip("%s", withKey("Find a command, an object, a file or a guide", "find").c_str());
                ui::SameLine();
                if (button("##settings", "settings"))
                    settingsOpen = true;
                check.mark("settings");
                ui::SetItemTooltip("Settings of the editor");
                ui::SameLine();
                if (button("##big view", "panels", bigView ? Look::On : Look::Flat))
                    setBigView(!bigView);
                check.mark("big view");
                ui::SetItemTooltip("Big view: small panels at the edges, and the 3D view in the rest of the window");
                ui::SameLine();
                if (button("##maximize", "maximize", immersive ? Look::On : Look::Flat))
                    immersive = !immersive;
                check.mark("maximize");
                ui::SetItemTooltip("%s", withKey("Only the 3D view", "maximize").c_str());
                ui::EndDisabled();
                if (!narrow) {
                    ui::BeginDisabled(sim.has_value() || dragging);
                    askWorkspace |= workspaceTabs();
                    ui::EndDisabled();
                }
                if (pending)
                    pending();
                commands();
            } catch (const std::exception& e) {
                message = e.what();
                error("studio", "{}", e.what());
            }
        }
        ui::End();
        if (ui::BeginViewportSideBar("##status", vp, ImGuiDir_Down, std::floor(26 * s), flags)) {
            ui::PushFont(nullptr, ui::GetStyle().FontSizeBase * 11 / 13);
            ui::SetCursorPosY(std::floor((26 * s - ui::GetTextLineHeight()) / 2));
            ui::TextColored(sim ? rgb(0xffcb76) : rgb(0x63e1cf), "%s",
                            sim ? (paused ? "PAUSED" : "PLAYING") : "EDIT");
            ui::SameLine(0, 12 * s);
            ui::TextDisabled("%s", dirty() ? "Not saved" : "Saved");
            ui::SameLine(0, 12 * s);
            auto numbers = vp->Size.x > 1000 * s ? std::format("{}   {} objects   {} culled   {} draws", bgfx::getRendererName(bgfx::getRendererType()), stats.objects, stats.culled, stats.draws) : "";
            auto speed = std::format("{:.0f} FPS", ui::GetIO().Framerate);
            float right = vp->Size.x - 24 * s - ui::CalcTextSize(numbers.c_str()).x - ui::CalcTextSize(speed.c_str()).x;
            auto pos = ui::GetCursorScreenPos();
            ui::PushClipRect(pos, {right - 10, pos.y + ui::GetTextLineHeight()}, true);
            if (auto loading = gpu->pending())
                ui::Text("Loading %zu assets", loading);
            else
                ui::TextUnformatted(message.c_str());
            ui::PopClipRect();
            ui::SetItemTooltip("%s", message.c_str());
            ui::SameLine(right);
            ui::TextDisabled("%s", numbers.c_str());
            ui::SameLine(0, 12 * s);
            ui::TextUnformatted(speed.c_str());
            ui::PopFont();
        }
        ui::End();
        ui::PopStyleColor();
        ui::PopStyleVar();
    }
    std::string gameName() const { return project ? project->name : fs::path(file).stem().string(); }
    // The player starts at the object named "Player start", which the game does not show, or else where the view points.
    void exportTo(const fs::path& folder, const std::string& name, bool here = false) { // here: it begins in the open scene.
        // A project begins in its startup scene. Other levels come from their files, so those must be saved.
        for (int i = 0; i < int(scenes.size()); i++)
            if (i != active && scenes[i].dirty())
                throw std::runtime_error("Save or close this tab first: " + fs::path(scenes[i].file).filename().string());
        auto same = [](const fs::path& a, const fs::path& b) { return fs::weakly_canonical(fs::absolute(a)) == fs::weakly_canonical(fs::absolute(b)); };
        auto first = project && !here ? project->folder / project->level : fs::path(file);
        bool open = same(first, file) || !fs::exists(first);
        if (open)
            first = file;
        else if (dirty())
            throw std::runtime_error("Save this scene first. The game begins in " + project->level + ".");
        Level scene = open ? level : Level::load(first);
        Game game{name, {}, yawOf(camera.target - camera.eye), first};
        if (project && fs::exists(project->folder / "Icon.png"))
            game.icon = project->folder / "Icon.png";
        if (auto start = playerStart(scene)) {
            game.yaw = start->yaw;
            game.start = open ? surfaceBelow(scene, scene.matrices(), start->position) + Vec3{0, .1f, 0} : Physics(scene).standing(start->position);
        } else if (open)
            game.start = surfaceBelow(scene, scene.matrices(), camera.target) + Vec3{0, .1f, 0};
        else
            throw std::runtime_error(project->level + " needs an object named Player start, because the game begins there.");
        if (project)
            game.mods = project->mods, game.version = project->version, game.first = project->first;
        exportGame(scene, game, engineRoot, folder);
        lessonExported = true;
        message = "Exported " + (folder / (name + ".exe")).string() + ", which begins in " + first.filename().string();
    }
    void playMatch() {
        const auto name = gameName() + " test"; // Not the saved games of the real one.
        const auto to = fs::temp_directory_path() / "AQUA-match" / name;
        exportTo(to, name);
        for (auto* what : {L"--host", L"--join 127.0.0.1"})
            if (!automated && reinterpret_cast<intptr_t>(ShellExecuteW(nullptr, L"open", (to / (name + ".exe")).c_str(), what, to.c_str(), SW_SHOWNORMAL)) <= 32)
                throw std::runtime_error("Cannot start " + name);
        message = "Two windows play " + name;
    }
    // A button that looks like a search box: it opens the list of commands.
    bool searchCommand() {
        const float s = scaleFactor();
        ui::PushStyleColor(ImGuiCol_Button, rgb(0x10151c));
        ui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 1);
        const bool hit = ui::Button("##commands", {190 * s, 0});
        ui::PopStyleVar();
        ui::PopStyleColor();
        const auto a = ui::GetItemRectMin(), b = ui::GetItemRectMax();
        const float middle = (a.y + b.y) / 2, y = std::floor(middle - ui::GetTextLineHeight() / 2), keys = ui::CalcTextSize(keyFor("find").c_str()).x;
        auto* d = ui::GetWindowDrawList();
        icon(d, {a.x + 15 * s, middle}, "search", ui::GetColorU32(ImGuiCol_Text), 14 * s);
        d->AddText({a.x + 28 * s, y}, ui::GetColorU32(ImGuiCol_TextDisabled), "Find anything");
        d->AddText({b.x - keys - 8 * s, y}, ui::GetColorU32(rgb(0x6b7a8c)), keyFor("find").c_str());
        return hit;
    }
    std::future<Object> baking;
    fs::path bakeSource;
    uint64_t bakeRevision = 0;
    void lightingTools() {
        if (baking.valid() && baking.wait_for(std::chrono::seconds(0)) == std::future_status::ready) {
            try {
                auto volume = baking.get();
                if (bakeSource != fs::absolute(file) || revision != bakeRevision)
                    throw std::runtime_error("Scene changed during bake. Bake again for the current scene.");
                auto next = level;
                auto it = std::ranges::find_if(next.objects, [](const Object& o) {
                    const auto* c = findComponent(o, "RoomLight");
                    return c && c->file.ends_with(".aqualight") && o.name == "Baked scene lighting";
                });
                if (it == next.objects.end()) next.objects.push_back(std::move(volume));
                else *it = std::move(volume);
                next.validate();
                replace(std::move(next), selected);
                message = "Lighting baked. Save the scene to keep it. Bake again after static lighting changes.";
            } catch (const std::exception& e) {
                message = e.what();
                error("studio", "Lighting bake: {}", message);
            }
        }
        ui::BeginDisabled(baking.valid());
        if (flatButton(baking.valid() ? "Baking..." : "Bake Lighting")) {
            try {
                bakeSource = fs::absolute(file);
                bakeRevision = revision;
                auto folder = bakeSource.parent_path() / "Lighting";
                fs::create_directories(folder);
                auto path = folder / (bakeSource.stem().string() + "-" + std::to_string(std::chrono::system_clock::now().time_since_epoch().count()) + ".aqualight");
                baking = std::async(std::launch::async, [scene = level, path] {
                    return bakeSceneLight(scene, path.string());
                });
                message = "Baking static indirect light across the scene...";
            } catch (const std::exception& e) { message = e.what(); }
        }
        check.mark("Bake Lighting");
        ui::EndDisabled();
        ui::SetItemTooltip("Trace indirect light for the static scene. Save after baking. Undo restores the previous bake.");
        ui::SameLine();
        const auto& scale = graphicsOptions[std::size(graphicsOptions)-1];
        if (flatButton((std::string("STAA ") + scale.levels[graphics.size] + "###temporalScale").c_str()))
            ui::OpenPopup("Temporal render scale");
        check.mark("Temporal render scale");
        ui::SetItemTooltip("%s", scale.help);
        if (ui::BeginPopup("Temporal render scale")) {
            ui::TextDisabled("Temporal render scale");
            for (int i : {0,5,6,1,2,7,3,8,9,4}) {
                if (ui::MenuItem(scale.levels[i], nullptr, graphics.size == i))
                    graphics.size = i;
                check.mark(scale.levels[i]);
            }
            ui::EndPopup();
        }
        ui::SameLine();
    }
    void toolsRow() {
        const float s = scaleFactor(), end = ui::GetWindowWidth() - 10 * s;
        if (sim) {
            ui::AlignTextToFramePadding();
            ui::TextColored(rgb(0xffcb76), "Simulation / %s%s", paused ? "Paused" : "Running",
                            timeScale == 1 ? "" : std::format(" / {}x speed", timeScale).c_str());
            const char* help = walker ? "Esc stops the game" : course ? "F1 stops the game" : "";
            ui::SameLine(end - ui::CalcTextSize(help).x);
            if (*help && ui::GetCursorPosX() > 220 * s)
                ui::TextDisabled("%s", help);
            return;
        }
        const char* labels[] = {"Select", "Move", "Rotate", "Scale"};
        const char* icons[] = {"select", "move", "rotate", "scale"};
        const char* keys[] = {"select", "move", "rotate", "scale"};
        for (int i = 0; i < 4; i++) {
            if (i)
                ui::SameLine(0, 4 * s);
            if (button(std::string("##") + labels[i], icons[i], tool == i ? Look::On : Look::Flat))
                tool = i;
            check.mark(labels[i]);
            ui::SetItemTooltip("%s", withKey(labels[i], keys[i]).c_str());
        }
        barLine();
        if (button("##snap", "magnet", snap ? Look::On : Look::Flat))
            snap = !snap;
        check.mark("snap");
        ui::SetItemTooltip("Snap to steps. Hold Ctrl while dragging to invert.\nWith the Move tool, hold V and drag a corner of the selection to a corner of something else");
        ui::SameLine(0, 4 * s);
        if (flatButton((tool == 2 ? std::format("{:.0f}\xC2\xB0", snapAngle) : tool == 3 ? std::format("{:.2f} x", snapScale) : std::format("{:.2f} m", snapMove)).append("###step").c_str()))
            ui::OpenPopup("Snap settings");
        check.mark("snap settings");
        ui::SetItemTooltip("The steps of Snap");
        if (Menu menu("Snap settings", Menu::Below, 290); menu) {
            ui::PushStyleVar(ImGuiStyleVar_ItemSpacing, {6 * s, 6 * s});
            slider("##move", &snapMove, .01f, 10, "Move  %.2f m", ImGuiSliderFlags_AlwaysClamp | ImGuiSliderFlags_Logarithmic);
            ui::Checkbox("Move to the grid of the world", &snapGrid);
            check.mark("snap grid");
            ui::SetItemTooltip("Off: steps from where the object was");
            slider("##rotate", &snapAngle, 1, 90, "Rotate  %.0f deg", ImGuiSliderFlags_AlwaysClamp);
            slider("##scale", &snapScale, .01f, 1, "Scale  %.2f x", ImGuiSliderFlags_AlwaysClamp);
            smallText(snap ? "Hold Ctrl to move freely for one drag." : "Hold Ctrl to snap for one drag.");
            smallText("Hold V and drag a corner to another corner.");
            ui::PopStyleVar();
        }
        ui::SameLine(0, 4 * s);
        const float room = end - ui::GetCursorPosX();
        if (room > 78 * s) {
            if (button(worldAxes ? "World" : "Local", worldAxes ? "globe" : "cube"))
                worldAxes = !worldAxes;
            ui::SetItemTooltip("Move and rotate in local or world space. Scale uses local axes.");
            ui::SameLine(0, 4 * s);
        }
        if (level.plane == Plane::None && end - ui::GetCursorPosX() > 58 * s) {
            if (button("2D", "plane", flatLook ? Look::On : Look::Flat))
                flatLook = !flatLook;
            check.mark("2D");
            ui::SetItemTooltip("See the scene flat, without perspective. Drag with the right button to move, and use the wheel to zoom.\nThe camera menu chooses the side");
            ui::SameLine(0, 4 * s);
        }
        if (level.plane == Plane::None) lightingTools();
        // At the right end. In a narrow view the rest is in the menus and on keys.
        const char* view = level.plane == Plane::None && !flatLook ? "Perspective" : "2D view";
        const float eye = ui::GetFrameHeight(), arrange = ui::CalcTextSize("Arrange").x + 42 * s, camera = ui::CalcTextSize(view).x + 42 * s;
        const float left = ui::GetCursorPosX();
        const int count = left + eye + arrange + camera < end ? 3 : left + eye + arrange < end ? 2 : left + eye < end ? 1 : 0;
        if (count)
            ui::SetCursorPosX(end - eye - (count > 1 ? arrange : 0) - (count > 2 ? camera : 0));
        if (count > 2) {
            if (button(view, "camera"))
                ui::OpenPopup("Camera views");
            check.mark("camera views");
            if (Menu menu("Camera views"); menu) {
                if (ui::MenuItem("Perspective"))
                    flatLook = false, homeView();
                if (ui::MenuItem("From above")) {
                    angle = 0;
                    elevation = 1.54f;
                }
                check.mark("From above");
                if (ui::MenuItem("From front")) {
                    angle = 0;
                    elevation = 0;
                }
                if (ui::MenuItem("From right")) {
                    angle = 1.570796f;
                    elevation = 0;
                }
                ui::Separator();
                for (int k = 0; k < 9; k++)
                    if (views[k] && ui::MenuItem(std::format("View {}", k + 1).c_str(), std::to_string(k + 1).c_str()))
                        goToView(k);
                if (auto free = std::ranges::find(views, false, &std::optional<View>::has_value); free != views.end() && ui::MenuItem("Keep this view", std::format("Ctrl+{}", free - views.begin() + 1).c_str()))
                    keepView(int(free - views.begin()));
                check.mark("keep view");
                ui::Separator();
                if (Menu inner("Screen shape", Menu::Inside, 170); inner)
                    for (int i = 0; i < int(std::size(screenShapes)); i++) {
                        if (ui::MenuItem(screenShapes[i].first, nullptr, screenShape == i))
                            screenShape = i;
                    }
                if (ui::MenuItem("Frame selection", keyFor("focus").c_str()))
                    focus();
                if (ui::MenuItem("Reset layout"))
                    resetLayout = true;
            }
            ui::SameLine(0, 4 * s);
        }
        if (count > 1) { // Its actions are also commands and keys.
            arrangeMenu();
            ui::SameLine(0, 4 * s);
        }
        if (count) {
            if (button("##overlays", "eye"))
                ui::OpenPopup("Overlays");
            check.mark("overlays");
            ui::SetItemTooltip("What the view shows over the scene");
            if (Menu menu("Overlays"); menu) {
                overlayItems();
            }
        }
    }
