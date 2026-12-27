    // The library of projects, before one opens.
    void banner(ImVec2 p, float wide, float high) const {
        const float s = scaleFactor();
        auto* d = ui::GetWindowDrawList();
        d->PushClipRect(p, {p.x + wide, p.y + high}, true);
        const auto a = IM_COL32(29, 43, 60, 255), b = IM_COL32(25, 75, 84, 255);
        d->AddRectFilledMultiColor(p, {p.x + wide, p.y + high}, a, b, b, a);
        if (wide > 850 * s) { // Else the buttons would cover the cubes.
            const float x = p.x + wide - 240 * s, y = p.y + 108 * s;
            d->PushClipRect({p.x + wide - 620 * s, p.y}, {p.x + wide, p.y + high}, true);
            for (int i = -14; i <= 14; ++i)
                for (float slope : {-.5f, .5f})
                    d->AddLine({x - 380 * s, y + (26 * i - 380 * slope) * s}, {x + 240 * s, y + (26 * i + 240 * slope) * s}, IM_COL32(118, 245, 230, 26));
            d->PopClipRect();
            for (float r : {120.f, 98.f, 78.f})
                d->AddQuad({x - r * s, y + 44 * s}, {x, y + (44 - r * .5f) * s}, {x + r * s, y + 44 * s}, {x, y + (44 + r * .5f) * s}, IM_COL32(110, 235, 210, 90), 1.2f * s);
            cube(d, x, y, 49 * s);
            cube(d, x - 150 * s, y + 24 * s, 15 * s);
            cube(d, x + 116 * s, y - 46 * s, 11 * s);
        }
        d->PopClipRect();
    }
    // The view that the editor opens with.
    static Camera levelCamera(const Level& level) {
        Camera c;
        if (level.plane != Plane::None) {
            c.target = {};
            c.eye = {0, 0, -200};
            c.ortho = 10;
            flatBack(level, c);
            return c;
        }
        const float angle = .32f, elevation = .38f, away = 10 * std::cos(elevation);
        c.target = {0, 1, 0};
        c.eye = {std::sin(angle) * away, 1 + 10 * std::sin(elevation), -std::cos(angle) * away};
        c.fov = 47;
        c.clear = 0x172230ff;
        return c;
    }
    // Draws a level that is made on a worker: the one a project begins with, or a template.
    const Preview* levelPicture(const std::string& key, std::function<Level()> make, ImVec2 a, ImVec2 b, const char* without = "cube") {
        auto [it, added] = previews.try_emplace(key);
        auto& p = it->second;
        p.seen = ui::GetFrameCount();
        if (added) {
            p.wide = true;
            p.job = std::async(std::launch::async, [make = std::move(make)] {
                PreviewScene scene{make()};
                scene.camera = levelCamera(scene.level);
                return scene;
            });
        }
        auto* d = ui::GetWindowDrawList();
        if (bgfx::isValid(p.target)) {
            const float shape = (b.x - a.x) / (b.y - a.y) * 150 / 264; // Of this place, compared with the picture.
            const float x = shape < 1 ? (1 - shape) / 2 : 0, y = shape > 1 ? (1 - 1 / shape) / 2 : 0;
            const bool below = bgfx::getCaps()->originBottomLeft;
            d->AddImage(host::uiPicture(bgfx::getTexture(p.target)), a, b, {x, below ? 1 - y : y}, {1 - x, below ? y : 1 - y});
        } else
            blank(a, b, without, 0x6b7a8c);
        return &p;
    }
    void blank(ImVec2 a, ImVec2 b, const char* picture, unsigned color) const {
        ui::GetWindowDrawList()->AddRectFilled(a, b, ui::GetColorU32(rgb(0x242b38)), 3 * scaleFactor());
        icon(ui::GetWindowDrawList(), {(a.x + b.x) / 2, (a.y + b.y) / 2}, picture, ui::GetColorU32(rgb(color)), 18 * scaleFactor());
    }
    void smallText(const char* text, unsigned color = 0xa1afbf) const {
        ui::PushFont(nullptr, ui::GetStyle().FontSizeBase * 11 / 13);
        ui::TextColored(rgb(color), "%s", text);
        ui::PopFont();
    }
    void newProjectButton(bool tested) {
        if (button("New project", "plus", Look::Primary)) {
            hubMessage.clear();
            ui::OpenPopup(newProjectId);
        }
        if (tested)
            check.mark("new project");
    }
    ImGuiID newProjectId = 0;
    // In place of the list. Returns true for the button of a search without a result.
    bool emptyList(float left, float wide) {
        const float s = scaleFactor(), high = 220 * s, y = ui::GetCursorPosY() + 24 * s;
        ui::SetCursorPos({left, y});
        const auto p = ui::GetCursorScreenPos();
        ui::GetWindowDrawList()->AddRect(p, {p.x + wide, p.y + high}, ui::GetColorU32(ImGuiCol_Border), 6 * s);
        icon(ui::GetWindowDrawList(), {p.x + wide / 2, p.y + 58 * s}, recent.empty() ? "folder" : "search", ui::GetColorU32(ImGuiCol_TextDisabled), 20 * s);
        auto centre = [&](float width, float at) { ui::SetCursorPos({left + std::max(0.f, (wide - width) / 2), y + at * s}); };
        const auto head = recent.empty() ? std::string("Your library is empty") : std::format("No projects match \"{}\"", projectFilter);
        const char* help = recent.empty() ? "Make a new project, or add an existing .aqua-proj file." : "Try part of the name or the folder.";
        ui::PushFont(strong, ui::GetStyle().FontSizeBase * 16 / 13);
        centre(ui::CalcTextSize(head.c_str()).x, 80);
        ui::TextUnformatted(head.c_str());
        ui::PopFont();
        centre(ui::CalcTextSize(help).x, 110);
        ui::TextDisabled("%s", help);
        bool clear = false;
        if (recent.empty()) {
            centre(ui::CalcTextSize("New project").x + 38 * s, 146);
            newProjectButton(false);
        } else {
            centre(ui::CalcTextSize("Clear search").x + 2 * ui::GetStyle().FramePadding.x, 146);
            clear = ui::Button("Clear search");
        }
        ui::SetCursorPos({left, y + high});
        ui::Dummy({wide, 24 * s});
        return clear;
    }
    void hubScreen() {
        const float s = scaleFactor(), bar = std::floor(44 * s);
        const auto size = ui::GetIO().DisplaySize;
        ui::SetNextWindowPos({0, 0});
        ui::SetNextWindowSize(size);
        ui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2());
        ui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0);
        ui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0);
        ui::Begin("Hub", nullptr,
                  ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings |
                      ImGuiWindowFlags_NoBringToFrontOnFocus);
        ui::PopStyleVar(3);
        auto* d = ui::GetWindowDrawList();
        d->AddRectFilled({0, 0}, {size.x, bar}, ui::GetColorU32(rgb(0x10151c)));
        d->AddLine({0, bar}, {size.x, bar}, ui::GetColorU32(ImGuiCol_Border));
        cube(d, 22 * s, bar / 2, 9 * s);
        d->AddText(strong, ui::GetFontSize(), {38 * s, std::floor((bar - ui::GetTextLineHeight()) / 2)}, ui::GetColorU32(rgb(0x63e1cf)), "AQUA");
        ui::SetCursorPos({size.x - ui::GetFrameHeight() - 12 * s, std::floor((bar - ui::GetFrameHeight()) / 2)});
        if (button("##settings", "settings"))
            settingsOpen = true;
        check.mark("settings");
        ui::SetItemTooltip("Settings of the editor");
        ui::SetCursorPos({0, bar + 1});
        ui::BeginChild("library");
        const float wide = std::floor(std::min(1120 * s, ui::GetContentRegionAvail().x - 32 * s)), left = std::floor((ui::GetContentRegionAvail().x - wide) / 2);
        const float top = std::floor(40 * s);
        newProjectId = ui::GetID("New project");
        ui::SetCursorPos({left, top});
        banner(ui::GetCursorScreenPos(), wide, 200 * s);
        ui::SetCursorPos({left + 32 * s, top + 36 * s});
        ui::PushFont(strong, 0);
        ui::TextColored(rgb(0x63e1cf), "AQUA");
        ui::PopFont();
        ui::SetCursorPos({left + 32 * s, top + 58 * s});
        ui::PushFont(nullptr, ui::GetStyle().FontSizeBase * 30 / 13);
        ui::TextUnformatted("Projects");
        ui::PopFont();
        ui::SetCursorPos({left + 32 * s, top + 136 * s});
        ui::PushStyleVar(ImGuiStyleVar_FramePadding, {10 * s, 8.4f * s});
        newProjectButton(true);
        ui::SameLine(0, 8 * s);
        if (ui::Button("Add existing...")) {
            auto path = pickFile("AQUA project (*.aqua-proj)\0*.aqua-proj;project.engine\0");
            if (!path.empty())
                try {
                    auto added = Project::load(path);
                    recent = touchRecent(recent, added);
                    writeRecent(recentFile, recent);
                    hubMessage.clear();
                } catch (const std::exception& e) {
                    hubMessage = e.what();
                }
        }
        ui::SameLine(0, 8 * s);
        if (flatButton(project ? "Back to editor" : "Continue without a project")) { // Without one, the editor works in the engine folder.
            forgetCaches();
            fs::current_path(project ? project->folder : engineRoot);
            hub = false;
            if (!project)
                offerLost();
        }
        check.mark("leave hub");
        ui::SameLine(0, 8 * s);
        if (flatButton("Learn")) // The first lesson that is not done.
            try {
                openLearn();
                int next = 0;
                while (next + 1 < int(lessons.size()) && lessonsDone.contains(next + 1))
                    next++;
                beginLesson(next);
            } catch (const std::exception& e) {
                hubMessage = e.what();
                error("studio", "{}", e.what());
            }
        check.mark("learn");
        ui::SetItemTooltip("Six short lessons, from the first click to a game");
        ui::PopStyleVar();
        ui::SetCursorPos({left, top + 226 * s});
        ui::PushFont(strong, ui::GetStyle().FontSizeBase * 16 / 13);
        ui::AlignTextToFramePadding();
        ui::TextUnformatted("Recent projects");
        ui::PopFont();
        ui::SameLine(0, 8 * s);
        ui::AlignTextToFramePadding();
        ui::TextDisabled("%zu", recent.size());
        if (!recent.empty()) {
            ui::SameLine(left + std::max(wide - 256 * s, 200 * s));
            ui::SetNextItemWidth(std::min(256 * s, wide - 200 * s));
            searchBox("##recent", "Search name or folder", projectFilter, sizeof(projectFilter));
        }
        if (!hubMessage.empty()) {
            ui::SetCursorPosX(left);
            ui::PushTextWrapPos(left + wide);
            ui::TextColored(rgb(0xff7066), "%s", hubMessage.c_str());
            ui::PopTextWrapPos();
        }
        projectRows(left, wide);
        newProject();
        ui::EndChild();
        ui::End();
        updatePreviews();
    }
    void projectRows(float left, float wide) {
        const float s = scaleFactor(), high = std::floor(72 * s), folderAt = std::floor(wide * .332f), dateAt = wide - 184 * s;
        std::vector<RecentProject> shown;
        for (auto& r : recent)
            if (matches(r.name, projectFilter) || matches(r.folder.string(), projectFilter))
                shown.push_back(r);
        if (shown.empty()) {
            if (emptyList(left, wide))
                projectFilter[0] = 0;
            return;
        }
        float y = ui::GetCursorPosY() + 14 * s;
        for (auto [x, name] : {std::pair{12 * s, "Name"}, {folderAt, "Folder"}, {dateAt, "Last opened"}}) {
            ui::SetCursorPos({left + x, y});
            smallText(name);
        }
        y = std::floor(y + 22 * s);
        std::optional<fs::path> openThis, removeThis;
        auto* d = ui::GetWindowDrawList();
        for (auto& r : shown) {
            const auto path = r.folder.string();
            ui::PushID(path.c_str());
            const bool missing = projectFile(r.folder).empty();
            ui::SetCursorPos({left, y});
            const auto p = ui::GetCursorScreenPos();
            ui::PushStyleColor(ImGuiCol_HeaderHovered, rgb(0x242b38));
            ui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2());
            ui::SetNextItemAllowOverlap();
            if (ui::Selectable("##open", ui::IsPopupOpen("row"), 0, {wide, high}))
                openThis = r.folder;
            ui::PopStyleVar();
            ui::PopStyleColor();
            check.mark("project:" + r.name);
            ui::OpenPopupOnItemClick("row", ImGuiPopupFlags_MouseButtonRight);
            d->AddLine({p.x, p.y + high - 1}, {p.x + wide, p.y + high - 1}, ui::GetColorU32(ImGuiCol_Border));
            const ImVec2 a{p.x + 12 * s, p.y + 11 * s}, b{a.x + 88 * s, a.y + 50 * s};
            const char* kind = "";
            if (missing)
                blank(a, b, "warning", 0xff7066);
            else if (ui::IsItemVisible())
                kind = levelPicture(path, [folder = r.folder] {
                           const auto found = Project::load(folder);
                           return Level::load(found.folder / found.level);
                       }, a, b)->kind;
            ui::PushClipRect(p, {p.x + folderAt - 8 * s, p.y + high}, true);
            ui::SetCursorPos({left + 116 * s, y + 18 * s});
            ui::PushFont(strong, 0);
            ui::TextColored(rgb(missing ? 0xa1afbf : 0xe4eaf2), "%s", r.name.c_str());
            ui::PopFont();
            ui::SetCursorPos({left + 116 * s, y + 38 * s});
            smallText(missing ? "Not found" : kind, missing ? 0xff7066 : 0xa1afbf);
            ui::PopClipRect();
            const float line = std::floor(y + (high - ui::GetTextLineHeight()) / 2);
            ui::PushClipRect(p, {p.x + dateAt - 8 * s, p.y + high}, true);
            ui::SetCursorPos({left + folderAt, line});
            ui::TextColored(rgb(missing ? 0xff7066 : 0xa1afbf), "%s", path.c_str());
            ui::PopClipRect();
            std::time_t t = r.opened;
            std::tm local{};
            localtime_s(&local, &t);
            char when[32];
            std::strftime(when, sizeof(when), "%Y-%m-%d %H:%M", &local);
            ui::SetCursorPos({left + dateAt, line});
            ui::TextDisabled("%s", when);
            ui::SetCursorPos({left + wide - 12 * s - ui::GetFrameHeight(), std::floor(y + (high - ui::GetFrameHeight()) / 2)});
            if (button("##more", "more"))
                ui::OpenPopup("row");
            if (Menu menu("row", Menu::Mouse, 190); menu) {
                if (ui::MenuItem("Open", nullptr, false, !missing))
                    openThis = r.folder;
                if (ui::MenuItem("Show in Explorer", nullptr, false, !missing))
                    ShellExecuteW(nullptr, L"open", r.folder.wstring().c_str(), nullptr, nullptr, SW_SHOWNORMAL);
                if (ui::MenuItem("Rename...", nullptr, false, !missing)) {
                    renameThis = r.folder, renames = true;
                    std::snprintf(newTitle, sizeof(newTitle), "%s", r.name.c_str());
                }
                check.mark("rename project");
                ui::Separator();
                if (ui::MenuItem("Remove from list"))
                    removeThis = r.folder;
                check.mark("remove project");
                if (ui::MenuItem("Delete...", nullptr, false, !missing))
                    deleteThis = r.folder, deletes = true;
                check.mark("delete project");
            }
            ui::PopID();
            y += high;
        }
        ui::SetCursorPos({left, y});
        ui::Dummy({wide, 24 * s});
        if (removeThis)
            forgetProject(*removeThis);
        if (std::exchange(renames, false))
            ui::OpenPopup("Rename project");
        renameProject();
        if (std::exchange(deletes, false))
            ui::OpenPopup("Delete project");
        deleteProject();
        if (openThis)
            try {
                openProject(*openThis);
            } catch (const std::exception& e) {
                hubMessage = e.what();
                error("studio", "Cannot open project: {}", e.what());
            }
    }
    fs::path deleteThis; // The project of the open dialog.
    bool deletes = false;
    void deleteProject() {
        Dialog dialog("Delete project", strong);
        if (!dialog)
            return;
        ui::TextWrapped("Move this folder, with everything in it, to the Recycle Bin?");
        ui::TextWrapped("%s", deleteThis.string().c_str());
        ui::Spacing();
        const int answer = dialog.answers(*this, {{"Cancel", "keep project"}, {"Delete", "delete project folder", Look::Primary}});
        if (answer == 1)
            try {
                const auto folder = fs::canonical(deleteThis);
                auto holds = [&](const fs::path& p) { return std::mismatch(folder.begin(), folder.end(), p.begin(), p.end()).first == folder.end(); };
                if (holds(fs::canonical(fs::current_path())) || folder == folder.root_path())
                    throw std::runtime_error("This folder also has other things than the project. Delete it in Explorer.");
                if (project && holds(fs::canonical(project->folder)))
                    throw std::runtime_error("Close the project first.");
                Project::load(folder); // Only a folder that is a project.
                recycle(folder);
                forgetProject(deleteThis);
                hubMessage.clear();
            } catch (const std::exception& e) {
                hubMessage = e.what();
            }
        if (answer >= 0)
            ui::CloseCurrentPopup();
    }
    fs::path renameThis; // The project of the open dialog.
    bool renames = false;
    char newTitle[128] = "";
    void renameProject() {
        Dialog dialog("Rename project", strong);
        if (!dialog)
            return;
        if (ui::IsWindowAppearing())
            ui::SetKeyboardFocusHere();
        field("Name");
        const bool enter = ui::InputText("##name", newTitle, sizeof(newTitle), ImGuiInputTextFlags_AutoSelectAll | ImGuiInputTextFlags_EnterReturnsTrue);
        check.mark("new project name");
        hint("The folder and the files keep their names. A game that you export from now on has the new name, and begins with new saved games.");
        ui::Spacing();
        const int answer = dialog.answers(*this, {{"Cancel", "keep project name"}, {"Rename", "save project name", Look::Primary, !*newTitle}});
        if (answer == 0)
            ui::CloseCurrentPopup();
        if (answer != 1 && !(enter && *newTitle))
            return;
        try {
            auto changed = Project::load(renameThis);
            changed.name = newTitle;
            keepProject(changed);
            hubMessage.clear();
        } catch (const std::exception& e) {
            hubMessage = e.what();
        }
        ui::CloseCurrentPopup();
    }
    // One picture to choose, with its name and a line of help.
    bool card(const char* name, const char* help, bool chosen, float wide, std::function<Level()> make, std::string key = {}) {
        const float s = scaleFactor(), high = 148 * s, picture = 79 * s;
        const bool hit = ui::InvisibleButton(name, {wide, high}, ImGuiButtonFlags_EnableNav);
        const auto a = ui::GetItemRectMin(), b = ui::GetItemRectMax();
        auto* d = ui::GetWindowDrawList();
        d->AddRectFilled(a, b, ui::GetColorU32(rgb(0x10151c)), 4 * s);
        if (make)
            levelPicture(key.empty() ? "template:" + std::string(name) : key, std::move(make), a, {b.x, a.y + picture});
        else
            blank(a, {b.x, a.y + picture}, "plus", 0xa1afbf);
        d->AddRect(a, b, ui::GetColorU32(rgb(chosen ? 0x63e1cf : ui::IsItemHovered() ? 0x385566 : 0x34404e)), 4 * s, chosen ? 1.5f * s : 1);
        d->AddText(strong, ui::GetFontSize(), {a.x + 11 * s, a.y + picture + 9 * s}, ui::GetColorU32(rgb(chosen ? 0x63e1cf : 0xe4eaf2)), name);
        d->AddText(nullptr, ui::GetFontSize() * 11 / 13, {a.x + 11 * s, a.y + picture + 28 * s}, ui::GetColorU32(ImGuiCol_TextDisabled), help, nullptr, wide - 20 * s);
        return hit;
    }
    std::vector<Project> ownTemplates;
    std::string ownTemplate; // The name of the chosen one.
    void readTemplates() {
        ownTemplates.clear();
        std::error_code none;
        for (fs::directory_iterator it(templateFolder(), none), end; !none && it != end; it.increment(none))
            try {
                if (!projectFile(it->path()).empty())
                    ownTemplates.push_back(Project::load(it->path()));
            } catch (const std::exception& e) {
                warn("studio", "Cannot use a template: {}", e.what());
            }
        std::ranges::sort(ownTemplates, {}, &Project::name);
        if (std::ranges::find(ownTemplates, ownTemplate, &Project::name) == ownTemplates.end())
            ownTemplate = ownTemplates.empty() ? "" : ownTemplates[0].name;
    }
    void templateCards(float wide, float gap) {
        if (ownTemplates.empty())
            return hint("No templates yet. Open a project, and select File > Save as template.");
        const float s = scaleFactor(), one = std::floor((wide - 3 * gap - ui::GetStyle().ScrollbarSize) / 4);
        std::optional<fs::path> gone;
        ui::BeginChild("templates", {0, 148 * s * std::min(2.f, std::ceil(ownTemplates.size() / 4.f)) + gap}, ImGuiChildFlags_NavFlattened);
        for (size_t i = 0; i < ownTemplates.size(); i++) {
            auto& t = ownTemplates[i];
            if (i % 4)
                ui::SameLine(0, gap);
            if (card(t.name.c_str(), "Right-click to delete it", ownTemplate == t.name, one, [file = t.folder / t.level] { return Level::load(file); }, t.folder.string()))
                ownTemplate = t.name;
            check.mark("template " + t.name);
            ui::PushID(int(i));
            ui::OpenPopupOnItemClick("template menu", ImGuiPopupFlags_MouseButtonRight);
            if (Menu menu("template menu", Menu::Mouse); menu) {
                if (ui::MenuItem("Delete"))
                    gone = t.folder;
                check.mark("delete template");
                ui::SetItemTooltip("It goes to the Recycle Bin. Projects that began with it stay as they are");
            }
            ui::PopID();
        }
        ui::EndChild();
        if (gone)
            try {
                recycle(*gone);
                if (auto it = previews.find(gone->string()); it != previews.end()) {
                    if (bgfx::isValid(it->second.target))
                        bgfx::destroy(it->second.target);
                    previews.erase(it);
                }
                readTemplates();
            } catch (const std::exception& e) {
                hubMessage = e.what();
            }
    }
    void newProject() {
        Dialog dialog("New project", strong, 640);
        if (!dialog)
            return;
        const float s = scaleFactor();
        if (ui::IsWindowAppearing())
            readTemplates(), ui::SetKeyboardFocusHere();
        field("Name", .17f);
        ui::InputText("##name", projectName, sizeof(projectName), ImGuiInputTextFlags_AutoSelectAll);
        field("Location", .17f);
        ui::SetNextItemWidth(-ui::CalcTextSize("Browse...").x - 2 * ui::GetStyle().FramePadding.x - ui::GetStyle().ItemSpacing.x);
        ui::InputText("##location", projectLocation, sizeof(projectLocation));
        ui::SameLine();
        if (ui::Button("Browse...")) {
            auto chosen = pickFolder();
            if (!chosen.empty())
                std::snprintf(projectLocation, sizeof(projectLocation), "%s", chosen.c_str());
        }
        ui::Dummy({0, 4 * s});
        const float wide = ui::GetContentRegionAvail().x, gap = 8 * s;
        const auto p = ui::GetCursorScreenPos();
        ui::GetWindowDrawList()->AddRectFilled(p, {p.x + wide, p.y + ui::GetFrameHeight()}, ui::GetColorU32(ImGuiCol_FrameBg), 3 * s);
        const bool flatProject = projectKind == 1, own = projectKind == 2;
        for (auto [kind, label, picture, mark] : {std::tuple{0, "3D game", "cube", "3d game"}, {1, "2D game", "sprite", "2d game"}, {2, "My templates", "folder", "my templates"}}) {
            if (kind)
                ui::SameLine(0, 0);
            if (button(label, picture, projectKind == kind ? Look::On : Look::Flat, wide / 3 / s))
                projectKind = kind;
            check.mark(mark);
        }
        struct Choice {
            const char *name, *help, *mark;
            int value;
            std::function<Level()> make;
        };
        const auto assets = engineRoot / "Runtime/assets";
        auto ready = [&](const char* file) { return [path = assets / "flat" / file] { return Level::load(path); }; };
        const std::vector<Choice> choices = flatProject ?
            std::vector<Choice>{{"Platformer", "Run, jump and find coins, seen from the side", "platformer", 1, ready("Platformer.level")},
                                {"From above", "Walk in all directions", "above template", 2, ready("Above.level")},
                                {"Empty", "Only a camera and a player start", "empty 2d", 0, {}}} :
            std::vector<Choice>{{"Sample scene", "Ground, light and a few bodies", "sample", 1, [assets] { return starterLevel(assets); }},
                                {"Empty", "Only a sun and a player start", "empty", 0, {}},
                                {"Time trial", "Roll through a course", "time trial", 2, [] { return fluxRun(); }},
                                {"Tactical FPS", "Guards, rounds and a site", "fps template", 3, [] { return strike::harbor(); }}};
        int& chosen = flatProject ? flatTemplate : starterTemplate;
        ui::Dummy({0, 1});
        if (own)
            templateCards(wide, gap);
        else for (auto& c : choices) {
            if (&c != &choices[0])
                ui::SameLine(0, gap);
            if (card(c.name, c.help, chosen == c.value, std::floor((wide - gap * (choices.size() - 1)) / choices.size()), c.make))
                chosen = c.value;
            check.mark(c.mark);
        }
        if (!hubMessage.empty()) {
            ui::PushTextWrapPos(0);
            ui::TextColored(rgb(0xff7066), "%s", hubMessage.c_str());
            ui::PopTextWrapPos();
        }
        ui::Dummy({0, 4 * s});
        const auto target = fs::path(projectLocation) / projectName;
        const auto creates = "Creates " + target.string();
        const auto line = ui::GetCursorScreenPos();
        ui::PushClipRect(line, {line.x + wide - 150 * s, line.y + ui::GetFrameHeight()}, true); // Up to the buttons.
        ui::AlignTextToFramePadding();
        ui::TextDisabled("%s", creates.c_str());
        ui::PopClipRect();
        ui::SetItemTooltip("%s", creates.c_str());
        ui::SameLine();
        switch (dialog.answers(*this, {{"Cancel", "cancel project"}, {"Create", "create project", Look::Primary, own && ownTemplate.empty()}})) {
        case 0:
            ui::CloseCurrentPopup();
            break;
        case 1:
            try {
                if (own)
                    copyProject(Project::load(templateFolder() / ownTemplate), target, projectName);
                else {
                    const fs::path start = flatProject && flatTemplate ? assets / "flat" / (flatTemplate == 1 ? "Platformer.level" : "Above.level") : fs::path();
                    auto created = createProject(target, projectName, !flatProject && starterTemplate == 1, assets, start);
                    if (flatProject && !flatTemplate)
                        flatLevel(Plane::Side).save(created.folder / created.level);
                    if (!flatProject && starterTemplate == 3) {
                        strike::harbor().save(created.folder / created.level);
                        strike::Rules{}.save(created.folder);
                    }
                    if (!flatProject && starterTemplate == 2)
                        fluxRun().save(created.folder / created.level);
                }
                info("studio", "Created project {}", target.string());
                ui::CloseCurrentPopup();
                openProject(target);
            } catch (const std::exception& e) {
                hubMessage = e.what();
                error("studio", "Cannot create project: {}", e.what());
            }
        }
    }
