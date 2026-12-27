    // Packages: parts of this project for another one, and of others for this one. See engine/package.hpp.
    enum class PackagePage { Project, Shelf, Make };
    PackagePage packagePage = PackagePage::Project;
    bool packagesOpen = false, packagesRead = false, packageTrust = false, packageRemoveScripts = true, packageFresh = false;
    std::vector<Package> packagesHere, packagesShelf; // Of this project, and in the folder Packages of AQUA for all projects.
    std::optional<Package> packageShown, packageLeaving;
    std::vector<PackageChange> packageChanges;
    std::set<std::string> packageReplace;
    std::string packageCode, packageCodeOf; // A script of it to read.
    char packageName[61]{}, packageMaker[61]{}, packageAbout[301]{}, packageQuery[41]{};
    int packageVersion = 1;
    std::vector<std::string> packageFiles;             // That can go into one: paths in the project.
    std::set<std::string> packagePicked, packagePickedScripts; // Paths, and names.
    std::vector<Package::File> packageGoes;            // With what they need.
    std::string packageProblem;
    fs::path packageShelf() const { return engineRoot / "Packages"; }
    PackagePlaces packagePlaces() const { return {project->folder.lexically_normal(), (engineRoot / "GameScripts").lexically_normal()}; }
    void readPackages() {
        packagesHere = packagesIn(project->folder), packagesShelf.clear();
        std::error_code ec;
        for (auto& e : fs::directory_iterator(packageShelf(), ec))
            if (e.path().extension() == ".aqua-pack")
                attempt([&] { packagesShelf.push_back(readPackage(e.path())); });
        std::ranges::sort(packagesShelf, {}, &Package::name);
        packagesRead = true;
    }
    const Package* packageHere(const std::string& id) const {
        auto it = std::ranges::find(packagesHere, id, &Package::id);
        return it == packagesHere.end() ? nullptr : &*it;
    }
    void lookAtPackage(const fs::path& path) {
        if (!project)
            throw std::runtime_error("Open a project first. A package goes into a project");
        packagesOpen = true;
        readPackages();
        auto p = readPackage(path);
        packageChanges = comparePackage(p, packagePlaces());
        packageShown = std::move(p), packageReplace.clear(), packageTrust = false, packageCode.clear(), packageCodeOf.clear();
    }
    void afterPackages(const Package& p) {
        readPackages();
        const bool uses = std::ranges::any_of(level.objects, [&](auto& o) {
            return !o.prefab.empty() && std::ranges::any_of(p.files, [&](auto& f) { return samePath(project->folder / f.name, o.prefab); });
        });
        if (Level next = level; uses) // Its prefabs can be other ones now.
            refreshPrefabs(next, false), replace(std::move(next), selected);
        gpu->request(level, jobs);
    }
    void takePackage() {
        const auto p = *packageShown;
        addPackage(p, packagePlaces(), packageReplace, [this](const fs::path& f) { recycle(f); });
        packageShown.reset(), packagePage = PackagePage::Project;
        message = std::format("Added {} {}", p.name, p.version);
        if (p.scripts())
            message += buildOnSave ? ". Its scripts build now." : ". Build scripts to run its scripts.";
        afterPackages(p);
    }
    void leavePackage(bool scripts) {
        const auto p = *std::exchange(packageLeaving, {});
        const auto stay = removePackage(p, packagePlaces(), scripts, [this](const fs::path& f) { recycle(f); });
        message = "Removed " + p.name + (stay.empty() ? "" : std::format(". {} file{} stay{}", stay.size(), stay.size() == 1 ? "" : "s", stay.size() == 1 ? "s" : ""));
        for (auto& name : stay)
            info("project", "{} stays", name);
        afterPackages(p);
    }
    void listForPackage() {
        findFiles(".prefab.level.glb.gltf.fbx.obj.stl.material.physics.effect.surface.anim.sequence.states.brain.story.csv.fnt.png.jpg.jpeg.tga.bmp.hdr.wav.ogg.mp3.m4a.flac");
        packageFiles.clear();
        for (auto& f : fileChoices)
            packageFiles.push_back(fs::path(f).lexically_relative(project->folder).generic_string());
        readScriptFiles();
        std::erase_if(packagePicked, [&](auto& f) { return std::ranges::find(packageFiles, f) == packageFiles.end(); });
        std::erase_if(packagePickedScripts, [&](auto& f) { return std::ranges::find(scriptFiles, f) == scriptFiles.end(); });
        packageFresh = false;
    }
    void gatherPackage() {
        packageProblem.clear(), packageGoes.clear(), packageFresh = true;
        try {
            std::vector<fs::path> files;
            for (auto& f : packagePicked)
                files.push_back(project->folder / f);
            packageGoes = gather(packagePlaces(), files, {packagePickedScripts.begin(), packagePickedScripts.end()});
        } catch (const std::exception& e) {
            packageProblem = e.what();
        }
    }
    void selectionToPackage() { // It becomes a prefab, as with Save as prefab.
        auto path = level.objects.at(size_t(selected)).prefab;
        if (path.empty()) {
            path = newAsset("Assets/Prefabs", level.objects[size_t(selected)].name, ".prefab");
            savePrefab(level, selected, path);
            Level next = level;
            linkPrefab(next, selected, path);
            replace(std::move(next), selected);
        }
        listForPackage();
        packagePicked.insert(fs::path(path).lexically_relative(project->folder).generic_string());
        if (!*packageName)
            snprintf(packageName, sizeof(packageName), "%s", level.objects[size_t(selected)].name.c_str());
    }
    void nextVersion(const Package& p) { // Its files that this project has.
        snprintf(packageName, sizeof(packageName), "%s", p.name.c_str()), snprintf(packageMaker, sizeof(packageMaker), "%s", p.maker.c_str());
        snprintf(packageAbout, sizeof(packageAbout), "%s", p.about.c_str());
        packageVersion = p.version + 1, packagePicked.clear(), packagePickedScripts.clear();
        for (auto& f : p.files)
            f.script ? packagePickedScripts.insert(fs::path(f.name).stem().string()) : packagePicked.insert(f.name);
        listForPackage();
        packagePage = PackagePage::Make;
    }
    void makePackage(const fs::path& to) {
        gatherPackage();
        if (!packageProblem.empty())
            throw std::runtime_error(packageProblem);
        exportPackage(packagePlaces(), {packageName, packageMaker, packageAbout, packageVersion, packageGoes}, to);
        message = std::format("Made the package {} with {} files, {} KB", to.filename().string(), packageGoes.size(), (fs::file_size(to) >> 10) + 1);
        readPackages();
    }
    fs::path onShelf() const { return packageShelf() / (Package{packageName}.id() + ".aqua-pack"); }
    void packageRow(const Package& p, const std::string& state, unsigned color, const std::function<void()>& open) {
        const float s = scaleFactor();
        const auto at = ui::GetCursorScreenPos();
        if (listRow("##package", false, 42 * s))
            open();
        check.mark("package " + p.name);
        ui::SetItemTooltip("%s", p.about.empty() ? p.name.c_str() : p.about.c_str());
        auto* d = ui::GetWindowDrawList();
        icon(d, {at.x + 18 * s, at.y + 21 * s}, "layers", ui::GetColorU32(ImGuiCol_Text), 16 * s);
        d->AddText(strong, ui::GetFontSize(), {at.x + 36 * s, at.y + 5 * s}, ui::GetColorU32(ImGuiCol_Text), std::format("{}  {}", p.name, p.version).c_str());
        const auto below = p.maker.empty() ? state : p.maker + "  -  " + state;
        d->AddText(nullptr, ui::GetFontSize() * 11 / 13, {at.x + 36 * s, at.y + 23 * s}, ui::GetColorU32(rgb(color)), below.c_str());
    }
    void packagesOfProject(std::function<void()>& run) {
        if (packagesHere.empty())
            hint("This project has no packages yet. Take one from the shelf, or drop an .aqua-pack file on AQUA.");
        for (auto& p : packagesHere) {
            ui::PushID(p.id().c_str());
            const auto it = std::ranges::find(packagesShelf, p.id(), &Package::id);
            const bool newer = it != packagesShelf.end() && it->version > p.version && it->maker == p.maker;
            packageRow(p, newer ? std::format("The shelf has version {}", it->version) : std::format("{} files", p.files.size()), newer ? 0xffcb76 : 0xa1afbf, [&] {
                if (it != packagesShelf.end())
                    run = [this, file = it->from] { lookAtPackage(file); };
            });
            rowItem(-ui::GetFrameHeight() - 4 * scaleFactor());
            ui::SetCursorPosY(ui::GetCursorPosY() + 8 * scaleFactor());
            if (button("##remove", "trash"))
                run = [this, p] { packageLeaving = p, packageRemoveScripts = true; };
            check.mark("remove package " + p.name);
            ui::SetItemTooltip("Take it out of the project");
            ui::PopID();
        }
    }
    void packagesOnShelf(std::function<void()>& run) {
        if (button("Bring a file...", "import", Look::Filled))
            run = [this] {
                if (auto from = pickFile("Package\0*.aqua-pack\0", false, "aqua-pack"); !from.empty()) {
                    const auto p = readPackage(from); // Only a good one.
                    fs::create_directories(packageShelf());
                    fs::copy_file(from, packageShelf() / (p.id() + ".aqua-pack"), fs::copy_options::overwrite_existing);
                    readPackages();
                }
            };
        hint("All your projects share the shelf. It is the folder Packages of AQUA.");
        for (auto& p : packagesShelf) {
            ui::PushID(p.id().c_str());
            const auto* here = packageHere(p.id());
            packageRow(p, !here ? std::format("{} files", p.files.size()) : here->version == p.version ? "In this project" : std::format("This project has version {}", here->version),
                       here && here->version < p.version ? 0xffcb76 : 0xa1afbf, [&] { run = [this, file = p.from] { lookAtPackage(file); }; });
            rowItem(-2 * ui::GetFrameHeight() - 8 * scaleFactor());
            ui::SetCursorPosY(ui::GetCursorPosY() + 8 * scaleFactor());
            if (button("##version", "plus"))
                run = [this, p] { nextVersion(p); };
            check.mark("next version " + p.name);
            ui::SetItemTooltip("Make version %d from this project", p.version + 1);
            ui::SameLine();
            ui::SetCursorPosY(ui::GetCursorPosY() + 8 * scaleFactor());
            if (button("##away", "trash"))
                run = [this, p] { recycle(p.from), readPackages(), message = p.name + " is in the Recycle Bin"; };
            check.mark("off the shelf " + p.name);
            ui::SetItemTooltip("Off the shelf. Projects that have it keep it");
            ui::PopID();
        }
    }
    void packageMaking(std::function<void()>& run) {
        const float s = scaleFactor();
        ui::BeginDisabled(sim || selected < 0 || selected >= int(level.objects.size()));
        if (button("Add the selected object", "plus", Look::Filled))
            run = [this] { selectionToPackage(); };
        ui::EndDisabled();
        check.mark("package selection");
        ui::SetItemTooltip("Saves it as a prefab, with all below it");
        ui::SetNextItemWidth(-1);
        searchBox("##find for package", "Find file or script...", packageQuery, sizeof(packageQuery));
        ui::BeginChild("package files", {0, std::max(ui::GetContentRegionAvail().y - 8.6f * ui::GetFrameHeightWithSpacing(), 90 * s)}, ImGuiChildFlags_Borders);
        auto row = [&](const std::string& name, const std::string& label, std::set<std::string>& picked) {
            if (!matches(label, packageQuery))
                return;
            bool on = picked.contains(name);
            if (tick(label.c_str(), &on))
                on ? void(picked.insert(name)) : void(picked.erase(name)), packageFresh = false;
            check.mark("pick " + label);
        };
        for (auto& f : packageFiles)
            row(f, f, packagePicked);
        for (auto& f : scriptFiles)
            row(f, "Script " + f, packagePickedScripts);
        ui::EndChild();
        if (!packageFresh)
            gatherPackage();
        const auto chosen = packagePicked.size() + packagePickedScripts.size();
        hint(!packageProblem.empty() ? packageProblem : !chosen ? "Choose files. What they need goes along by itself."
             : std::format("{} files go in: {} that you chose, and {} that they need.", packageGoes.size(), chosen, packageGoes.size() - std::min(chosen, packageGoes.size())),
             packageProblem.empty() ? 0xa1afbf : 0xffcb76);
        if (ui::IsItemHovered() && !packageGoes.empty() && ui::BeginTooltip()) {
            for (auto& f : packageGoes)
                ui::TextUnformatted(f.name.c_str());
            ui::EndTooltip();
        }
        field("Name", .25f), ui::InputText("##package name", packageName, sizeof(packageName));
        check.mark("package name");
        field("Made by", .25f), ui::InputText("##package maker", packageMaker, sizeof(packageMaker));
        field("What it is", .25f), ui::InputText("##package about", packageAbout, sizeof(packageAbout));
        field("Version", .25f), ui::DragInt("##package version", &packageVersion, .1f, 1, 1000000, "%d", ImGuiSliderFlags_AlwaysClamp);
        check.mark("package version");
        ui::BeginDisabled(packageGoes.empty() || !packageProblem.empty() || !*packageName);
        if (button("Put it on the shelf", "save", Look::Primary))
            run = [this] {
                if (const auto to = onShelf(); fs::exists(to))
                    if (const auto old = readPackage(to); old.maker != packageMaker || old.version >= packageVersion)
                        throw std::runtime_error(std::format("The shelf has {} {}{}. Use a higher version, or another name", old.name, old.version, old.maker.empty() ? "" : " by " + old.maker));
                makePackage(onShelf());
                packagePage = PackagePage::Shelf;
            };
        check.mark("package to shelf");
        flow(wideOf("Save as a file...", true));
        if (button("Save as a file...", "file", Look::Filled))
            run = [this] {
                if (auto to = pickFile("Package\0*.aqua-pack\0", true, "aqua-pack"); !to.empty())
                    makePackage(to);
            };
        ui::EndDisabled();
    }
    void packageLook(std::function<void()>& run) {
        const float s = scaleFactor();
        auto& p = *packageShown;
        const auto* here = packageHere(p.id());
        if (ui::Button("Back"))
            run = [this] { packageShown.reset(); };
        check.mark("package back");
        ui::SameLine();
        ui::AlignTextToFramePadding();
        ui::Text("%s  %d%s%s", p.name.c_str(), p.version, p.maker.empty() ? "" : "  by ", p.maker.c_str());
        if (!p.about.empty())
            hint(p.about);
        bool programs = false, work = !here || here->version != p.version;
        for (auto& [what, f] : packageChanges) {
            const bool taken = what == PackageChange::New || what == PackageChange::Newer || packageReplace.contains(f.name);
            programs |= f.script && taken, work |= taken || what == PackageChange::Gone;
        }
        const float foot = (programs ? 4.6f : 1.2f) * ui::GetFrameHeightWithSpacing() + (packageCodeOf.empty() ? 0 : 170 * s);
        ui::BeginChild("package list", {0, std::max(ui::GetContentRegionAvail().y - foot, 80 * s)}, ImGuiChildFlags_Borders);
        for (auto& [what, f] : packageChanges) {
            static constexpr std::pair<const char*, unsigned> words[]{{"New", 0x7fe0a0}, {"Already here", 0x8190a2}, {"Newer", 0x7fd0ff}, {"You changed it", 0xffcb76}, {"You have another one", 0xffcb76}, {"Goes away", 0xff8c8c}};
            ui::PushID(f.name.c_str());
            const auto at = ui::GetCursorScreenPos();
            const float wide = ui::GetContentRegionAvail().x;
            if (listRow("##file", f.script && packageCodeOf == f.name) && f.script && what != PackageChange::Gone)
                run = [this, f] { packageCode = readPackageFile(*packageShown, f), packageCodeOf = f.name; };
            check.mark("package file " + f.name);
            if (f.script)
                ui::SetItemTooltip("A script. Click to read it");
            auto* d = ui::GetWindowDrawList();
            const float y = at.y + (ui::GetFrameHeight() - ui::GetTextLineHeight()) / 2;
            icon(d, {at.x + 12 * s, at.y + ui::GetFrameHeight() / 2}, f.script ? "script" : "file", ui::GetColorU32(ImGuiCol_Text), 14 * s);
            d->AddText({at.x + 26 * s, y}, ui::GetColorU32(ImGuiCol_Text), f.name.c_str());
            const bool asks = what == PackageChange::Changed || what == PackageChange::Other;
            const auto [text, color] = words[what];
            const float box = asks ? tickWide("Replace") + 8 * s : 0, left = at.x + wide - ui::CalcTextSize(text).x - box - 8 * s;
            d->AddRectFilled({left - 6 * s, at.y + 1}, {at.x + wide, at.y + ui::GetFrameHeight() - 1}, ui::GetColorU32(ImGuiCol_FrameBg));
            d->AddText({left, y}, ui::GetColorU32(rgb(color)), text);
            if (asks) {
                rowItem(-box);
                bool on = packageReplace.contains(f.name);
                if (tick("Replace", &on))
                    on ? void(packageReplace.insert(f.name)) : void(packageReplace.erase(f.name));
                check.mark("replace " + f.name);
                ui::SetItemTooltip("Yours goes to the Recycle Bin. Off: yours stays");
            }
            ui::PopID();
        }
        ui::EndChild();
        if (!packageCodeOf.empty()) {
            ui::BeginChild("package code", {0, 162 * s}, ImGuiChildFlags_Borders, ImGuiWindowFlags_HorizontalScrollbar);
            ui::TextUnformatted(packageCode.data(), packageCode.data() + packageCode.size());
            ui::EndChild();
        }
        if (programs) {
            hint("This package has scripts. A script is a program: when AQUA builds it, it can do all that you can do on this computer. Take scripts only from somebody that you trust. Click one to read it.", 0xffcb76);
            tick("I trust who made it", &packageTrust);
            check.mark("trust package");
        }
        ui::BeginDisabled(sim || !work || (programs && !packageTrust));
        if (button(!work ? "All of it is here" : !here ? "Add to the project" : here->version > p.version ? "Go back to this version" : "Update", "check", Look::Primary))
            run = [this] { takePackage(); };
        ui::EndDisabled();
        check.mark("package take");
    }
    void packagesPanel() {
        if (packagesOpen) {
            const float s = scaleFactor();
            openBeside("Inspector");
            ui::SetNextWindowSize({340 * s, 560 * s}, ImGuiCond_FirstUseEver);
            if (ui::Begin("Packages", &packagesOpen)) {
                std::function<void()> run; // After the lists: it changes them.
                if (!project) {
                    packagesRead = false;
                    ui::TextWrapped("Open a project first. A package takes parts of one project to another one.");
                } else {
                    if (!packagesRead || ui::IsWindowAppearing())
                        attempt([&] { readPackages(), listForPackage(); });
                    if (packageShown)
                        packageLook(run);
                    else {
                        auto tab = [&](const char* name, PackagePage page) {
                            if (choice(name, packagePage == page))
                                packagePage = page, attempt([&] { listForPackage(); });
                            check.mark(std::string("packages ") + name);
                        };
                        tab("In this project", PackagePage::Project), ui::SameLine(), tab("Shelf", PackagePage::Shelf), ui::SameLine(), tab("Make one", PackagePage::Make);
                        ui::Spacing();
                        packagePage == PackagePage::Project ? packagesOfProject(run) : packagePage == PackagePage::Shelf ? packagesOnShelf(run) : packageMaking(run);
                    }
                }
                if (run)
                    attempt(run);
            }
            ui::End();
        }
        if (packageLeaving && !ui::IsPopupOpen("Remove package"))
            ui::OpenPopup("Remove package");
        Dialog dialog("Remove package", strong);
        if (!dialog)
            return;
        ui::TextWrapped("Take %s out of the project? Its files go to the Recycle Bin. Files that you changed stay.", packageLeaving->name.c_str());
        hint("Levels that use them show them as missing.");
        if (packageLeaving->scripts()) {
            tick("Also its scripts", &packageRemoveScripts);
            check.mark("remove scripts too");
            hint("All your projects share the scripts.");
        }
        const int hit = dialog.answers(*this, {{"Cancel", "keep package"}, {"Remove", "remove package now", Look::Danger}});
        if (hit >= 0 || dialog.cancelled)
            ui::CloseCurrentPopup();
        if (hit == 1)
            attempt([&] { leavePackage(packageRemoveScripts); });
        else if (hit == 0 || dialog.cancelled)
            packageLeaving.reset();
    }
