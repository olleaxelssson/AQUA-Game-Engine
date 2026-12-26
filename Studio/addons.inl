    // File > Export a patch and Export a mod. See addon.hpp.
    char modName[41]{}, modMaker[61]{}, modAbout[301]{};
    bool modAsked = false, modLevel = true;
    std::string modProblem;
    void exportPatchTo(const fs::path& released, const fs::path& to) {
        struct Fresh { // The game as it is now.
            fs::path at = fs::temp_directory_path() / std::format("AQUA-patch-{}", GetCurrentProcessId());
            ~Fresh() {
                std::error_code none;
                fs::remove_all(at, none);
            }
        } fresh;
        exportTo(fresh.at, gameName());
        exportPatch(released, fresh.at, to);
        message = std::format("The patch {} has {} KB. Players put it beside the game", to.filename().string(), fs::file_size(to) >> 10);
    }
    void exportModTo(const fs::path& to, Mod mod, bool withLevel) {
        for (auto& s : scenes) // Other levels come from their files.
            if (withLevel && &s != &scenes[size_t(active)] && s.dirty())
                throw std::runtime_error("Save or close this tab first: " + fs::path(s.file).filename().string());
        exportMod(withLevel ? std::optional(level) : std::nullopt, file, std::move(mod), (project ? project->folder : fs::current_path()) / "Replace", to);
        message = std::format("The mod {} has {} KB", to.filename().string(), fs::file_size(to) >> 10);
    }
    void patchDialog() {
        auto released = pickFolder(L"Choose the folder of the exported game that the players have");
        if (released.empty())
            return;
        if (auto to = pickFile("Patch\0*.patch\0", true, "patch"); !to.empty())
            exportPatchTo(released, to);
    }
    void modDialog() {
        if (std::exchange(modAsked, false))
            ui::OpenPopup("Export a mod");
        Dialog dialog("Export a mod", strong, 460);
        if (!dialog)
            return;
        field("Name", .2f), ui::InputText("##mod name", modName, sizeof(modName));
        check.mark("mod name");
        field("Made by", .2f), ui::InputText("##mod maker", modMaker, sizeof(modMaker));
        field("What it does", .2f), ui::InputText("##mod about", modAbout, sizeof(modAbout));
        ui::Checkbox("With the open level", &modLevel);
        ui::SetItemTooltip("And all that its exits lead to. It needs an object named Player start");
        hint("Files in the folder Replace of the project take the place of pictures, sounds and models of the game with the same name. A mod has no scripts.");
        if (!modProblem.empty())
            hint(modProblem);
        const int hit = dialog.answers(*this, {{"Cancel", "mod cancel"}, {"Export...", "mod export", Look::Primary, !*modName}});
        if (hit == 1) {
            modProblem.clear();
            try {
                Mod mod{modName, modMaker, modAbout};
                mod.id(); // Its name must work, before the player of the dialog looks for a place.
                if (auto to = pickFile("Mod\0*.mod\0", true, "mod"); !to.empty())
                    exportModTo(to, mod, modLevel), ui::CloseCurrentPopup();
            } catch (const std::exception& e) {
                modProblem = e.what();
            }
        }
        if (hit == 0 || dialog.cancelled)
            ui::CloseCurrentPopup(), modProblem.clear();
    }
