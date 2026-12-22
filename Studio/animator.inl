    // Keyframe animation of the selected object (engine/keyframes.hpp). The Animator component has the file, and each finished
    // change is saved in it at once, so there is nothing to lose and Play always shows the newest.
    Keyframes anim;
    std::string animPath; // The file in anim. Empty: the selected object has none.
    std::vector<Keyframes> animUndo, animRedo;
    std::optional<Keyframes> animBefore; // While a change goes on.
    bool animOpen = false, animPlaying = false, animRecording = false, animScrub = false, animFocused = false;
    float animTime = 0;
    int animKey = -1;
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
        animKey = -1;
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
        anim = {}, animUndo.clear(), animRedo.clear(), animKey = -1, animTime = 0;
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
            if (ui::IsItemActivated())
                animKey = k, animTime = key.time, animPlaying = false;
            if (ui::IsItemActive() && ui::IsMouseDragging(0, 3)) {
                animChange();
                const float low = k ? anim.keys[k - 1].time + .01f : 0, top = k + 1 < int(anim.keys.size()) ? anim.keys[k + 1].time - .01f : anim.length;
                animTime = key.time = std::clamp(at(ui::GetIO().MousePos.x), low, std::max(low, top));
            }
            ui::SetItemTooltip("%.2f s   Drag to another time", key.time);
            draw->AddQuadFilled({cx - r, cy}, {cx, cy - r}, {cx + r, cy}, {cx, cy + r}, animKey == k ? IM_COL32(255, 255, 255, 255) : IM_COL32(255, 203, 118, 255));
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
        const float third = (ui::GetContentRegionAvail().x - 2 * ui::GetStyle().ItemSpacing.x) / 3;
        Vec3 degrees = k.turn * (180 / pi);
        int way = int(k.way);
        ui::PushItemWidth(third);
        edited |= ui::DragFloat3("##move", &k.move.x, .02f, 0, 0, "%.2f m");
        ui::SetItemTooltip("Move: meters from its own place");
        ui::SameLine();
        if (ui::DragFloat3("##turn", &degrees.x, 1, 0, 0, "%.0f deg"))
            k.turn = degrees * (pi / 180), edited = true;
        ui::SetItemTooltip("Turn: degrees from its own direction. 360 is one round.");
        ui::SameLine();
        edited |= ui::DragFloat3("##scale", &k.scale.x, .01f, .01f, 100, "%.2f x", ImGuiSliderFlags_AlwaysClamp);
        ui::SetItemTooltip("Scale: 1 is its own size");
        ui::PopItemWidth();
        ui::SetNextItemWidth(200 * scaleFactor());
        if (ui::Combo("##way", &way, "Smooth to the next key\0Straight to the next key\0Hold, then jump\0"))
            k.way = Keyframes::Way(way), edited = true;
        if (edited)
            animChange(), anim.keys[animKey] = k;
        ui::SameLine();
        ui::BeginDisabled(anim.keys.size() < 2);
        if (ui::Button("Delete key"))
            animChange(), anim.keys.erase(anim.keys.begin() + animKey), animKey = -1;
        check.mark("anim delete");
        ui::EndDisabled();
    }
    void animatorPanel() {
        animFocused = animScrub = false;
        if (!animOpen)
            return;
        attempt([&] { animFollow(); });
        const float s = scaleFactor();
        float bottom = ui::GetMainViewport()->WorkPos.y + ui::GetMainViewport()->WorkSize.y, high = std::max(bottom - vy - vh, 215 * s);
        ui::SetNextWindowPos({vx, bottom - high}, ImGuiCond_FirstUseEver); // Over the bottom panels, so that the 3D view stays free.
        ui::SetNextWindowSize({std::max(560 * s, vw), high}, ImGuiCond_FirstUseEver);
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
                if (primary(animPlaying ? "Pause" : "Play", {60 * s, 0})) {
                    animPlaying = !animPlaying;
                    if (animTime >= anim.length)
                        animTime = 0;
                }
                check.mark("anim play");
                ui::SameLine();
                if (animRecording)
                    ui::PushStyleColor(ImGuiCol_Button, rgb(0xb93a48));
                const bool was = animRecording;
                if (ui::Button(was ? "Recording" : "Record"))
                    was ? void(animRecording = false) : record();
                if (was)
                    ui::PopStyleColor();
                check.mark("anim record");
                ui::SetItemTooltip("While it is on, moving the object in the 3D view makes keys. The object keeps its own place in the scene.");
                ui::SameLine();
                if (ui::Button("+ Key")) {
                    animChange();
                    auto& home = level.objects[selected].transform;
                    animKey = int(anim.set(home, animTime, anim.pose(home, animTime)));
                }
                check.mark("anim add");
                ui::SameLine();
                ui::BeginDisabled(animUndo.empty());
                if (ui::Button("Undo"))
                    attempt([&] { animTravel(animUndo, animRedo); });
                check.mark("anim undo");
                ui::EndDisabled();
                ui::SameLine();
                ui::BeginDisabled(animRedo.empty());
                if (ui::Button("Redo"))
                    attempt([&] { animTravel(animRedo, animUndo); });
                ui::EndDisabled();
                ui::SameLine();
                bool again = loop;
                if (ui::Checkbox("Loop", &again)) {
                    history(level);
                    c->values["loop"] = again;
                }
                ui::SameLine();
                ui::AlignTextToFramePadding();
                ui::Text("%.2f /", animTime);
                ui::SameLine();
                ui::SetNextItemWidth(75 * s);
                float length = anim.length;
                if (ui::DragFloat("##length", &length, .02f, std::max(.1f, anim.keys.empty() ? 0 : anim.keys.back().time), 3600, "%.2f s", ImGuiSliderFlags_AlwaysClamp))
                    animChange(), anim.length = length, animTime = std::min(animTime, length);
                ui::SetItemTooltip("Length");
                ui::SameLine();
                ui::TextDisabled("%s", fs::path(animPath).filename().string().c_str());
                animTimeline();
                animFields();
            }
        }
        ui::End();
    }
