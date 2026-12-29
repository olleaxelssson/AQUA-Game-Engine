    // What each person sets for themself: colors, keys and workspaces. The files are beside AQUA and are not in the project.
    // --- Colors. The editor names its colors by those of the theme Night, and rgb changes them to those of the chosen theme.
    static inline int theme = 4, accent = 8;
    int shownTheme = theme, shownAccent = accent;
    static constexpr const char* themeNames[]{"Night", "Black", "Grey", "Light", "Graphite"};
    static constexpr std::pair<const char*, unsigned> accents[]{{"Teal", 0x63e1cf}, {"Blue", 0x6fb3ff}, {"Violet", 0xb49bff}, {"Pink", 0xff9bd2},
                                                                {"Red", 0xff8f87}, {"Orange", 0xffb074}, {"Yellow", 0xf5d76e}, {"Green", 0x8fdc8a}, {"Azure", 0x258fe1}};
    static ImVec4 plain(unsigned c) { return {float(c >> 16) / 255, float((c >> 8) & 255) / 255, float(c & 255) / 255, 1}; }
    static unsigned blend(unsigned a, unsigned b, float part) {
        unsigned out = 0;
        for (int at : {16, 8, 0})
            out |= unsigned(std::lround(mix(float(a >> at & 255), float(b >> at & 255), part))) << at;
        return out;
    }
    static float brightness(unsigned c) { return (float(c >> 16) * .3f + float(c >> 8 & 255) * .59f + float(c & 255) * .11f) / 255; }
    static unsigned themed(unsigned c) {
        if (!theme && !accent)
            return c;
        // From the back to the front: window, tab bars, fields, panels, menus, empty pictures, buttons, lines, quiet text, dim text, text.
        static constexpr unsigned greys[][5]{{0x0d1117, 0x000000, 0x1a1a1a, 0xc9d0d8, 0x000000}, {0x0f141b, 0x050607, 0x202020, 0xdfe4ea, 0x141516}, {0x10151c, 0x050607, 0x202020, 0xdfe4ea, 0x1a1b1c},
                                             {0x191f28, 0x0e1013, 0x2d2d2d, 0xf5f7f9, 0x2b2c2f}, {0x1d2530, 0x15181c, 0x343434, 0xe8ecf0, 0x333337}, {0x222b37, 0x181b20, 0x383838, 0xffffff, 0x333337},
                                             {0x242b38, 0x181b20, 0x3a3a3a, 0xe3e8ee, 0x1f2023}, {0x303b4b, 0x272b32, 0x484848, 0xcfd7e0, 0x3e3d41}, {0x34404e, 0x2e333a, 0x4a4a4a, 0xb9c3ce, 0x1d1d20},
                                             {0x6b7a8c, 0x7a828c, 0x8a8a8a, 0x748090, 0x8c8d91}, {0xa1afbf, 0xadb5be, 0xb4b4b4, 0x4d5968, 0xbcbdc1}, {0xe4eaf2, 0xf4f6f8, 0xe6e6e6, 0x18202a, 0xe6e6e7}};
        for (auto& g : greys)
            if (g[0] == c)
                return g[theme];
        const bool light = theme == 3;
        const unsigned own = accents[accent].second, main = light ? blend(own, 0, .52f) : own, panel = greys[3][theme];
        if (theme == 4) // What is chosen is grey here, and the accent marks only values and the tab in use.
            switch (c) {
            case 0x215157: return 0x46464b;
            case 0x385566: return 0x4f4f54;
            case 0x21696d: return 0x5b5b61;
            }
        switch (c) {
        case 0x63e1cf: return main;
        case 0x75ecda: return blend(main, 0xffffff, .1f);
        case 0x94f4e3: return blend(main, 0xffffff, light ? .15f : .35f);
        case 0x48bfaf: return blend(main, 0, .15f);
        case 0xb2fff1: return blend(main, light ? 0 : 0xffffff, .5f);
        case 0x215157: return blend(panel, main, light ? .22f : .28f);
        case 0x21696d: return blend(panel, main, light ? .34f : .4f);
        case 0x385566: return blend(greys[7][theme], main, .22f);
        case 0x092527: return light ? 0xffffff : blend(own, 0, .88f);
        }
        return !light ? c : brightness(c) > .45f ? blend(c, 0, .5f) : blend(c, 0xffffff, .72f); // Signs and marks: dark on light.
    }
    static ImVec4 rgb(unsigned c) { return plain(themed(c)); }
    void followTheme() { // Before the frame begins.
        if (shownTheme == theme && shownAccent == accent)
            return;
        shownTheme = theme, shownAccent = accent;
        ui::GetStyle() = originalStyle;
        workspaceStyle();
        originalStyle = ui::GetStyle();
        appliedScale = 0; // applyScale puts the size back.
        if (!automated)
            std::ofstream(engineRoot / "Studio.theme") << theme << ' ' << accent << '\n';
    }
    void themeSettings() {
        const float s = scaleFactor();
        field("Theme");
        combo("##theme", &theme, themeNames, int(std::size(themeNames)));
        check.mark("theme");
        field("Accent");
        const float side = ui::GetFrameHeight();
        for (int i = 0; i < int(std::size(accents)); i++) {
            if (i)
                ui::SameLine(0, 4 * s);
            ui::PushID(i);
            if (ui::InvisibleButton("accent", {side, side}))
                accent = i;
            check.mark(std::string("accent ") + accents[i].first);
            ui::SetItemTooltip("%s", accents[i].first);
            const auto a = ui::GetItemRectMin();
            const ImVec2 middle{a.x + side / 2, a.y + side / 2};
            auto* d = ui::GetWindowDrawList();
            d->AddCircleFilled(middle, side * .3f, ui::GetColorU32(plain(accents[i].second)));
            if (accent == i || ui::IsItemHovered())
                d->AddCircle(middle, side * .42f, ui::GetColorU32(accent == i ? ImGuiCol_Text : ImGuiCol_Border), 0, 1.5f * s);
            ui::PopID();
        }
    }
    // --- Keys. Those that a person can change. The mouse, the arrow keys and Ctrl with + and - stay as they are.
    struct Shortcut {
        const char *id, *name;
        ImGuiKeyChord normal, now = normal;
    };
    std::vector<Shortcut> shortcutKeys{
        {"save", "Save scene", ImGuiMod_Ctrl | ImGuiKey_S}, {"undo", "Undo", ImGuiMod_Ctrl | ImGuiKey_Z}, {"redo", "Redo", ImGuiMod_Ctrl | ImGuiKey_Y},
        {"redo2", "Redo, second key", ImGuiMod_Ctrl | ImGuiMod_Shift | ImGuiKey_Z}, {"find", "Find anything", ImGuiMod_Ctrl | ImGuiKey_K},
        {"play", "Play and stop", ImGuiKey_F5}, {"select", "Select tool", ImGuiKey_Q}, {"move", "Move tool", ImGuiKey_W}, {"rotate", "Rotate tool", ImGuiKey_E},
        {"scale", "Scale tool", ImGuiKey_R}, {"focus", "Focus on the selection", ImGuiKey_F}, {"rename", "Rename object", ImGuiMod_Ctrl | ImGuiKey_R},
        {"clone", "Clone", ImGuiMod_Ctrl | ImGuiKey_D}, {"delete", "Delete", ImGuiKey_Delete}, {"copy", "Copy", ImGuiMod_Ctrl | ImGuiKey_C},
        {"paste", "Paste", ImGuiMod_Ctrl | ImGuiKey_V}, {"group", "Group", ImGuiMod_Ctrl | ImGuiKey_G}, {"all", "Select all", ImGuiMod_Ctrl | ImGuiKey_A},
        {"hide", "Hide or show the selection", ImGuiKey_H}, {"solo", "Show only the selection", ImGuiMod_Shift | ImGuiKey_H}, {"drop", "Drop to floor", ImGuiKey_End},
        {"maximize", "Only the 3D view", ImGuiMod_Ctrl | ImGuiKey_Space}, {"history", "History", ImGuiMod_Ctrl | ImGuiKey_H}, {"help", "Help", ImGuiKey_F1},
        {"commands", "Command line", ImGuiKey_F2}, {"performance", "Performance", ImGuiKey_F4}};
    bool keysOpen = false;
    int keyAsked = -1; // The one that waits for a key.
    char keyQuery[64]{};
    const Shortcut& shortcut(std::string_view id) const {
        return *std::ranges::find_if(shortcutKeys, [&](auto& k) { return id == k.id; });
    }
    bool pressed(const char* id) const {
        const auto now = shortcut(id).now;
        return now && ui::IsKeyChordPressed(now, ImGuiInputFlags_None);
    }
    static std::string chordName(ImGuiKeyChord chord) {
        std::string out;
        for (auto [mod, name] : {std::pair{ImGuiMod_Ctrl, "Ctrl+"}, {ImGuiMod_Shift, "Shift+"}, {ImGuiMod_Alt, "Alt+"}})
            if (chord & mod)
                out += name;
        return chord ? out + ui::GetKeyName(ImGuiKey(chord & ~ImGuiMod_Mask_)) : out;
    }
    static ImGuiKeyChord chordOf(std::string text) { // 0: none, or not a key.
        ImGuiKeyChord out = 0;
        for (auto [mod, name] : {std::pair{ImGuiMod_Ctrl, std::string("Ctrl+")}, {ImGuiMod_Shift, "Shift+"}, {ImGuiMod_Alt, "Alt+"}})
            if (text.starts_with(name))
                out |= mod, text.erase(0, name.size());
        for (int k = ImGuiKey_NamedKey_BEGIN; k < ImGuiKey_NamedKey_END; k++)
            if (text == ui::GetKeyName(ImGuiKey(k)))
                return out | k;
        return 0;
    }
    std::string keyFor(std::string_view id) const { return chordName(shortcut(id).now); }
    std::string withKey(const char* what, std::string_view id) const {
        auto key = keyFor(id);
        return key.empty() ? what : std::string(what) + "   " + key;
    }
    void setKey(size_t at, ImGuiKeyChord chord) { // Another one with this key loses it.
        for (auto& k : shortcutKeys)
            if (chord && k.now == chord && &k != &shortcutKeys[at])
                k.now = 0, message = std::string(k.name) + " has no key now";
        shortcutKeys[at].now = chord;
        if (automated && !check.enabled)
            return;
        std::ofstream out(engineRoot / "Studio.keys");
        for (auto& k : shortcutKeys)
            if (k.now != k.normal)
                out << k.id << ' ' << (k.now ? chordName(k.now) : "none") << '\n';
    }
    void loadPersonal() {
        if (automated)
            return;
        if (int t = 0, a = 0; std::ifstream(engineRoot / "Studio.theme") >> t >> a)
            theme = std::clamp(t, 0, int(std::size(themeNames)) - 1), accent = std::clamp(a, 0, int(std::size(accents)) - 1);
        std::ifstream marked(engineRoot / "Studio.favorites");
        for (std::string line; std::getline(marked, line);)
            favorites.push_back(line);
        std::ifstream keys(engineRoot / "Studio.keys");
        for (std::string id, chord; keys >> id >> chord;)
            for (auto& k : shortcutKeys)
                if (id == k.id)
                    k.now = chord == "none" ? 0 : chordOf(chord) ? chordOf(chord) : k.now;
    }
    void askedKey() { // Takes the next key for the row that waits.
        if (keyAsked < 0)
            return;
        for (int k = ImGuiKey_NamedKey_BEGIN; k < ImGuiKey_GamepadStart; k++) {
            if ((k >= ImGuiKey_LeftCtrl && k <= ImGuiKey_RightSuper) || !ui::IsKeyPressed(ImGuiKey(k), false))
                continue;
            if (k != ImGuiKey_Escape)
                setKey(size_t(keyAsked), k | (ui::GetIO().KeyMods & (ImGuiMod_Ctrl | ImGuiMod_Shift | ImGuiMod_Alt)));
            keyAsked = -1;
            return;
        }
    }
    void keysPanel() {
        if (!keysOpen)
            return void(keyAsked = -1);
        const float s = scaleFactor();
        ui::SetNextWindowSize({440 * s, 520 * s}, ImGuiCond_FirstUseEver);
        ui::SetNextWindowPos(ui::GetMainViewport()->GetCenter(), ImGuiCond_FirstUseEver, {.5f, .5f});
        if (ui::Begin("Shortcut keys", &keysOpen, ImGuiWindowFlags_NoCollapse)) {
            ui::SetNextItemWidth(-1);
            searchBox("##find key", "Find an action or a key", keyQuery, sizeof(keyQuery));
            hint("Click a key and press the new one. Esc keeps the old one.");
            ui::BeginChild("Keys", {0, -ui::GetFrameHeightWithSpacing()});
            const float wide = 150 * s, little = ui::GetFrameHeight();
            const float right = ui::GetCursorPosX() + ui::GetContentRegionAvail().x;
            for (int i = 0; i < int(shortcutKeys.size()); i++) {
                auto& k = shortcutKeys[size_t(i)];
                const auto name = chordName(k.now);
                if (!matches(k.name, keyQuery) && !matches(name, keyQuery))
                    continue;
                ui::PushID(k.id);
                ui::AlignTextToFramePadding();
                ui::TextUnformatted(k.name);
                ui::SameLine(right - wide - 2 * (little + 4 * s));
                if (page(keyAsked == i ? "Press a key...###key" : name.empty() ? "No key###key" : (name + "###key").c_str(), keyAsked == i, rgb(0x303b4b)))
                    keyAsked = keyAsked == i ? -1 : i;
                check.mark(std::string("key ") + k.id);
                ui::SameLine(right - 2 * little - 4 * s);
                ui::BeginDisabled(!k.now);
                if (button("##none", "close"))
                    setKey(size_t(i), 0);
                ui::SetItemTooltip("No key");
                ui::EndDisabled();
                ui::SameLine(0, 4 * s);
                ui::BeginDisabled(k.now == k.normal);
                if (button("##normal", "undo"))
                    setKey(size_t(i), k.normal);
                ui::SetItemTooltip("Back to %s", chordName(k.normal).c_str());
                ui::EndDisabled();
                ui::PopID();
            }
            if (!*keyQuery && section("Always the same")) {
                for (auto [key, does] : {std::pair{"Right drag", "Turn the view"}, {"Right button and W A S D Q E", "Fly. Shift is faster"}, {"Middle drag", "Move the view"}, {"Wheel", "Zoom"},
                                         {"Left drag", "Select what is in the box"}, {"Ctrl and click", "Add to the selection"}, {"1 to 9", "Go to a view that you kept"}, {"Ctrl and 1 to 9", "Keep this view"},
                                         {"Ctrl and + or -", "Size of the interface"}, {"Ctrl+0", "Normal size"}, {"Esc", "Stop walking"}}) {
                    field(key, .55f);
                    ui::TextWrapped("%s", does);
                }
            }
            ui::EndChild();
            if (flatButton("All back to normal"))
                for (size_t i = 0; i < shortcutKeys.size(); i++)
                    setKey(i, shortcutKeys[i].normal);
        }
        ui::End();
        askedKey();
    }
    // --- Workspaces: where the panels are and which tools are open, under a name.
    std::vector<std::pair<const char*, bool*>> toolFlags() {
        return {{"physics", &physicsOpen}, {"assets", &assetsOpen}, {"cutscene", &cutOpen}, {"story", &storyOpen}, {"states", &statesOpen}, {"surface", &surfaceOpen}, {"effect", &effectOpen}, {"mixer", &mixerOpen}, {"look", &lookOpen}, {"timeline", &timelineOpen}, {"brain", &brainOpen}, {"animator", &animOpen}, {"clips", &posesOpen},
                {"pixels", &artOpen}, {"sounds", &soundsOpen}, {"textures", &texturesOpen}, {"playtest", &playtestOpen}, {"explorer", &explorerOpen}, {"scripts", &scriptsOpen}, {"collector", &collectorOpen}, {"packages", &packagesOpen}, {"terrain", &terrainOpen},
                {"place", &placeOpen}, {"tiles", &tilesOpen}, {"performance", &performanceOpen}, {"report", &reportOpen}, {"commands", &commandOpen}, {"history", &historyOpen}, {"compare", &compareOpen}, {"check", &checkOpen}, {"help", &helpOpen}};
    }
    static constexpr std::pair<const char*, const char*> readyWorkspaces[]{
        {"Normal", ""}, {"Build a world", " terrain place "}, {"Animate", " animator clips cutscene states "}, {"Write a story", " story "}, {"Draw and record", " pixels sounds textures "}, {"Script", " scripts commands "}};
    char workspaceName[41]{};
    bool askWorkspace = false;
    fs::path workspaceFolder() const { return engineRoot / "Studio.workspaces"; }
    void openTools(const std::string& names) { // " a b "
        for (auto [name, on] : toolFlags())
            *on = names.find(" " + std::string(name) + " ") != std::string::npos;
    }
    void saveWorkspace(const std::string& name) {
        if (name.empty() || name.find_first_of("<>:\"/\\|?*") != std::string::npos || name.ends_with('.') || name.ends_with(' '))
            throw std::runtime_error("Use a name with letters, numbers and spaces");
        fs::create_directories(workspaceFolder());
        std::ofstream out(workspaceFolder() / (name + ".ini"), std::ios::binary);
        out << "tools";
        for (auto [tool, on] : toolFlags())
            if (*on)
                out << ' ' << tool;
        out << " \n" << ui::SaveIniSettingsToMemory();
        if (!out.flush())
            throw std::runtime_error("Could not save the workspace " + name);
        workspace = name;
        message = "Saved the workspace " + name;
    }
    std::string workspace = "Normal"; // The one in use.
    void useWorkspace(const std::string& name) {
        immersive = false;
        if (bigView)
            setBigView(false);
        for (auto [ready, tools] : readyWorkspaces)
            if (name == ready) {
                openTools(tools);
                restoreLayout.clear(), resetLayout = true, workspace = name;
                return;
            }
        const auto text = readText(workspaceFolder() / (name + ".ini"));
        const auto line = text.find('\n');
        if (!text.starts_with("tools") || line == text.npos)
            throw std::runtime_error("This is not a workspace: " + name);
        openTools(text.substr(5, line - 5));
        restoreLayout = text.substr(line + 1), resetLayout = false, workspace = name;
        if (oldLayout(restoreLayout)) // Its tools open, and the panels go to their usual places.
            restoreLayout.clear(), resetLayout = true;
    }
    static bool oldLayout(std::string_view ini) { return ini.find("[Window][Scene]") != ini.npos; } // Before the Hierarchy had its own name.
    // The workspaces as tabs below the menus. True: the button that keeps a new one.
    bool workspaceTabs() {
        std::string wanted;
        auto tab = [&](const std::string& name) {
            if (page(name.c_str(), workspace == name))
                wanted = name;
            check.mark("tab workspace " + name);
            ui::SameLine(0, 2 * scaleFactor());
        };
        for (auto [name, tools] : readyWorkspaces)
            tab(name);
        if (std::ranges::none_of(readyWorkspaces, [&](auto& w) { return workspace == w.first; }))
            tab(workspace);
        if (!wanted.empty())
            attempt([&] { useWorkspace(wanted); });
        const bool more = button("##new workspace", "plus");
        ui::SetItemTooltip("Keep the panels that you see as a workspace");
        return more;
    }
    void windowMenu() {
        if (flatButton("Window") || std::exchange(askWorkspace, false))
            ui::OpenPopup("Window menu"), workspaceName[0] = 0;
        check.mark("window");
        std::function<void()> run;
        if (Menu menu("Window menu", Menu::Below, 250); menu) {
            smallText("Workspaces");
            for (auto [name, tools] : readyWorkspaces) {
                if (ui::MenuItem(name))
                    run = [this, name] { useWorkspace(name); };
                check.mark(std::string("workspace ") + name);
            }
            std::error_code ec;
            for (auto& e : fs::directory_iterator(workspaceFolder(), ec)) {
                if (e.path().extension() != ".ini")
                    continue;
                const auto name = e.path().stem().string();
                ui::PushID(name.c_str());
                const float little = ui::GetFrameHeight();
                if (ui::Selectable(name.c_str(), false, ImGuiSelectableFlags_AllowOverlap, {ui::GetContentRegionAvail().x - little, 0}))
                    run = [this, name] { useWorkspace(name); };
                check.mark("workspace " + name);
                ui::SameLine();
                if (ui::SmallButton("x"))
                    run = [this, path = e.path()] { fs::remove(path); };
                ui::SetItemTooltip("Remove this workspace");
                ui::PopID();
            }
            ui::SetNextItemWidth(-ui::CalcTextSize("Save").x - 24 * scaleFactor());
            const bool enter = ui::InputTextWithHint("##workspace name", "Name for the one you see", workspaceName, sizeof(workspaceName), ImGuiInputTextFlags_EnterReturnsTrue);
            check.mark("workspace name");
            ui::SameLine();
            ui::BeginDisabled(!*workspaceName);
            if (ui::Button("Save") || (enter && *workspaceName)) {
                run = [this, name = std::string(workspaceName)] { saveWorkspace(name); };
                ui::CloseCurrentPopup();
            }
            ui::EndDisabled();
            ui::Separator();
            if (ui::MenuItem("History", keyFor("history").c_str(), historyOpen))
                historyOpen = !historyOpen;
            check.mark("open history");
            if (ui::MenuItem("Shortcut keys", nullptr, keysOpen))
                keysOpen = !keysOpen;
            check.mark("open keys");
            if (ui::MenuItem("Help", keyFor("help").c_str(), helpOpen))
                helpOpen = !helpOpen;
            check.mark("open help");
            if (ui::MenuItem("Learn", nullptr, learnOpen))
                learnOpen ? void(learnOpen = false) : openLearn();
            check.mark("open learn");
        }
        attempt(run);
    }
    // --- Notices: each new message shows for a moment over the 3D view.
    struct Notice {
        std::string text;
        Severity severity;
        double until;
    };
    std::vector<Notice> notices;
    bool showNotices = true;
    int noticed = 0;
    void followMessage() {
        if (message.told == noticed)
            return;
        noticed = message.told;
        if (message.empty() || !showNotices)
            return;
        auto severity = Severity::Info;
        const auto all = logHistory(); // Who writes an error logs the same words.
        for (size_t i = all.size() - std::min<size_t>(all.size(), 4); i < all.size(); i++)
            if (all[i].text.find(message) != std::string::npos)
                severity = std::max(severity, all[i].severity);
        const double now = ui::GetTime(), until = now + (severity > Severity::Info ? 9 : 4);
        if (auto same = std::ranges::find(notices, message, &Notice::text); same != notices.end())
            return void(same->until = until);
        notices.push_back({message, severity, until});
        if (notices.size() > 4)
            notices.erase(notices.begin());
    }
    void noticePanel() {
        followMessage();
        const double now = ui::GetTime();
        std::erase_if(notices, [&](auto& n) { return n.until <= now; });
        const float s = scaleFactor(), wide = std::min(340 * s, vw - 24 * s);
        if (wide < 120 * s)
            return;
        float bottom = vy + vh - 12 * s;
        constexpr auto flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoDocking | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoNav |
                               ImGuiWindowFlags_NoMove | ImGuiWindowFlags_AlwaysAutoResize;
        for (size_t i = notices.size(); i-- > 0;) { // The newest is the lowest.
            auto& n = notices[i];
            const unsigned color = n.severity == Severity::Error ? 0xff7066 : n.severity == Severity::Warning ? 0xffcb76 : 0x63e1cf;
            ui::SetNextWindowPos({vx + vw - 12 * s, bottom}, ImGuiCond_Always, {1, 1});
            ui::SetNextWindowSizeConstraints({wide, 0}, {wide, vh});
            ui::PushStyleVar(ImGuiStyleVar_Alpha, float(std::clamp((n.until - now) / .3, 0., 1.)));
            ui::PushStyleVar(ImGuiStyleVar_WindowPadding, {14 * s, 9 * s});
            ui::PushStyleColor(ImGuiCol_WindowBg, rgb(0x222b37));
            if (ui::Begin(std::format("##notice{}", i).c_str(), nullptr, flags)) {
                const auto p = ui::GetWindowPos();
                ui::GetWindowDrawList()->AddRectFilled({p.x, p.y}, {p.x + 4 * s, p.y + ui::GetWindowHeight()}, ui::GetColorU32(rgb(color)), 3 * s);
                ui::PushTextWrapPos(0);
                ui::TextUnformatted(n.text.c_str());
                ui::PopTextWrapPos();
                if (ui::IsWindowHovered()) {
                    n.until = std::max(n.until, now + 1); // It stays while one reads it.
                    if (ui::IsMouseClicked(0)) {
                        n.until = now;
                        if (n.severity > Severity::Info)
                            showConsole = true, showProfiler = false, ui::SetWindowFocus("Console");
                    }
                }
                bottom -= ui::GetWindowHeight() + 6 * s;
            }
            ui::End();
            ui::PopStyleColor();
            ui::PopStyleVar(2);
        }
    }
