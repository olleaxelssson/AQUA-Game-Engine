    // The list of undo steps. Each one says what it did, found by comparing the scene before and after it.
    bool historyOpen = false;
    std::vector<std::string> steps; // steps[k]: from state k to state k + 1.
    std::array<uint64_t, 3> stepsOf{~0ull};
    static std::string changeOf(const Object& a, const Object& b) { // Empty: the same.
        if (a.name != b.name)
            return "Rename";
        if (a.model != b.model)
            return "Change the model of";
        if (a.parent != b.parent)
            return "Move into another object";
        if (a.components.size() != b.components.size()) {
            const bool more = b.components.size() > a.components.size();
            auto &longer = more ? b.components : a.components, &shorter = more ? a.components : b.components;
            size_t k = 0;
            while (k < shorter.size() && shorter[k].type == longer[k].type)
                k++;
            return (more ? "Add " : "Remove ") + longer[k].type + (more ? " to" : " from");
        }
        for (size_t k = 0; k < a.components.size(); k++)
            if (!(a.components[k] == b.components[k]))
                return "Change " + b.components[k].type + " of";
        const auto &s = a.transform, &t = b.transform;
        if (!(s.scale == t.scale))
            return "Scale";
        if (!(s.rotation == t.rotation))
            return "Rotate";
        if (!(s.position == t.position))
            return "Move";
        if (a.visible != b.visible)
            return b.visible ? "Show" : "Hide";
        if (!(a.material == b.material) || a.materialFile != b.materialFile)
            return "Change the look of";
        if (a.terrain != b.terrain)
            return "Shape";
        if (!(a.sound == b.sound))
            return "Change the sound of";
        if (a.body != b.body || a.collider != b.collider || a.customShape != b.customShape || a.colliders != b.colliders || a.trigger != b.trigger || a.mass != b.mass || a.friction != b.friction ||
            a.bounce != b.bounce || a.layer != b.layer || a.collides != b.collides || a.physicsFile != b.physicsFile)
            return "Change the body of";
        if (a.joints != b.joints)
            return "Change the joints of";
        if (a.cast != b.cast || a.impostor != b.impostor || a.impostorAbove != b.impostorAbove || a.details != b.details || a.detailBand != b.detailBand || a.prefab != b.prefab || a.role != b.role || a.driveSpeed != b.driveSpeed ||
            a.response != b.response || a.travel != b.travel || a.period != b.period || a.phase != b.phase || a.duration != b.duration || a.boost != b.boost || a.penalty != b.penalty)
            return "Change";
        return {};
    }
    static std::string describe(const Level& a, const Level& b) {
        const size_t n = a.objects.size(), m = b.objects.size();
        if (m > n)
            return m == n + 1 ? "Add " + b.objects.back().name : std::format("Add {} objects", m - n);
        if (m < n) {
            size_t k = 0;
            while (k < m && a.objects[k].name == b.objects[k].name)
                k++;
            return m + 1 == n ? "Delete " + a.objects[k].name : std::format("Delete {} objects", n - m);
        }
        size_t count = 0;
        std::string what, name;
        for (size_t i = 0; i < n; i++)
            if (auto change = changeOf(a.objects[i], b.objects[i]); !change.empty() && !count++)
                what = std::move(change), name = b.objects[i].name;
        if (count)
            return what + " " + (count == 1 ? name : std::format("{} objects", count));
        if (!(a.look == b.look))
            return "Change the picture settings";
        return a.plane != b.plane ? "Change between 2D and 3D" : "Change the light or the scene";
    }
    void goToStep(size_t state) {
        while (undo.size() > state)
            travel(undo, redo);
        while (undo.size() < state && !redo.empty())
            travel(redo, undo);
    }
    void historyPanel() {
        if (!historyOpen)
            return;
        const float s = scaleFactor();
        openBeside("Inspector");
        ui::SetNextWindowSize({300 * s, 420 * s}, ImGuiCond_FirstUseEver);
        if (ui::Begin("History", &historyOpen)) {
            const size_t now = undo.size(), all = now + redo.size();
            // shortcut: compares all kept scenes after each edit, about 30 ms at the most objects. Keep the words with each step when that shows.
            if (const std::array<uint64_t, 3> key{uint64_t(scenes[active].id), revision, now}; key != stepsOf || steps.size() != all) {
                stepsOf = key, steps.clear();
                auto state = [&](size_t k) -> const Level& { return k < now ? undo[k] : k == now ? level : redo[all - k]; };
                for (size_t k = 0; k < all; k++)
                    if (auto named = std::ranges::find_if(fileSteps, [&](auto& f) { return f.at == k && f.path.empty(); }); named != fileSteps.end())
                        steps.push_back(named->after);
                    else
                        steps.push_back(describe(state(k), state(k + 1)));
            }
            ui::BeginDisabled(sim.has_value() || dragging);
            std::optional<size_t> chosen;
            for (size_t k = 0; k <= all; k++) {
                ui::PushID(int(k));
                if (k > now)
                    ui::PushStyleColor(ImGuiCol_Text, rgb(0x6b7a8c));
                if (ui::Selectable(k ? steps[k - 1].c_str() : "Start", k == now))
                    chosen = k;
                if (k > now)
                    ui::PopStyleColor();
                check.mark("step " + std::to_string(k));
                if (k == now && stepShown != now)
                    ui::SetScrollHereY(), stepShown = now;
                ui::PopID();
            }
            ui::EndDisabled();
            if (chosen)
                goToStep(*chosen);
        }
        ui::End();
    }
    size_t stepShown = 0;
