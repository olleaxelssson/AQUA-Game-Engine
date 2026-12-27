    // Components in the Inspector: one header for each, a menu, and Add component with search. A script is a C++ file in
    // GameScripts that registers a component type. AQUA writes it, and BuildScripts.cmd compiles all of them to build/GameScripts.dll.
    char componentQuery[41]{};
    std::optional<Component> copiedComponent;
    std::vector<std::string> scriptFiles; // Names in GameScripts. See readScriptFiles.
    // The scripts call the engine in this program, so their file can be replaced while nothing plays.
    HMODULE scriptCode = nullptr;
    fs::path scriptCopy; // The build cannot write to a file in use, so a copy is loaded.
    fs::file_time_type scriptsBuilt{};
    HANDLE scriptBuild = nullptr; // The build that runs.
    bool scriptsReady = false;    // Built, and not loaded yet.
    bool buildOnSave = !fs::exists(engineRoot / "Studio.scripts") || readText(engineRoot / "Studio.scripts").starts_with("1");
    std::optional<std::map<std::string, fs::file_time_type>> scriptTimes; // Of the files in GameScripts.
    HANDLE scriptTurn = CreateMutexW(nullptr, FALSE, L"AQUA script build"); // Two open AQUAs must not build at once.
    double scriptsLookAt = 0, scriptsBuildAt = 0;          // scriptsBuildAt: 0 when no file has changed since the last build.
    const size_t builtInTypes = componentTypes().size();
    bool rebuildAsked = false, quitting = false, showBody = false; // showBody: open the Body section.
    fs::path scriptFile(const std::string& name) const { return engineRoot / "GameScripts" / (name + ".cpp"); }
    // The file is new or changed since the scripts were built.
    bool needsBuild(const std::string& name) const {
        std::error_code ec;
        auto changedAt = fs::last_write_time(scriptFile(name), ec);
        if (ec)
            return false;
        return !findComponent(name) || changedAt > scriptsBuilt;
    }
    const std::vector<editors::Editor> codeEditors = editors::find();
    // The program that opens scripts. Empty: the one that Windows has for .cpp files.
    fs::path codeEditor = [this] {
        const auto text = fs::exists(engineRoot / "Studio.editor") ? readText(engineRoot / "Studio.editor") : std::string();
        return fs::path(text.substr(0, text.find_first_of("\r\n")));
    }();
    std::string editorName(const fs::path& program) const {
        if (program.empty())
            return "Windows default";
        auto it = std::find_if(codeEditors.begin(), codeEditors.end(), [&](auto& e) { return e.program == program; });
        return it == codeEditors.end() ? program.stem().string() : it->name;
    }
    void setCodeEditor(const fs::path& program) {
        codeEditor = program;
        if (!(std::ofstream(engineRoot / "Studio.editor") << program.string() << '\n'))
            message = "Could not save Studio.editor";
    }
    // The programs to choose from, in an open menu or list.
    std::optional<fs::path> editorItems(bool marks) {
        std::optional<fs::path> out;
        auto item = [&](const fs::path& program) {
            if (ui::MenuItem(editorName(program).c_str(), nullptr, marks && program == codeEditor))
                out = program;
            check.mark("editor:" + editorName(program));
        };
        item({});
        for (auto& e : codeEditors)
            item(e.program);
        if (!codeEditor.empty() && std::none_of(codeEditors.begin(), codeEditors.end(), [&](auto& e) { return e.program == codeEditor; }))
            item(codeEditor);
        ui::Separator();
        if (ui::MenuItem("Another program..."))
            if (auto file = pickFile("Programs\0*.exe\0"); !file.empty())
                out = file;
        return out;
    }
    void editScript(const std::string& name) { editScript(scriptFile(name), codeEditor); }
    void editScript(const fs::path& path, const fs::path& program) {
        const auto open = [&](const wchar_t* what, const std::wstring& with) {
            return automated || reinterpret_cast<intptr_t>(ShellExecuteW(nullptr, L"open", what, with.empty() ? nullptr : with.c_str(), nullptr, SW_SHOWNORMAL)) > 32;
        };
        if (!program.empty() && fs::exists(program)) {
            const auto with = editors::arguments(program, engineRoot, path);
            if (open(program.c_str(), with))
                return info("scripts", "Opened with {}: {}", editorName(program), fs::path(with).string());
        }
        if (!program.empty())
            message = "Could not start " + editorName(program) + ". Choose another program in Editor settings.";
        if (!open(path.c_str(), {}))
            open(L"notepad.exe", L"\"" + path.wstring() + L"\""); // No program for .cpp files.
    }
    void scriptItems(const fs::path& path) { // Of a menu.
        if (ui::MenuItem("Edit script"))
            editScript(path, codeEditor);
        if (Menu menu("Open with", Menu::Inside); menu)
            if (auto program = editorItems(false))
                editScript(path, *program);
    }
    void saveItem(const std::string& name) { // Of a menu.
        if (ui::MenuItem("Save to collector..."))
            attempt([&] { askToSave(name); });
        check.mark("save to collector...");
    }
    static void freeForPlayer(Object& o, const ComponentType* type) {
        if (type && type->player) // The player has a body of its own.
            o.body = Body::None, o.trigger = false;
    }
    // Adds the component to every selected object that can have it.
    void addComponent(const std::string& type) {
        auto next = level;
        int n = 0;
        std::string reason = "Select an object first";
        for (int i : selection) {
            if (i < 0 || i >= int(next.objects.size()))
                continue;
            auto& o = next.objects[i];
            Component c{type, {}};
            auto* known = findComponent(type);
            const auto before = o;
            freeForPlayer(o, known);
            if (o.role != GameRole::None)
                reason = "Gameplay objects cannot have components";
            else if (o.components.size() >= 8)
                reason = "An object can have 8 components";
            else if (auto problem = known ? componentProblem(o, c) : ""; !problem.empty())
                reason = problem;
            else {
                o.components.push_back(c), n++;
                continue;
            }
            o = before;
        }
        if (!n)
            throw std::runtime_error(reason);
        removeInvalidJoints(next); // To a body that is gone now.
        next.validate();
        history(level);
        level = std::move(next);
        message = std::format("Added {} to {} object{}", type, n, n == 1 ? "" : "s");
    }
    // Scripts panel: ready-made behaviour to drop on an object in the 3D view or in the Hierarchy.
    bool scriptsOpen = false;
    char scriptQuery[41]{};
    static std::optional<std::string> droppedScript(bool accept) {
        auto* p = accept ? ui::AcceptDragDropPayload("STUDIO_SCRIPT") : ui::GetDragDropPayload();
        if (!p || !p->IsDataType("STUDIO_SCRIPT"))
            return {};
        return std::string(static_cast<const char*>(p->Data), size_t(p->DataSize));
    }
    void addScript(int object, const std::string& type) {
        if (!selection.contains(object))
            select(object);
        addComponent(type);
        message = type + " on " + level.objects[object].name;
        takeScript(type);
    }
    // A row of a list of scripts. Drag it to an object, or double-click it. room: for a button at its right end.
    void scriptRow(const std::string& name, const std::string& help, const char* picture, unsigned color, float room) {
        const float s = scaleFactor(), size = ui::GetFontSize() * 11 / 13, left = 36 * s, right = ui::GetContentRegionAvail().x - room - 6 * s;
        const float high = ui::GetFont()->CalcTextSizeA(size, FLT_MAX, right - left, help.c_str()).y + ui::GetTextLineHeight() + 14 * s;
        ui::SetNextItemAllowOverlap();
        ui::Selectable("##script", false, ImGuiSelectableFlags_AllowDoubleClick, {0, high});
        check.mark("script:" + name);
        const auto a = ui::GetItemRectMin();
        auto* d = ui::GetWindowDrawList();
        icon(d, {a.x + 18 * s, a.y + 6 * s + ui::GetTextLineHeight() / 2}, picture, ui::GetColorU32(rgb(color)), 15 * s);
        d->AddText(strong, ui::GetFontSize(), {a.x + left, a.y + 6 * s}, ui::GetColorU32(ImGuiCol_Text), name.c_str());
        d->AddText(nullptr, size, {a.x + left, a.y + 8 * s + ui::GetTextLineHeight()}, ui::GetColorU32(ImGuiCol_TextDisabled), help.c_str(), nullptr, right - left);
        if (!sim && ui::IsItemHovered() && ui::IsMouseDoubleClicked(0))
            attempt([&] { addComponent(name), takeScript(name); });
        if (!sim && ui::BeginDragDropSource()) {
            ui::SetDragDropPayload("STUDIO_SCRIPT", name.data(), name.size());
            ui::Text("%s", name.c_str());
            ui::EndDragDropSource();
        }
    }
    void scriptPanel() {
        if (!scriptsOpen)
            return;
        const float s = scaleFactor();
        openBeside("Inspector");
        ui::SetNextWindowSize({304 * s, 520 * s}, ImGuiCond_FirstUseEver);
        if (ui::Begin("Scripts", &scriptsOpen)) {
            ui::SetNextItemWidth(-1);
            searchBox("##find script", "Find script...", scriptQuery, sizeof(scriptQuery));
            hint("Drag one to an object, or double-click to add it to the selection.");
            ui::BeginChild("list");
            auto list = [&](const char* title, bool files) {
                if (!section(title, true))
                    return;
                bool any = false;
                for (auto& t : componentTypes()) {
                    if (fs::exists(scriptFile(t.name)) != files)
                        continue;
                    if (!matches(t.name + " " + t.help, scriptQuery))
                        continue;
                    ui::PushID(t.name.c_str());
                    any = true;
                    scriptRow(t.name, t.help, files ? "script" : "cube", files ? 0xffcb76 : 0x63e1cf, files ? ui::GetFrameHeight() : 0);
                    if (files)
                        ui::OpenPopupOnItemClick("script menu", ImGuiPopupFlags_MouseButtonRight);
                    if (Menu menu("script menu", Menu::Mouse); menu) {
                        scriptItems(scriptFile(t.name));
                        saveItem(t.name);
                    }
                    if (files) {
                        rowItem(-ui::GetFrameHeight());
                        if (button("##edit", "file"))
                            editScript(t.name);
                        ui::SetItemTooltip("Edit script with %s", editorName(codeEditor).c_str());
                    }
                    ui::PopID();
                }
                if (!any)
                    hint(scriptQuery[0] ? "No script matches." : "Make one with New script in Add component.");
                if (files) {
                    ui::BeginDisabled(scriptBuild);
                    if (button(scriptBuild ? "Building..." : "Build scripts", "wrench", Look::Filled, ui::GetContentRegionAvail().x / s))
                        attempt([&] { buildScripts(); });
                    ui::EndDisabled();
                    check.mark("build scripts");
                }
            };
            list("Yours", true);
            list("Built in", false);
            ui::EndChild();
        }
        ui::End();
    }
    void newScript(const std::string& name) {
        auto path = scriptFile(name);
        if (!validComponentName(name) || std::isdigit(uint8_t(name[0])))
            throw std::runtime_error("Use letters, digits and underscores, and start with a letter");
        if (findComponent(name) || fs::exists(path))
            throw std::runtime_error("There is already a component named " + name);
        auto text = scriptTemplate(name);
        addComponent(name); // First: without an object for it, no file is made.
        fs::create_directories(path.parent_path());
        std::ofstream out(path);
        if (!(out << text) || !out.flush())
            throw std::runtime_error("Cannot write " + path.string());
        message = "Made script " + name + (buildOnSave ? ". It builds now." : ". Build scripts to run it.");
        info("scripts", "Made {}", path.string());
        editScript(name);
    }
    void unloadScripts() {
        keepComponents(builtInTypes); // First: their code is in the file.
        for (auto& [name, own] : ownTools)
            own.code.reset(), own.error.clear();
        forgetTools();
        if (scriptCode)
            profileFrame(), FreeLibrary(std::exchange(scriptCode, nullptr)); // First: names of its scopes are in the file.
        std::error_code ec;
        fs::remove(scriptCopy, ec);
    }
    void loadScripts() {
        auto from = engineRoot / "build/GameScripts.dll";
        if (!fs::exists(from))
            from = launch::program().parent_path() / "build/GameScripts.dll";
        if (!fs::exists(from)) {
            warn("scripts", "Your scripts are not built. Select Tools > Scripts > Build scripts.");
            return;
        }
        static int count = 0;
        auto copy = fs::temp_directory_path() / std::format("AQUA-scripts-{}-{}.dll", GetCurrentProcessId(), count++);
        fs::copy_file(from, copy, fs::copy_options::overwrite_existing);
        unloadScripts();
        scriptCopy = copy, scriptsBuilt = fs::last_write_time(from);
        scriptCode = LoadLibraryW(copy.c_str()); // Each Script in it registers its type.
        if (!scriptCode)
            throw std::runtime_error(std::format("Cannot load the scripts (error {}). Close AQUA and run Scripts/BuildStudio.cmd.", GetLastError()));
        for (auto* list : {&scriptProblems(), &toolProblems()})
            for (auto& problem : *list)
                error("scripts", "{}", problem);
    }
    fs::path scriptLog() const { return engineRoot / "build/scripts.log"; }
    void buildScripts() {
        if (scriptBuild)
            return;
        scriptsBuildAt = 0;
        auto tool = engineRoot / "Scripts" / "BuildScripts.cmd";
        if (!fs::exists(tool))
            throw std::runtime_error("Missing " + tool.string());
        if (WaitForSingleObject(scriptTurn, 0) == WAIT_TIMEOUT) {
            scriptsBuildAt = ui::GetTime() + 1;
            message = "Another AQUA builds the scripts now.";
            return;
        }
        wchar_t shell[MAX_PATH]{};
        GetSystemDirectoryW(shell, MAX_PATH);
        auto program = fs::path(shell) / "cmd.exe";
        auto line = std::format(L"\"{}\" /d /s /c \"\"{}\" > \"{}\" 2>&1 < nul\"", program.wstring(), tool.wstring(), scriptLog().wstring());
        STARTUPINFOW start{sizeof(start)};
        PROCESS_INFORMATION process{};
        if (!CreateProcessW(program.c_str(), line.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, engineRoot.c_str(), &start, &process)) {
            ReleaseMutex(scriptTurn);
            throw std::runtime_error("Cannot start " + tool.string());
        }
        CloseHandle(process.hThread);
        scriptBuild = process.hProcess;
        message = "Building scripts. You can go on.";
    }
    void setBuildOnSave(bool on) {
        buildOnSave = on, scriptsBuildAt = 0;
        if (!(std::ofstream(engineRoot / "Studio.scripts") << on << '\n'))
            message = "Could not save Studio.scripts";
    }
    void watchScripts() { // Builds when a script file was saved.
        const double now = ui::GetTime();
        if (!buildOnSave || now < scriptsLookAt || (automated && !fs::exists(engineRoot / "Studio.scripts")))
            return;
        scriptsLookAt = now + .5;
        std::map<std::string, fs::file_time_type> times;
        std::error_code ec;
        for (fs::recursive_directory_iterator it(engineRoot / "GameScripts", ec), end; !ec && it != end; it.increment(ec)) // Also those in Tools.
            if (const auto ext = it->path().extension(); ext == ".cpp" || ext == ".hpp") {
                std::error_code gone;
                times[it->path().string()] = it->last_write_time(gone);
            }
        if (ec && fs::exists(engineRoot / "GameScripts")) // Not readable now is not the same as no scripts.
            return;
        if (!scriptTimes)
            scriptTimes = std::move(times);
        else if (times != *scriptTimes)
            scriptTimes = std::move(times), scriptsBuildAt = now + .7; // An editor can save more than one file.
        else if (scriptsBuildAt && now >= scriptsBuildAt && !scriptBuild)
            attempt([&] { buildScripts(); });
    }
    // The game goes on where it is, with the new scripts: as for a saved game, each component begins with what its save() gave.
    void reloadPlaying() {
        const auto here = playFile;
        rememberHome();
        auto next = here.empty() ? playHome->level : Level::load(here);
        auto state = progressOf(here.empty() ? fs::weakly_canonical(fs::absolute(file)).string() : here, playOwn, *sim, *parts, regions ? &*regions : nullptr);
        addCopies(next, state);
        auto kept = parts->kept();
        std::optional<Vec3> feet;
        if (walker)
            feet = walker->feet();
        walker.reset(), flatWalker.reset(), regions.reset(), sounds.reset(), parts.reset();
        attempt([&] { loadScripts(); });
        level = std::move(next), frameStart = level;
        gpu->request(level, jobs);
        startSim(std::move(kept), feet, &state);
        playFile = here;
        if (feet && level.plane != Plane::None)
            flatWalker.emplace(level), flatWalker->enter(walker, *sim, *feet);
        else if (feet)
            walker.emplace(*sim, *feet);
    }
    // Once each frame: loads the scripts after a build, also during play.
    void followScripts() {
        watchScripts();
        if (scriptBuild && WaitForSingleObject(scriptBuild, 0) == WAIT_OBJECT_0) {
            DWORD code = 1;
            GetExitCodeProcess(scriptBuild, &code);
            CloseHandle(std::exchange(scriptBuild, nullptr));
            ReleaseMutex(scriptTurn);
            scriptsReady = code == 0;
            if (!scriptsReady) {
                message = "The scripts have an error. See the console. The last build still runs.";
                std::ifstream in(scriptLog());
                int errors = 0;
                for (std::string text; std::getline(in, text) && errors < 10;)
                    if (text.find("error C") != text.npos || text.find("error LNK") != text.npos) {
                        error("scripts", "{}", text.substr(0, 500)), errors++;
                        rebuildAsked |= text.find("AQUA.exe") != text.npos; // The engine changed too, and Windows does not replace a program that runs.
                    }
                if (!errors)
                    error("scripts", "The build failed. See {}", scriptLog().string());
            }
        }
        if (scriptsReady && (!sim || (parts && !course && !tactical))) {
            scriptsReady = false;
            attempt([&] {
                sim ? reloadPlaying() : loadScripts();
                message = sim ? "Scripts loaded. The game goes on." : "Scripts loaded";
                info("scripts", "Loaded {} scripts", componentTypes().size() - builtInTypes);
            });
        }
    }
    // Saves, closes AQUA, and starts the script that builds it and opens it again.
    void rebuildStudio() {
        auto tool = engineRoot / "Scripts" / "RebuildStudio.cmd";
        if (automated || sim)
            throw std::runtime_error("Stop the simulation first");
        if (!fs::exists(tool))
            throw std::runtime_error("Missing " + tool.string());
        for (int i = 0; i < int(scenes.size()); i++)
            if (i != active && scenes[i].dirty())
                throw std::runtime_error("Save or close this tab first: " + fs::path(scenes[i].file).filename().string());
        if (!settleSettings())
            return;
        if (dirty())
            save(file);
        auto args = std::to_wstring(GetCurrentProcessId()) + L" \"" + fs::absolute(file).wstring() + L"\"";
        if (project)
            args += L" \"" + project->folder.wstring() + L"\"";
        if (reinterpret_cast<intptr_t>(ShellExecuteW(nullptr, L"open", tool.wstring().c_str(), args.c_str(), engineRoot.wstring().c_str(), SW_SHOWNORMAL)) <= 32)
            throw std::runtime_error("Cannot start " + tool.string());
        quitting = true;
    }
    void rebuildDialog() {
        if (std::exchange(rebuildAsked, false))
            ui::OpenPopup("Build AQUA");
        Dialog dialog("Build AQUA", strong);
        if (!dialog)
            return;
        ui::TextWrapped("The engine changed too, and AQUA cannot replace itself while it runs. AQUA saves the scene and closes. A window shows the build. Then AQUA opens again with the same scene.");
        ui::Spacing();
        const int answer = dialog.answers(*this, {{"Cancel", "keep scripts"}, {"Build and reopen", "build and reopen", Look::Primary}});
        if (answer < 0)
            return;
        ui::CloseCurrentPopup();
        if (answer)
            attempt([&] { rebuildStudio(); });
    }
    struct RigNames {
        std::vector<std::string> clips, shapes, bones;
    };
    std::map<std::string, RigNames> rigNames; // By file.
    const RigNames* rigBelow(int object) {
        for (int i = object; i < int(level.objects.size()); i++)
            for (int k = i; k >= 0 && isRigModel(level.objects[i].model); k = level.objects[k].parent)
                if (k == object) {
                    auto [names, fresh] = rigNames.try_emplace(level.objects[i].model.substr(0, level.objects[i].model.rfind('#')));
                    if (fresh)
                        try {
                            auto rig = Rig::load(names->first); // Outside the loop, which would not keep it.
                            for (auto& clip : rig->clips)
                                names->second.clips.push_back(clip.name);
                            std::copy_if(rig->names.begin(), rig->names.end(), std::back_inserter(names->second.bones), [](auto& n) { return !n.empty(); });
                            for (auto& node : rig->shapes)
                                for (auto& shape : node)
                                    if (auto& all = names->second.shapes; std::find(all.begin(), all.end(), shape) == all.end())
                                        all.push_back(shape);
                        } catch (const std::exception& e) {
                            error("studio", "{}", e.what());
                        }
                    return &names->second;
                }
        return nullptr;
    }
    void borrowFor(int object, const std::string& from) { // Of the character in or below it.
        for (int i = object; i < int(level.objects.size()); i++)
            for (int k = i; k >= 0 && isRigModel(level.objects[size_t(i)].model); k = level.objects[size_t(k)].parent)
                if (k == object) {
                    auto& model = level.objects[size_t(i)].model;
                    const auto count = borrowClips(model.substr(0, model.rfind('#')), from);
                    rigNames.clear(), animations.emplace();
                    message = std::format("{} clips from {}", count, fs::path(from).filename().string());
                    info("studio", "{}", message);
                    return;
                }
        throw std::runtime_error("Select an imported character first");
    }
    const std::vector<std::string>* clipsBelow(int object) {
        auto* names = rigBelow(object);
        return names ? &names->clips : nullptr;
    }
    std::vector<std::string> fileChoices; // While the list is open.
    char objectQuery[64]{};
    static std::string fileWord(const std::string& types) { return types.find('.', 1) == types.npos ? types.substr(1) : "sound"; }
    void findFiles(const std::string& types) { // Of the project. types: such as ".wav.mp3".
        fileChoices.clear();
        std::error_code ec;
        int visited = 0;
        for (fs::recursive_directory_iterator it(filesBase(), fs::directory_options::skip_permission_denied, ec), end; !ec && it != end && ++visited < 20000; it.increment(ec))
            if (it->path().filename().string().starts_with("."))
                it.disable_recursion_pending();
            else if (auto type = extension(it->path().string()); !type.empty() && (types + ".").find(type + ".") != std::string::npos)
                fileChoices.push_back(it->path().lexically_normal().string());
        std::sort(fileChoices.begin(), fileChoices.end());
    }
    fs::path filesBase() const { return project ? project->folder : fs::absolute(file).parent_path(); }
    void addWords(Component& c) {
        auto words = wordsOf(level); // Throws before anything changes.
        for (auto& w : menuWords())
            words.push_back(std::move(w));
        const bool fresh = c.file.empty();
        const auto path = fresh ? newAsset("Languages", "Words", ".csv") : c.file;
        WordTable table;
        if (fresh) {
            wchar_t sign[8]{}; // Of Windows: Excel splits the columns only there.
            GetLocaleInfoEx(LOCALE_NAME_USER_DEFAULT, LOCALE_SLIST, sign, 8);
            table.between = sign[0] == L';' ? ';' : ',';
            table.rows[0].push_back("Language 1");
        } else
            table = WordTable::load(path);
        const auto count = table.add(words);
        table.save(path);
        if (fresh)
            history(level), c.file = path;
        message = std::to_string(count) + " new texts in " + fs::path(path).filename().string();
    }
    std::string scatterNow() {
        auto old = level;
        int at = selected;
        const auto count = scatter(level, at);
        history(std::move(old));
        select(at);
        gpu->request(level, jobs);
        return message = std::format("{} things", count);
    }
    std::string drawFlow() { // Always a new picture: the old one can be painted by hand.
        if (selected < 0)
            throw std::runtime_error("Select an object with Water");
        auto& parts = level.objects.at(size_t(selected)).components;
        const auto water = std::ranges::find(parts, "Water", &Component::type);
        if (water == parts.end())
            throw std::runtime_error("Select an object with Water");
        const auto picture = flowAround(level, size_t(selected), valueOf(*water, "turn", 0) * pi / 180);
        const auto path = newAsset("Pictures", "Flow", ".png");
        savePng(picture, path);
        history(level);
        water->file = path;
        if (valueOf(*water, "flow", 0) <= 0)
            water->values["flow"] = 1;
        gpu->request(level, jobs);
        return message = "The water flows by " + fs::path(path).filename().string();
    }
    void componentText(Component& c, float label) {
        ui::PushID("text");
        ui::AlignTextToFramePadding();
        ui::TextDisabled("%s", c.type == "Slider" || c.type == "Entry" ? "name" : c.type == "Shape" || c.type == "Lips" ? "shape" : c.type == "Clip" || c.type == "BoneLimit" || c.type == "BoneFollow" ? "bone" : c.type == "Agent" ? "goal" : "text");
        rowLabel = {ui::GetItemRectMin(), ui::GetItemRectMax()};
        ui::SameLine(label);
        ui::SetNextItemWidth(-1);
        if (c.type == "Shape" || c.type == "Lips" || c.type == "Clip" || c.type == "BoneLimit" || c.type == "BoneFollow") {
            const bool shape = c.type == "Shape" || c.type == "Lips", whole = c.type == "Clip";
            const char* none = whole ? "Whole body" : c.type == "Lips" ? "By its name" : "Choose...";
            if (ui::BeginCombo("##value", c.text.empty() ? none : c.text.c_str())) {
                auto* names = rigBelow(selected);
                for (int k = selected; c.type == "BoneFollow" && !names && k >= 0; k = level.objects[size_t(k)].parent)
                    names = rigBelow(k);
                auto choices = !names ? std::vector<std::string>{} : shape ? names->shapes : names->bones;
                if (whole || c.type == "Lips")
                    choices.insert(choices.begin(), "");
                if (choices.empty())
                    ui::TextDisabled(shape ? "The model has no shapes (morph targets)" : "The model has no bones");
                for (auto& name : choices) {
                    if (ui::Selectable(name.empty() ? none : name.c_str(), name == c.text) && name != c.text) {
                        history(level);
                        c.text = name;
                    }
                    check.mark((shape ? "shape " : "bone ") + name);
                }
                ui::EndCombo();
            }
            check.mark("text " + c.type);
            if (whole)
                ui::SetItemTooltip("Only this bone and those below it, such as an arm. The rest of the body goes on.");
            ui::PopID();
            return;
        }
        char text[1001];
        snprintf(text, sizeof(text), "%s", c.text.c_str());
        const float lines = 1 + float(std::min<ptrdiff_t>(std::count(c.text.begin(), c.text.end(), '\n'), 4));
        sharedComponent(c, std::string{}, 0, [](auto& x) { return x.text; }, [](auto& x, auto& v) { x.text = std::get<std::string>(v); });
        if (c.type == "Slider" || c.type == "Entry" || c.type == "Agent" || c.type == "Press" ? ui::InputText("##value", text, sizeof(text))
                               : ui::InputTextMultiline("##value", text, sizeof(text), {-1, lines * ui::GetTextLineHeight() + 2 * ui::GetStyle().FramePadding.y}, ImGuiInputTextFlags_CtrlEnterForNewLine))
            c.text = text;
        changed();
        check.mark("text " + c.type);
        ui::SetItemTooltip(c.type == "Agent" ? "The name of an object, or player" : c.type == "Press" ? "What the key does, such as Open the door. The player sees it near the object, after the name of the key." : c.type == "Slider" ? "The kept number that it changes, such as setting.sound" : c.type == "Image" ? "What the picture shows, for players who hear the menus. It does not show. Empty: it is only for the eye" : c.type != "Text" && c.type != "Button" && c.type != "Toggle" ? findComponent(c.type)->help.c_str() : "{coins} shows the kept number coins. Ctrl+Enter begins a line.");
        ui::PopID();
    }
    void componentFile(Component& c, const std::string& type, float label) {
        ui::PushID("file");
        ui::AlignTextToFramePadding();
        ui::TextDisabled("%s", c.type == "Water" ? "flow map" : fileWord(type).c_str());
        rowLabel = {ui::GetItemRectMin(), ui::GetItemRectMax()};
        ui::SameLine(label);
        ui::SetNextItemWidth(-1);
        const bool mixed = sharedComponent(c, std::string{}, fieldList | fieldPath, [](auto& x) { return x.file; }, [](auto& x, auto& v) { x.file = std::get<std::string>(v); });
        if (ui::BeginCombo("##file", mixed ? "-" : c.file.empty() ? "Choose..." : fs::path(c.file).filename().string().c_str())) {
            const auto base = filesBase();
            if (ui::IsWindowAppearing())
                findFiles(type);
            for (auto& name : Effect::ready())
                if (type == ".effect" && ui::Selectable((name + " of the engine").c_str(), c.file == "@" + name)) {
                    history(level);
                    c.file = "@" + name;
                }
            for (auto& path : fileChoices)
                if (ui::Selectable(fs::path(path).lexically_relative(base).generic_string().c_str(), path == c.file) && path != c.file) {
                    history(level);
                    c.file = path;
                }
            ui::EndCombo();
        }
        fieldDone();
        if (!c.file.empty())
            ui::SetItemTooltip("%s", c.file.c_str());
        ui::PopID();
    }
    void componentColor(Component& c, const ComponentType::Field* f, float label) { // Three fields: red, green and blue.
        float v[3];
        for (int k = 0; k < 3; k++) {
            auto it = c.values.find(f[k].name);
            v[k] = it == c.values.end() ? f[k].value : it->second;
        }
        ui::PushID(f->name.c_str());
        ui::AlignTextToFramePadding();
        ui::TextDisabled("%s", f->name == "red" ? "color" : (f->name.substr(0, f->name.size() - 3) + "color").c_str());
        rowLabel = {ui::GetItemRectMin(), ui::GetItemRectMax()};
        ui::SameLine(label);
        ui::SetNextItemWidth(-1);
        const std::array names{f[0].name, f[1].name, f[2].name};
        const std::array plain{f[0].value, f[1].value, f[2].value};
        sharedComponent(c, Color{plain[0], plain[1], plain[2]}, 0,
                        [names, plain](auto& x) { return Color{valueOf(x, names[0].c_str(), plain[0]), valueOf(x, names[1].c_str(), plain[1]), valueOf(x, names[2].c_str(), plain[2])}; },
                        [names](auto& x, auto& v) {
                            const auto color = std::get<Color>(v);
                            x.values[names[0]] = color.r, x.values[names[1]] = color.g, x.values[names[2]] = color.b;
                        });
        if (ui::ColorEdit3("##value", v, ImGuiColorEditFlags_NoInputs))
            for (int k = 0; k < 3; k++)
                c.values[f[k].name] = v[k];
        check.mark("color " + f->name);
        changed();
        if (!f->help.empty())
            ui::SetItemTooltip("%s", f->help.c_str());
        ui::PopID();
    }
    // The particles of the selected object while nothing plays.
    std::vector<std::pair<Component, Emitter>> emitters;
    int previewed = -1;
    struct ShownEffect { // Of the selected object, the same way.
        Component of;
        fs::file_time_type time;
        EffectPlayer player;
    };
    std::vector<ShownEffect> shownEffects;
    int effectsOf = -1;
    std::unique_ptr<Physics> solids; // What stops solid ones.
    size_t solidsOf = 0;             // See bodiesNow.
    EffectPlayer playerOf(const Component& c) { return EffectPlayer(std::make_shared<const Effect>(Effect::of(c.file)), unsigned(selected), valueOf(c, "size", 1), level.objects[selected].model); }
    bool showEffects() { // True when one needs the ground.
        std::vector<const Component*> now;
        if (!sim && selected >= 0 && selected < int(level.objects.size()))
            for (auto& c : level.objects[selected].components)
                if (c.type == "Effect" && !c.file.empty())
                    now.push_back(&c);
        std::error_code none;
        auto same = [&](auto* c, auto& e) { return *c == e.of && fs::last_write_time(c->file, none) == e.time; };
        if (std::exchange(effectsOf, selected) != selected || !std::equal(now.begin(), now.end(), shownEffects.begin(), shownEffects.end(), same)) {
            shownEffects.clear();
            for (auto* c : now)
                try {
                    shownEffects.push_back({*c, fs::last_write_time(c->file, none), playerOf(*c)});
                } catch (const std::exception&) { // It says so when it plays.
                }
        }
        return !shownEffects.empty();
    }
    void showParticles(std::span<const Matrix> poses) {
        if (parts)
            return emitters.clear(), shownEffects.clear(), gpu->particles(lookStep ? std::vector<Particles>{} : parts->particles()); // Those of the past are not kept.
        std::vector<Component> now;
        if (!sim && selected < int(level.objects.size()))
            for (auto c : level.objects[selected].components)
                if (auto* type = findComponent(c.type); type && c.type == "Particles") {
                    for (auto& f : type->fields)
                        c.values.emplace(f.name, f.value);
                    now.push_back(std::move(c));
                }
        if (std::exchange(previewed, selected) != selected || !std::equal(now.begin(), now.end(), emitters.begin(), emitters.end(), [](auto& a, auto& b) { return a == b.first; })) {
            emitters.clear();
            for (auto& c : now)
                emitters.emplace_back(c, Emitter(c, unsigned(selected)));
        }
        const bool other = showEffects();
        if (!other && std::none_of(now.begin(), now.end(), [](auto& c) { return c.values.at("solid") > 0; }))
            solids.reset(), solidsOf = 0;
        else if (const auto is = bodiesNow(); is != solidsOf && !ui::IsAnyItemActive() && !ui::IsMouseDown(0)) { // Not at each move of a drag.
            solidsOf = is, solids.reset();
            attempt([&] { solids = std::make_unique<Physics>(level); });
        }
        const Emitter::Wall wall = [this](Vec3 from, Vec3 way, float most) -> std::optional<std::pair<Vec3, Vec3>> {
            if (auto hit = solids->raycast(from, way, most, 0xffff, size_t(selected)))
                return std::pair{hit->point, hit->normal};
            return {};
        };
        std::vector<Particles> out;
        for (auto& [c, emitter] : emitters) {
            emitter.step(std::min(ui::GetIO().DeltaTime, .05f), poses[selected], true, solids && c.values.at("solid") > 0 ? wall : nullptr);
            out.push_back(emitter.particles());
        }
        for (auto& e : shownEffects) {
            if (e.player.done()) // Again and again.
                attempt([&] { e.player = playerOf(e.of); });
            e.player.step(std::min(ui::GetIO().DeltaTime, .05f), poses[selected], true, solids ? wall : nullptr);
            e.player.particles(out);
        }
        if (!sim)
            for (size_t i = 0; i < level.objects.size(); i++)
                if (auto* c = level.objects[i].visible && !level.objects[i].joints.empty() ? findComponent(level.objects[i], "Cord") : nullptr)
                    for (auto& j : level.objects[i].joints)
                        if (j.type == BodyJoint::Type::Rope) {
                            const auto p = bx::mul(bx::Vec3{j.anchor.x, j.anchor.y, j.anchor.z}, poses[i].m);
                            const Vec3 at{p.x, p.y, p.z};
                            out.push_back(cord(*c, at, at + j.rope, 0)); // At the start it is as long as the way.
                        }
        gpu->particles(std::move(out));
    }
    void componentValue(Component& c, const ComponentType::Field& f, float label) {
        auto it = c.values.find(f.name);
        float value = it == c.values.end() ? f.value : it->second;
        ui::PushID(f.name.c_str());
        findRow(f.name);
        ui::AlignTextToFramePadding();
        ui::TextDisabled("%s", f.name.c_str());
        rowLabel = {ui::GetItemRectMin(), ui::GetItemRectMax()};
        if (!f.help.empty())
            ui::SetItemTooltip("%s", f.help.c_str());
        ui::SameLine(label);
        using Kind = ComponentType::Field::Kind;
        if (f.kind >= Kind::Object) {
            auto old = c.words.find(f.name);
            const std::string now = old == c.words.end() ? f.words : old->second;
            ui::SetNextItemWidth(-1);
            auto word = [&](int how) {
                return sharedComponent(c, f.words, how, [name = f.name, plain = f.words](auto& x) {
                    auto it = x.words.find(name);
                    return it == x.words.end() ? plain : it->second;
                }, [name = f.name](auto& x, auto& v) { x.words[name] = std::get<std::string>(v); });
            };
            if (f.kind == Kind::Words) {
                char text[1001];
                snprintf(text, sizeof(text), "%s", now.c_str());
                word(0);
                if (ui::InputText("##value", text, sizeof(text)))
                    c.words[f.name] = text;
                changed();
            } else {
                auto chosenName = now;
                if (objectChoice(chosenName, word(fieldList)))
                    history(level), c.words[f.name] = chosenName;
                fieldDone();
            }
            check.mark("value " + f.name);
            if (!f.help.empty())
                ui::SetItemTooltip("%s", f.help.c_str());
            ui::PopID();
            return;
        }
        if (f.kind == Kind::Color) {
            const Color from{unsigned(value)};
            sharedComponent(c, Color{unsigned(f.value)}, 0, [name = f.name, plain = f.value](auto& x) { return Color{unsigned(valueOf(x, name.c_str(), plain))}; },
                            [name = f.name](auto& x, auto& v) {
                                const auto k = std::get<Color>(v);
                                x.values[name] = float(uint32_t(std::lround(k.r * 255)) << 16 | uint32_t(std::lround(k.g * 255)) << 8 | uint32_t(std::lround(k.b * 255)));
                            });
            float v[]{from.r, from.g, from.b};
            ui::SetNextItemWidth(-1);
            if (ui::ColorEdit3("##value", v, ImGuiColorEditFlags_NoInputs))
                c.values[f.name] = float(uint32_t(std::lround(v[0] * 255)) << 16 | uint32_t(std::lround(v[1] * 255)) << 8 | uint32_t(std::lround(v[2] * 255)));
            changed();
            check.mark("value " + f.name);
            if (!f.help.empty())
                ui::SetItemTooltip("%s", f.help.c_str());
            ui::PopID();
            return;
        }
        bool edited;
        const bool isClip = f.name == "clip" || (c.type == "Animate" && f.name == "other") || (c.type == "Walk" && f.whole && f.high == 255);
        auto* clips = isClip ? clipsBelow(selected) : nullptr;
        const bool list = clips && !clips->empty(), yes = !list && f.whole && f.low == 0 && f.high == 1;
        const bool mixed = sharedComponent(c, yes ? FieldValue(f.value > 0) : FieldValue(f.value), list ? fieldList : 0,
                                           [name = f.name, plain = f.value, yes](auto& x) {
                                               const float v = valueOf(x, name.c_str(), plain);
                                               return yes ? FieldValue(v > 0) : FieldValue(v);
                                           },
                                           [name = f.name, yes, whole = f.whole](auto& x, auto& v) {
                                               x.values[name] = yes ? float(std::get<bool>(v)) : whole ? std::round(std::get<float>(v)) : std::get<float>(v);
                                           }, f.low, f.high);
        if (list) {
            int chosen = int(value);
            ui::SetNextItemWidth(-1);
            edited = false;
            if (ui::BeginCombo("##value", mixed ? "-" : chosen < 0 ? "None" : chosen < int(clips->size()) ? (*clips)[chosen].c_str() : "Missing clip")) {
                for (int i = int(f.low); i < int(clips->size()); i++) {
                    ui::PushID(i);
                    if (ui::Selectable(i < 0 ? "None" : (*clips)[i].c_str(), i == chosen) && i != chosen) {
                        history(level);
                        c.values[f.name] = float(i);
                    }
                    ui::PopID();
                }
                ui::EndCombo();
            }
        } else if (yes) {
            bool on = value > 0;
            edited = tick("##value", &on);
            value = on;
        } else if (f.choices) {
            int chosen = int(value);
            ui::SetNextItemWidth(-1);
            edited = ui::Combo("##value", &chosen, f.choices);
            value = float(chosen);
        } else {
            ui::SetNextItemWidth(-1);
            edited = ui::DragFloat("##value", &value, f.whole ? .1f : (f.high - f.low) > 1000 ? 1.f : .05f, f.low, f.high, f.whole ? "%.0f" : "%.2f",
                                   ImGuiSliderFlags_AlwaysClamp);
        }
        if (edited)
            c.values[f.name] = f.whole ? std::round(value) : value;
        changed();
        if (!f.help.empty())
            ui::SetItemTooltip("%s", f.help.c_str());
        check.mark("value " + f.name);
        ui::PopID();
    }
    static constexpr const char* soundStarts[]{"play", "touch", "channel", "script"}; // As SoundSource::Start.
    void setSound(const std::string& path) { // On the selected objects. Keeps their other settings.
        if (level.objects.empty())
            throw std::runtime_error("Select an object before adding a sound");
        loadSound(path); // Refuses what it cannot play.
        auto next = level;
        for (int i : chosen())
            next.objects.at(i).sound.file = path;
        history(level);
        level = std::move(next);
        message = "Sound " + fs::path(path).filename().string();
    }
    void soundFields() {
        auto& s = level.objects[selected].sound;
        if (s.file.empty() || !section("Sound", true))
            return;
        ui::PushID("sound");
        std::string file = s.file; // set after the widgets, because it replaces the level.
        bool remove = false, pick = ui::Button("File...");
        if (ui::BeginDragDropTarget()) {
            auto asset = droppedAsset(true);
            ui::EndDragDropTarget();
            if (asset && assetFolder(*asset) == "Audio")
                file = *asset;
        }
        ui::SameLine();
        if (ui::Button(heard && heard->playing() ? "Stop" : "Listen"))
            attempt([&] {
                if (heard && heard->playing()) {
                    heard.reset();
                    return;
                }
                Level one;
                one.objects.emplace_back().sound = s;
                one.objects[0].sound.reach = 0, one.objects[0].sound.loop = false;
                loadSound(s.file); // Says why, when it cannot.
                heard.emplace(one, !automated);
                heard->play(0);
            });
        check.mark("listen");
        ui::SameLine();
        remove = ui::Button("Remove");
        ui::TextWrapped("%s", fs::path(s.file).filename().string().c_str());
        ui::SetItemTooltip("%s", s.file.c_str());
        ui::SetNextItemWidth(-1);
        int start = int(s.start);
        field("Plays");
        if (ui::Combo("##start", &start, "From the start\0When something hits it\0With a channel\0When a script says so\0")) {
            history(level);
            s.start = SoundSource::Start(start);
        }
        if (s.start == SoundSource::Start::Touch && level.objects[selected].body == Body::None)
            ui::TextWrapped("It needs a body or a trigger.");
        if (s.start == SoundSource::Start::Channel) {
            ui::SetNextItemWidth(-1);
            sharedSound(FIELD(channel));
            slider("##channel", &s.channel, 1, 64, "Channel  %d", ImGuiSliderFlags_AlwaysClamp);
            changed();
            ui::SetItemTooltip("A Switch with this number starts it");
        }
        if (s.start != SoundSource::Start::Touch) {
            sharedSound(FIELD(loop));
            tick("Loop", &s.loop);
            changed();
        }
        ui::SetNextItemWidth(-1);
        sharedSound(FIELD(volume));
        slider("##volume", &s.volume, 0, 1, "Volume  %.2f", ImGuiSliderFlags_AlwaysClamp);
        changed();
        ui::SetNextItemWidth(-1);
        sharedSound(FIELD(vary));
        slider("##vary", &s.vary, 0, .5f, s.vary > 0 ? "Pitch varies  %.2f" : "Always the same pitch", ImGuiSliderFlags_AlwaysClamp);
        changed();
        check.mark("vary");
        ui::SetItemTooltip("Each start is a little higher or lower, so that steps and hits do not sound the same.");
        field("Mixer");
        if (int bus = s.bus; ui::Combo("##bus", &bus, "By itself\0Effects\0Music\0Voices\0Surroundings\0"))
            history(level), s.bus = bus;
        check.mark("sound bus");
        ui::SetItemTooltip("The channel of the window Mixer. By itself: %s", soundBusNames[int(busOf(level.objects[selected], SoundSource{s.file, s.start, s.loop, s.channel, s.volume, s.reach}))]);
        bool everywhere = s.reach <= 0;
        if (tick("Same everywhere", &everywhere))
            s.reach = everywhere ? 0.f : 20.f;
        changed();
        ui::SetItemTooltip("For music and wind. Else the sound comes from the object.");
        if (!everywhere) {
            ui::SetNextItemWidth(-1);
            sharedSound(FIELD(reach));
            drag("##reach", &s.reach, .2f, .5f, 10000, "Silent at  %.1f m", ImGuiSliderFlags_AlwaysClamp);
            changed();
        }
        ui::PopID();
        if (pick)
            if (auto chosenFile = pickFile(soundFiles); !chosenFile.empty())
                file = chosenFile;
        if (remove) {
            history(level);
            level.objects[selected].sound = {};
        } else if (file != s.file)
            attempt([&] { setSound(file); });
    }
    void componentFields() {
        auto& o = level.objects[selected];
        std::function<void(std::vector<Component>&)> edit; // After the loop: it changes the list.
        for (size_t k = 0; k < o.components.size(); k++) {
            auto& c = o.components[k];
            auto* type = findComponent(c.type);
            if (!rowQuery.empty() && !matches(c.type, rowQuery.c_str()) && (!type || std::ranges::none_of(type->fields, [](auto& f) { return matches(f.name, rowQuery.c_str()); })))
                continue; // The search looks for something else.
            bool script = fs::exists(scriptFile(c.type));
            ui::PushID(int(k));
            float right = ui::GetCursorPosX() + ui::GetContentRegionAvail().x;
            bool open = section(c.type.c_str(), true, ImGuiTreeNodeFlags_AllowOverlap);
            if (type && !type->help.empty())
                ui::SetItemTooltip("%s", type->help.c_str());
            ui::OpenPopupOnItemClick("component menu", ImGuiPopupFlags_MouseButtonRight);
            if (moreButton("##menu", right))
                ui::OpenPopup("component menu");
            check.mark("menu:" + c.type);
            if (Menu menu("component menu"); menu) {
                if (ui::MenuItem("Reset"))
                    edit = [k](auto& list) { list[k].values.clear(), list[k].words.clear(); };
                if (ui::MenuItem("Copy"))
                    copiedComponent = c;
                if (ui::MenuItem("Paste values", nullptr, false, copiedComponent && copiedComponent->type == c.type))
                    edit = [this, k](auto& list) { list[k] = *copiedComponent; };
                if (ui::MenuItem("Paste as new", nullptr, false, copiedComponent && o.components.size() < 8))
                    edit = [this](auto& list) { list.push_back(*copiedComponent); };
                ui::Separator();
                if (ui::MenuItem("Move up", nullptr, false, k > 0))
                    edit = [k](auto& list) { std::swap(list[k], list[k - 1]); };
                if (ui::MenuItem("Move down", nullptr, false, k + 1 < o.components.size()))
                    edit = [k](auto& list) { std::swap(list[k], list[k + 1]); };
                if (type && !script && ui::MenuItem("Help"))
                    openHelp(c.type, "Components.md");
                check.mark("component help");
                if (script) {
                    scriptItems(scriptFile(c.type));
                    saveItem(c.type);
                }
                ui::Separator();
                if (dangerItem("Remove"))
                    edit = [k](auto& list) { list.erase(list.begin() + k); };
                check.mark("component remove");
            }
            if (open) {
                if (script && needsBuild(c.type)) {
                    ui::TextWrapped(type ? "The script changed after the last build." : "New script. Build it to run it.");
                    ui::BeginDisabled(scriptBuild);
                    if (ui::Button(scriptBuild ? "Building...###build" : "Build scripts###build"))
                        attempt([&] { buildScripts(); });
                    ui::EndDisabled();
                    ui::SameLine();
                    if (ui::Button("Edit"))
                        editScript(c.type);
                } else if (auto problem = componentProblem(o, c); !problem.empty())
                    ui::TextWrapped("%s", problem.c_str());
                else if (controlKind(c.type) && canvasOf(selected) < 0)
                    ui::TextWrapped("Put this object below one with a Canvas to see it.");
                if (type) {
                    float label = 0;
                    for (auto& f : type->fields)
                        label = std::max(label, ui::CalcTextSize(f.name.c_str()).x);
                    if (!type->file.empty())
                        label = std::max(label, ui::CalcTextSize(fileWord(type->file).c_str()).x);
                    label = std::clamp(label + 16 * scaleFactor() + ui::GetCursorPosX(), right * .38f, right * .5f);
                    if (!type->file.empty())
                        componentFile(c, type->file, label);
                    if (type->text)
                        componentText(c, label);
                    if (c.type == "Language") {
                        if (ui::Button("Add the words of this level"))
                            attempt([&] { addWords(c); });
                        check.mark("add words");
                        ui::SetItemTooltip("Puts what the player can read here into the table. Open it with Excel or a text editor,\nname a language in the first row, and write its words below.");
                    }
                    if (c.type == "Road" || c.type == "River") {
                        if (ui::Button(c.type == "River" ? "Dig the bed" : "Level the ground"))
                            attempt([&] { levelRoad(); });
                        check.mark("level the ground");
                        ui::SetItemTooltip("%s", c.type == "River" ? "Brings the terrain below the water, with banks at its sides." : "Brings the terrain to the height of the road. With bridges: not where the ground is far below it.");
                    }
                    if (c.type == "Water") {
                        if (ui::Button("Flow around things"))
                            attempt([&] { drawFlow(); });
                        check.mark("flow around things");
                        ui::SetItemTooltip("Draws a flow map: the current goes into the direction of turn, and around the ground and the things that stand in the water.\nClick it again after you move them.");
                    }
                    if (c.type == "Effect") {
                        const bool own = !c.file.empty() && c.file[0] != '@';
                        if (ui::Button(own ? "Open the Effect window" : c.file.empty() ? "Make a new one" : "Make it your own"))
                            attempt([&, name = c.file.empty() ? c.file : c.file.substr(1)] { own ? openEffect(c.file) : newEffect(name); });
                        check.mark("change effect");
                    }
                    if (c.type == "Cut") {
                        if (ui::Button("Add a hole"))
                            attempt([&] { addHole(); });
                        check.mark("add a hole");
                        ui::SetItemTooltip("A door in the middle of this object. Move it and change its size as any object.");
                    }
                    if ((c.type == "Building" || c.type == "Rooms" || c.type == "Voxels") && valueOf(c, "part", 0) == 0) {
                        if (ui::Button(c.type == "Voxels" ? "Add materials" : c.type == "Rooms" ? "Add floor and ceiling" : "Add roof, glass and floors"))
                            attempt([&] { addBuildingParts(); });
                        check.mark("building parts");
                        ui::SetItemTooltip("Objects inside this one for them, so that each has its own material. They follow the size of this one.");
                    }
                    if (c.type == "HandShape" && valueOf(c, "part", 0) == 0) {
                        if (ui::Button(shaping == selected ? "Done editing" : "Edit shape"))
                            attempt([&] { shaping == selected ? void(shaping = -1) : startShaping(selected); });
                        check.mark("edit shape");
                        ui::SetItemTooltip("Shows the corners, edges and faces of this object in the 3D view, with tools to change them.");
                    }
                    if (c.type == "Animate") {
                        if (ui::Button("Clips of another character..."))
                            if (auto from = pickFile(models); !from.empty())
                                attempt([&] { borrowFor(selected, from); });
                        check.mark("borrow clips");
                        ui::SetItemTooltip("Reads the clips of a file with a person in it, such as from Mixamo, Unreal, Blender or VRM, and fits them to this character.\nThey stay in a file beside it, and appear in the list of clips.");
                    }
                    if (c.type == "Animate" || c.type == "StateGraph" || c.type == "Walk") {
                        if (ui::Button("Make clips by hand"))
                            posesOpen = true;
                        check.mark("make clips");
                    }
                    if (c.type == "Scatter" && valueOf(c, "kind", 0) == 0) {
                        if (ui::Button("Place things"))
                            attempt([&] { scatterNow(); });
                        check.mark("place things");
                        ui::SetItemTooltip("Everything that is in this object goes, and new copies come in its place.\nThose with a body are beside it, with its name in front.");
                    }
                    if (c.type == "Navigation") {
                        tick("Show the walkable floor", &showWalkable);
                        check.mark("show walkable");
                        if (showWalkable && !walkProblem.empty())
                            ui::TextWrapped("%s", walkProblem.c_str());
                    }
                    for (size_t i = 0; i < type->fields.size(); i++)
                        if (i + 2 < type->fields.size() && type->fields[i].name.ends_with("red") && type->fields[i + 2].name.ends_with("blue"))
                            componentColor(c, &type->fields[i], label), i += 2;
                        else
                            componentValue(c, type->fields[i], label);
                    pictureFields(o, c);
                }
            }
            ui::PopID();
        }
        if (edit) {
            auto old = level;
            edit(o.components);
            history(std::move(old));
        }
    }
    void readScriptFiles() {
        scriptFiles.clear();
        std::error_code ec;
        for (auto& e : fs::directory_iterator(engineRoot / "GameScripts", ec))
            if (e.path().extension() == ".cpp" && validComponentName(e.path().stem().string()))
                scriptFiles.push_back(e.path().stem().string());
        std::sort(scriptFiles.begin(), scriptFiles.end());
    }
    void addComponentButton() { // At the bottom of the Inspector, under the fields that scroll.
        ui::Spacing();
        if (button("Add component", "plus", Look::Filled, ui::GetContentRegionAvail().x / scaleFactor())) {
            componentQuery[0] = 0;
            readScriptFiles();
            ui::OpenPopup("Add component list");
        }
        check.mark("add component");
        componentList();
    }
    void componentList() {
        ui::SetNextWindowSize({284 * scaleFactor(), 0});
        if (!ui::BeginPopup("Add component list"))
            return;
        if (ui::IsWindowAppearing())
            ui::SetKeyboardFocusHere();
        ui::SetNextItemWidth(-1);
        bool enter = searchBox("##find component", "Find, or name a new script", componentQuery, sizeof(componentQuery),
                                           ImGuiInputTextFlags_EnterReturnsTrue);
        auto& o = level.objects[selected];
        std::function<void()> pick; // Enter takes the first entry that can be used.
        const char* group = nullptr;
        auto entry = [&](const char* in, const std::string& name, const std::string& help, const std::string& problem, std::function<void()> run) {
            if (!matches(name, componentQuery))
                return;
            if (group != in)
                ui::Spacing(), smallText(group = in);
            bool full = o.components.size() >= 8 && (std::string_view(in) == "Gameplay" || std::string_view(in) == "Scripts" || std::string_view(in) == "New");
            bool chosen = ui::Selectable(name.c_str(), false, problem.empty() && !full ? 0 : ImGuiSelectableFlags_Disabled);
            if (ui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
                ui::SetTooltip("%s%s%s", help.c_str(), problem.empty() ? "" : "\n", problem.c_str());
            if (chosen || (enter && (!pick || name.size() == std::strlen(componentQuery)) && !full && problem.empty() && *componentQuery)) // The exact name wins.
                pick = std::move(run);
        };
        auto body = [&](const char* name, const char* help, Body kind, bool trigger) {
            std::string problem = o.model.empty() && !holdsModel(selected) ? "A group has no shape." : o.parent >= 0 ? "An object with a parent cannot have a body." : o.terrain && (trigger || kind == Body::Dynamic) ? "Terrain can only be static." : "";
            entry("Physics", name, help, problem, [this, kind, trigger] {
                auto next = level;
                auto& target = next.objects.at(selected);
                setBody(target, kind);
                target.trigger = trigger;
                if (trigger && target.collider == Collider::Mesh)
                    target.collider = Collider::Hull; // Triggers cannot use the exact mesh.
                removeInvalidJoints(next);
                next.validate();
                history(level);
                level = std::move(next);
                showBody = true;
            });
        };
        auto isScript = [&](const std::string& name) { return std::binary_search(scriptFiles.begin(), scriptFiles.end(), name); };
        for (bool scripts : {false, true})
            for (auto& t : componentTypes())
                if (isScript(t.name) == scripts)
                    entry(scripts ? "Scripts" : controlKind(t.name) ? "Screens" : "Gameplay", t.name, t.help, componentProblem(o, {t.name, {}}), [this, name = t.name] { addComponent(name); });
        for (auto& name : scriptFiles)
            if (!findComponent(name))
                entry("Scripts", name, "Not built yet", "", [this, name] { addComponent(name); });
        body("Rigid body", "Falls, rolls and gets pushed", Body::Dynamic, false);
        body("Static collider", "Solid and does not move by itself", Body::Fixed, false);
        auto addShape = [&](const char* name, Collider kind, bool trigger) {
            std::string problem = o.model.empty() || o.parent >= 0 || o.terrain || o.role != GameRole::None ? "Select a root model without a course role." :
                o.colliders.size() >= 15 ? "This body already has 16 shapes." : o.trigger && !trigger ? "Turn off Primary trigger first." : "";
            entry("Physics", name, trigger ? "Add an independent pass-through zone" : "Add a solid shape to this body", problem, [this, kind, trigger] {
                auto next = level;
                auto& target = next.objects.at(selected);
                auto part = fittedPart(target, kind);
                part.trigger = trigger;
                if (target.body == Body::None && !trigger) {
                    setBody(target, Body::Fixed);
                    target.collider = kind;
                    target.customShape = part;
                } else
                    target.colliders.push_back(part);
                next.validate();
                history(level);
                level = std::move(next);
                showBody = true;
                editShape(int(level.objects[selected].colliders.size()));
            });
        };
        if (o.body == Body::None)
            body("Trigger", "Notices what enters it, and is not solid", Body::Fixed, true);
        else
            addShape("Trigger", Collider::Sphere, true);
        addShape("Box collider", Collider::Box, false);
        addShape("Sphere collider", Collider::Sphere, false);
        addShape("Capsule collider", Collider::Capsule, false);
        entry("Audio", "Sound", "Plays a sound file from this object", o.sound.file.empty() ? "" : "The object already has a sound. Use a child object for one more.",
              [this] {
                  if (auto file = pickFile(soundFiles); !file.empty())
                      setSound(file);
              });
        std::string name = componentQuery;
        if (validComponentName(name) && !std::isdigit(uint8_t(name[0])) && !findComponent(name) && !fs::exists(scriptFile(name)))
            entry("New", "New script " + name, "Makes GameScripts/" + name + ".cpp and adds it to the object", "", [this, name] { newScript(name); });
        else if (name.empty())
            ui::TextDisabled("Type a name to make a new script");
        if (pick) {
            attempt(pick);
            ui::CloseCurrentPopup();
        }
        ui::EndPopup();
    }
