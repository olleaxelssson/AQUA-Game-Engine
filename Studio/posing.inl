    // Clips made by hand (PoseClip in engine/animation.hpp): the bones of the selected character in the 3D view, and a window with the
    // keys. Each finished change is saved at once in the file beside the model.
    struct Posing {
        int object = 0;   // The selected one, with the character in it.
        int skin = 0;     // Its first object that follows the bones.
        std::string file;
        std::shared_ptr<const Rig> rig;
        std::vector<size_t> pairs;
        std::map<size_t, Vec3> ends;
        std::set<size_t> bones; // Those that move the skin.
        PoseClip clip;
        std::string saved; // The name in the file.
        std::vector<PoseClip> undo, redo;
        float time = 0;
        bool playing = false;
        int key = -1, bone = -1;
        bool end = false; // Of that bone, not where it begins.
        std::optional<PoseClip> before; // While a change goes on.
        std::vector<Matrix> from; // Of a drag, with its gizmo then and now.
        Matrix gizmoFrom, gizmoNow;
        bool gizmo = false;
        std::vector<Rig::Node> now() const { return clip.at(*rig, time); }
    };
    std::optional<Posing> posing;
    std::vector<Rig::Node> poseCopied;
    bool posesOpen = false, onionSkin = true, feetStay = true;
    std::vector<int> skinsBelow(int object) const {
        std::vector<int> out;
        for (int i = object; i < int(level.objects.size()); i++)
            for (int k = i; k >= 0 && isRigModel(level.objects[size_t(i)].model); k = level.objects[size_t(k)].parent)
                if (k == object) {
                    out.push_back(i);
                    break;
                }
        return out;
    }
    void startPosing(PoseClip (*make)(const Rig&, const std::string&), const std::string& name) {
        const auto skins = skinsBelow(selected);
        if (skins.empty())
            throw std::runtime_error("Select an imported character first");
        finishPosing(), finishShapeEdit(), shaping = -1;
        Posing p;
        p.object = selected, p.skin = skins[0];
        const auto& model = level.objects[size_t(skins[0])].model;
        p.file = model.substr(0, model.rfind('#'));
        p.rig = Rig::load(p.file);
        std::vector<RigSkin> loaded;
        for (int i : skins)
            if (auto& m = level.objects[size_t(i)].model; m.substr(0, m.rfind('#')) == p.file)
                loaded.push_back(RigSkin::load(m)), p.bones.insert(loaded.back().nodes.begin(), loaded.back().nodes.end());
        p.pairs = p.rig->pairs(), p.ends = boneEnds(*p.rig, loaded);
        p.clip = make(*p.rig, name);
        const bool fresh = !p.rig->find(p.clip.name);
        p.saved = p.clip.name;
        posing = std::move(p), posesOpen = true;
        if (tool == 0 || tool == 3)
            tool = 1;
        if (fresh)
            savePoses();
    }
    static std::string freeClip(const Rig& rig, std::string name) {
        const auto first = name;
        for (int n = 2; rig.find(name); n++)
            name = first + "_" + std::to_string(n);
        return name;
    }
    void newPoses(const std::string& name) {
        startPosing([](const Rig& rig, const std::string& n) { return PoseClip{freeClip(rig, n), 1, {{0, rig.rest}}}; }, name);
    }
    void openPoses(const std::string& name) { // A clip of the model stays as it is: this makes a copy with fewer keys.
        startPosing([](const Rig& rig, const std::string& n) {
            const auto* clip = rig.find(n);
            if (!clip)
                throw std::runtime_error("There is no clip " + n);
            auto out = PoseClip::of(rig, *clip);
            if (!clip->byHand)
                out.name = freeClip(rig, n + "_own");
            return out; }, name);
    }
    void savePoses() {
        keepClip(posing->file, posing->clip, posing->saved);
        posing->saved = posing->clip.name;
        rigNames.clear();
    }
    void finishPosing() {
        if (posing)
            posing.reset(), animations.emplace(); // It reads the clips again.
    }
    void poseChange() { // Before each change.
        if (!posing->before)
            posing->before = posing->clip;
    }
    void poseSettle() { // After it.
        auto& p = *posing;
        if (!p.before || ui::IsMouseDown(0) || ui::IsAnyItemActive())
            return;
        p.undo.push_back(std::move(*p.before)), p.before.reset(), p.redo.clear();
        if (p.undo.size() > 80)
            p.undo.erase(p.undo.begin());
        attempt([&] { savePoses(); });
    }
    void poseTravel(std::vector<PoseClip>& from, std::vector<PoseClip>& to) {
        if (from.empty() || posing->before)
            return;
        to.push_back(std::exchange(posing->clip, std::move(from.back())));
        from.pop_back(), posing->key = -1;
        savePoses();
    }
    void poseSet(std::vector<Rig::Node> nodes) { // At the playhead.
        poseChange();
        posing->playing = false;
        posing->key = int(posing->clip.set(posing->time, std::move(nodes)));
    }
    void poseCopy() { poseCopied = posing->now(), message = "Copied the pose"; }
    void posePaste() {
        if (poseCopied.size() == posing->rig->rest.size())
            poseSet(poseCopied);
    }
    void poseRemove() {
        auto& p = *posing;
        if (p.key < 0 || p.clip.keys.size() < 2) // One must stay.
            return;
        poseChange();
        p.clip.keys.erase(p.clip.keys.begin() + p.key), p.key = -1;
    }
    void poseRest(bool all) { // Of a bone, or of all.
        auto now = posing->now();
        if (all)
            now = posing->rig->rest;
        else if (posing->bone >= 0)
            now[size_t(posing->bone)] = posing->rig->rest[size_t(posing->bone)];
        poseSet(std::move(now));
    }
    void poseTimeline() {
        auto& p = *posing;
        auto& c = p.clip;
        const float s = scaleFactor(), row = ui::GetTextLineHeight() + 12 * s, left = 14 * s;
        const auto at0 = ui::GetCursorScreenPos();
        const float wide = std::max(ui::GetContentRegionAvail().x, 200.f), span = wide - 2 * left, high = row * 2.2f;
        auto* draw = ui::GetWindowDrawList();
        auto x = [&](float t) { return at0.x + left + t / c.length * span; };
        auto at = [&](float px) { return std::clamp(std::round((px - at0.x - left) / span * c.length * 100) / 100, 0.f, c.length); };
        draw->AddRectFilled(at0, {at0.x + wide, at0.y + high}, IM_COL32(16, 21, 28, 255), 4 * s);
        ruler(at0, left, span, high, c.length);
        ui::InvisibleButton("pose ruler", {wide, row});
        check.mark("pose ruler");
        if (check.enabled) // Times to click.
            for (float t : {.25f, .5f, .75f, 1.f})
                check.where[std::format("pose time {:g}", t)] = {x(t * c.length), at0.y + row / 2};
        if (ui::IsItemActive())
            p.time = at(ui::GetIO().MousePos.x), p.playing = false, p.key = -1;
        const float cy = at0.y + row * 1.6f, r = 7 * s;
        draw->AddLine({x(c.keys.front().time), cy}, {x(c.keys.back().time), cy}, IM_COL32(255, 203, 118, 150), 3 * s);
        for (int k = 0; k < int(c.keys.size()); k++) {
            const float cx = x(c.keys[size_t(k)].time);
            ui::PushID(k);
            ui::SetCursorScreenPos({cx - r, cy - r});
            ui::InvisibleButton("key", {2 * r, 2 * r});
            check.mark("pose key " + std::to_string(k));
            if (ui::IsItemActivated())
                p.key = k, p.time = c.keys[size_t(k)].time, p.playing = false;
            if (ui::IsItemActive() && ui::IsMouseDragging(0, 3) && p.key == k) {
                poseChange();
                const float low = k ? c.keys[size_t(k - 1)].time + .01f : 0, top = k + 1 < int(c.keys.size()) ? c.keys[size_t(k + 1)].time - .01f : c.length;
                p.time = c.keys[size_t(k)].time = std::clamp(at(ui::GetIO().MousePos.x), low, std::max(low, top));
            }
            ui::SetItemTooltip("%.2f s   Drag to another time. Delete removes it", c.keys[size_t(k)].time);
            draw->AddQuadFilled({cx - r, cy}, {cx, cy - r}, {cx + r, cy}, {cx, cy + r}, p.key == k ? IM_COL32(255, 255, 255, 255) : IM_COL32(255, 203, 118, 255));
            ui::PopID();
        }
        const float now = x(p.time);
        draw->AddLine({now, at0.y}, {now, at0.y + high}, IM_COL32(255, 255, 255, 230), 1.5f);
        draw->AddTriangleFilled({now - 6 * s, at0.y}, {now + 6 * s, at0.y}, {now, at0.y + 8 * s}, IM_COL32(255, 255, 255, 255));
        ui::SetCursorScreenPos(at0);
        ui::Dummy({wide, high + 4 * s});
    }
    void poseChoose() { // Without a clip.
        const auto* names = rigBelow(selected);
        if (!names) {
            ui::TextWrapped("Select an imported character. Here you make clips for it: turn its bones or pull its hands and feet, and set a pose at each time.");
            return;
        }
        std::function<void()> run;
        if (primary("New clip"))
            run = [this] { newPoses("own"); };
        check.mark("new clip");
        hint("Or change one. A clip of the model stays as it is, and you get a copy with fewer keys.");
        for (auto& name : names->clips) {
            if (ui::Selectable(name.c_str()))
                run = [this, name] { openPoses(name); };
            check.mark("clip " + name);
        }
        if (run)
            attempt(run);
    }
    void posesPanel() {
        if (posing && (sim || posing->object != selected || size_t(posing->skin) >= level.objects.size() || !level.objects[size_t(posing->skin)].model.starts_with(posing->file + "#")))
            finishPosing();
        if (!posesOpen)
            return finishPosing();
        const float s = scaleFactor(), bottom = ui::GetMainViewport()->WorkPos.y + ui::GetMainViewport()->WorkSize.y, high = std::max(bottom - vy - vh, 215 * s);
        ui::SetNextWindowPos({vx, bottom - high}, ImGuiCond_FirstUseEver);
        ui::SetNextWindowSize({std::min(std::max(620 * s, vw), width - vx), high}, ImGuiCond_FirstUseEver);
        std::function<void()> run;
        if (ui::Begin("Clip maker", &posesOpen)) {
            if (sim)
                ui::TextDisabled("Stop the game to change a clip.");
            else if (!posing)
                poseChoose();
            else {
                auto& p = *posing;
                auto& c = p.clip;
                if (p.playing)
                    p.time = std::fmod(p.time + float(bx::toSeconds<double>(timer.getDeltaTime())), c.length), p.key = -1;
                auto tip = [&](const char* mark, const char* text) { check.mark(mark), ui::SetItemTooltip("%s", text), ui::SameLine(); };
                if (button(p.playing ? "Pause" : "Play", p.playing ? "pause" : "play", Look::Filled))
                    p.playing = !p.playing;
                tip("pose play", "Shows the clip, again and again");
                if (button("Key", "plus", Look::Filled))
                    poseSet(p.now());
                tip("pose key", "Keeps the pose at the white line. A change of a bone does this too");
                if (button("Copy", "copy"))
                    poseCopy();
                tip("pose copy", "Copy the pose at the white line");
                ui::BeginDisabled(poseCopied.size() != p.rig->rest.size());
                if (ui::Button("Paste"))
                    posePaste();
                ui::EndDisabled();
                tip("pose paste", "The copied pose, at the white line");
                if (ui::Button("Mirror"))
                    poseSet(p.rig->mirrored(p.now()));
                tip("pose mirror", "Left and right change places in this pose");
                ui::BeginDisabled(p.undo.empty());
                if (button("##Undo", "undo"))
                    run = [this] { poseTravel(posing->undo, posing->redo); };
                ui::EndDisabled();
                tip("pose undo", "Undo");
                ui::BeginDisabled(p.redo.empty());
                if (button("##Redo", "redo"))
                    run = [this] { poseTravel(posing->redo, posing->undo); };
                ui::EndDisabled();
                tip("pose redo", "Redo");
                atRight(75 * s + 130 * s + wideOf("Done") + 2 * ui::GetStyle().ItemSpacing.x);
                ui::SetNextItemWidth(130 * s);
                char name[96];
                snprintf(name, sizeof(name), "%s", c.name.c_str());
                if (ui::InputText("##clip name", name, sizeof(name)))
                    c.name = name;
                if (ui::IsItemDeactivatedAfterEdit())
                    run = [this] {
                        std::ranges::replace(posing->clip.name, ' ', '_');
                        try {
                            savePoses();
                        } catch (...) {
                            posing->clip.name = posing->saved;
                            throw;
                        }
                        for (auto* list : {&posing->undo, &posing->redo})
                            for (auto& old : *list)
                                old.name = posing->clip.name;
                    };
                tip("pose name", "The name of the clip, for Clip, Animate and the state graph");
                ui::SetNextItemWidth(75 * s);
                float length = c.length;
                if (ui::DragFloat("##clip length", &length, .02f, std::max(.05f, c.keys.back().time), 600, "%.2f s", ImGuiSliderFlags_AlwaysClamp))
                    poseChange(), c.length = length, p.time = std::min(p.time, length);
                tip("pose length", "Length");
                if (ui::Button("Done"))
                    run = [this] { finishPosing(); };
                check.mark("pose done");
                poseTimeline();
                ui::AlignTextToFramePadding();
                ui::Text("%.2f s   %s", p.time, p.bone < 0 ? "Click a bone in the 3D view. W pulls it, E turns it." : p.rig->names[size_t(p.bone)].c_str());
                ui::SameLine();
                ui::BeginDisabled(p.bone < 0);
                if (flatButton("Bone to rest"))
                    poseRest(false);
                ui::EndDisabled();
                tip("pose bone rest", "Takes back all turns of this bone, in this pose");
                if (flatButton("All to rest"))
                    poseRest(true);
                tip("pose rest", "The pose of the model");
                ui::BeginDisabled(p.key < 0 || c.keys.size() < 2);
                if (flatButton("Delete key"))
                    poseRemove();
                ui::EndDisabled();
                tip("pose delete", "Removes the selected key");
                tick("Feet stay", &feetStay);
                tip("pose feet", "When you move the hips, the feet stay where they are, and the legs bend");
                tick("Poses near", &onionSkin);
                tip("pose onion", "Shows the bones at the key before (blue) and after (green)");
                if (flatButton("Delete clip"))
                    run = [this] {
                        const auto file = posing->file, name = posing->saved;
                        finishPosing(), dropClip(file, name), rigNames.clear();
                        message = "Deleted the clip " + name;
                    };
                check.mark("pose delete clip");
            }
        }
        ui::End();
        if (run)
            attempt(run);
        if (posing)
            poseSettle();
    }
    // True while it takes the place of picking and the gizmo.
    bool poseByHand(const std::vector<Matrix>& poses) {
        if (!posing || sim)
            return false;
        auto& p = *posing;
        const auto& rig = *p.rig;
        const auto& world = poses[size_t(p.skin)];
        auto places = rig.place(p.now());
        auto spot = [&](const std::vector<Matrix>& m, size_t bone, bool end) { return along(world, along(m[bone], end ? p.ends.at(bone) : Vec3{})); };
        if (p.bone >= 0 && tool > 0) {
            Matrix view, projection;
            const auto &e = camera.eye, &c = camera.target;
            bx::mtxLookAt(view.m, {e.x, e.y, e.z}, {c.x, c.y, c.z}, {camera.up.x, camera.up.y, camera.up.z});
            engine::lens(projection.m, camera, vw / vh, bgfx::getCaps()->homogeneousDepth);
            ImGuizmo::SetRect(vx, vy, vw, vh);
            ImGuizmo::SetOrthographic(camera.ortho > 0);
            const size_t bone = size_t(p.bone);
            const bool pulls = tool == 1 && (p.end || pullOf(rig, p.pairs, bone) != Pull::None);
            auto place = p.gizmoNow;
            if (!p.gizmo) {
                if (pulls)
                    place = world;
                else
                    bx::mtxMul(place.m, places[bone].m, world.m);
                const auto size = sizeOf(place);
                const auto middle = spot(places, bone, pulls && p.end);
                for (int k = 0; k < 3; k++)
                    for (int r = 0; r < 3; r++)
                        place.m[4 * k + r] /= (&size.x)[k];
                place.m[12] = middle.x, place.m[13] = middle.y, place.m[14] = middle.z;
                if (check.enabled) { // The arrow that points up, and a place 0.3 m higher.
                    aim(camera);
                    const float half = vw / 40 / lens.k * (lens.flat ? 1 : dot(middle - camera.eye, lens.forward));
                    check.where["pose up"] = screenPoint(middle + Vec3{0, half, 0} - camera.eye), check.where["pose higher"] = screenPoint(middle + Vec3{0, half + .3f, 0} - camera.eye);
                }
            }
            const auto start = place;
            const float step = pulls ? snapMove : snapAngle, all[3] = {step, step, step};
            if (ImGuizmo::Manipulate(view.m, projection.m, pulls ? ImGuizmo::TRANSLATE : ImGuizmo::ROTATE, worldAxes ? ImGuizmo::WORLD : ImGuizmo::LOCAL, place.m, nullptr, snap != ui::GetIO().KeyCtrl ? all : nullptr) && ui::IsMouseDown(0)) {
                if (!p.gizmo)
                    p.gizmo = true, p.gizmoFrom = start, p.from = places;
                p.gizmoNow = place;
                Matrix from, delta, a, b, back;
                bx::mtxInverse(from.m, p.gizmoFrom.m), bx::mtxInverse(back.m, world.m);
                bx::mtxMul(delta.m, from.m, place.m); // In the world, and then for the character.
                bx::mtxMul(a.m, world.m, delta.m), bx::mtxMul(b.m, a.m, back.m);
                places = p.from;
                if (pulls)
                    pullBone(rig, p.pairs, places, bone, along(b, along(places[bone], p.end ? p.ends.at(bone) : Vec3{})), p.end ? &p.ends.at(bone) : nullptr, feetStay);
                else
                    swing(rig, places, bone, turnOf(b));
                poseSet(rig.back(places, p.now()));
            }
        }
        if (p.gizmo && !ui::IsMouseDown(0))
            p.gizmo = false;
        const bool held = p.gizmo || (p.bone >= 0 && tool > 0 && (ImGuizmo::IsOver() || ImGuizmo::IsUsing()));
        cutMotions[size_t(p.object)].nodes = places;
        aim(camera);
        auto* d = canvas();
        d->PushClipRect({vx, vy}, {vx + vw, vy + vh});
        auto ahead = [&](Vec3 at) { return lens.flat || dot(at - camera.eye, lens.forward) > .05f; };
        auto bones = [&](const std::vector<Matrix>& m, ImU32 color, float wide) {
            for (size_t i : p.bones) {
                if (const int above = rig.parents[i]; above >= 0 && p.bones.contains(size_t(above)))
                    line(spot(m, size_t(above), false), spot(m, i, false), color, wide);
                if (p.ends.contains(i))
                    line(spot(m, i, false), spot(m, i, true), color, wide);
            }
        };
        if (onionSkin && !p.playing) {
            const PoseClip::Key *before = nullptr, *after = nullptr;
            for (auto& k : p.clip.keys)
                if (k.time < p.time - .005f)
                    before = &k;
                else if (k.time > p.time + .005f && !after)
                    after = &k;
            if (before)
                bones(rig.place(before->nodes), IM_COL32(90, 150, 255, 150), 2);
            if (after)
                bones(rig.place(after->nodes), IM_COL32(120, 220, 110, 150), 2);
        }
        bones(places, IM_COL32(110, 230, 215, 200), 2.5f);
        // The places to take: where each bone begins, and the ends of the last ones.
        const float s = scaleFactor();
        const auto mouseAt = ui::GetIO().MousePos;
        const bool free = !held && mouseRay().has_value();
        std::pair<int, bool> over{-1, false};
        float near_ = 11 * s;
        std::vector<std::tuple<ImVec2, size_t, bool>> dots;
        for (size_t i : p.bones)
            for (bool end : {false, true})
                if (!end || p.ends.contains(i))
                    if (const auto at = spot(places, i, end); ahead(at)) {
                        const auto on = screenPoint(at - camera.eye);
                        dots.push_back({on, i, end});
                        if (check.enabled)
                            check.where[(end ? "bone end " : "bone ") + rig.names[i]] = on;
                        if (const float far_ = std::hypot(on.x - mouseAt.x, on.y - mouseAt.y); free && far_ < near_)
                            near_ = far_, over = {int(i), end};
                    }
        for (auto& [on, i, end] : dots) {
            const bool chosen = p.bone == int(i) && p.end == end, under = over == std::pair{int(i), end};
            d->AddCircleFilled(on, (chosen || under ? 6 : 4.5f) * s, IM_COL32(0, 0, 0, 160));
            d->AddCircleFilled(on, (chosen || under ? 5 : 3.5f) * s, chosen ? IM_COL32(255, 170, 60, 255) : under ? IM_COL32(255, 255, 255, 255) : end ? IM_COL32(255, 226, 120, 255) : IM_COL32(110, 230, 215, 255));
            if (under)
                d->AddText({on.x + 9 * s, on.y - 9 * s}, IM_COL32(255, 255, 255, 255), (rig.names[i] + (end ? " (end)" : "")).c_str());
        }
        if (free && ui::IsMouseClicked(0))
            p.bone = over.first, p.end = over.second;
        d->PopClipRect();
        return true;
    }
