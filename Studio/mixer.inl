    // The window Mixer: a strip for each channel, see the component SoundBus. While the game plays, one hears each change, and Stop keeps it.
    bool mixerOpen = false, headphones = false; // headphones: for this session.
    std::array<float, size_t(SoundBus::Count) + 1> mixerShown{}; // The meters. They fall slowly.
    std::map<int, std::map<std::string, float>> mixerTuned;      // Changed while the game plays.
    // The SoundBus without a channel of the level, or nothing.
    static Component* busIn(Level& l, int bus) {
        for (auto& o : l.objects)
            for (auto& c : o.components)
                if (c.type == "SoundBus" && int(valueOf(c, "bus", 0)) == bus && valueOf(c, "channel", 0) == 0)
                    return &c;
        return nullptr;
    }
    void setBus(int bus, const std::map<std::string, float>& values) { // Makes the object Mixer when there is none.
        if (auto* c = busIn(level, bus)) {
            for (auto& [name, v] : values)
                c->values[name] = v;
            return;
        }
        auto it = std::ranges::find(level.objects, "Mixer", &Object::name);
        if (it == level.objects.end()) {
            Object o;
            o.name = "Mixer", o.model.clear(); // Nothing to see.
            level.objects.push_back(o), it = level.objects.end() - 1;
        }
        it->components.push_back({.type = "SoundBus", .values = values}), it->components.back().values["bus"] = float(bus);
    }
    void mixerPanel() {
        if (!sim && !mixerTuned.empty()) {
            history(level);
            for (auto& [bus, values] : std::exchange(mixerTuned, {}))
                setBus(bus, values);
            message = "The mixer keeps what you changed while playing";
        }
        if (!mixerOpen)
            return;
        if (sounds) {
            if (automated && !paused) { // No audio device: the meters need someone who takes the sound.
                std::vector<float> none(735 * 2);
                sounds->mix(none.data(), 735);
            }
            auto now = sounds->levels();
            for (size_t k = 0; k < now.size(); k++)
                mixerShown[k] = std::max(now[k], mixerShown[k] - ui::GetIO().DeltaTime * .8f);
        } else
            mixerShown = {};
        const float s = scaleFactor(), wide = 92 * s, high = 130 * s;
        openBeside("Console");
        ui::SetNextWindowSize({520 * s, 360 * s}, ImGuiCond_FirstUseEver);
        if (ui::Begin("Mixer", &mixerOpen, ImGuiWindowFlags_HorizontalScrollbar)) {
            auto meter = [&](size_t k) {
                const auto a = ui::GetCursorScreenPos();
                const ImVec2 b{a.x + 10 * s, a.y + high};
                auto* d = ui::GetWindowDrawList();
                const float part = std::clamp(mixerShown[k], 0.f, 1.f);
                d->AddRectFilled(a, b, ui::GetColorU32(ImGuiCol_FrameBg), 3 * s);
                d->AddRectFilled({a.x, b.y - high * part}, b, part > .9f ? IM_COL32(255, 120, 100, 255) : part > .7f ? IM_COL32(255, 203, 118, 255) : ui::GetColorU32(ImGuiCol_CheckMark), 3 * s);
                ui::Dummy({10 * s, high});
                ui::SetItemTooltip("%.0f %% of the loudest that is possible", part * 100);
            };
            for (int bus = 0; bus < int(SoundBus::Count); bus++) {
                ui::PushID(bus);
                ui::BeginGroup();
                ui::AlignTextToFramePadding();
                ui::TextUnformatted(soundBusNames[bus]);
                std::map<std::string, float> values;
                if (auto it = mixerTuned.find(bus); it != mixerTuned.end())
                    values = it->second;
                else if (auto* c = busIn(level, bus))
                    values = c->values;
                auto of = [&](const char* name, float normal) -> float& { return values.try_emplace(name, normal).first->second; };
                bool edited = false;
                auto after = [&](const char* name) {
                    if (ui::IsItemActivated() && !sim)
                        history(level);
                    check.mark(std::string(soundBusNames[bus]) + " " + name);
                };
                edited |= ui::VSliderFloat("##volume", {26 * s, high}, &of("volume", 1), 0, 1, "", ImGuiSliderFlags_AlwaysClamp);
                ui::SetItemTooltip("Volume %.0f %%", of("volume", 1) * 100);
                after("volume");
                ui::SameLine();
                meter(size_t(bus));
                auto amount = [&](const char* name, float normal, float low, float top, const char* format, const char* help) {
                    ui::SetNextItemWidth(wide);
                    edited |= ui::SliderFloat((std::string("##") + name).c_str(), &of(name, normal), low, top, format, ImGuiSliderFlags_AlwaysClamp);
                    ui::SetItemTooltip("%s", help);
                    after(name);
                };
                amount("dull", 0, 0, 1, "Dull %.2f", "1: as behind a thick wall, or under water");
                amount("echo", 0, 0, 1, "Echo %.2f", "How loud the echo is");
                if (of("echo", 0) > 0)
                    amount("tail", 1.5f, .1f, 10, "%.1f s", "Until the echo is gone");
                amount("most", 1, .05f, 1, "Limit %.2f", "These sounds never get louder than this together. 1: no limit of their own");
                if (edited && sim)
                    mixerTuned[bus] = values, sounds ? sounds->tune(SoundBus(bus), values) : void();
                else if (edited)
                    setBus(bus, values), ++revision;
                ui::EndGroup();
                ui::PopID();
                ui::SameLine(0, 18 * s);
            }
            ui::BeginGroup();
            ui::AlignTextToFramePadding();
            ui::TextUnformatted("All");
            meter(size_t(SoundBus::Count));
            ui::EndGroup();
            ui::Checkbox("Headphones", &headphones);
            check.mark("headphones");
            ui::SetItemTooltip("Hear with a head between the ears: also what is behind, above and below.\nPlayers of a game choose this in Settings.");
            if (!sim)
                hint("Play the game to see the meters move.");
        }
        ui::End();
    }
