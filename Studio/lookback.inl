    // Look back: while the game plays, each step is kept. The window goes to any of them, and the game goes on from now. See engine/recorder.hpp.
    bool lookOpen = false, lookSelected = false;
    std::optional<size_t> lookStep; // The step that the 3D view shows. Nothing: now.
    Recorder::Moment past;          // How all was then.
    std::map<std::string, std::vector<std::string>> brainParts; // By file: the kinds of its parts, for the list.
    static constexpr ImU32 lookColors[]{IM_COL32(96, 165, 250, 255), IM_COL32(250, 204, 21, 255), IM_COL32(192, 132, 252, 255), IM_COL32(94, 234, 212, 255), IM_COL32(148, 163, 184, 255), IM_COL32(134, 239, 172, 255), IM_COL32(251, 146, 60, 255), IM_COL32(248, 113, 113, 255)}; // By Recorder::Event::Kind.
    void lookAt(size_t step) {
        if (!recorder || recorder->empty())
            throw std::runtime_error("Play the game first");
        step = std::clamp(step, recorder->first(), recorder->last());
        paused = true;
        if (step == recorder->last())
            return lookStep.reset();
        past = recorder->at(step), lookStep = step;
    }
    void lookPoses(std::vector<Matrix>& poses) { // Objects that came later do not show.
        if (!sim || !paused || !recorder || recorder->empty())
            lookStep.reset();
        if (!lookStep)
            return;
        std::copy_n(past.poses.begin(), std::min(poses.size(), past.poses.size()), poses.begin());
        for (size_t i = past.poses.size(); i < poses.size(); i++)
            past.hidden.insert(i);
    }
    std::string lookWords(const Recorder::Event& e) {
        auto name = [&](size_t i) { return i < level.objects.size() ? level.objects[i].name : std::string("Player"); };
        const auto who = e.object == Recorder::none ? std::string("The game") : name(e.object);
        const bool on = e.value > 0;
        switch (e.kind) {
        case Recorder::Event::Channel: return std::format("{} turned channel {} {}", who, std::abs(int(e.value)), on ? "on" : "off");
        case Recorder::Event::Kept: return std::format("{} set {} to {:g}", who, e.text, e.value);
        case Recorder::Event::Shown: return std::format("{} {} {}", who, on ? "showed" : "hid", e.object == e.other ? "itself" : name(e.other));
        case Recorder::Event::Clip: return std::format("{} plays the clip {}", who, e.text);
        case Recorder::Event::Touch: return std::format("{} {} {}", who, on ? "touches" : "left", name(e.other));
        case Recorder::Event::Sound: return on ? std::format("{} made a sound", name(e.other)) : std::format("The sound of {} ended", name(e.other));
        case Recorder::Event::Thought: {
            const auto* c = e.object < level.objects.size() ? findComponent(level.objects[e.object], "Brain") : nullptr;
            auto [it, first] = brainParts.try_emplace(c ? c->file : "");
            if (first && c)
                attempt([&] {
                    for (auto& n : Brain::load(c->file).nodes)
                        it->second.push_back(n.text.empty() ? n.kind : n.kind + " " + n.text);
                });
            return std::format("{} chose {}", who, size_t(e.value) < it->second.size() ? it->second[size_t(e.value)] : "part " + std::to_string(int(e.value) + 1));
        }
        default: return e.text;
        }
    }
    void lookPanel() {
        if (!lookOpen)
            return;
        const float s = scaleFactor();
        openBeside("Console");
        ui::SetNextWindowSize({560 * s, 320 * s}, ImGuiCond_FirstUseEver);
        if (ui::Begin("Look back", &lookOpen)) {
            if (!recorder || recorder->empty())
                ui::TextWrapped("Play the game. Then go back to any moment, and see what each object did. The game goes on from where it is.");
            else {
                const auto& r = *recorder;
                const size_t first = r.first(), last = r.last(), at = lookStep.value_or(last);
                const float wide = std::max(ui::GetContentRegionAvail().x, 60.f), high = 40 * s, length = float(std::max<size_t>(last - first, 1));
                const auto a = ui::GetCursorScreenPos();
                auto* d = ui::GetWindowDrawList();
                ui::InvisibleButton("##bar", {wide, high});
                check.mark("look bar");
                std::optional<size_t> go;
                if (ui::IsItemActive())
                    go = first + size_t(std::clamp((ui::GetIO().MousePos.x - a.x) / wide, 0.f, 1.f) * length + .5f);
                d->AddRectFilled(a, {a.x + wide, a.y + high}, ui::GetColorU32(ImGuiCol_FrameBg), 4 * s);
                auto x = [&](size_t step) { return a.x + float(step - first) / length * wide; };
                auto shows = [&](const Recorder::Event& e) { return !lookSelected || e.object == size_t(selected) || e.other == size_t(selected); };
                std::vector<const Recorder::Event*> rows;
                std::array<float, Recorder::Event::Count> drawn;
                drawn.fill(-1);
                for (auto& e : r.events())
                    if (shows(e)) {
                        rows.push_back(&e);
                        if (const float to = x(e.step); to >= drawn[e.kind] + 1.5f) { // Not many on the same pixel.
                            const float y = a.y + 3 * s + float(e.kind) * (high - 6 * s) / Recorder::Event::Count;
                            d->AddRectFilled({to - .75f * s, y}, {to + .75f * s, y + (high - 6 * s) / Recorder::Event::Count - 1}, lookColors[e.kind]);
                            drawn[e.kind] = to;
                        }
                    }
                d->AddLine({x(at), a.y}, {x(at), a.y + high}, IM_COL32_WHITE, 2 * s);
                for (auto [label, by] : {std::pair{"-60", -60}, {"-1", -1}, {"+1", 1}, {"+60", 60}}) {
                    if (ui::Button(label))
                        go = size_t(std::max<int64_t>(int64_t(at) + by, int64_t(first)));
                    check.mark(std::string("look ") + label);
                    ui::SetItemTooltip("Steps. 60 of them are a second");
                    ui::SameLine();
                }
                if (ui::Button("Now"))
                    go = last;
                check.mark("look now");
                ui::SameLine();
                ui::Text("%.2f s of play%s", double(at) / 60, lookStep ? std::format(", {:.2f} s ago", double(last - at) / 60).c_str() : "");
                flow(180 * s);
                tick("Only the selected object", &lookSelected);
                check.mark("look selected");
                if (go)
                    attempt([&] { lookAt(*go); });
                if (ui::BeginChild("events")) {
                    ImGuiListClipper clip;
                    clip.Begin(int(rows.size()));
                    const auto near0 = std::upper_bound(rows.begin(), rows.end(), at, [](size_t step, auto* e) { return step < e->step; }) - rows.begin();
                    if (go || !paused) // The list follows the bar.
                        ui::SetScrollY(std::max(0.f, float(near0) * ui::GetTextLineHeightWithSpacing() - ui::GetWindowHeight() * .7f));
                    while (clip.Step())
                        for (int k = clip.DisplayStart; k < clip.DisplayEnd; k++) {
                            auto& e = *rows[size_t(k)];
                            ui::PushID(k);
                            const auto p = ui::GetCursorScreenPos();
                            ui::GetWindowDrawList()->AddRectFilled({p.x, p.y + 3 * s}, {p.x + 4 * s, p.y + ui::GetTextLineHeight() - 1}, lookColors[e.kind]);
                            ui::SetCursorPosX(ui::GetCursorPosX() + 10 * s);
                            if (ui::Selectable(std::format("{:7.2f}  {}", double(e.step) / 60, lookWords(e)).c_str(), lookStep == e.step))
                                attempt([&] { lookAt(e.step); });
                            check.mark("look event " + std::to_string(k));
                            ui::PopID();
                        }
                }
                ui::EndChild();
            }
        }
        ui::End();
    }
