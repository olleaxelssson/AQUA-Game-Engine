    // Cutscene editor for .sequence files (engine/sequence.hpp): a timeline, a preview and the camera's path.
    enum class Track { None, View, Mark, Line, Fade, Cue, Speed };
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
    CutKey cutKey;               // The fields show this one.
    std::vector<CutKey> cutMore; // Also selected, with Ctrl.
    Sequence cutCopied;          // The entries of Ctrl+C.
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
        cutKey = {}, cutMore.clear(), cutTakeShown = false;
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
        cutKey = {}, cutMore.clear();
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
    float* keyTime(const CutKey& k) { return keyTime(*cut, k); }
    static float* keyTime(Sequence& in, const CutKey& k) {
        switch (k.track) {
        case Track::View: return &in.views.at(k.index).time;
        case Track::Mark: return &in.marks.at(k.actor).at(k.index).time;
        case Track::Line: return &in.lines.at(k.index).start;
        case Track::Fade: return &in.fades.at(k.index).time;
        case Track::Cue: return &in.cues.at(k.index).first;
        case Track::Speed: return &in.speeds.at(k.index).first;
        default: return nullptr;
        }
    }
    std::vector<CutKey> cutKeys() const { // All that are selected.
        auto all = cutMore;
        if (cutKey.track != Track::None)
            all.push_back(cutKey);
        return all;
    }
    void pickKey(const CutKey& key, bool add) {
        const auto more = std::find(cutMore.begin(), cutMore.end(), key);
        if (add && key == cutKey) { // Out again. Another one takes its place.
            cutKey = {};
            if (!cutMore.empty())
                cutKey = cutMore.back(), cutMore.pop_back();
        } else if (add && more != cutMore.end())
            cutMore.erase(more);
        else {
            if (more != cutMore.end()) // A drag moves all of them.
                cutMore.erase(more), add = true;
            if (key != cutKey && add && cutKey.track != Track::None)
                cutMore.push_back(cutKey);
            else if (key != cutKey)
                cutMore.clear();
            cutKey = key;
        }
        cutTakeShown = false;
    }
    void copyKeys() {
        const auto all = cutKeys();
        if (all.empty())
            return;
        cutCopied = {};
        auto& c = *cut;
        for (auto& k : all)
            switch (k.track) {
            case Track::View: cutCopied.views.push_back(c.views[k.index]); break;
            case Track::Mark: cutCopied.marks[k.actor].push_back(c.marks[k.actor][k.index]); break;
            case Track::Line: cutCopied.lines.push_back(c.lines[k.index]); break;
            case Track::Fade: cutCopied.fades.push_back(c.fades[k.index]); break;
            case Track::Cue: cutCopied.cues.push_back(c.cues[k.index]); break;
            case Track::Speed: cutCopied.speeds.push_back(c.speeds[k.index]); break;
            default: break;
            }
        message = std::format("Copied {} cutscene entr{}", all.size(), all.size() == 1 ? "y" : "ies");
    }
    void pasteKeys() { // The first one goes to the playhead. A cutscene that is too short gets longer.
        if (cut->play.empty() ? !cutCopied.speeds.empty() : !cutCopied.marks.empty() || !cutCopied.cues.empty()) {
            message = "A film of recorded play has speeds, and other cutscenes have marks and events";
            return;
        }
        std::vector<CutKey> fresh;
        const Sequence old = *cut;
        auto add = [&](Track track, const std::string& actor, auto& to, const auto& from) {
            for (auto& entry : from)
                fresh.push_back({track, actor, int(to.size())}), to.push_back(entry);
        };
        add(Track::View, "", cut->views, cutCopied.views);
        for (auto& [actor, list] : cutCopied.marks)
            add(Track::Mark, actor, cut->marks[actor], list);
        add(Track::Speed, "", cut->speeds, cutCopied.speeds);
        add(Track::Line, "", cut->lines, cutCopied.lines);
        add(Track::Fade, "", cut->fades, cutCopied.fades);
        add(Track::Cue, "", cut->cues, cutCopied.cues);
        if (fresh.empty())
            return;
        float first = INFINITY;
        for (auto& k : fresh)
            first = std::min(first, *keyTime(k));
        for (auto& k : fresh)
            cut->end = std::min(3600.f, std::max(cut->end, *keyTime(k) += std::round(cutTime * 100) / 100 - first));
        cutHistory(old);
        cutKey = fresh.back(), fresh.pop_back(), cutMore = std::move(fresh);
        settle();
    }
    // Sorts the lists after a time changed and keeps the same entries selected.
    void settle() {
        for (auto& k : cutKeys())
            *keyTime(k) = std::clamp(*keyTime(k), 0.f, cut->end);
        auto place = [&](CutKey& k) {
            auto order = [&](auto& list, auto get) { // Where a stable sort puts entry index.
                float mine = get(list[k.index]);
                int at = 0;
                for (int i = 0; i < int(list.size()); i++)
                    at += get(list[i]) < mine || (get(list[i]) == mine && i < k.index);
                k.index = at;
            };
            switch (k.track) {
            case Track::View: order(cut->views, [](auto& v) { return v.time; }); break;
            case Track::Mark: order(cut->marks[k.actor], [](auto& m) { return m.time; }); break;
            case Track::Line: order(cut->lines, [](auto& l) { return l.start; }); break;
            case Track::Fade: order(cut->fades, [](auto& f) { return f.time; }); break;
            case Track::Cue: order(cut->cues, [](auto& c) { return c.first; }); break;
            case Track::Speed: order(cut->speeds, [](auto& c) { return c.first; }); break;
            default: break;
            }
        };
        place(cutKey);
        std::for_each(cutMore.begin(), cutMore.end(), place);
        cut->sort();
        if (!cut->views.empty())
            cut->views[0].cut = true; // A sequence starts with a shot.
    }
    void addKey(Track track) {
        cutHistory(*cut);
        auto& c = *cut;
        cutKey = {track, "", 0}, cutMore.clear(), cutTakeShown = false;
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
        case Track::Fade: push(c.fades, Sequence::Fade{t, c.sample(t).black}); break;
        case Track::Cue: push(c.cues, std::pair{t, std::string("event")}); break;
        case Track::Speed: push(c.speeds, std::pair{t, .25f}); break;
        default: break;
        }
        settle();
    }
    void removeKey() {
        if (cutKey.track == Track::None)
            return;
        cutHistory(*cut);
        auto all = cutKeys();
        std::sort(all.begin(), all.end(), [](auto& a, auto& b) { return a.index > b.index; }); // The last first: the others keep their places.
        for (auto& k : all) {
            auto drop = [&](auto& list) { list.erase(list.begin() + k.index); };
            switch (k.track) {
            case Track::View: drop(cut->views); break;
            case Track::Mark: drop(cut->marks[k.actor]); break;
            case Track::Line: drop(cut->lines); break;
            case Track::Fade: drop(cut->fades); break;
            case Track::Cue: drop(cut->cues); break;
            case Track::Speed: drop(cut->speeds); break;
            default: break;
            }
        }
        std::erase_if(cut->marks, [](auto& m) { return m.second.empty(); });
        cutKey = {}, cutMore.clear();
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
        auto each = [&](int) { done(); };
        if (!cutMore.empty()) {
            const bool gone = headTrash(std::format("{} entries", cutMore.size() + 1).c_str());
            check.mark("cut delete");
            hint("Drag one of them to move all. Ctrl+C copies them, and Ctrl+V puts them at the white line.");
            return gone ? removeKey() : void();
        }
        const auto name = cutKey.track == Track::View   ? std::format("Camera, view {}", cutKey.index + 1)
                          : cutKey.track == Track::Mark ? std::format("{}, mark {}", cutKey.actor, cutKey.index + 1)
                          : cutKey.track == Track::Line ? "Speech"
                          : cutKey.track == Track::Fade ? "Fade"
                          : cutKey.track == Track::Speed ? "Speed of the play"
                                                        : "Event";
        const bool gone = headTrash(name.c_str());
        check.mark("cut delete");
        if (gone)
            return removeKey();
        float t = *keyTime(cutKey);
        // The list is sorted when the edit ends, so that the field keeps its entry while it moves.
        field("Time");
        if (ui::DragFloat("##Time", &t, .02f, 0, cut->end, "%.2f s", ImGuiSliderFlags_AlwaysClamp))
            *keyTime(cutKey) = t;
        bool moved = ui::IsItemDeactivatedAfterEdit();
        done();
        switch (cutKey.track) {
        case Track::View: {
            auto& v = cut->views[cutKey.index];
            ui::BeginDisabled(!cutKey.index);
            bool smooth = !v.cut;
            if (tick("Move from the last view", &smooth))
                cutHistory(start), v.cut = !smooth;
            ui::EndDisabled();
            axes("Camera", &v.eye.x, .05f, 0, 0, "%.2f", each);
            axes("Look at", &v.look.x, .05f, 0, 0, "%.2f", each);
            slider("##fov", &v.fov, 5, 120, "View angle  %.0f deg", ImGuiSliderFlags_AlwaysClamp), done();
            slider("##blur", &v.blur, 0, 1, "Blur  %.2f", ImGuiSliderFlags_AlwaysClamp), done();
            check.mark("cut blur");
            ui::SetItemTooltip("Of what is nearer or farther away than the point that the camera looks at");
            field("Holds on to");
            if (auto name = v.on; objectChoice(name, false, "Player")) {
                cutHistory(start);
                holdView(v, v.hold ? v.hold : Sequence::View::Follow, name);
            }
            check.mark("cut hold");
            if (v.hold) {
                field("How");
                int how = v.hold - 1;
                if (ui::Combo("##how", &how, "Looks at it\0Goes along with it\0Goes along and turns\0"))
                    cutHistory(start), holdView(v, Sequence::View::Hold(how + 1), std::string(v.on));
                check.mark("cut how");
                ui::SetItemTooltip("Camera and Look at then count from the object");
            }
            if (ui::Button("Set from view")) {
                cutHistory(start);
                const auto how = v.hold;
                const auto on = v.on;
                v.hold = Sequence::View::Free, v.eye = camera.eye, v.look = camera.target, v.fov = std::clamp(camera.fov, 5.f, 120.f);
                if (how)
                    holdView(v, how, on);
            }
            check.mark("set from view");
            ui::SameLine();
            if (ui::Button("Go to view")) {
                const auto now = inWorld(v);
                viewFrom(now.eye, now.look);
                camera.fov = std::clamp(v.fov, 15.f, 110.f);
                cutPreview = false;
            }
            break;
        }
        case Track::Mark: {
            auto& m = cut->marks[cutKey.actor][cutKey.index];
            axes("Position", &m.position.x, .05f, 0, 0, "%.2f", each);
            float degrees = m.yaw * 180 / pi;
            if (slider("##Faces", &degrees, -180, 180, "Faces  %.0f deg"))
                m.yaw = degrees * pi / 180;
            done();
            field("Clip");
            textField("##Clip", m.clip, true), done();
            if (button("Move to view target", "focus", Look::Filled)) {
                cutHistory(start);
                m.position = camera.target;
            }
            break;
        }
        case Track::Line: {
            auto& l = cut->lines[cutKey.index];
            drag("##Length", &l.length, .02f, .1f, 60, "Length  %.2f s", ImGuiSliderFlags_AlwaysClamp), done();
            field("Speaker");
            textField("##Speaker", l.speaker, true), done();
            field("Words");
            textField("##Words", l.text, false), done();
            break;
        }
        case Track::Fade: {
            auto& f = cut->fades[cutKey.index];
            slider("##Black", &f.black, 0, 1, "Black  %.2f", ImGuiSliderFlags_AlwaysClamp), done();
            field("Comes and goes");
            constexpr const char* names[]{"All at once", "As a circle", "From a side", "In strips"};
            static_assert(std::size(names) == Sequence::Shapes);
            if (ui::BeginCombo("##Shape", names[f.shape])) {
                for (int i = 0; i < Sequence::Shapes; i++) {
                    if (ui::Selectable(names[i], i == f.shape))
                        cutHistory(start), f.shape = Sequence::Shape(i);
                    check.mark("cut shape " + std::to_string(i));
                }
                ui::EndCombo();
            }
            check.mark("cut shape");
            ui::SetItemTooltip("How the black gets here from the fade before");
            if (f.shape == Sequence::Circle) {
                field("Around");
                if (auto name = f.on; objectChoice(name, false, "Player"))
                    cutHistory(start), f.on = name;
                check.mark("cut around");
                ui::SetItemTooltip("The circle closes on this object, where the camera of the cutscene sees it. None: on the middle of the picture");
            } else if (f.shape) {
                field("Comes from");
                static constexpr const char* sides[]{"The left", "The right", "The top", "The bottom"};
                if (ui::BeginCombo("##side", sides[f.side])) {
                    for (int i = 0; i < Sequence::Sides; i++) {
                        if (ui::Selectable(sides[i], f.side == i) && f.side != i)
                            cutHistory(start), f.side = Sequence::Side(i);
                        check.mark(sides[i]);
                    }
                    ui::EndCombo();
                }
                check.mark("cut side");
            }
            break;
        }
        case Track::Speed:
            slider("##Speed", &cut->speeds[cutKey.index].second, 0, Sequence::fastest, "%.2f times", ImGuiSliderFlags_AlwaysClamp | ImGuiSliderFlags_Logarithmic), done();
            check.mark("cut speed");
            hint("From here on. Below 1 is slow motion, and at 0 the play stands still.");
            break;
        case Track::Cue:
            field("Name");
            textField("##Name", cut->cues[cutKey.index].second, true), done();
            break;
        default: break;
        }
        if (moved)
            settle();
    }
    // Seconds and lines behind a timeline that begins at p and has its times from p.x + label on.
    void ruler(ImVec2 p, float label, float span, float high, float end) {
        const float s = scaleFactor();
        auto* draw = ui::GetWindowDrawList();
        float every = 1; // Seconds between ruler numbers: 1, 2, 5, 10, 20...
        for (int k = 0; every / end * span < 40 * s; k++)
            every *= k % 3 == 1 ? 2.5f : 2;
        for (float t = 0; t <= end + 1e-3f; t += every) {
            const float x = p.x + label + t / end * span;
            draw->AddLine({x, p.y}, {x, p.y + high}, IM_COL32(52, 64, 78, 255));
            const auto text = std::format("{:g} s", t);
            const float wide = ui::CalcTextSize(text.c_str()).x + 3; // The last one can be left of its line.
            draw->AddText({x + 3 + wide > draw->GetClipRectMax().x ? x - wide : x + 3, p.y + 3 * s}, IM_COL32(161, 175, 191, 255), text.c_str());
        }
    }
    // The tracks. Click an entry to select it and drag it to another time. Click the ruler to move the playhead.
    void timeline(const Sequence& start) {
        float s = scaleFactor(), row = ui::GetTextLineHeight() + 8 * s, label = 90 * s;
        auto& c = *cut;
        const bool film = !c.play.empty();
        int rows = film ? 6 : 5 + int(c.marks.size());
        auto p = ui::GetCursorScreenPos();
        float width = std::max(ui::GetContentRegionAvail().x, 200.f), span = width - label - 12 * s;
        auto* draw = ui::GetWindowDrawList();
        auto x = [&](float t) { return p.x + label + t / c.end * span; };
        auto at = [&](float px) { return std::clamp((px - p.x - label) / span * c.end, 0.f, c.end); };
        ui::PushClipRect(p, {p.x + width, p.y + rows * row}, true);
        draw->AddRectFilled(p, {p.x + width, p.y + rows * row}, IM_COL32(16, 21, 28, 255), 3);
        ruler(p, label, span, rows * row, c.end);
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
                pickKey(key, ui::GetIO().KeyCtrl);
                cutBefore.reset();
            }
            if (ui::IsItemDeactivated() && !cutBefore && !ui::GetIO().KeyCtrl) // A click without a drag: only this one.
                cutMore.clear();
            bool dragged = ui::IsItemActive() && ui::IsMouseDragging(0, 3) && cutKey == key;
            if (dragged) {
                if (!cutBefore)
                    cutBefore = start, grabOffset = at(ui::GetIO().MouseClickedPos[0].x) - from;
                const auto all = cutKeys();
                float early = INFINITY, late = 0;
                for (auto& k : all)
                    early = std::min(early, *keyTime(*cutBefore, k)), late = std::max(late, *keyTime(*cutBefore, k));
                const float mine = *keyTime(*cutBefore, key), by = std::clamp(std::round((at(ui::GetIO().MousePos.x) - grabOffset) * 100) / 100 - mine, -early, c.end - late);
                for (auto& k : all)
                    *keyTime(k) = *keyTime(*cutBefore, k) + by;
            }
            if (ui::IsItemDeactivated() && cutBefore && cutKey == key) {
                cutHistory(std::move(*cutBefore));
                cutBefore.reset();
                resort = true;
            }
            if (key.track == Track::Line && !key.index)
                check.mark("first line");
            check.mark(std::format("cut {} {}", int(key.track), key.index));
            ui::SetItemTooltip("%.2f s  %s", from, text.c_str());
            ui::PopID();
            ui::PopID();
            const bool chosen = cutKey == key || std::find(cutMore.begin(), cutMore.end(), key) != cutMore.end();
            auto edge = chosen ? IM_COL32(255, 255, 255, 255) : IM_COL32(0, 0, 0, 160);
            if (diamond) {
                float r = 5.5f * s;
                draw->AddQuadFilled({left - r, middle}, {left, middle - r}, {left + r, middle}, {left, middle + r}, chosen ? IM_COL32_WHITE : color);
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
                entry({Track::Mark, name, i}, list[i].time, list[i].time, IM_COL32(255, 203, 118, 255), list[i].clip, true);
            y += row;
        }
        heading("Speech");
        for (int i = 0; i < int(c.lines.size()); i++)
            entry({Track::Line, "", i}, c.lines[i].start, std::min(c.end, c.lines[i].start + c.lines[i].length), IM_COL32(155, 107, 224, 255),
                  c.lines[i].speaker + ": " + c.lines[i].text, false);
        y += row;
        heading("Fade");
        for (int i = 0; i < int(c.fades.size()); i++)
            entry({Track::Fade, "", i}, c.fades[i].time, c.fades[i].time, IM_COL32(150, 160, 175, 255), std::format("Black {:.2f}", c.fades[i].black), true);
        y += row;
        if (film) {
            heading("Play");
            const auto name = fs::path(c.play).stem().string();
            ui::SetCursorScreenPos({x(0), y});
            if (ui::InvisibleButton("recording", {span, row}))
                cutTakeShown = true, cutKey = {}, cutMore.clear();
            check.mark("cut play bar");
            draw->AddRectFilled({x(0), y + 2}, {x(c.end), y + row - 2}, IM_COL32(120, 200, 120, 255), 3);
            draw->AddRect({x(0), y + 2}, {x(c.end), y + row - 2}, cutTakeShown ? IM_COL32_WHITE : IM_COL32(0, 0, 0, 160), 3);
            draw->AddText({x(0) + 4 * s, y + 4 * s}, IM_COL32(9, 37, 39, 255), name.c_str());
            y += row;
            heading("Speed");
            for (int i = 0; i < int(c.speeds.size()); i++)
                entry({Track::Speed, "", i}, c.speeds[i].first, i + 1 < int(c.speeds.size()) ? c.speeds[i + 1].first : c.end, IM_COL32(255, 203, 118, 255), std::format("{:.2g}x", c.speeds[i].second), false);
        } else
            heading("Events");
        for (int i = 0; i < int(c.cues.size()); i++)
            entry({Track::Cue, "", i}, c.cues[i].first, c.cues[i].first, IM_COL32(255, 203, 118, 255), c.cues[i].second, true);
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
    float lastEntry() const { // The end cannot pass an entry.
        float last = .5f;
        for (auto& v : cut->views) last = std::max(last, v.time);
        for (auto& [actor, list] : cut->marks) for (auto& m : list) last = std::max(last, m.time);
        for (auto& l : cut->lines) last = std::max(last, l.start);
        for (auto& f : cut->fades) last = std::max(last, f.time);
        for (auto& e : cut->cues) last = std::max(last, e.first);
        for (auto& e : cut->speeds) last = std::max(last, e.first);
        return last;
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
        ui::SetNextWindowSize({std::min(std::max(560 * s, vw), width - vx), high}, ImGuiCond_FirstUseEver);
        std::string name = cutPath.empty() ? "New cutscene" : fs::path(cutPath).filename().string();
        if (ui::Begin((name + (cutDirty() ? " *" : "") + " - Cutscene###Cutscene").c_str(), &cutOpen)) {
            cutFocused = ui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows);
            std::function<void()> run;
            // Actions run at the end, because they can replace the cutscene.
            const auto open = [this] {
                if (auto path = pickFile(sequences); !path.empty())
                    openCut(path);
            };
            if (!cut) {
                title("No cutscene is open");
                ui::TextWrapped("A cutscene moves the camera and actors along a timeline. Start a new one from the current view, or open a .sequence file.");
                if (primary("New cutscene"))
                    run = [this] { showCut(blankCut(), "", ""); };
                check.mark("cut new");
                ui::SameLine();
                if (ui::Button("Open..."))
                    run = open;
                attempt(run);
                ui::End();
                return;
            }
            if (flatButton("File"))
                ui::OpenPopup("cut file");
            check.mark("cut file");
            if (Menu menu("cut file"); menu) {
                if (ui::MenuItem("New"))
                    run = [this] { guardCut([this] { showCut(blankCut(), "", ""); }); };
                check.mark("cut new");
                if (ui::MenuItem("Open..."))
                    run = open;
                if (ui::MenuItem("Save as..."))
                    run = [this] { saveCut(true); };
            }
            ui::SameLine();
            if (button("##Save", "save"))
                run = [this] { saveCut(); };
            check.mark("cut save");
            ui::SetItemTooltip("Save");
            ui::SameLine();
            ui::BeginDisabled(cutUndo.empty());
            if (button("##Undo", "undo"))
                run = [this] { cutTravel(cutUndo, cutRedo); };
            check.mark("cut undo");
            ui::SetItemTooltip("Undo");
            ui::EndDisabled();
            ui::SameLine();
            ui::BeginDisabled(cutRedo.empty());
            if (button("##Redo", "redo"))
                run = [this] { cutTravel(cutRedo, cutUndo); };
            check.mark("cut redo");
            ui::SetItemTooltip("Redo");
            ui::EndDisabled();
            ui::SameLine();
            ui::BeginDisabled(bool(sim) || making);
            if (button("##Movie", "camera"))
                run = [this] {
                    if (cutPath.empty() || cutDirty())
                        throw std::runtime_error("Save the cutscene first");
                    makeMovie(fs::path(cutPath).stem().string(), cut->end, {}, cutPath);
                };
            check.mark("cut movie");
            ui::SetItemTooltip("Make a movie of it: an MP4 file in the folder Movies. Developer > Recorded play has the size.");
            ui::EndDisabled();
            ui::SameLine();
            if (button(cutPlaying ? "Pause" : "Play", cutPlaying ? "pause" : "play", Look::Filled)) {
                cutPlaying = !cutPlaying;
                if (cutPlaying) {
                    cutPreview = true;
                    if (cutTime >= cut->end)
                        cutTime = 0;
                }
            }
            check.mark("cut play");
            const Sequence start = *cut;
            flow(ui::CalcTextSize("+").x + wideOf("Camera"));
            ui::AlignTextToFramePadding();
            ui::TextDisabled("+");
            auto plus = [&](const char* label, Track track) {
                flow(wideOf(label));
                if (ui::Button(label))
                    run = [this, track] { addKey(track); };
                check.mark(std::string("+ ") + label);
            };
            plus("Camera", Track::View);
            plus("Speech", Track::Line);
            plus("Fade", Track::Fade);
            if (cut->play.empty()) {
                plus("Event", Track::Cue);
                ui::BeginDisabled(!*cutActor);
                plus("Actor mark", Track::Mark);
                ui::EndDisabled();
                flow(90 * s);
                ui::SetNextItemWidth(90 * s);
                ui::InputTextWithHint("##actor", "Actor name", cutActor, sizeof(cutActor), ImGuiInputTextFlags_CharsNoBlank);
                check.mark("actor name");
                ui::SetItemTooltip("The next actor mark is for this object. It moves with its marks.");
                flow(wideOf("Recorded play"));
                if (ui::Button("Recorded play"))
                    run = [this] { addRecording(); };
                check.mark("+ Recorded play");
                ui::SetItemTooltip("Make this a film of play that you recorded: Developer > Recorded play.\nThen its cameras show that play from any side, also slower.");
            } else
                plus("Speed", Track::Speed);
            const auto now = std::format("{:.2f} of", cutTime);
            atRight(ui::CalcTextSize(now.c_str()).x + 75 * s + tickWide("Preview") + tickWide("Path") + 3 * ui::GetStyle().ItemSpacing.x);
            ui::AlignTextToFramePadding();
            ui::TextDisabled("%s", now.c_str());
            ui::SameLine();
            ui::SetNextItemWidth(75 * s);
            ui::DragFloat("##length", &cut->end, .05f, lastEntry(), 3600, "%.2f s", ImGuiSliderFlags_AlwaysClamp);
            check.mark("cut length");
            cutChanged(start);
            ui::SetItemTooltip("Length");
            ui::SameLine();
            tick("Preview", &cutPreview);
            check.mark("cut preview");
            ui::SetItemTooltip("Look through the cutscene's camera");
            ui::SameLine();
            tick("Path", &cutPathShown);
            ui::SetItemTooltip("Draw the camera's path and the actors in the scene");
            cutTime = std::min(cutTime, cut->end);
            ui::BeginChild("tracks", {std::max(ui::GetContentRegionAvail().x - 268 * s - ui::GetStyle().ItemSpacing.x, 100.f), 0});
            timeline(start);
            ui::EndChild();
            ui::SameLine();
            ui::BeginChild("entry", {0, 0});
            if (cutTakeShown && !cut->play.empty())
                takeFields(start);
            else if (cutKey.track != Track::None)
                keyFields(start);
            else
                hint("Select an entry to edit it, or drag it to another time. Ctrl selects more than one.");
            ui::EndChild();
            if (!cutNext && run)
                attempt(run);
        }
        ui::End();
    }
    void cutDialog() {
        if (cutNext && !ui::IsPopupOpen("Unsaved cutscene"))
            ui::OpenPopup("Unsaved cutscene");
        Dialog dialog("Unsaved cutscene", strong);
        if (dialog.cancelled)
            cutNext = nullptr;
        if (!dialog)
            return;
        ui::TextWrapped("Save changes to %s?", cutPath.empty() ? "the new cutscene" : fs::path(cutPath).filename().string().c_str());
        auto close = [&](bool go) {
            auto next = std::exchange(cutNext, nullptr);
            ui::CloseCurrentPopup();
            if (go)
                attempt(next);
        };
        ui::Spacing();
        switch (dialog.answers(*this, {{"Cancel", "keep cutscene"}, {"Don't save", "discard cutscene", Look::Filled}, {"Save", "save cutscene", Look::Primary}})) {
        case 0:
            close(false);
            break;
        case 1:
            close(true);
            break;
        case 2:
            attempt([&] {
                if (saveCut())
                    close(true);
            });
        }
    }
    // Moves level objects named after the cutscene's actors, and returns the camera to draw with.
    std::optional<Camera> cutFrame(std::vector<Matrix>& poses) {
        cutNow.reset();
        followTake();
        if (!cut || !cutOpen || sim)
            return {};
        if (cutPlaying) {
            cutTime += float(timer.delta()) * timeScale;
            if (cutTime >= cut->end)
                cutTime = cut->end, cutPlaying = false;
        }
        if (cutTake) {
            stepCut(poses);
            std::copy_n(cutStep.poses.begin(), std::min(poses.size(), cutStep.poses.size()), poses.begin());
            cutMotions = cutStep.motions;
            if (!cutPreview) // The play, from any side.
                return camera;
            return throughCut();
        }
        if (!cutPreview) {
            stepCut(poses);
            return {};
        }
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
        stepCut(poses);
        return throughCut();
    }
    Camera throughCut() {
        cutNow = cut->sample(cutTime, placesOf(cutLevel(), cutStep));
        auto& frame = *cutNow;
        auto view = cutTake ? cutStep.eye : camera;
        if (frame.camera)
            view.eye = frame.camera->eye, view.target = frame.camera->target, view.fov = frame.camera->fov;
        auto* d = canvas();
        d->PushClipRect({vx, vy}, {vx + vw, vy + vh});
        drawFilm(*d, frame, vx, vy, vw, vh);
        d->PopClipRect();
        return view;
    }
    void cutOverlay() { // Called by overlays(), after aim().
        if (!cut || !cutOpen || cutPreview || !cutPathShown || sim)
            return;
        auto path = IM_COL32(99, 225, 207, 255), chosen = IM_COL32(255, 255, 255, 255), person = IM_COL32(140, 180, 255, 255);
        const auto place = placesOf(cutLevel(), cutStep);
        for (int i = 0; i < int(cut->views.size()); i++) {
            const auto v = inWorld(cut->views[i]);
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
                        line(cut->sample(a + span * k / 24, place).camera->eye, cut->sample(a + span * (k + .99f) / 24, place).camera->eye, path);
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
