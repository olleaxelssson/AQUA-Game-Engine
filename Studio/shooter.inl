    strike::Rules rules, savedRules; // savedRules: as in the file, to find unsaved edits.
    std::optional<strike::Round> battle;
    bool briefing = false;
    bool tactical = false, matchOpen = false, matchPause = false, centered = false;
    std::string matchNote;
    void readMatch() {
        tactical = matchOpen = false;
        matchNote.clear();
        rules = {};
        auto path = project->folder / "match.settings";
        if (fs::exists(path)) {
            try {
                strike::Rules tmp;
                tmp.load(path);
                rules = tmp;
                tactical = true;
                angle = .05f;
                elevation = .92f;
                distance = 34;
                camera.target = {};
            } catch (const std::exception& e) {
                matchOpen = true;
                matchNote = e.what();
            }
        }
        savedRules = rules;
    }
    void saveRules() {
        rules.save(project->folder);
        savedRules = rules;
    }
    void startMatch() {
        try {
            battle.emplace(level, rules);
            gpu->request(battle->scene, jobs);
            briefing = matchPause = true;
            centered = false;
            matchNote.clear();
        } catch (const std::exception& e) {
            battle.reset();
            matchOpen = true;
            matchNote = e.what();
        }
    }
    void matchPanel() {
        if (!matchOpen || !project || sim)
            return;
        ui::SetNextWindowSize({442 * scaleFactor(), 545 * scaleFactor()}, ImGuiCond_FirstUseEver);
        if (ui::Begin("Match Designer", &matchOpen)) {
            try {
                if (button("Test match", "play", Look::Primary))
                    startMatch();
                check.mark("test match");
                ui::SameLine();
                if (ui::Button("Save match")) {
                    strike::Round verify(level, rules);
                    save(file);
                    saveRules();
                    tactical = true;
                    matchNote = "Saved map and project rules.";
                    if (check.fps) {
                        std::ofstream out(engineRoot / "fps.log", std::ios::app);
                        out << "saved\n";
                        strike::Input input{};
                        input.switchTo = -1;
                        verify.pos = verify.site.center;
                        verify.pos.y = 0;
                        input.use = true;
                        verify.rules.reaction = 4;
                        verify.rules.upload = 1;
                        for (int i = 0; i < 390; i++)
                            verify.tick(input, 1.f / 120);
                        if (verify.armed && verify.score == 1)
                            out << "upload\n";
                        verify.reset();
                        verify.time = .001f;
                        input.use = false;
                        verify.tick(input, .01f);
                        if (verify.loss == 1)
                            out << "timeout\n";
                        verify.reset();
                        verify.bots.resize(1);
                        input.fire = true;
                        verify.tick(input, .01f);
                        if (verify.score == 2 && verify.kills == 1)
                            out << "elimination\n";
                        verify.reset();
                        input.fire = false;
                        input.switchTo = 1;
                        verify.tick(input, .01f);
                        if (verify.slot == 1)
                            out << "sidearm\n";
                        verify.reset();
                        verify.rules.damage = 100;
                        verify.rules.reaction = .1f;
                        for (int i = 0; i < 360; i++)
                            verify.tick(input, 1.f / 120);
                        if (verify.loss == 2)
                            out << "defeat\n";
                    }
                }
                check.mark("save match");
                ui::SameLine();
                if (ui::Button("Validate")) {
                    strike::Round verify(level, rules);
                    matchNote = "Spawn and uplink paths verified.";
                }
                if (!tactical)
                    ui::TextWrapped(
                        "Save match enables FPS Play for this project. Start with a flat floor at Y = 0.");
                if (!matchNote.empty())
                    hint(matchNote);
                if (ui::BeginTabBar("match", ImGuiTabBarFlags_DrawSelectedOverline)) {
                    if (ui::BeginTabItem("Arena")) {
                        const float each = (ui::GetContentRegionAvail().x - 3 * ui::GetStyle().ItemSpacing.x) / 4 / scaleFactor();
                        int starts = 0, sites = 0, guards = 0;
                        for (int k = 1; k <= 4; k++) {
                            if (k > 1)
                                ui::SameLine();
                            if (button(k == 1 ? "Start" : k == 2 ? "Guard" : k == 3 ? "Site" : "Cover", "plus", Look::Filled, each)) {
                                auto next = level;
                                next.objects.push_back(strike::marker(k, {0, k == 3 ? .02f : k == 4 ? 1.f : .9f, 0}));
                                replace(std::move(next), int(level.objects.size()));
                            }
                        }
                        for (int i = 0; i < int(level.objects.size()); i++) {
                            auto& o = level.objects[i];
                            int k = strike::kind(o);
                            if (!k || k == 4)
                                continue;
                            ui::PushID(i);
                            (k == 1 ? starts : k == 2 ? guards : sites)++;
                            const auto p = o.transform.position;
                            const bool hit = ui::Selectable("##marker", selected == i, 0, {0, ui::GetFrameHeight()});
                            const auto a = ui::GetItemRectMin(), b = ui::GetItemRectMax();
                            const float s = scaleFactor(), y = a.y + ui::GetStyle().FramePadding.y;
                            const auto place = std::format("{:.1f} / {:.1f}", p.x, p.z);
                            auto* d = ui::GetWindowDrawList();
                            icon(d, {a.x + 14 * s, (a.y + b.y) / 2}, k == 1 ? "flag" : k == 2 ? "person" : "focus", ui::GetColorU32(rgb(k == 1 ? 0x63e1cf : k == 2 ? 0xff7066 : 0xffcb76)), 14 * s);
                            d->AddText({a.x + 28 * s, y}, ui::GetColorU32(ImGuiCol_Text), o.name.c_str());
                            d->AddText({b.x - 8 * s - ui::CalcTextSize(place.c_str()).x, y}, ui::GetColorU32(ImGuiCol_TextDisabled), place.c_str());
                            if (hit) {
                                select(i);
                                focus();
                            }
                            ui::PopID();
                        }
                        ui::Spacing();
                        ui::TextColored(rgb(starts == 1 && sites == 1 && guards >= 1 && guards <= 12 ? 0xe4eaf2 : 0xffcb76), "%d of 1 start, %d of 1 site, %d guards (1 to 12)", starts, sites, guards);
                        hint("New parts appear at the scene origin: move them in the view. Keep the tag in brackets when you rename one. "
                             "Fixed bodies use their box bounds. Keep play inside 40 m, and rotate around Y only. "
                             "The yaw of the start is where the player looks. The X and Z scale of the site is the upload area.");
                        ui::EndTabItem();
                    }
                    if (ui::BeginTabItem("Rules")) {
                        slider("##First to", &rules.wins, 1, 12, "First to  %d rounds", ImGuiSliderFlags_AlwaysClamp);
                        slider("##Round", &rules.seconds, 15, 300, "Round  %d s", ImGuiSliderFlags_AlwaysClamp);
                        slider("##Upload", &rules.upload, 1, 40, "Upload  %.2f s", ImGuiSliderFlags_AlwaysClamp);
                        slider("##Health", &rules.health, 1, 500, "Player health  %d", ImGuiSliderFlags_AlwaysClamp);
                        slider("##Damage", &rules.damage, 1, 100, "Guard damage  %d", ImGuiSliderFlags_AlwaysClamp);
                        slider("##Reaction", &rules.reaction, .1f, 4, "Reaction  %.2f s", ImGuiSliderFlags_AlwaysClamp);
                        slider("##Sensitivity", &rules.sensitivity, .1f, 4, "Mouse speed  %.2f", ImGuiSliderFlags_AlwaysClamp);
                        slider("##Volume", &rules.volume, 0, 1, "Volume  %.2f", ImGuiSliderFlags_AlwaysClamp);
                        ui::EndTabItem();
                    }
                    const bool guns = ui::BeginTabItem("Loadout");
                    check.mark("loadout page");
                    if (guns) {
                        for (int i : {0, 1}) {
                            ui::PushID(i);
                            auto& g = rules.guns[i];
                            hint(i ? "2   Kestrel, sidearm" : "1   Vesper, carbine", 0x63e1cf);
                            slider("##Magazine", &g.mag, 1, 100, "Magazine  %d", ImGuiSliderFlags_AlwaysClamp);
                            slider("##Damage", &g.damage, 1, 200, "Damage  %d", ImGuiSliderFlags_AlwaysClamp);
                            slider("##Rate", &g.rpm, 60, 1200, "Rate  %.0f RPM", ImGuiSliderFlags_AlwaysClamp);
                            slider("##Recoil", &g.kick, 0, 5, "Recoil  %.2f", ImGuiSliderFlags_AlwaysClamp);
                            slider("##Reload", &g.reload, .2f, 5, "Reload  %.2f s", ImGuiSliderFlags_AlwaysClamp);
                            ui::PopID();
                        }
                        ui::EndTabItem();
                    }
                    ui::EndTabBar();
                }
            } catch (const std::exception& e) {
                matchNote = e.what();
            }
        }
        ui::End();
    }
    void matchAudio(int event) {
        if (!event || automated || !rules.volume)
            return;
        std::vector<short> samples(event > 3 ? 18000 : 8500);
        static std::mt19937 noise{53};
        for (int i = 0; i < int(samples.size()); i++) {
            float t = i / 44100.f, hiss = int(noise() % 2001) * .001f - 1;
            float a = event < 3    ? (hiss * .64f + sinf(t * (event == 1 ? 680 : 940)) * .4f) * expf(-t * 24)
                      : event == 3 ? hiss * .5f * (expf(-t * 80) + expf(-fabsf(t - .14f) * 110))
                                   : sinf(t *
                                          (event == 6   ? 1200
                                           : event == 5 ? 4100
                                                        : 5600) *
                                          (i < 8500 ? 1 : 1.5f)) *
                                         .4f * expf(-t * 6);
            samples[i] = short(a * 29000 * rules.volume);
        }
        voices[voiceIndex++ % voices.size()].play(std::move(samples));
    }
    void matchFrame() {
        auto& b = *battle;
        auto down = [](ImGuiKey k) { return ui::IsKeyDown(k); };
        auto tap = [](ImGuiKey k) { return ui::IsKeyPressed(k, false); };
        bool leave = tap(ImGuiKey_F1);
        if (tap(ImGuiKey_P) || tap(ImGuiKey_Escape)) {
            matchPause = !matchPause;
            briefing = false;
        }
        HWND hwnd = (HWND)entry::getNativeWindowHandle(entry::kDefaultWindowHandle);
        if (!automated && GetForegroundWindow() != hwnd)
            matchPause = true;
        if (!matchPause && !b.done() && !leave) {
            float dx = 0, dy = 0;
            if (!automated) {
                POINT c{LONG(width / 2), LONG(height / 2)}, p{};
                ClientToScreen(hwnd, &c);
                GetCursorPos(&p);
                float k = .0022f * rules.sensitivity * (1 - b.zoom * .5f);
                if (centered) {
                    dx = (p.x - c.x) * k;
                    dy = (p.y - c.y) * k;
                }
                SetCursorPos(c.x, c.y);
                centered = true;
                ui::SetMouseCursor(ImGuiMouseCursor_None);
            }
            strike::Input input{float(down(ImGuiKey_D)) - down(ImGuiKey_A),
                                float(down(ImGuiKey_W)) - down(ImGuiKey_S),
                                dx,
                                dy,
                                bool(mouse.m_buttons[entry::MouseButton::Left]),
                                bool(mouse.m_buttons[entry::MouseButton::Right]),
                                ui::GetIO().KeyShift,
                                down(ImGuiKey_E),
                                tap(ImGuiKey_R),
                                tap(ImGuiKey_1)   ? 0
                                : tap(ImGuiKey_2) ? 1
                                                  : -1};
            float dt =
                check.fps ? 1.f / 60 : std::clamp(float(bx::toSeconds<double>(timer.getDeltaTime())), .00001f, .08f);
            int steps = int(ceilf(dt * 120));
            for (int i = 0; i < steps; i++) {
                b.tick(input, dt / steps);
                matchAudio(b.sound);
                input.dx = input.dy = 0;
                input.reload = false;
                input.switchTo = -1;
            }
        } else
            centered = false;
        auto cam = b.draw();
        gpu->poll();
        auto effects = b.scene.look;
        effects.bloom = .15f;
        stats = gpu->render(b.scene, b.poses, cam, uint16_t(width), uint16_t(height), effects, 1);
        if (check.fps && check.frame % 10 == 0)
            std::ofstream(engineRoot / "fps.log", std::ios::app)
                << check.frame << " " << b.kills << " " << b.ammo[0] << " " << b.pos.z << " " << b.time << " "
                << matchPause << "\n";
        matchHud(b);
        if (b.done() || matchPause) {
            ui::SetNextWindowPos({width * .5f, height * .5f}, ImGuiCond_Always, {.5f, .5f});
            if (ui::Begin("Mission", nullptr, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoDecoration)) {
                ui::TextUnformatted(b.done()   ? b.won ? "MISSION COMPLETE" : "MISSION FAILED"
                                    : briefing ? "BREAKWATER    /    DEPLOYMENT"
                                               : "INTERMISSION");
                ui::Text("First to %d    /    %d eliminations", rules.wins, b.kills);
                ui::TextUnformatted("Clear all guards or link at A for 2s and survive.\n");
                ui::TextUnformatted(
                    "WASD move   Shift walk   LMB fire   RMB aim\n1 / 2 switch   R reload   E uplink   P pause");
                if (ui::Button(b.done() ? "Rematch" : briefing ? "Deploy" : "Resume") || tap(ImGuiKey_Enter)) {
                    if (b.done()) {
                        b.score = b.loss = b.kills = 0;
                        b.reset();
                    }
                    briefing = matchPause = false;
                }
                check.mark("deploy");
                ui::SameLine();
                if (ui::Button("Editor  [F1]"))
                    leave = true;
            }
            ui::End();
        }
        if (leave) {
            battle.reset();
            silence();
            gpu->request(level, jobs);
            if (check.fps)
                std::ofstream(engineRoot / "fps.log", std::ios::app) << "exit " << dirty() << "\n";
        }
    }
    void matchHud(strike::Round& b) {
        auto d = ui::GetBackgroundDrawList();
        float w = float(width), h = float(height), s = std::min(w / 1280, h / 720), cx = w * .5f, cy = h * .5f;
        constexpr auto glass = IM_COL32(7, 19, 29, 220), mint = IM_COL32(72, 255, 214, 255),
                       amber = IM_COL32(255, 176, 74, 255), white = IM_COL32(246, 250, 255, 255),
                       red = IM_COL32(255, 80, 57, 255);
        auto panel = [&](float x, float y, float a, float z) {
            d->AddRectFilled({x, y}, {x + a * s, y + z * s}, glass, 5 * s);
        };
        auto label = [&](float x, float y, float size, ImU32 color, std::string str, bool mid = false) {
            auto f = ui::GetFont();
            if (mid)
                x -= f->CalcTextSizeA(size * s, 10000, 0, str.c_str()).x * .5f;
            d->AddText(f, size * s, {x + 1, y + 1}, 0xb0000000, str.c_str());
            d->AddText(f, size * s, {x, y}, color, str.c_str());
        };
        if (b.hurt > 0)
            d->AddRect({0, 0}, {w, h}, IM_COL32(245, 44, 15, int(740 * b.hurt)), 0, 26 * s);
        panel(cx - 116 * s, 20 * s, 232, 54);
        label(cx - 81 * s, 29 * s, 34, mint, std::to_string(b.score), true);
        label(cx + 81 * s, 29 * s, 34, amber, std::to_string(b.loss), true);
        int t = std::max(0, int(ceilf(b.time)));
        label(cx, 31 * s, 29, t <= 10 ? amber : white, std::format("{:02}:{:02}", t / 60, t % 60), true);
        label(cx, 81 * s, 17, white,
              std::format("ROUND  {:02}    /    FIRST TO {}", b.score + b.loss + (b.delay <= 0), rules.wins), true);
        panel(22 * s, 20 * s, 180, 196);
        label(36 * s, 31 * s, 16, mint, "BREAKWATER   /   01");
        float radius = 20;
        for (auto& o : b.scene.objects)
            if (strike::kind(o) > 0 && o.transform.position.y > 0)
                radius = std::max(radius, std::max(fabsf(o.transform.position.x), fabsf(o.transform.position.z)) + 1);
        auto map = [&](Vec3 p) { return ImVec2{(112 + p.x * 78 / radius) * s, (131 - p.z * 78 / radius) * s}; };
        d->PushClipRect({24 * s, 51 * s}, {200 * s, 212 * s});
        for (auto& a : b.walls)
            if (a.center.y + a.half.y > .07f) {
                auto x = a.right * a.half.x, z = a.front * a.half.z;
                d->AddQuadFilled(map(a.center + x + z), map(a.center + x - z), map(a.center - x - z),
                                 map(a.center - x + z), 0xff776659);
            }
        auto site = map(b.site.center);
        d->AddCircleFilled(site, 10 * s, amber);
        label(site.x, site.y - 8 * s, 16, glass, "A", true);
        for (auto& g : b.bots)
            if (g.sees && g.hp > 0)
                d->AddCircleFilled(map(g.pos), 4 * s, red);
        Vec3 f{sinf(b.yaw), 0, cosf(b.yaw)}, r{f.z, 0, -f.x};
        d->AddTriangleFilled(map(b.pos + f * 2), map(b.pos - f + r * 1.3f), map(b.pos - f - r * 1.3f), mint);
        d->PopClipRect();
        int alive = 0;
        for (auto& g : b.bots)
            alive += g.hp > 0;
        label(26 * s, 224 * s, 17, white, std::format("{} GUARDS LEFT", alive));
        panel(w - 300 * s, 20 * s, 278, 56);
        label(w - 284 * s, 29 * s, 17, amber, b.armed ? "DEFEND THE UPLINK" : "A    /    SECURE THE UPLINK");
        label(w - 284 * s, 52 * s, 15, white,
              b.armed ? "Stay alive until upload completes" : "Hold E on site or clear all guards");
        if (b.feed > 0)
            label(w - 198 * s, 93 * s, 21, mint, b.message);
        panel(22 * s, h - 87 * s, 193, 63);
        label(36 * s, h - 76 * s, 35, mint, std::format("+  {}", b.hp));
        d->AddRectFilled({37 * s, h - 40 * s}, {(37 + 160.f * b.hp / rules.health) * s, h - 35 * s}, mint);
        panel(w - 282 * s, h - 87 * s, 260, 63);
        label(w - 266 * s, h - 65 * s, 19, mint, b.slot ? "2   KESTREL" : "1   VESPER");
        label(w - 144 * s, h - 72 * s, 31, white, std::format("{:02} / {}", b.ammo[b.slot], b.spare[b.slot]));
        label(cx, h - 52 * s, 16, white, "1 / 2   SWITCH      R   RELOAD      P   PAUSE      F1   EDITOR", true);
        if (b.delay > 0 && !b.done()) {
            panel(cx - 160 * s, cy - 47 * s, 320, 94);
            label(cx, cy - 35 * s, 30, b.won ? mint : amber, b.won ? "ROUND WON" : "ROUND LOST", true);
            label(cx, cy + 4 * s, 21, white, b.reason, true);
        } else if (!matchPause && !b.done()) {
            for (float a : {-1.f, 1.f})
                for (float j : {-1.f, 1.f}) {
                    if (b.hit > 0)
                        d->AddLine({cx + a * 9 * s, cy + j * 9 * s}, {cx + a * 16 * s, cy + j * 16 * s},
                                   b.head ? red : white, 3 * s);
                    float off = (4 + 7 * b.recoil) * s;
                    ImVec2 p{cx + (j > 0 ? a * off : 0), cy + (j < 0 ? a * off : 0)},
                        q{p.x + (j > 0 ? a * 7 * s : 0), p.y + (j < 0 ? a * 7 * s : 0)};
                    d->AddLine(p, q, glass, 4 * s);
                    d->AddLine(p, q, mint, 2 * s);
                }
            if (!b.armed && b.site.contains(b.pos))
                label(cx, cy + 50 * s, 22, mint, std::format("HOLD E   /   LINK   {:.0f}%", b.progress * 50), true);
            if (b.reloading > 0)
                label(cx, cy + 90 * s, 18, white, "RELOADING", true);
        }
    }
