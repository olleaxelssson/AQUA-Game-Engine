    // Tools that somebody made: the files in GameScripts/Tools, see engine/tool.hpp. Each has a window.
    struct OwnTool {
        bool open = false, front = false;
        std::unique_ptr<engine::Tool> code;
        std::string error, press; // press: the button that a command asked for.
        bool found = false;
    };
    std::map<std::string, OwnTool> ownTools; // By name. They stay open when the scripts load again.
    char newToolName[41]{};
    ImGuiID toolHeld = 0; // The part that the user held at the last change.
    std::string toolStep;
    struct ToolParts final : ToolWindow {
        Studio& s;
        OwnTool& own;
        const std::string& name;
        ToolParts(Studio& studio, OwnTool& tool, const std::string& title) : s(studio), own(tool), name(title) {}
        template <class F> bool part(const std::string& label, F draw) {
            Studio::field(label.c_str());
            ui::PushID(label.c_str());
            const bool edited = draw();
            s.check.mark("tool " + label);
            ui::PopID();
            return edited;
        }
        void text(const std::string& words) override { ui::TextWrapped("%s", words.c_str()); }
        bool button(const std::string& label) override {
            const bool hit = ui::Button(label.c_str());
            s.check.mark("tool " + label);
            if (own.press == label)
                return own.press.clear(), own.found = true;
            return hit;
        }
        bool number(const std::string& label, float& value, float low, float high) override {
            return part(label, [&] { return ui::DragFloat("##value", &value, std::clamp((high - low) / 500, .001f, .1f), low, high, "%.3g", ImGuiSliderFlags_AlwaysClamp); });
        }
        bool whole(const std::string& label, int& value, int low, int high) override {
            return part(label, [&] { return ui::DragInt("##value", &value, .1f, low, high, "%d", ImGuiSliderFlags_AlwaysClamp); });
        }
        bool toggle(const std::string& label, bool& on) override {
            const bool edited = Studio::tick(label.c_str(), &on);
            s.check.mark("tool " + label);
            return edited;
        }
        bool choice(const std::string& label, int& value, const std::vector<std::string>& names) override {
            return part(label, [&] {
                bool edited = false;
                if (ui::BeginCombo("##value", value >= 0 && value < int(names.size()) ? names[size_t(value)].c_str() : "")) {
                    for (int k = 0; k < int(names.size()); k++) {
                        ui::PushID(k);
                        if (ui::Selectable(names[size_t(k)].c_str(), k == value) && k != value)
                            value = k, edited = true;
                        s.check.mark("tool choice " + names[size_t(k)]);
                        ui::PopID();
                    }
                    ui::EndCombo();
                }
                return edited;
            });
        }
        bool color(const std::string& label, Color& value) override {
            return part(label, [&] { return ui::ColorEdit3("##value", &value.r, ImGuiColorEditFlags_Float); });
        }
        bool words(const std::string& label, std::string& value) override {
            return part(label, [&] {
                char buffer[1001];
                snprintf(buffer, sizeof(buffer), "%s", value.c_str());
                if (!ui::InputText("##value", buffer, sizeof(buffer)))
                    return false;
                value = buffer;
                return true;
            });
        }
        bool object(const std::string& label, std::string& value) override {
            return part(label, [&] { return s.objectChoice(value); });
        }
        const Level& level() const override { return s.level; }
        const std::set<int>& selection() const override { return s.selection; }
        void select(const std::set<int>& objects) override {
            for (int i : objects)
                if (i < 0 || i >= int(s.level.objects.size()))
                    throw std::out_of_range("There is no object " + std::to_string(i));
            if (!objects.empty())
                s.select(*objects.begin()), s.selection = objects;
        }
        Camera& camera() override { return s.camera; }
        void change(Level next, const std::string& what) override {
            if (s.sim)
                throw std::runtime_error("Stop the game first");
            next.validate();
            s.finishShapeEdit();
            s.gpu->request(next, s.jobs);
            const auto held = ui::IsAnyItemActive() && ui::IsMouseDown(0) ? ui::GetActiveID() : 0;
            if (!held || held != s.toolHeld || s.toolStep != name) {
                s.history(s.level);
                s.fileSteps.push_back({s.undo.size() - 1, "", "", name + ": " + what});
            } else
                ++s.revision;
            s.toolHeld = held, s.toolStep = name;
            const int most = int(next.objects.size()) - 1;
            s.level = std::move(next);
            std::erase_if(s.selection, [&](int i) { return i > most; });
            if (s.selection.empty() || s.selected > most)
                s.select(std::clamp(s.selected, 0, std::max(most, 0)));
            s.message = name + ": " + what;
            if (!held)
                info("tools", "{}", s.message);
        }
        void say(const std::string& words) override { s.message = words; }
    };
    bool objectChoice(std::string& value, bool mixed = false, const char* also = "") { // A list with the names of the scene. also: one more.
        bool edited = false;
        if (!ui::BeginCombo("##value", mixed ? "-" : value.empty() ? "None" : value.c_str()))
            return false;
        if (ui::IsWindowAppearing())
            objectQuery[0] = 0, ui::SetKeyboardFocusHere();
        ui::SetNextItemWidth(-1);
        searchBox("##find object", "Find object...", objectQuery, sizeof(objectQuery));
        std::set<std::string> names{"", also};
        for (auto& o : level.objects)
            names.insert(o.name);
        for (auto& name : names) // shortcut: all rows are drawn. Use a clipper when a level with thousands of names is slow here.
            if (name.empty() ? !*objectQuery : matches(name, objectQuery)) {
                if (ui::Selectable(name.empty() ? "None" : name.c_str(), name == value) && name != value)
                    value = name, edited = true;
                check.mark("object " + name);
            }
        ui::EndCombo();
        return edited;
    }
    fs::path toolFolder() const { return engineRoot / "GameScripts/Tools"; }
    void openTool(const std::string& name, const std::string& press = {}) {
        if (std::ranges::none_of(toolTypes(), [&](auto& t) { return t.name == name; }))
            throw std::runtime_error("There is no tool " + name);
        auto& own = ownTools[name];
        own.open = own.front = true, own.press = press;
    }
    void newTool(const std::string& name) {
        std::string file; // "Paint trees" becomes PaintTreesTool.cpp.
        bool big = true;
        for (unsigned char c : name)
            if (std::isalnum(c) && c < 128)
                file += char(big ? std::toupper(c) : c), big = false;
            else if (c == ' ')
                big = true;
            else
                throw std::runtime_error("Use letters, digits and spaces for the name of a tool");
        if (file.empty() || std::isdigit(uint8_t(file[0])))
            throw std::runtime_error("Start the name of the tool with a letter");
        const auto path = toolFolder() / (file + "Tool.cpp");
        if (fs::exists(path) || std::ranges::any_of(toolTypes(), [&](auto& t) { return t.name == name; }))
            throw std::runtime_error("There is already a tool " + name);
        fs::create_directories(path.parent_path());
        writeFile(path, toolTemplate(name));
        ownTools[name].open = true; // Its window comes after the build.
        message = "Made the tool " + name + (buildOnSave ? ". It builds now." : ". Select Build scripts to use it.");
        info("scripts", "Made {}", path.string());
        editScript(path, codeEditor);
    }
    void ownToolMenu() {
        if (!ui::BeginMenu("Own tools")) {
            check.mark("own tools");
            return;
        }
        check.mark("own tools");
        for (auto& t : toolTypes()) {
            auto& own = ownTools[t.name];
            if (ui::MenuItem(t.name.c_str(), nullptr, own.open))
                own.front = own.open = !own.open;
            check.mark("own " + t.name);
            if (!t.help.empty())
                ui::SetItemTooltip("%s", t.help.c_str());
        }
        ui::Separator();
        ui::SetNextItemWidth(180 * scaleFactor());
        const bool enter = ui::InputTextWithHint("##tool name", "Name for a new tool", newToolName, sizeof(newToolName), ImGuiInputTextFlags_EnterReturnsTrue);
        check.mark("tool name");
        ui::SameLine();
        ui::BeginDisabled(!*newToolName);
        if (ui::Button("Make") || (enter && *newToolName)) {
            attempt([&] { newTool(newToolName), newToolName[0] = 0; });
            ui::CloseCurrentPopup();
        }
        ui::EndDisabled();
        ui::EndMenu();
    }
    void ownToolPanels() {
        if (!ui::IsMouseDown(0))
            toolHeld = 0;
        for (auto& t : toolTypes()) {
            auto& own = ownTools[t.name];
            if (!own.open) {
                own.code.reset();
                continue;
            }
            const float s = scaleFactor();
            openBeside("Inspector");
            ui::SetNextWindowSize({304 * s, 360 * s}, ImGuiCond_FirstUseEver);
            if (std::exchange(own.front, false))
                ui::SetNextWindowFocus();
            if (ui::Begin(t.name.c_str(), &own.open) || !own.press.empty()) { // A command also works behind another tab.
                if (own.error.empty())
                    try {
                        if (!own.code)
                            own.code = t.make();
                        if (!own.code)
                            throw std::runtime_error("It made nothing");
                        ToolParts window(*this, own, t.name);
                        own.found = false;
                        ui::BeginDisabled(sim.has_value());
                        struct End {
                            ~End() { ui::EndDisabled(); }
                        } end;
                        const auto pressed = own.press;
                        own.code->draw(window);
                        if (!pressed.empty() && !own.found)
                            own.press.clear(), message = t.name + " has no button " + pressed;
                    } catch (const std::exception& e) {
                        own.error = e.what();
                    } catch (...) {
                        own.error = "An unknown error";
                    }
                if (!own.error.empty()) {
                    if (own.code)
                        error("tools", "{} stopped: {}", t.name, own.error);
                    own.code.reset(), own.press.clear();
                    hint("This tool stopped: " + own.error, 0xffcb76);
                    if (ui::Button("Start it again"))
                        own.error.clear();
                    check.mark("tool again");
                }
                ui::Separator();
                if (const auto path = toolFolder() / t.file; fs::exists(path)) {
                    if (flatButton("Edit the code"))
                        attempt([&] { editScript(path, codeEditor); });
                    ui::SetItemTooltip("%s", path.string().c_str());
                }
            }
            ui::End();
        }
    }
