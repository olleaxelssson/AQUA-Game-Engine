    // Keyframe animation of the selected object (engine/keyframes.hpp). The Animator component has the file, and each finished
    // change is saved in it at once, so there is nothing to lose and Play always shows the newest.
    Keyframes anim;
    std::string animPath; // The file in anim. Empty: the selected object has none.
    std::vector<Keyframes> animUndo, animRedo;
    std::optional<Keyframes> animBefore; // While a change goes on.
    bool animOpen = false, animPlaying = false, animRecording = false, animScrub = false, animFocused = false;
    float animTime = 0;
    int animKey = -1;
    std::set<int> animMore; // The other keys that are selected with it.
    std::vector<Keyframes::Key> animCopied; // The first one is at time 0.
    void pickKey(int k) { animKey = k, animMore.clear(); }
    bool keyPicked(int k) const { return k == animKey || animMore.contains(k); }
    void removeKeys() {
        if (animKey < 0 || animMore.size() + 1 >= anim.keys.size()) // One must stay.
            return;
        animChange();
        for (int k = int(anim.keys.size()); k-- > 0;)
            if (keyPicked(k))
                anim.keys.erase(anim.keys.begin() + k);
        pickKey(-1);
    }
    void copyAnimKeys() {
        if (animKey < 0)
            return;
        animCopied.clear();
        for (int k = 0; k < int(anim.keys.size()); k++)
            if (keyPicked(k))
                animCopied.push_back(anim.keys[size_t(k)]);
        for (size_t k = animCopied.size(); k-- > 0;)
            animCopied[k].time -= animCopied[0].time;
        message = std::format("Copied {} keys", animCopied.size());
    }
    void pasteAnimKeys() { // At the playhead, in place of keys that are there.
        if (animCopied.empty() || anim.keys.empty())
            return;
        animChange(), pickKey(-1);
        for (auto k : animCopied) {
            k.time = std::round((k.time + animTime) * 100) / 100;
            std::erase_if(anim.keys, [&](auto& other) { return std::abs(other.time - k.time) < .005f; });
            anim.keys.insert(std::upper_bound(anim.keys.begin(), anim.keys.end(), k, [](auto& a, auto& b) { return a.time < b.time; }), k);
            anim.length = std::max(anim.length, k.time);
        }
        const float from = std::round(animTime * 100) / 100, to = from + animCopied.back().time;
        for (int k = 0; k < int(anim.keys.size()); k++)
            for (auto& c : animCopied)
                if (const float t = anim.keys[size_t(k)].time; t >= from - .005f && t <= to + .005f && std::abs(t - from - c.time) < .006f)
                    animKey < 0 ? void(animKey = k) : void(animMore.insert(k));
        if (animKey >= 0)
            animMore.erase(animKey);
    }
    void dragKeys(int k, float to) {
        float low = -1e9f, high = 1e9f;
        const int n = int(anim.keys.size());
        for (int i = 0; i < n; i++)
            if (keyPicked(i)) {
                const float t = anim.keys[size_t(i)].time;
                if (!i || !keyPicked(i - 1))
                    low = std::max(low, (i ? anim.keys[size_t(i - 1)].time + .01f : 0) - t);
                if (i + 1 == n || !keyPicked(i + 1))
                    high = std::min(high, (i + 1 < n ? anim.keys[size_t(i + 1)].time - .01f : anim.length) - t);
            }
        const float way = std::clamp(to - anim.keys[size_t(k)].time, low, std::max(low, high));
        for (int i = 0; i < n; i++)
            if (keyPicked(i))
                anim.keys[size_t(i)].time += way;
        animTime = anim.keys[size_t(k)].time;
    }
    // A name for a new file in a folder of the project.
    std::string newAsset(const std::string& folder, std::string stem, const std::string& type) const {
        for (char& c : stem)
            if (std::strchr("/\\:*?\"<>|", c))
                c = '_';
        auto place = fs::absolute(project ? project->folder : fs::absolute(file).parent_path()) / folder;
        fs::create_directories(place);
        for (int n = 1;; n++)
            if (auto path = place / (stem + (n > 1 ? " " + std::to_string(n) : "") + type); !fs::exists(path))
                return path.lexically_normal().string();
    }
    Component* animatorOf(int object) {
        if (object < 0 || object >= int(level.objects.size()))
            return nullptr;
        for (auto& c : level.objects[object].components)
            if (c.type == "Animator")
                return &c;
        return nullptr;
    }
    void animChange() { // Before each change.
        if (!animBefore)
            animBefore = anim;
    }
    void animTravel(std::vector<Keyframes>& from, std::vector<Keyframes>& to) {
        if (from.empty() || animBefore)
            return;
        to.push_back(anim);
        anim = std::move(from.back());
        from.pop_back();
        pickKey(-1);
        anim.save(animPath);
    }
    // The file of the selected object, and the end of a change.
    void animFollow() {
        if (animBefore && !ui::IsMouseDown(0) && !ui::IsAnyItemActive()) {
            animUndo.push_back(std::move(*animBefore));
            if (animUndo.size() > 80)
                animUndo.erase(animUndo.begin());
            animRedo.clear(), animBefore.reset();
            anim.save(animPath);
        }
        auto* c = animatorOf(selected);
        auto path = c ? c->file : std::string();
        if (path == animPath || animBefore)
            return;
        animPath = path;
        anim = {}, animUndo.clear(), animRedo.clear(), pickKey(-1), animTime = 0;
        animPlaying = animRecording = false;
        if (!path.empty())
            anim = Keyframes::load(path);
    }
    void useAnimation(const std::string& path) { // On the selected object.
        Keyframes::load(path);
        if (!animatorOf(selected)) {
            select(selected);
            addComponent("Animator");
        } else
            history(level);
        animatorOf(selected)->file = fs::absolute(path).lexically_normal().string();
    }
    void record() {
        animRecording = true, animPlaying = false;
        if (tool == 0)
            tool = 1; // Select has no handles to make keys with.
    }
    void newAnimation() {
        if (level.objects.empty())
            throw std::runtime_error("Select an object first");
        auto& o = level.objects[selected];
        if (auto problem = componentProblem(o, {"Animator", {}}); !problem.empty())
            throw std::runtime_error(problem);
        auto path = newAsset("Animations", o.name, ".anim");
        Keyframes{2, {{}}}.save(path);
        useAnimation(path);
        animFollow();
        record();
        animTime = 1;
        message = "New animation " + fs::path(path).filename().string();
    }
    // Where the selected object is at the playhead. Nothing while it stands in its own place.
    std::optional<Transform> animPose() const {
        if (!animOpen || sim || animPath.empty() || anim.keys.empty() || level.objects.empty() || !(animRecording || animPlaying || animScrub))
            return {};
        return anim.pose(level.objects[selected].transform, animTime);
    }
    void animPath3d() { // Called by overlays(), after aim().
        if (!animOpen || sim || anim.keys.size() < 2 || level.objects.empty() || level.objects[selected].parent >= 0)
            return;
        auto& home = level.objects[selected].transform;
        auto color = IM_COL32(255, 203, 118, 220);
        for (int k = 0; k < 64; k++)
            line(anim.pose(home, anim.length * k / 64).position, anim.pose(home, anim.length * (k + 1) / 64).position, color, 2);
        for (auto& k : anim.keys)
            note(home.position + k.move, std::format("{:.1f} s", k.time), color);
    }
    void animTimeline() {
        const float s = scaleFactor(), row = ui::GetTextLineHeight() + 12 * s, left = 14 * s;
        auto p = ui::GetCursorScreenPos();
        const float width = std::max(ui::GetContentRegionAvail().x, 200.f), span = width - 2 * left, high = row * 2.2f;
        auto* draw = ui::GetWindowDrawList();
        auto x = [&](float t) { return p.x + left + t / anim.length * span; };
        auto at = [&](float px) { return std::clamp(std::round((px - p.x - left) / span * anim.length * 100) / 100, 0.f, anim.length); };
        draw->AddRectFilled(p, {p.x + width, p.y + high}, IM_COL32(16, 21, 28, 255), 4 * s);
        ruler(p, left, span, high, anim.length);
        for (size_t k = 0; k + 1 < anim.keys.size(); k++) // The way from key to key.
            draw->AddLine({x(anim.keys[k].time), p.y + row * 1.6f}, {x(anim.keys[k + 1].time), p.y + row * 1.6f},
                          anim.keys[k].way == Keyframes::Way::Hold ? IM_COL32(90, 104, 122, 255) : IM_COL32(255, 203, 118, 150), 3 * s);
        ui::InvisibleButton("anim ruler", {width, row});
        check.mark("anim ruler");
        animScrub = ui::IsItemActive();
        if (animScrub)
            animTime = at(ui::GetIO().MousePos.x), animPlaying = false;
        for (int k = 0; k < int(anim.keys.size()); k++) {
            auto& key = anim.keys[k];
            const float r = 7 * s, cx = x(key.time), cy = p.y + row * 1.6f;
            ui::PushID(k);
            ui::SetCursorScreenPos({cx - r, cy - r});
            ui::InvisibleButton("key", {2 * r, 2 * r});
            check.mark("anim key " + std::to_string(k));
            if (ui::IsItemActivated()) {
                animTime = key.time, animPlaying = false;
                if (!ui::GetIO().KeyCtrl) {
                    if (!keyPicked(k))
                        pickKey(k);
                } else if (animMore.erase(k))
                    ;
                else if (k != animKey) {
                    if (animKey >= 0)
                        animMore.insert(animKey);
                    animKey = k;
                } else if (!animMore.empty())
                    animKey = animMore.extract(animMore.begin()).value();
            }
            if (ui::IsItemActive() && keyPicked(k) && ui::IsMouseDragging(0, 3))
                animChange(), dragKeys(k, at(ui::GetIO().MousePos.x));
            if (ui::IsItemDeactivated() && !animBefore && !ui::GetIO().KeyCtrl)
                pickKey(k); // A click on one of many.
            ui::SetItemTooltip("%.2f s   Drag to another time. Ctrl+click: more keys, Ctrl+C and Ctrl+V: copy them to the white line", key.time);
            draw->AddQuadFilled({cx - r, cy}, {cx, cy - r}, {cx + r, cy}, {cx, cy + r}, keyPicked(k) ? IM_COL32(255, 255, 255, 255) : IM_COL32(255, 203, 118, 255));
            ui::PopID();
        }
        const float now = x(animTime);
        draw->AddLine({now, p.y}, {now, p.y + high}, IM_COL32(255, 255, 255, 230), 1.5f);
        draw->AddTriangleFilled({now - 6 * s, p.y}, {now + 6 * s, p.y}, {now, p.y + 8 * s}, IM_COL32(255, 255, 255, 255));
        ui::SetCursorScreenPos(p);
        ui::Dummy({width, high + 4 * s});
    }
    void animFields() {
        if (animKey < 0 || animKey >= int(anim.keys.size())) {
            ui::TextDisabled("Record, move the white line to a time, then move, turn or scale the object in the 3D view. Each change makes a key.");
            return;
        }
        auto k = anim.keys[animKey];
        bool edited = false;
        Vec3 degrees = k.turn * (180 / pi);
        int way = int(k.way);
        const float half = (ui::GetContentRegionAvail().x - 2 * ui::GetStyle().ItemSpacing.x) / 2, high = 2 * ui::GetFrameHeightWithSpacing();
        ui::BeginChild("move and turn", {half, high});
        edited |= axes("Move (m)", &k.move.x, .02f, 0, 0, "%.2f", [](int) { ui::SetItemTooltip("Meters from its own place"); });
        if (axes("Turn (deg)", &degrees.x, 1, 0, 0, "%.0f", [](int) { ui::SetItemTooltip("Degrees from its own direction. 360 is one round."); }))
            k.turn = degrees * (pi / 180), edited = true;
        ui::EndChild();
        ui::SameLine(0, 2 * ui::GetStyle().ItemSpacing.x);
        ui::BeginChild("scale and way", {0, high});
        edited |= axes("Scale", &k.scale.x, .01f, .01f, 100, "%.2f", [](int) { ui::SetItemTooltip("1 is its own size"); });
        field("To the next");
        ui::SetNextItemWidth(-wideOf("Delete key") - ui::GetStyle().ItemSpacing.x);
        if (ui::Combo("##way", &way, "Smooth\0Straight\0Hold, then jump\0Slow start\0Slow end\0Too far, then back\0Bounce\0"))
            k.way = Keyframes::Way(way), edited = true;
        if (edited)
            animChange(), anim.keys[animKey] = k;
        ui::SameLine();
        ui::BeginDisabled(anim.keys.size() < animMore.size() + 2);
        if (flatButton("Delete key"))
            removeKeys();
        check.mark("anim delete");
        ui::EndDisabled();
        ui::EndChild();
        if (animRecording)
            hint("Recording: move, turn or scale the object in the view to set this key.");
    }
    void animatorPanel() {
        animFocused = animScrub = false;
        if (!animOpen)
            return;
        attempt([&] { animFollow(); });
        const float s = scaleFactor();
        float bottom = ui::GetMainViewport()->WorkPos.y + ui::GetMainViewport()->WorkSize.y, high = std::max(bottom - vy - vh, 215 * s);
        ui::SetNextWindowPos({vx, bottom - high}, ImGuiCond_FirstUseEver); // Over the bottom panels, so that the 3D view stays free.
        ui::SetNextWindowSize({std::min(std::max(560 * s, vw), width - vx), high}, ImGuiCond_FirstUseEver);
        if (ui::Begin("Animator", &animOpen)) {
            animFocused = ui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows);
            if (sim)
                ui::TextDisabled("Stop the game to change an animation.");
            else if (level.objects.empty())
                ui::TextDisabled("Add an object first.");
            else if (animPath.empty()) {
                ui::TextWrapped("%s has no animation. An animation moves, turns and scales an object over time.", level.objects[selected].name.c_str());
                if (primary(("Animate " + level.objects[selected].name).c_str()))
                    attempt([&] { newAnimation(); });
                check.mark("animate object");
                ui::TextDisabled("Or drag an .anim file from Content to the 3D view to use it again. Clips of imported characters play with the component Animate.");
            } else if (anim.keys.empty()) // Editing would write over a file that has an error.
                ui::TextWrapped("%s has no keys, or it cannot be read. See the Console.", animPath.c_str());
            else {
                auto* c = animatorOf(selected);
                const bool loop = !c->values.contains("loop") || c->values["loop"] > 0;
                if (animPlaying) {
                    animTime += float(bx::toSeconds<double>(timer.getDeltaTime()));
                    if (animTime >= anim.length)
                        animTime = loop ? std::fmod(animTime, anim.length) : anim.length, animPlaying = loop;
                }
                if (button(animPlaying ? "Pause" : "Play", animPlaying ? "pause" : "play", Look::Filled)) {
                    animPlaying = !animPlaying;
                    if (animTime >= anim.length)
                        animTime = 0;
                }
                check.mark("anim play");
                ui::SameLine();
                if (animRecording)
                    ui::PushStyleColor(ImGuiCol_Button, rgb(0xa8323e));
                const bool was = animRecording;
                if (ui::Button(was ? "Recording" : "Record"))
                    was ? void(animRecording = false) : record();
                if (was)
                    ui::PopStyleColor();
                check.mark("anim record");
                ui::SetItemTooltip("While it is on, moving the object in the 3D view makes keys. The object keeps its own place in the scene.");
                ui::SameLine();
                if (button("Key", "plus", Look::Filled)) {
                    animChange();
                    auto& home = level.objects[selected].transform;
                    pickKey(int(anim.set(home, animTime, anim.pose(home, animTime))));
                }
                check.mark("anim add");
                ui::SameLine();
                ui::BeginDisabled(animUndo.empty());
                if (button("##Undo", "undo"))
                    attempt([&] { animTravel(animUndo, animRedo); });
                check.mark("anim undo");
                ui::SetItemTooltip("Undo");
                ui::EndDisabled();
                ui::SameLine();
                ui::BeginDisabled(animRedo.empty());
                if (button("##Redo", "redo"))
                    attempt([&] { animTravel(animRedo, animUndo); });
                ui::SetItemTooltip("Redo");
                ui::EndDisabled();
                if (std::count_if(level.objects.begin(), level.objects.end(), [&](auto& o) { auto* a = findComponent(o, "Animator"); return a && a->file == animPath; }) > 1) {
                    ui::SameLine();
                    if (button("Own copy", "copy"))
                        attempt([&] {
                            const auto path = newAsset("Animations", level.objects[selected].name, ".anim");
                            anim.save(path);
                            useAnimation(path);
                        });
                    check.mark("anim own");
                    ui::SetItemTooltip("Other objects of this scene use the same file. With a copy, changes here leave them alone.");
                }
                const auto now = std::format("{:.2f} of", animTime), name = fs::path(animPath).filename().string();
                atRight(tickWide("Loop") + ui::CalcTextSize((now + name).c_str()).x + 75 * s + 3 * ui::GetStyle().ItemSpacing.x);
                bool again = loop;
                if (tick("Loop", &again)) {
                    history(level);
                    c->values["loop"] = again;
                }
                ui::SameLine();
                ui::AlignTextToFramePadding();
                ui::TextDisabled("%s", now.c_str());
                ui::SameLine();
                ui::SetNextItemWidth(75 * s);
                float length = anim.length;
                if (ui::DragFloat("##length", &length, .02f, std::max(.1f, anim.keys.empty() ? 0 : anim.keys.back().time), 3600, "%.2f s", ImGuiSliderFlags_AlwaysClamp))
                    animChange(), anim.length = length, animTime = std::min(animTime, length);
                ui::SetItemTooltip("Length");
                ui::SameLine();
                ui::AlignTextToFramePadding();
                ui::TextDisabled("%s", name.c_str());
                animTimeline();
                animFields();
            }
        }
        ui::End();
    }
