    // Global controls live outside the dock tree so panel arrangements survive focus mode.
    bool immersive = false, requestCommands = false;
    char sceneFilter[128]{}, projectFilter[128]{}, query[128]{};
    int commandIndex = 0;
    static ImVec4 rgb(unsigned c) {
        return {float(c >> 16) / 255, float((c >> 8) & 255) / 255, float(c & 255) / 255, 1};
    }
    void workspaceStyle() {
        auto& s = ui::GetStyle();
        s.WindowPadding = {10, 9};
        s.FramePadding = {8, 5.4f};
        s.ItemSpacing = {6, 5};
        s.FontSizeBase = 15.2f; // Letters of 13 pixels. The size of ImGui counts the space above and below them.
        s.WindowMenuButtonPosition = ImGuiDir_None;
        s.DockingSeparatorSize = 1;
        s.GrabMinSize = 3;
        s.FrameRounding = s.GrabRounding = s.TabRounding = 3;
        s.PopupRounding = s.WindowRounding = 6;
        s.ScrollbarSize = 10;
        auto* c = s.Colors;
        c[ImGuiCol_Text] = rgb(0xe4eaf2);
        c[ImGuiCol_ScrollbarBg] = {};
        c[ImGuiCol_ModalWindowDimBg] = {.04f, .05f, .07f, .65f};
        c[ImGuiCol_NavCursor] = rgb(0x63e1cf);
        c[ImGuiCol_ScrollbarGrab] = rgb(0x34404e);
        c[ImGuiCol_ScrollbarGrabHovered] = rgb(0x385566);
        c[ImGuiCol_ScrollbarGrabActive] = rgb(0x21696d);
        c[ImGuiCol_TextDisabled] = rgb(0xa1afbf);
        c[ImGuiCol_WindowBg] = rgb(0x191f28);
        c[ImGuiCol_PopupBg] = rgb(0x222b37);
        c[ImGuiCol_Border] = c[ImGuiCol_Separator] = rgb(0x34404e);
        c[ImGuiCol_DockingEmptyBg] = c[ImGuiCol_TitleBg] = c[ImGuiCol_TitleBgActive] = c[ImGuiCol_FrameBg] =
            c[ImGuiCol_Tab] = c[ImGuiCol_TabDimmed] = rgb(0x10151c);
        c[ImGuiCol_TabSelected] = c[ImGuiCol_TabDimmedSelected] = rgb(0x191f28); // As the panel below it.
        c[ImGuiCol_UnsavedMarker] = rgb(0xffcb76);
        c[ImGuiCol_Button] = c[ImGuiCol_TableHeaderBg] = rgb(0x303b4b);
        c[ImGuiCol_Header] = rgb(0x215157);
        c[ImGuiCol_ButtonHovered] = c[ImGuiCol_HeaderHovered] = c[ImGuiCol_TabHovered] = c[ImGuiCol_FrameBgHovered] =
            rgb(0x385566);
        c[ImGuiCol_ButtonActive] = c[ImGuiCol_HeaderActive] = c[ImGuiCol_FrameBgActive] = rgb(0x21696d);
        c[ImGuiCol_TabSelectedOverline] = c[ImGuiCol_TabDimmedSelectedOverline] = c[ImGuiCol_SliderGrab] = c[ImGuiCol_CheckMark] =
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
    void banner(float w) {
        auto p = ui::GetCursorScreenPos();
        auto* d = ui::GetWindowDrawList();
        const float h = 156 * scaleFactor();
        d->PushClipRect(p, {p.x + w, p.y + h}, true);
        auto a = IM_COL32(29, 43, 60, 255), b = IM_COL32(25, 75, 84, 255);
        d->AddRectFilledMultiColor(p, {p.x + w, p.y + h}, a, b, b, a);
        float x = p.x + w - 196 * scaleFactor(), y = p.y + 78 * scaleFactor();
        if (w > 715 * scaleFactor()) {
            for (int i = -10; i <= 10; ++i)
                for (float slope : {-.5f, .5f})
                    d->AddLine({x - 364, y + 26 * i - 364 * slope}, {x + 240, y + 26 * i + 240 * slope},
                               IM_COL32(118, 245, 230, 30));
            for (float r : {78.f, 62.f, 48.f})
                d->AddQuad({x - r, y + 19}, {x, y + 19 - r * .5f}, {x + r, y + 19}, {x, y + 19 + r * .5f},
                           IM_COL32(110, 235, 210, 120), 1.5f);
            cube(d, x, y - 6, 43);
            cube(d, x - 109, y + 29, 14);
            cube(d, x + 82, y - 31, 10);
        }
        d->PopClipRect();
        ui::Dummy({w, h});
        ui::SetCursorScreenPos({p.x + 26, p.y + 23});
        ui::TextColored(rgb(0x76ecda), "S T U D I O    /    PROJECTS");
        ui::SetCursorScreenPos({p.x + 24, p.y + 49 * scaleFactor()});
        ui::PushFont(nullptr, ui::GetStyle().FontSizeBase * 2.15f);
        ui::TextUnformatted("Project library");
        ui::PopFont();
        ui::SetCursorScreenPos({p.x + 26, p.y + 102 * scaleFactor()});
    }
    void togglePlay() {
        if(tactical&&!sim){startMatch();return;}
        hit.reset();
        contacts.clear();
        if (sim) {
            stopWalking();
            regions.reset();
            sounds.reset();
            parts.reset();
            sim.reset();
            backHome();
            silence();
            if(course){
                course.reset();
                playSource={};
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
            if (level.plane == Plane::None ? hasStory() : std::any_of(level.objects.begin(), level.objects.end(), [](auto& o) { return findComponent(o, "Player2D"); }))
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
    void commands() {
        if (requestCommands) {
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
        if (ui::InputTextWithHint("##command", "Find a command...", query, sizeof(query)))
            commandIndex = 0;
        struct Action {
            const char* label;
            const char* key;
            std::function<void()> run;
        };
        std::vector<Action> actions;
        auto addCommand = [&](const char* label, const char* key, std::function<void()> run) {
            if (matches(label, query))
                actions.push_back({label, key, std::move(run)});
        };
        addCommand(immersive ? "Restore panels" : "Maximize viewport", "Ctrl+Space",
                   [this] { immersive = !immersive; });
        addCommand(bigView ? "Normal view" : "Big view", "", [this] { setBigView(!bigView); });
        addCommand("Smaller interface", "Ctrl -", [this] { zoomUi(-1); });
        addCommand("Larger interface", "Ctrl +", [this] { zoomUi(1); });
        if (!sim)
            addCommand("Build scripts", "", [this] { rebuildAsked = true; });
        addCommand("Editor settings", "", [this] { settingsOpen = true; });
        addCommand("Physics debugger", "", [this] { physicsOpen = true; });
        if(project && !sim)addCommand("Campaign and sound","",[this]{campaignOpen=true;});
        addCommand("Asset inspector", "", [this] { assetsOpen = true; });
        addCommand("Command line", "F2", [this] { openCommands(); });
        addCommand("Performance", "F4", [this] { performanceOpen = true; });
        addCommand("Scene report", "", [this] {
            inspectScene();
            reportOpen = true;
        });
        addCommand("Take screenshot", "", [this] { screenshot(""); });
        addCommand("Cutscene editor", "", [this] { cutOpen = true; });
        addCommand("Animator", "", [this] { animOpen = true; });
        addCommand("Story", "", [this] { storyOpen = true; });
        addCommand("Pixel art", "", [this] { artOpen = true; });
        addCommand("Scripts", "", [this] { scriptsOpen = true; });
        if (!course && !walker)
            addCommand("Terrain", "", [this] { terrainOpen = true; });
            addCommand("Tiles", "", [this] { tilesOpen = true; });
        addCommand("Walk in scene", "", [this] { walk(); });
        if (!sim) {
            addCommand("Highland driving", "", [this] { enterRoad(); });
            addCommand("Create group", "", [this] { add(""); });
        }
        addCommand("Reset layout", "", [this] {
            immersive = false;
            resetLayout = true;
        });
        addCommand("Home view", "", [this] { homeView(); });
        if (!level.objects.empty())
            addCommand("Focus selection", "F", [this] { focus(); });
        addCommand(sim ? "Stop simulation" : "Play simulation", "", [this] { togglePlay(); });
        if (!sim) {
            addCommand("Save scene", "Ctrl+S", [this] { save(file); });
            addCommand("Open scene", "", [this] { openDialog(); });
            addCommand("Import model", "", [this] { importDialog(); });
            addCommand("Projects", "", [this] { showHub(); });
            addCommand("Copy objects", "Ctrl+C", [this] { copyObjects(); });
            addCommand("Paste objects", "Ctrl+V", [this] { pasteObjects(); });
            addCommand("Repeat selection", "", [this] { arrayObjects(arrayCount, arrayStep); });
            addCommand("Drop to floor", "End", [this] { dropToFloor(); });
            addCommand("Toggle snapping", "", [this] { snap = !snap; });
            addCommand("Select tool", "Q", [this] { tool = 0; });
            addCommand("Move tool", "W", [this] { tool = 1; });
            addCommand("Rotate tool", "E", [this] { tool = 2; });
            addCommand("Scale tool", "R", [this] { tool = 3; });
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
        ui::BeginChild("Results", {0, std::min(vp->Size.y * .5f, ui::GetTextLineHeightWithSpacing() * 9)});
        for (int i = 0; i < count; ++i) {
            auto& action = actions[i];
            if (ui::Selectable(action.label, i == commandIndex))
                chosen = i;
            check.mark(std::string("command:") + action.label);
            if (i == commandIndex && (ui::IsKeyPressed(ImGuiKey_UpArrow) || ui::IsKeyPressed(ImGuiKey_DownArrow)))
                ui::SetScrollHereY();
            ui::SameLine(ui::GetWindowWidth() - 112);
            ui::TextDisabled("%s", action.key);
        }
        ui::EndChild();
        ui::TextDisabled("Up / Down    Navigate     Enter    Run     Esc    Close");
        if (chosen >= 0)
            ui::CloseCurrentPopup();
        ui::EndPopup();
        if (chosen >= 0)
            actions[chosen].run();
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
        ui::PushStyleVar(ImGuiStyleVar_WindowPadding, {12 * s, 9 * s});
        ui::PushStyleColor(ImGuiCol_WindowBg, rgb(0x10151c));
        bool twoRows = vp->Size.x < 900 * s;
        if (ui::BeginViewportSideBar("##workspace", vp, ImGuiDir_Up,
                                     ui::GetFrameHeight() + 18 * s + (twoRows ? ui::GetFrameHeightWithSpacing() : 0),
                                     flags)) {
            bool compact = vp->Size.x < 1120 * s;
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
                ui::BeginDisabled(sim.has_value() || dragging);
                if (flatButton("File"))
                    ui::OpenPopup("File actions");
                std::function<void()> pending;
                if (ui::BeginPopup("File actions")) {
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
                    if (ui::MenuItem("Export game..."))
                        pending = [this] {
                            if (auto folder = pickFolder(L"Choose where to put the game's folder"); !folder.empty()) {
                                auto to = fs::path(folder) / gameName();
                                exportTo(to, gameName());
                                ShellExecuteW(nullptr, L"open", to.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
                            }
                        };
                    check.mark("export game");
                    ui::SetItemTooltip("Make a program that runs without AQUA. In a project, it begins in the startup scene.");
                    if (ui::MenuItem("Import model..."))
                        pending = [this] { importDialog(); };
                    ui::EndPopup();
                }
                ui::SameLine();
                if (flatButton("Projects"))
                    pending = [this] { showHub(); };
                check.mark("projects");
                ui::SameLine();
                if (button("##save", "save"))
                    pending = [this] { save(file); };
                check.mark("Save");
                ui::SetItemTooltip("Save   Ctrl+S");
                barLine();
                ui::BeginDisabled(undo.empty());
                if (button("##undo", "undo"))
                    pending = [this] { travel(undo, redo); };
                check.mark("Undo");
                ui::SetItemTooltip("Undo   Ctrl+Z");
                ui::EndDisabled();
                ui::SameLine();
                ui::BeginDisabled(redo.empty());
                if (button("##redo", "redo"))
                    pending = [this] { travel(redo, undo); };
                check.mark("Redo");
                ui::SetItemTooltip("Redo   Ctrl+Y");
                ui::EndDisabled();
                ui::EndDisabled();
                // The width of the group at the right end, to keep Play clear of it.
                const float right = vp->Size.x - 12 * s - ui::CalcTextSize("ToolsDeveloper").x - 4 * ui::GetFrameHeight() - (compact ? 72 : 236) * s;
                if (!twoRows)
                    ui::SameLine(std::max(ui::GetItemRectMax().x + 12,
                                          std::min(vp->Size.x / 2 - (sim ? 110.f : 44.f) * s, right - (sim ? 232.f : 100.f) * s)));
                else if (vp->Size.x > 750 * scaleFactor())
                    ui::SameLine(0, 20);
                ui::BeginDisabled(dragging);
                if (button(sim ? "Stop" : "Play", sim ? "stop" : "play", Look::Primary, 88))
                    pending = [this] { togglePlay(); };
                check.mark("Play");
                if (sim) {
                    ui::SameLine();
                    if (button(paused ? "Continue" : "Pause", paused ? "play" : "pause", Look::Filled, 96))
                        paused = !paused;
                    ui::SameLine();
                    if (button("##step", "step", Look::Filled))
                        pending = [this] {
                            paused = true;
                            playStep();
                        };
                    ui::SetItemTooltip("One step");
                }
                if (!twoRows)
                    ui::SameLine(std::max(ui::GetItemRectMax().x - vp->Pos.x + 12 * s, right));
                else if (vp->Size.x <= 750 * scaleFactor())
                    ui::SameLine();
                toolMenu();
                ui::SameLine();
                developerMenu();
                barLine();
                if (compact ? button("##find", "search") : searchCommand())
                    requestCommands = true;
                check.mark("commands");
                ui::SetItemTooltip("Find a command   Ctrl+K");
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
                ui::SetItemTooltip("Only the 3D view   Ctrl+Space");
                ui::EndDisabled();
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
    void exportTo(const fs::path& folder, const std::string& name) {
        // A project begins in its startup scene. Other levels come from their files, so those must be saved.
        for (int i = 0; i < int(scenes.size()); i++)
            if (i != active && scenes[i].dirty())
                throw std::runtime_error("Save or close this tab first: " + fs::path(scenes[i].file).filename().string());
        auto same = [](const fs::path& a, const fs::path& b) { return fs::weakly_canonical(fs::absolute(a)) == fs::weakly_canonical(fs::absolute(b)); };
        auto first = project ? project->folder / project->level : fs::path(file);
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
        exportGame(scene, game, engineRoot, folder);
        message = "Exported " + (folder / (name + ".exe")).string() + ", which begins in " + first.filename().string();
    }
    // A button that looks like a search box: it opens the list of commands.
    bool searchCommand() {
        const float s = scaleFactor();
        ui::PushStyleColor(ImGuiCol_Button, rgb(0x191f28));
        ui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 1);
        const bool hit = ui::Button("##commands", {190 * s, 0});
        ui::PopStyleVar();
        ui::PopStyleColor();
        const auto a = ui::GetItemRectMin(), b = ui::GetItemRectMax();
        const float middle = (a.y + b.y) / 2, y = std::floor(middle - ui::GetTextLineHeight() / 2), keys = ui::CalcTextSize("Ctrl+K").x;
        auto* d = ui::GetWindowDrawList();
        icon(d, {a.x + 15 * s, middle}, "search", ui::GetColorU32(ImGuiCol_Text), 14 * s);
        d->AddText({a.x + 28 * s, y}, ui::GetColorU32(ImGuiCol_TextDisabled), "Find a command");
        d->AddText({b.x - keys - 8 * s, y}, ui::GetColorU32(rgb(0x6b7a8c)), "Ctrl+K");
        return hit;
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
        const char* keys[] = {"Q", "W", "E", "R"};
        for (int i = 0; i < 4; i++) {
            if (i)
                ui::SameLine(0, 4 * s);
            if (button(std::string("##") + labels[i], icons[i], tool == i ? Look::On : Look::Flat))
                tool = i;
            check.mark(labels[i]);
            ui::SetItemTooltip("%s   %s", labels[i], keys[i]);
        }
        barLine();
        if (button("##snap", "magnet", snap ? Look::On : Look::Flat))
            snap = !snap;
        check.mark("snap");
        ui::SetItemTooltip("Snap to steps. Hold Ctrl while dragging to invert");
        ui::SameLine(0, 4 * s);
        if (flatButton((tool == 2 ? std::format("{:.0f}\u00b0", snapAngle) : tool == 3 ? std::format("{:.2f} x", snapScale) : std::format("{:.2f} m", snapMove)).append("###step").c_str()))
            ui::OpenPopup("Snap settings");
        check.mark("snap settings");
        ui::SetItemTooltip("The steps of Snap");
        if (ui::BeginPopup("Snap settings")) {
            ui::DragFloat("Move", &snapMove, .05f, .01f, 10, "%.2f m", ImGuiSliderFlags_AlwaysClamp);
            ui::DragFloat("Rotate", &snapAngle, 1, 1, 90, "%.0f deg", ImGuiSliderFlags_AlwaysClamp);
            ui::DragFloat("Scale", &snapScale, .01f, .01f, 1, "%.2f x", ImGuiSliderFlags_AlwaysClamp);
            ui::EndPopup();
        }
        ui::SameLine(0, 4 * s);
        const float room = end - ui::GetCursorPosX();
        if (room > 78 * s) {
            if (button(worldAxes ? "World" : "Local", worldAxes ? "globe" : "cube"))
                worldAxes = !worldAxes;
            ui::SetItemTooltip("Move and rotate in local or world space. Scale uses local axes.");
            ui::SameLine(0, 4 * s);
        }
        // At the right end. In a narrow view the rest is in the menus and on keys.
        const char* view = level.plane == Plane::None ? "Perspective" : "2D view";
        const float eye = ui::GetFrameHeight(), arrange = ui::CalcTextSize("Arrange").x + 42 * s, camera = ui::CalcTextSize(view).x + 42 * s;
        const float left = ui::GetCursorPosX();
        const int count = left + eye + arrange + camera < end ? 3 : left + eye + arrange < end ? 2 : left + eye < end ? 1 : 0;
        if (count)
            ui::SetCursorPosX(end - eye - (count > 1 ? arrange : 0) - (count > 2 ? camera : 0));
        if (count > 2) {
            if (button(view, "camera"))
                ui::OpenPopup("Camera views");
            check.mark("camera views");
            if (ui::BeginPopup("Camera views")) {
                if (ui::MenuItem("Perspective"))
                    homeView();
                if (ui::MenuItem("From above")) {
                    angle = 0;
                    elevation = 1.54f;
                }
                if (ui::MenuItem("From front")) {
                    angle = 0;
                    elevation = 0;
                }
                if (ui::MenuItem("From right")) {
                    angle = 1.570796f;
                    elevation = 0;
                }
                if (ui::MenuItem("Frame selection", "F"))
                    focus();
                if (ui::MenuItem("Reset layout"))
                    resetLayout = true;
                ui::EndPopup();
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
            if (ui::BeginPopup("Overlays")) {
                overlayItems();
                ui::EndPopup();
            }
        }
    }
