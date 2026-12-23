    // Script collector: ready scripts to copy into the game, and a place to keep your own. Each folder in ScriptCollector is a
    // category. The files are not part of the build, until one goes to GameScripts.
    bool collectorOpen = false, saveAsked = false;
    char collectorQuery[41]{}, saveCategory[61] = "My scripts";
    std::string saveName; // The script that the dialog saves.
    struct Collected {
        std::string name, help;
        fs::path file;
    };
    std::map<std::string, std::vector<Collected>> collection; // By category.
    // The second text after "Script script(": the first one is the name.
    static std::string helpOf(const std::string& code) {
        std::string out;
        size_t at = code.find("Script script(");
        for (int n = 0; n < 2 && at != code.npos; n++) {
            out.clear();
            at = code.find('"', at);
            while (at < code.size() && code[at] == '"') { // A long text can go on in the next line.
                for (at++; at < code.size() && code[at] != '"'; at++)
                    out += code[at] == '\\' && at + 1 < code.size() ? code[++at] : code[at];
                at = code.find_first_not_of(" \t\r\n", at + 1);
            }
        }
        return out;
    }
    void readCollection() {
        collection.clear();
        std::error_code ec;
        for (fs::recursive_directory_iterator it(engineRoot / "ScriptCollector", ec), end; !ec && it != end; it.increment(ec))
            if (const auto& p = it->path(); it.depth() == 1 && p.extension() == ".cpp" && validComponentName(p.stem().string()))
                collection[p.parent_path().filename().string()].push_back({p.stem().string(), helpOf(readText(p)), p});
        for (auto& [category, all] : collection)
            std::sort(all.begin(), all.end(), [](auto& a, auto& b) { return a.name < b.name; });
    }
    std::pair<std::string, const Collected*> collected(const std::string& name) const { // With its category.
        for (auto& [category, all] : collection)
            for (auto& one : all)
                if (one.name == name)
                    return {category, &one};
        return {};
    }
    // Copies the script into the game, if it comes from the collector and the game does not have it.
    void takeScript(const std::string& name) {
        const auto to = scriptFile(name);
        const auto* from = collected(name).second;
        if (!from || fs::exists(to))
            return;
        fs::create_directories(to.parent_path());
        fs::copy_file(from->file, to);
        fs::last_write_time(to, fs::file_time_type::clock::now()); // The build must see that it is new.
        message += buildOnSave ? ". It builds now." : ". Build scripts to run it.";
        info("scripts", "Copied {} from the collector", name);
    }
    void askToSave(const std::string& name = {}) {
        readScriptFiles(), readCollection();
        if (scriptFiles.empty())
            throw std::runtime_error("There is no script in GameScripts yet");
        saveName = name.empty() ? scriptFiles[0] : name;
        saveAsked = true;
    }
    static bool categoryName(std::string_view name) {
        return name.find_first_not_of(" .") != name.npos && name.find_first_of("/\\:*?\"<>|") == name.npos;
    }
    void saveScript(const std::string& name, const std::string& category) {
        if (!categoryName(category))
            throw std::runtime_error("Use a category without / \\ : * ? \" < > |");
        const auto folder = engineRoot / "ScriptCollector" / category, from = scriptFile(name);
        if (!fs::exists(from))
            throw std::runtime_error("Missing " + from.string());
        fs::create_directories(folder);
        if (const auto* old = collected(name).second)
            recycle(old->file);
        fs::copy_file(from, folder / from.filename());
        readCollection();
        message = "Saved " + name + " in " + category;
        info("scripts", "{}", message);
    }
    void saveScriptDialog() {
        if (std::exchange(saveAsked, false))
            ui::OpenPopup("Save to the collector");
        Dialog dialog("Save to the collector", strong);
        if (dialog.cancelled)
            ui::CloseCurrentPopup();
        if (!dialog)
            return;
        field("Script");
        if (ui::BeginCombo("##script", saveName.c_str())) {
            for (auto& name : scriptFiles) {
                if (ui::Selectable(name.c_str(), name == saveName))
                    saveName = name;
                check.mark("save:" + name);
            }
            ui::EndCombo();
        }
        check.mark("script to save");
        field("Category");
        ui::SetNextItemWidth(-ui::GetFrameHeight());
        ui::InputText("##category", saveCategory, sizeof(saveCategory));
        check.mark("category to save in");
        ui::SameLine(0, 0);
        if (ui::BeginCombo("##categories", nullptr, ImGuiComboFlags_NoPreview | ImGuiComboFlags_PopupAlignLeft)) {
            for (auto& [category, all] : collection)
                if (ui::Selectable(category.c_str(), category == saveCategory))
                    snprintf(saveCategory, sizeof(saveCategory), "%s", category.c_str());
            ui::EndCombo();
        }
        const auto [category, old] = collected(saveName);
        hint(old ? "The collector already has this script, in " + category + ". The old one goes to the Recycle Bin."
                 : "The collector gets a copy. It stays as it is when you change the script in your game.");
        ui::Spacing();
        const int answer = dialog.answers(*this, {{"Cancel", "cancel save"}, {old ? "Replace" : "Save", "save to collector", Look::Primary, !categoryName(saveCategory)}});
        if (answer < 0)
            return;
        ui::CloseCurrentPopup();
        if (answer)
            attempt([&] { saveScript(saveName, saveCategory); });
    }
    void collectorPanel() {
        if (!collectorOpen)
            return;
        const float s = scaleFactor();
        openBeside("Inspector");
        ui::SetNextWindowSize({304 * s, 520 * s}, ImGuiCond_FirstUseEver);
        if (ui::Begin("Script collector", &collectorOpen)) {
            if (ui::IsWindowAppearing())
                attempt([&] { readCollection(); });
            ui::SetNextItemWidth(-1);
            searchBox("##find collected", "Find script...", collectorQuery, sizeof(collectorQuery));
            if (button("Save a script...", "save", Look::Filled, ui::GetContentRegionAvail().x / s))
                attempt([&] { askToSave(); });
            check.mark("save script");
            hint("Drag one to an object, or press + to add it to the selection. Your game gets a copy in GameScripts.");
            ui::BeginChild("list");
            std::function<void()> run; // After the loop: it can change the list.
            bool any = false;
            for (auto& [category, all] : collection) {
                const auto count = std::count_if(all.begin(), all.end(), [&](auto& one) { return matches(one.name + " " + one.help, collectorQuery); });
                if (!count)
                    continue;
                any = true;
                // The search opens every category, and does not change which ones are open without it.
                const bool open = section(std::format("{}  {}###{}{}", category, count, *collectorQuery ? "found " : "", category).c_str(), *collectorQuery);
                check.mark("category:" + category);
                if (!open)
                    continue;
                for (auto& one : all) {
                    if (!matches(one.name + " " + one.help, collectorQuery))
                        continue;
                    ui::PushID(one.name.c_str());
                    const bool have = ui::IsRectVisible({1, ui::GetFrameHeight()}) && fs::exists(scriptFile(one.name));
                    scriptRow(one.name, one.help, "script", have ? 0xffcb76 : 0xa1afbf, ui::GetFrameHeight());
                    ui::OpenPopupOnItemClick("collected menu", ImGuiPopupFlags_MouseButtonRight);
                    if (Menu menu("collected menu", Menu::Mouse); menu) {
                        scriptItems(one.file);
                        ui::Separator();
                        if (dangerItem("Remove from collector"))
                            run = [this, name = one.name, file = one.file] {
                                recycle(file);
                                readCollection();
                                message = name + " is in the Recycle Bin";
                            };
                        check.mark("remove collected");
                    }
                    rowItem(-ui::GetFrameHeight());
                    ui::BeginDisabled(sim.has_value());
                    if (button("##use", "plus"))
                        run = [this, name = one.name] { addComponent(name), takeScript(name); };
                    ui::EndDisabled();
                    check.mark("use:" + one.name);
                    ui::SetItemTooltip(have ? "Add to the selected objects. Your game has this script." : "Add to the selected objects");
                    ui::PopID();
                }
            }
            if (!any)
                hint(collection.empty() ? "The collector is empty. Save a script to begin." : "No script matches.");
            if (run)
                attempt(run);
            ui::EndChild();
        }
        ui::End();
    }
