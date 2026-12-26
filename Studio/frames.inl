    // The window Timeline: what each thread did in each of the last 300 frames, and what uses the memory. See ProfileFrame and MemoryUse.
    bool timelineOpen = false, timelineHeld = false, timelineMemory = false;
    std::vector<std::shared_ptr<const ProfileFrame>> timelineFrames;
    struct CardPass {
        std::string name;
        double start, end; // Milliseconds after the first one.
    };
    std::deque<std::vector<CardPass>> timelineCard; // One for each of timelineFrames, the newest last. The card is a few frames behind.
    uint64_t timelineChosen = 0;                    // The start of the frame that shows. 0: the newest.
    double timelineLeft = 0, timelineWide = 0;      // Milliseconds of that frame. Wide 0: all of it.
    std::vector<MemoryUse> memoryRows;
    double memoryAt = -1;
    static std::string sizeWords(size_t bytes) { return bytes >= 10 << 20 ? std::format("{} MB", bytes >> 20) : bytes >= 1 << 20 ? std::format("{:.1f} MB", double(bytes) / (1 << 20)) : std::format("{} KB", (bytes + 1023) >> 10); }
    static size_t processBytes() {
        PROCESS_MEMORY_COUNTERS_EX all{.cb = sizeof(all)};
        return GetProcessMemoryInfo(GetCurrentProcess(), reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&all), sizeof(all)) ? all.PrivateUsage : 0;
    }
    std::vector<MemoryUse> memoryNow() {
        auto out = gpu->memory();
        auto more = [&](std::vector<MemoryUse> rows) { out.insert(out.end(), rows.begin(), rows.end()); };
        more(memoryOf(level));
        if (sounds)
            more(sounds->memory());
        if (sim)
            out.push_back({"Physics", "Bodies and their shapes", sim->memory(), false});
        if (recorder)
            out.push_back({"Look back", "Steps of play", recorder->bytes(), false});
        size_t listed = 0;
        for (auto& r : out)
            listed += r.card ? r.bytes : 0;
        if (const auto all = bgfx::getStats()->gpuMemoryUsed; all > int64_t(listed)) // As the driver counts it.
            out.push_back({"The rest", "Shadows, the pictures that a frame is drawn in, buffers", size_t(all) - listed, true});
        std::ranges::sort(out, std::greater{}, &MemoryUse::bytes);
        return out;
    }
    void timelineFollow() { // Each frame, while the window is open.
        if (timelineHeld)
            return;
        timelineFrames = profileFrames();
        auto* b = bgfx::getStats();
        auto& passes = timelineCard.emplace_back();
        for (int i = 0; i < b->numViewStats && b->gpuTimerFreq > 0; i++) {
            auto ms = [&](int64_t t) { return double(t - b->viewStats[0].gpuTimeBegin) * 1000 / double(b->gpuTimerFreq); };
            passes.push_back({b->viewStats[i].name, ms(b->viewStats[i].gpuTimeBegin), ms(b->viewStats[i].gpuTimeEnd)});
        }
        while (timelineCard.size() > timelineFrames.size())
            timelineCard.pop_front();
    }
    static ImU32 colorOfName(std::string_view name) { // The same name always has the same color.
        return ImU32(ImColor::HSV(float(std::hash<std::string_view>{}(name) % 360) / 360, .45f, .62f));
    }
    void timelineBars(const ProfileFrame& frame, const std::vector<CardPass>* card) {
        const float s = scaleFactor(), row = ui::GetTextLineHeight() + 4 * s, side = 96 * s;
        const double all = double(frame.end - frame.start) / 1e6;
        if (timelineWide <= 0)
            timelineLeft = 0, timelineWide = all;
        ui::BeginChild("bars", {}, 0, ImGuiWindowFlags_NoScrollWithMouse);
        auto* d = ui::GetWindowDrawList();
        const auto corner = ui::GetCursorScreenPos();
        const float wide = std::max(ui::GetContentRegionAvail().x - side, 40.f);
        if (ui::IsWindowHovered()) {
            auto& io = ui::GetIO();
            const double at = std::clamp((io.MousePos.x - corner.x - side) / wide, 0.f, 1.f);
            if (io.MouseWheel != 0) { // Towards the mouse.
                const double next = std::clamp(timelineWide * std::pow(.8, io.MouseWheel), .001, std::max(all, .001));
                timelineLeft += (timelineWide - next) * at, timelineWide = next;
            }
            if (ui::IsMouseDragging(0, 2))
                timelineLeft -= io.MouseDelta.x / wide * timelineWide;
            timelineLeft = std::clamp(timelineLeft, 0., std::max(all - timelineWide, 0.));
        }
        float y = corner.y;
        auto bar = [&](std::string_view name, double from, double to, float top, std::string_view more = {}) {
            const float a = corner.x + side + float((from - timelineLeft) / timelineWide) * wide, b = corner.x + side + float((to - timelineLeft) / timelineWide) * wide;
            const ImVec2 low{std::max(a, corner.x + side), top}, high{std::min(std::max(b, a + 1), corner.x + side + wide), top + row - 1};
            if (high.x <= low.x)
                return;
            d->AddRectFilled(low, high, colorOfName(name));
            if (high.x - low.x > 24 * s) {
                d->PushClipRect(low, high, true);
                d->AddText({low.x + 3 * s, top + s}, IM_COL32_WHITE, name.data(), name.data() + name.size());
                d->PopClipRect();
            }
            if (ui::IsWindowHovered() && ui::IsMouseHoveringRect(low, high))
                ui::SetTooltip("%.*s\n%.3f ms%.*s", int(name.size()), name.data(), to - from, int(more.size()), more.data());
        };
        const auto threads = profileThreads();
        for (size_t i = 0; i < frame.spans.size();) {
            const auto thread = frame.spans[i].thread;
            int deep = 0;
            d->AddText({corner.x, y + s}, ui::GetColorU32(ImGuiCol_TextDisabled), thread < threads.size() ? threads[thread].c_str() : "");
            for (; i < frame.spans.size() && frame.spans[i].thread == thread; i++) {
                auto& p = frame.spans[i];
                deep = std::max(deep, int(p.depth));
                bar(p.name, double(p.start - frame.start) / 1e6, double(p.end - frame.start) / 1e6, y + float(p.depth) * row);
            }
            y += float(deep + 1) * row + 6 * s;
        }
        if (card && !card->empty()) {
            d->AddText({corner.x, y + s}, ui::GetColorU32(ImGuiCol_TextDisabled), "Graphics card");
            for (auto& p : *card)
                bar(p.name.empty() ? "Unnamed" : std::string_view(p.name), p.start, p.end, y, "\nOf a frame shortly before");
            y += row + 6 * s;
        }
        ui::Dummy({side + wide, y - corner.y});
        ui::EndChild();
        check.mark("timeline bars");
    }
    void timelinePanel() {
        if (!timelineOpen)
            return;
        timelineFollow();
        const float s = scaleFactor();
        openBeside("Console");
        ui::SetNextWindowSize({620 * s, 340 * s}, ImGuiCond_FirstUseEver);
        if (ui::Begin("Timeline", &timelineOpen)) {
            for (auto [label, memory] : {std::pair{"Frames", false}, {"Memory", true}}) {
                if (button(label, memory ? "layers" : "chart", timelineMemory == memory ? Look::On : Look::Flat))
                    timelineMemory = memory, memoryAt = -1;
                check.mark(std::string("timeline ") + label);
                ui::SameLine();
            }
            if (timelineMemory)
                timelineMemoryList();
            else {
                if (ui::Button(timelineHeld ? "Go on" : "Hold"))
                    timelineHeld = !timelineHeld, timelineChosen = 0, timelineWide = 0;
                check.mark("timeline hold");
                ui::SetItemTooltip("Hold keeps these 300 frames. A click on a frame does it too");
                ui::SameLine();
                if (ui::Button("Save"))
                    attempt([&] { saveTimeline("timeline.json"); });
                check.mark("timeline save");
                ui::SetItemTooltip("timeline.json, for chrome://tracing or ui.perfetto.dev");
                if (!timelineFrames.empty()) {
                    size_t shown = timelineFrames.size() - 1;
                    std::vector<double> times;
                    for (size_t i = 0; i < timelineFrames.size(); i++) {
                        times.push_back(double(timelineFrames[i]->end - timelineFrames[i]->start) / 1e6);
                        if (uint64_t(timelineFrames[i]->start) == timelineChosen)
                            shown = i;
                    }
                    auto sorted = times;
                    std::ranges::nth_element(sorted, sorted.begin() + ptrdiff_t(sorted.size() / 2));
                    const double usual = sorted[sorted.size() / 2], top = std::max(usual * 3, .1);
                    ui::SameLine();
                    ui::Text("%.2f ms, usual %.2f", times[shown], usual);
                    const float wide = std::max(ui::GetContentRegionAvail().x, 60.f), high = 44 * s, each = wide / 300;
                    const auto a = ui::GetCursorScreenPos();
                    auto* d = ui::GetWindowDrawList();
                    ui::InvisibleButton("##frames", {wide, high});
                    check.mark("timeline frames");
                    const int over = int((ui::GetIO().MousePos.x - a.x) / each) - (300 - int(times.size()));
                    if (over >= 0 && over < int(times.size())) {
                        if (ui::IsItemActive())
                            timelineHeld = true, timelineChosen = uint64_t(timelineFrames[size_t(over)]->start), timelineWide = 0;
                        if (ui::IsItemHovered())
                            ui::SetTooltip("%.2f ms", times[size_t(over)]);
                    }
                    d->AddRectFilled(a, {a.x + wide, a.y + high}, ui::GetColorU32(ImGuiCol_FrameBg), 3 * s);
                    for (size_t i = 0; i < times.size(); i++) {
                        const float x = a.x + float(300 - times.size() + i) * each, up = float(std::min(times[i] / top, 1.)) * high;
                        d->AddRectFilled({x, a.y + high - up}, {x + std::max(each - 1, 1.f), a.y + high}, i == shown ? IM_COL32_WHITE : times[i] > usual * 1.5 ? IM_COL32(255, 115, 102, 255) : IM_COL32(99, 225, 207, 160)); // Red: slow.
                    }
                    if (!timelineHeld)
                        timelineWide = 0;
                    const size_t behind = timelineFrames.size() - 1 - shown;
                    timelineBars(*timelineFrames[shown], behind < timelineCard.size() ? &timelineCard[timelineCard.size() - 1 - behind] : nullptr);
                }
            }
        }
        ui::End();
    }
    void saveTimeline(const std::string& file) {
        saveProfile(timelineFrames.empty() ? profileFrames() : timelineFrames, engineRoot / file);
        message = "Saved " + file, info("tools", "Saved {}", (engineRoot / file).string());
    }
    void timelineMemoryList() {
        if (ui::GetTime() > memoryAt + 1 || memoryAt < 0)
            memoryRows = memoryNow(), memoryAt = ui::GetTime();
        size_t card = 0, here = 0;
        std::map<std::pair<bool, std::string>, size_t> kinds;
        for (auto& r : memoryRows)
            (r.card ? card : here) += r.bytes, kinds[{!r.card, r.kind}] += r.bytes;
        const size_t whole = processBytes();
        ui::Text("Graphics card %s, computer %s", sizeWords(card).c_str(), sizeWords(whole).c_str());
        ui::SetItemTooltip("The computer also has the driver, the editor and its history: %s that is in no row", sizeWords(whole > here ? whole - here : 0).c_str());
        if (!ui::BeginTable("memory", 4, ImGuiTableFlags_RowBg | ImGuiTableFlags_ScrollY))
            return;
        const float s = scaleFactor();
        ui::TableSetupColumn("What", ImGuiTableColumnFlags_WidthFixed, 90 * s);
        ui::TableSetupColumn("Name", ImGuiTableColumnFlags_WidthStretch);
        ui::TableSetupColumn("In", ImGuiTableColumnFlags_WidthFixed, 80 * s);
        ui::TableSetupColumn("Size", ImGuiTableColumnFlags_WidthFixed, 70 * s);
        tableHead();
        auto line = [&](const std::string& kind, const std::string& name, bool inCard, size_t bytes) {
            ui::TableNextRow();
            ui::TableNextColumn(), ui::TextUnformatted(kind.c_str());
            ui::TableNextColumn(), ui::TextUnformatted(fs::path(name).filename().string().c_str()), ui::SetItemTooltip("%s", name.c_str());
            ui::TableNextColumn(), ui::TextDisabled("%s", inCard ? "Card" : "Computer");
            ui::TableNextColumn(), ui::TextUnformatted(sizeWords(bytes).c_str());
        };
        for (auto& [kind, bytes] : kinds)
            line(kind.second, "All", !kind.first, bytes);
        for (size_t i = 0; i < std::min<size_t>(memoryRows.size(), 200); i++)
            line(memoryRows[i].kind, memoryRows[i].name, memoryRows[i].card, memoryRows[i].bytes);
        ui::EndTable();
    }
