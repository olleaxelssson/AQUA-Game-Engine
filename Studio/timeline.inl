    // Cutscene editor for .sequence files (engine/sequence.hpp): a timeline, a preview and the camera's path.
    enum class Track { None, View, Mark, Line, Fade, Cue };
    struct CutKey { // One entry of the timeline.
        Track track = Track::None;
        std::string actor; // For marks.
        int index = 0;
        bool operator==(const CutKey&) const = default;
    };
    std::optional<Sequence> cut;
    std::string cutPath, cutSaved; // cutSaved: the text on disk.
    std::vector<Sequence> cutUndo, cutRedo;
    std::optional<Sequence> cutBefore; // The timeline when the current edit or drag began.
    CutKey cutKey;
    bool cutOpen = false, cutPlaying = false, cutPreview = false, cutFocused = false, cutPathShown = true;
    float cutTime = 0;
    std::map<size_t, Motion> cutMotions; // The actors' clips in this frame.
    char cutActor[48] = "actor";
    std::function<void()> cutNext; // Waits for the answer about unsaved changes.
    static constexpr const char* sequences = "Cutscene\0*.sequence\0";

    bool cutDirty() const { return cut && cut->text() != cutSaved; }
    void showCut(Sequence next, const std::string& path, std::string saved) {
        cut = std::move(next);
        cutPath = path;
        cutSaved = std::move(saved);
        cutUndo.clear(), cutRedo.clear();
        cutBefore.reset();
        cutKey = {};
        cutTime = 0;
        cutPlaying = false;
        cutOpen = true;
    }
    void guardCut(std::function<void()> next) {
        if (cutDirty())
            cutNext = std::move(next), cutOpen = true;
        else
            next();
    }
    Sequence blankCut() const {
        Sequence s;
        s.end = 10;
        s.views.push_back({0, true, camera.eye, camera.target, camera.fov});
        return s;
    }
    void openCut(const std::string& name) {
        auto path = fs::absolute(name).lexically_normal().string();
        if (extension(path) != ".sequence")
            throw std::runtime_error("Use a .sequence file");
        if (fs::exists(path)) {
            auto loaded = Sequence::load(path); // Report a bad file before asking about unsaved changes.
            guardCut([this, loaded, path] {
                showCut(loaded, path, loaded.text());
                message = "Opened " + fs::path(path).filename().string();
            });
        } else
            guardCut([this, path] {
                showCut(blankCut(), path, "");
                message = "New cutscene " + fs::path(path).filename().string();
            });
    }
    bool saveCut(bool choose = false) {
        auto path = cutPath;
        if (choose || path.empty())
            path = pickFile(sequences, true, "sequence");
        if (path.empty())
            return false;
        cut->save(path);
        cutPath = path;
        cutSaved = cut->text();
        message = "Saved " + fs::path(path).filename().string();
        info("studio", "Saved cutscene {}", path);
        return true;
    }
    void cutHistory(Sequence old) {
        if (cutUndo.size() >= 80)
            cutUndo.erase(cutUndo.begin());
        cutUndo.push_back(std::move(old));
        cutRedo.clear();
    }
    void cutTravel(std::vector<Sequence>& from, std::vector<Sequence>& to) {
        if (from.empty() || !cut)
            return;
        to.push_back(std::move(*cut));
        cut = std::move(from.back());
        from.pop_back();
        cutKey = {};
        cutBefore.reset();
        cutTime = std::min(cutTime, cut->end);
    }
    // After each field: one undo step for each finished edit.
    void cutChanged(const Sequence& frameStart) {
        if (ui::IsItemActivated())
            cutBefore = frameStart;
        if (ui::IsItemDeactivatedAfterEdit() && cutBefore) {
            cutHistory(std::move(*cutBefore));
            cutBefore.reset();
        }
    }
    float* keyTime(const CutKey& k) {
        switch (k.track) {
        case Track::View: return &cut->views.at(k.index).time;
        case Track::Mark: return &cut->marks.at(k.actor).at(k.index).time;
        case Track::Line: return &cut->lines.at(k.index).start;
        case Track::Fade: return &cut->fades.at(k.index).first;
        case Track::Cue: return &cut->cues.at(k.index).first;
        default: return nullptr;
        }
    }
    // Sorts the lists after a time changed and keeps the same entry selected.
    void settle() {
        if (auto* t = keyTime(cutKey)) {
            auto order = [&](auto& list, auto get) { // Where a stable sort puts entry index.
                float mine = get(list[cutKey.index]);
                int at = 0;
                for (int i = 0; i < int(list.size()); i++)
                    at += get(list[i]) < mine || (get(list[i]) == mine && i < cutKey.index);
                cutKey.index = at;
            };
            *t = std::clamp(*t, 0.f, cut->end);
            switch (cutKey.track) {
            case Track::View: order(cut->views, [](auto& v) { return v.time; }); break;
            case Track::Mark: order(cut->marks[cutKey.actor], [](auto& m) { return m.time; }); break;
            case Track::Line: order(cut->lines, [](auto& l) { return l.start; }); break;
            case Track::Fade: order(cut->fades, [](auto& f) { return f.first; }); break;
            case Track::Cue: order(cut->cues, [](auto& c) { return c.first; }); break;
            default: break;
            }
        }
        cut->sort();
        if (!cut->views.empty())
            cut->views[0].cut = true; // A sequence starts with a shot.
    }
    void addKey(Track track) {
        cutHistory(*cut);
        auto& c = *cut;
        cutKey = {track, "", 0};
        float t = std::round(cutTime * 100) / 100;
        auto push = [&](auto& list, auto entry) {
            list.push_back(std::move(entry));
            cutKey.index = int(list.size()) - 1;
        };
        switch (track) {
        case Track::View: push(c.views, Sequence::View{t, true, camera.eye, camera.target, std::clamp(camera.fov, 5.f, 120.f)}); break;
        case Track::Mark: {
            cutKey.actor = cutActor;
            auto& list = c.marks[cutActor];
            Sequence::Mark m{t, camera.target, 0, "idle"};
            if (!list.empty()) { // Continue from where the actor is now.
                auto now = c.sample(t).actors.at(cutActor);
                m.position = now.position, m.yaw = now.yaw, m.clip = now.clip;
            }
            push(list, m);
            break;
        }
        case Track::Line: push(c.lines, Sequence::Line{t, std::min(2.f, std::max(.1f, c.end - t)), "Speaker", "New line"}); break;
        case Track::Fade: push(c.fades, std::pair{t, c.sample(t).black}); break;
        case Track::Cue: push(c.cues, std::pair{t, std::string("event")}); break;
        default: break;
        }
        settle();
    }
    void removeKey() {
        if (cutKey.track == Track::None)
            return;
        cutHistory(*cut);
        auto drop = [&](auto& list) { list.erase(list.begin() + cutKey.index); };
        switch (cutKey.track) {
        case Track::View: drop(cut->views); break;
        case Track::Mark:
            drop(cut->marks[cutKey.actor]);
            if (cut->marks[cutKey.actor].empty())
                cut->marks.erase(cutKey.actor);
            break;
        case Track::Line: drop(cut->lines); break;
        case Track::Fade: drop(cut->fades); break;
        case Track::Cue: drop(cut->cues); break;
        default: break;
        }
        cutKey = {};
        settle();
    }
    // Text field for a std::string. word: no spaces, because the file format separates words with them.
    static bool textField(const char* label, std::string& value, bool word) {
        char buffer[512];
        std::snprintf(buffer, sizeof(buffer), "%s", value.c_str());
        if (!ui::InputText(label, buffer, sizeof(buffer), word ? ImGuiInputTextFlags_CharsNoBlank : 0))
            return false;
        value = buffer;
        std::erase_if(value, [](char c) { return c == '#' || c == '\n' || c == '\r'; }); // # starts a comment.
        return true;
    }
    void keyFields(const Sequence& start) {
        auto done = [&] { cutChanged(start); };
        ui::PushItemWidth(-110 * scaleFactor());
        float t = *keyTime(cutKey);
        // The list is sorted when the edit ends, so that the field keeps its entry while it moves.
        if (ui::DragFloat("Time", &t, .02f, 0, cut->end, "%.2f s", ImGuiSliderFlags_AlwaysClamp))
            *keyTime(cutKey) = t;
        bool moved = ui::IsItemDeactivatedAfterEdit();
        done();
        switch (cutKey.track) {
        case Track::View: {
            auto& v = cut->views[cutKey.index];
            ui::BeginDisabled(!cutKey.index);
            bool smooth = !v.cut;
            if (ui::Checkbox("Move here from the previous view", &smooth))
                cutHistory(start), v.cut = !smooth;
            ui::EndDisabled();
            ui::DragFloat3("Camera", &v.eye.x, .05f), done();
            ui::DragFloat3("Look at", &v.look.x, .05f), done();
            ui::SliderFloat("Field of view", &v.fov, 5, 120, "%.0f deg", ImGuiSliderFlags_AlwaysClamp), done();
            if (ui::Button("Set from view")) {
                cutHistory(start);
                v.eye = camera.eye, v.look = camera.target, v.fov = std::clamp(camera.fov, 5.f, 120.f);
            }
            check.mark("set from view");
            ui::SameLine();
            if (ui::Button("Go to view")) { // Turn the editor camera to it.
                auto d = v.look - v.eye;
                distance = std::clamp(length(d), .5f, 150.f);
                elevation = std::clamp(std::asin(std::clamp(-unit(d).y, -1.f, 1.f)), -1.47f, 1.47f);
                angle = std::atan2(-d.x, d.z);
                camera.target = v.eye + unit(d) * distance;
                camera.fov = std::clamp(v.fov, 15.f, 110.f);
                cutPreview = false;
            }
            break;
        }
        case Track::Mark: {
            auto& m = cut->marks[cutKey.actor][cutKey.index];
            ui::DragFloat3("Position", &m.position.x, .05f), done();
            ui::SliderAngle("Faces", &m.yaw, -180, 180), done();
            textField("Clip", m.clip, true), done();
            if (ui::Button("Move to view target")) {
                cutHistory(start);
                m.position = camera.target;
            }
            break;
        }
        case Track::Line: {
            auto& l = cut->lines[cutKey.index];
            ui::DragFloat("Length", &l.length, .02f, .1f, 60, "%.2f s", ImGuiSliderFlags_AlwaysClamp), done();
            textField("Speaker", l.speaker, true), done();
            textField("Words", l.text, false), done();
            break;
        }
        case Track::Fade: ui::SliderFloat("Black", &cut->fades[cutKey.index].second, 0, 1, "%.2f", ImGuiSliderFlags_AlwaysClamp), done(); break;
        case Track::Cue: textField("Name", cut->cues[cutKey.index].second, true), done(); break;
        default: break;
        }
        ui::PopItemWidth();
        if (moved)
            settle();
        if (ui::Button("Delete entry"))
            removeKey();
    }
    // The tracks. Click an entry to select it and drag it to another time. Click the ruler to move the playhead.
    void timeline(const Sequence& start) {
        float s = scaleFactor(), row = ui::GetTextLineHeight() + 8 * s, label = 90 * s;
        auto& c = *cut;
        int rows = 5 + int(c.marks.size());
        auto p = ui::GetCursorScreenPos();
        float width = std::max(ui::GetContentRegionAvail().x, 200.f), span = width - label - 12 * s;
        auto* draw = ui::GetWindowDrawList();
        auto x = [&](float t) { return p.x + label + t / c.end * span; };
        auto at = [&](float px) { return std::clamp((px - p.x - label) / span * c.end, 0.f, c.end); };
        ui::PushClipRect(p, {p.x + width, p.y + rows * row}, true);
        draw->AddRectFilled(p, {p.x + width, p.y + rows * row}, IM_COL32(16, 21, 28, 255), 3);
        float every = 1; // Seconds between ruler numbers: 1, 2, 5, 10, 20...
        for (int k = 0; every / c.end * span < 40 * s; k++)
            every *= k % 3 == 1 ? 2.5f : 2;
        for (float t = 0; t <= c.end + 1e-3f; t += every) {
            draw->AddLine({x(t), p.y}, {x(t), p.y + rows * row}, IM_COL32(52, 64, 78, 255));
            draw->AddText({x(t) + 3, p.y + 3 * s}, IM_COL32(161, 175, 191, 255), std::format("{:g}", t).c_str());
        }
        ui::SetCursorScreenPos({p.x + label, p.y});
        ui::InvisibleButton("ruler", {span + 12 * s, row});
        if (ui::IsItemActive())
            cutTime = at(ui::GetIO().MousePos.x), cutPlaying = false;
        check.mark("ruler");
        float y = p.y + row;
        // One entry. to: its end for lines, or the same as from.
        auto entry = [&](CutKey key, float from, float to, ImU32 color, const std::string& text, bool diamond) {
            float left = x(from), right = std::max(x(to), left + 10 * s), middle = y + row / 2;
            float grab = diamond ? 6 * s : 0;
            ui::SetCursorScreenPos({left - grab, y});
            ui::PushID(int(key.track) * 100000 + key.index);
            ui::PushID(key.actor.c_str());
            ui::SetNextItemAllowOverlap();
            ui::InvisibleButton("entry", {std::max(right - left, 12 * s), row});
            if (ui::IsItemActivated()) {
                cutKey = key;
                cutBefore.reset();
            }
            bool dragged = ui::IsItemActive() && ui::IsMouseDragging(0, 3) && cutKey == key;
            if (dragged) {
                if (!cutBefore)
                    cutBefore = start, grabOffset = at(ui::GetIO().MouseClickedPos[0].x) - from;
                *keyTime(key) = std::clamp(std::round((at(ui::GetIO().MousePos.x) - grabOffset) * 100) / 100, 0.f, c.end);
            }
            if (ui::IsItemDeactivated() && cutBefore && cutKey == key) {
                cutHistory(std::move(*cutBefore));
                cutBefore.reset();
                resort = true;
            }
            if (key.track == Track::Line && !key.index)
                check.mark("first line");
            ui::SetItemTooltip("%.2f s  %s", from, text.c_str());
            ui::PopID();
            ui::PopID();
            auto edge = cutKey == key ? IM_COL32(255, 255, 255, 255) : IM_COL32(0, 0, 0, 160);
            if (diamond) {
                float r = 5.5f * s;
                draw->AddQuadFilled({left - r, middle}, {left, middle - r}, {left + r, middle}, {left, middle + r}, color);
                draw->AddQuad({left - r, middle}, {left, middle - r}, {left + r, middle}, {left, middle + r}, edge, 1.5f);
            } else {
                draw->AddRectFilled({left, y + 2}, {right, y + row - 2}, color, 3);
                draw->AddRect({left, y + 2}, {right, y + row - 2}, edge, 3);
                draw->PushClipRect({left, y}, {right - 2, y + row}, true);
                draw->AddText({left + 4 * s, y + 4 * s}, IM_COL32(9, 37, 39, 255), text.c_str());
                draw->PopClipRect();
            }
        };
        auto heading = [&](const char* name) {
            draw->AddText({p.x + 6 * s, y + 4 * s}, IM_COL32(200, 210, 222, 255), name);
            draw->AddLine({p.x, y}, {p.x + width, y}, IM_COL32(40, 50, 62, 255));
        };
        bool resortNow = std::exchange(resort, false);
        heading("Camera");
        int shot = 0;
        for (int i = 0; i < int(c.views.size()); i++)
            if (c.views[i].cut) { // A bar until the next cut, with its moves on top.
                int next = i + 1;
                while (next < int(c.views.size()) && !c.views[next].cut)
                    next++;
                entry({Track::View, "", i}, c.views[i].time, next < int(c.views.size()) ? c.views[next].time : c.end,
                      IM_COL32(99, 225, 207, 255), std::format("Shot {}", ++shot), false);
            }
        for (int i = 0; i < int(c.views.size()); i++)
            if (!c.views[i].cut)
                entry({Track::View, "", i}, c.views[i].time, c.views[i].time, IM_COL32(255, 203, 118, 255), "Camera move", true);
        y += row;
        for (auto& [name, list] : c.marks) {
            heading(name.c_str());
            for (int i = 0; i < int(list.size()); i++)
                entry({Track::Mark, name, i}, list[i].time, list[i].time, IM_COL32(140, 180, 255, 255), list[i].clip, true);
            y += row;
        }
        heading("Speech");
        for (int i = 0; i < int(c.lines.size()); i++)
            entry({Track::Line, "", i}, c.lines[i].start, std::min(c.end, c.lines[i].start + c.lines[i].length), IM_COL32(200, 170, 255, 255),
                  c.lines[i].speaker + ": " + c.lines[i].text, false);
        y += row;
        heading("Fade");
        for (int i = 0; i < int(c.fades.size()); i++)
            entry({Track::Fade, "", i}, c.fades[i].first, c.fades[i].first, IM_COL32(150, 160, 175, 255), std::format("Black {:.2f}", c.fades[i].second), true);
        y += row;
        heading("Events");
        for (int i = 0; i < int(c.cues.size()); i++)
            entry({Track::Cue, "", i}, c.cues[i].first, c.cues[i].first, IM_COL32(255, 130, 150, 255), c.cues[i].second, true);
        float now = x(cutTime);
        draw->AddLine({now, p.y}, {now, p.y + rows * row}, IM_COL32(255, 255, 255, 230), 1.5f);
        draw->AddTriangleFilled({now - 5 * s, p.y}, {now + 5 * s, p.y}, {now, p.y + 7 * s}, IM_COL32(255, 255, 255, 255));
        ui::PopClipRect();
        ui::SetCursorScreenPos({p.x, p.y + rows * row});
        ui::Dummy({width, 4 * s});
        if (resort || resortNow) {
            resort = false;
            settle();
        }
    }
    float grabOffset = 0;
    bool resort = false;
    void cutPanel() {
        cutFocused = false;
        if (!cutOpen)
            return;
        float s = scaleFactor();
        // Wide and low, over the bottom panels, so that the 3D view stays free.
        float bottom = ui::GetMainViewport()->WorkPos.y + ui::GetMainViewport()->WorkSize.y, high = std::max(bottom - vy - vh, 300 * s);
        ui::SetNextWindowPos({vx, bottom - high}, ImGuiCond_FirstUseEver);
        ui::SetNextWindowSize({std::max(560 * s, vw), high}, ImGuiCond_FirstUseEver);
        std::string name = cutPath.empty() ? "New cutscene" : fs::path(cutPath).filename().string();
        if (ui::Begin((name + (cutDirty() ? " *" : "") + " - Cutscene###Cutscene").c_str(), &cutOpen)) {
            cutFocused = ui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows);
            std::function<void()> run;
            if (ui::Button("New"))
                run = [this] { guardCut([this] { showCut(blankCut(), "", ""); }); };
            check.mark("cut new");
            ui::SameLine();
            if (ui::Button("Open..."))
                run = [this] {
                    if (auto path = pickFile(sequences); !path.empty())
                        openCut(path);
                };
            if (!cut) {
                attempt(run);
                ui::TextWrapped("A cutscene moves the camera and actors along a timeline. Start a new one from the current view, or open a .sequence file.");
                ui::End();
                return;
            }
            ui::SameLine();
            if (ui::Button("Save"))
                run = [this] { saveCut(); };
            check.mark("cut save");
            ui::SameLine();
            if (ui::Button("Save as..."))
                run = [this] { saveCut(true); };
            ui::SameLine();
            ui::BeginDisabled(cutUndo.empty());
            if (ui::Button("Undo"))
                run = [this] { cutTravel(cutUndo, cutRedo); };
            check.mark("cut undo");
            ui::EndDisabled();
            ui::SameLine();
            ui::BeginDisabled(cutRedo.empty());
            if (ui::Button("Redo"))
                run = [this] { cutTravel(cutRedo, cutUndo); };
            check.mark("cut redo");
            ui::EndDisabled();
            ui::SameLine(0, 16);
            if (primary(cutPlaying ? "Pause" : "Play", {60 * s, 0})) {
                cutPlaying = !cutPlaying;
                if (cutPlaying) {
                    cutPreview = true;
                    if (cutTime >= cut->end)
                        cutTime = 0;
                }
            }
            check.mark("cut play");
            ui::SameLine();
            ui::Checkbox("Preview", &cutPreview);
            check.mark("cut preview");
            ui::SetItemTooltip("Look through the cutscene's camera");
            ui::SameLine();
            ui::Checkbox("Path", &cutPathShown);
            ui::SetItemTooltip("Draw the camera's path and the actors in the scene");
            ui::SameLine();
            ui::Text("%.2f /", cutTime);
            ui::SameLine();
            const Sequence start = *cut;
            ui::SetNextItemWidth(80 * s);
            float last = 0; // The end cannot pass an entry.
            for (auto& v : cut->views) last = std::max(last, v.time);
            for (auto& [actor, list] : cut->marks) for (auto& m : list) last = std::max(last, m.time);
            for (auto& l : cut->lines) last = std::max(last, l.start);
            for (auto& f : cut->fades) last = std::max(last, f.first);
            for (auto& e : cut->cues) last = std::max(last, e.first);
            ui::DragFloat("##length", &cut->end, .05f, std::max(last, .5f), 3600, "%.2f s", ImGuiSliderFlags_AlwaysClamp);
            cutChanged(start);
            ui::SetItemTooltip("Length");
            cutTime = std::min(cutTime, cut->end);
            auto plus = [&](const char* label, Track track) {
                if (ui::Button(label))
                    run = [this, track] { addKey(track); };
                check.mark(label);
                ui::SameLine();
            };
            plus("+ Camera", Track::View);
            plus("+ Speech", Track::Line);
            plus("+ Fade", Track::Fade);
            plus("+ Event", Track::Cue);
            ui::BeginDisabled(!*cutActor);
            plus("+ Actor mark", Track::Mark);
            ui::EndDisabled();
            ui::SetNextItemWidth(120 * s);
            ui::InputTextWithHint("##actor", "Actor name", cutActor, sizeof(cutActor), ImGuiInputTextFlags_CharsNoBlank);
            check.mark("actor name");
            ui::SetItemTooltip("An object in the scene with this name moves with the marks");
            timeline(start);
            if (cutKey.track != Track::None)
                keyFields(start);
            else
                ui::TextDisabled("Select an entry to edit it, or drag it to another time.");
            if (!cutNext && run)
                attempt(run);
        }
        ui::End();
    }
    void cutDialog() {
        if (cutNext && !ui::IsPopupOpen("Unsaved cutscene"))
            ui::OpenPopup("Unsaved cutscene");
        if (!ui::BeginPopupModal("Unsaved cutscene", nullptr, ImGuiWindowFlags_AlwaysAutoResize))
            return;
        ui::Text("Save changes to %s?", cutPath.empty() ? "the new cutscene" : fs::path(cutPath).filename().string().c_str());
        auto close = [&](bool go) {
            auto next = std::exchange(cutNext, nullptr);
            ui::CloseCurrentPopup();
            if (go)
                attempt(next);
        };
        if (ui::Button("Save"))
            attempt([&] {
                if (saveCut())
                    close(true);
            });
        ui::SameLine();
        if (ui::Button("Don't save"))
            close(true);
        check.mark("discard cutscene");
        ui::SameLine();
        if (ui::Button("Cancel"))
            close(false);
        ui::EndPopup();
    }
    // Moves level objects named after the cutscene's actors, and returns the camera to draw with.
    std::optional<Camera> cutFrame(std::vector<Matrix>& poses) {
        if (!cut || !cutOpen || sim)
            return {};
        if (cutPlaying) {
            cutTime += float(bx::toSeconds<double>(timer.getDeltaTime())) * timeScale;
            if (cutTime >= cut->end)
                cutTime = cut->end, cutPlaying = false;
        }
        if (!cutPreview)
            return {};
        auto frame = cut->sample(cutTime);
        Level posed = level;
        bool moved = false;
        for (size_t i = 0; i < posed.objects.size(); i++) {
            auto& o = posed.objects[i];
            if (auto actor = frame.actors.find(o.name); actor != frame.actors.end() && o.parent < 0) {
                o.transform.position = actor->second.position;
                o.transform.rotation = {0, -actor->second.yaw, 0}; // bx turns the other way.
                moved = true;
                auto& a = actor->second;
                auto& layers = cutMotions[i].layers;
                if (!a.before.empty())
                    layers.push_back({a.before, 1, 0, true, a.beforeTime, 1});
                layers.push_back({a.clip, 1, 0, true, a.clipTime, layers.empty() ? 1 : std::min(1.f, a.clipTime / .25f)});
            }
        }
        if (moved)
            poses = posed.matrices();
        auto view = camera;
        if (frame.camera)
            view.eye = frame.camera->eye, view.target = frame.camera->target, view.fov = frame.camera->fov;
        auto* d = canvas();
        d->PushClipRect({vx, vy}, {vx + vw, vy + vh});
        if (frame.black > 0)
            d->AddRectFilled({vx, vy}, {vx + vw, vy + vh}, IM_COL32(0, 0, 0, int(frame.black * 255)));
        if (frame.line) {
            auto text = frame.line->speaker + ": " + frame.line->text;
            auto size = ui::CalcTextSize(text.c_str(), nullptr, false, vw * .7f);
            ImVec2 at{vx + (vw - size.x) / 2, vy + 14 * scaleFactor()};
            d->AddRectFilled({at.x - 10, at.y - 5}, {at.x + size.x + 10, at.y + size.y + 5}, IM_COL32(0, 0, 0, 170), 4);
            d->AddText(ui::GetFont(), ui::GetFontSize(), at, IM_COL32(255, 255, 255, 255), text.c_str(), nullptr, vw * .7f);
        }
        d->PopClipRect();
        return view;
    }
    void cutOverlay() { // Called by overlays(), after aim().
        if (!cut || !cutOpen || cutPreview || !cutPathShown || sim)
            return;
        auto path = IM_COL32(99, 225, 207, 255), chosen = IM_COL32(255, 255, 255, 255), person = IM_COL32(140, 180, 255, 255);
        for (int i = 0; i < int(cut->views.size()); i++) {
            auto& v = cut->views[i];
            auto color = cutKey == CutKey{Track::View, "", i} ? chosen : path;
            auto f = unit(v.look - v.eye), r = unit(cross({0, 1, 0}, f), {1, 0, 0}), u = cross(f, r);
            float h = std::tan(v.fov * .5f * pi / 180) * .6f, w = h * 16 / 9;
            Vec3 corners[] = {v.eye + f * .6f + r * w + u * h, v.eye + f * .6f + r * w - u * h, v.eye + f * .6f - r * w - u * h,
                              v.eye + f * .6f - r * w + u * h};
            for (int k = 0; k < 4; k++)
                line(v.eye, corners[k], color), line(corners[k], corners[(k + 1) % 4], color);
            note(v.eye, std::format("{:.1f} s", v.time), color);
            if (i + 1 < int(cut->views.size()) && !cut->views[i + 1].cut)
                for (int k = 0; k < 24; k++) {
                    float a = v.time, span = cut->views[i + 1].time - a;
                    if (span > 0) // Stop just before the next view, which may be followed by a cut.
                        line(cut->sample(a + span * k / 24).camera->eye, cut->sample(a + span * (k + .99f) / 24).camera->eye, path);
                }
        }
        auto now = cut->sample(cutTime);
        for (auto& [name, list] : cut->marks) {
            for (size_t i = 1; i < list.size(); i++)
                line(list[i - 1].position, list[i].position, IM_COL32(140, 180, 255, 130));
            auto& a = now.actors.at(name);
            constexpr Vec3 tall{0, 1.75f, 0};
            circle(a.position, {.3f, 0, 0}, {0, 0, .3f}, person);
            circle(a.position + tall, {.3f, 0, 0}, {0, 0, .3f}, person);
            for (Vec3 e : {Vec3{.3f, 0, 0}, {-.3f, 0, 0}, {0, 0, .3f}, {0, 0, -.3f}})
                line(a.position + e, a.position + tall + e, person);
            line(a.position + tall * .8f, a.position + tall * .8f + engine::heading(a.yaw) * .8f, chosen, 2.5f);
            note(a.position + tall * 1.1f, name + "  " + a.clip, person);
        }
    }
