    // What the windows with a graph share: Story and State graph.
    template <class T> struct Edited { // A file whose finished changes are saved at once, with undo.
        T now;
        std::string path;
        std::vector<T> undo, redo;
        std::optional<T> before; // While a change goes on.
        void change() { // Before each change.
            if (!before)
                before = now;
        }
        void travel(std::vector<T>& from, std::vector<T>& to) {
            if (from.empty() || before)
                return;
            to.push_back(now);
            now = std::move(from.back());
            from.pop_back();
            now.save(path);
        }
        bool settled() { // Ends a change with the mouse or the keys. False while one goes on.
            if (before && (ui::IsMouseClicked(0) || (!ui::IsMouseDown(0) && !ui::IsAnyItemActive()))) { // A click after typing begins another change.
                auto old = std::move(*before);
                before.reset();
                if (old.text() != now.text()) {
                    undo.push_back(std::move(old));
                    if (undo.size() > 80)
                        undo.erase(undo.begin());
                    redo.clear();
                    now.save(path);
                }
            }
            return !before;
        }
    };
    template <class T> void travelButtons(Edited<T>& file, const std::string& mark) {
        flow(2 * ui::GetFrameHeight() + 6 * scaleFactor());
        auto one = [&](const char* id, const char* picture, const char* help, std::vector<T>& from, std::vector<T>& to) {
            ui::BeginDisabled(from.empty());
            if (button(id, picture))
                attempt([&] { file.travel(from, to); });
            check.mark(mark + " " + picture);
            ui::SetItemTooltip("%s", help);
            ui::EndDisabled();
        };
        one("##Undo", "undo", "Undo", file.undo, file.redo);
        ui::SameLine();
        one("##Redo", "redo", "Redo", file.redo, file.undo);
    }
    struct GraphView { // The canvas. Units of the graph are pixels at zoom 1.
        ImVec2 pan{40, 60};
        float zoom = .8f;
        bool all = false; // In the next frame: show all of it.
        ImVec2 p{}, area{};
        float z = 1;
        bool over = false, inside = false;
        ImVec2 at(float x, float y) const { return {p.x + pan.x + x * z, p.y + pan.y + y * z}; }
        ImVec2 mouse() const { return {(ui::GetIO().MousePos.x - p.x - pan.x) / z, (ui::GetIO().MousePos.y - p.y - pan.y) / z}; }
        void ground(float base, ImVec2 low, ImVec2 high) { // low and high: around everything in the graph.
            auto& io = ui::GetIO();
            const auto room = ui::GetContentRegionAvail();
            p = ui::GetCursorScreenPos(), area = {std::max(room.x, 1.f), std::max(room.y, 1.f)};
            ui::GetWindowDrawList()->AddRectFilled(p, {p.x + area.x, p.y + area.y}, IM_COL32(16, 21, 28, 255));
            ui::SetNextItemAllowOverlap();
            ui::InvisibleButton("ground", area, ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonRight | ImGuiButtonFlags_MouseButtonMiddle);
            over = ui::IsItemHovered(), inside = ui::IsWindowHovered(ImGuiHoveredFlags_AllowWhenBlockedByActiveItem);
            if (ui::IsItemActive() && (ui::IsMouseDragging(0) || ui::IsMouseDragging(1) || ui::IsMouseDragging(2)))
                pan = {pan.x + io.MouseDelta.x, pan.y + io.MouseDelta.y};
            if (inside && io.MouseWheel != 0 && !io.KeyCtrl) { // The point under the mouse stays there.
                const float next = std::clamp(zoom * std::exp(io.MouseWheel * .12f), .1f, 2.f), by = next / zoom;
                pan = {io.MousePos.x - p.x - (io.MousePos.x - p.x - pan.x) * by, io.MousePos.y - p.y - (io.MousePos.y - p.y - pan.y) * by};
                zoom = next;
            }
            if (std::exchange(all, false)) {
                zoom = std::clamp(std::min(area.x / (high.x - low.x + 60), area.y / (high.y - low.y + 60)) / base, .1f, 1.f);
                pan = {area.x / 2 - (low.x + high.x) / 2 * zoom * base, area.y / 2 - (low.y + high.y) / 2 * zoom * base};
            }
            z = zoom * base;
        }
        void grid() const { // Also clips what comes after it, until PopClipRect.
            auto* d = ui::GetWindowDrawList();
            d->PushClipRect(p, {p.x + area.x, p.y + area.y}, true);
            for (float s = 40 * z, x = std::fmod(pan.x, s); s > 8 && x < area.x; x += s)
                for (float y = std::fmod(pan.y, s); y < area.y; y += s)
                    d->AddRectFilled({p.x + x, p.y + y}, {p.x + x + 1.5f, p.y + y + 1.5f}, IM_COL32(255, 255, 255, 28));
        }
        void words(float x, float y, float size, float width, float high, ImU32 color, const std::string& text, bool wrap) const {
            const auto a = at(x, y), b = at(x + width, y + high);
            const ImVec4 clip{a.x, a.y, b.x, b.y};
            ui::GetWindowDrawList()->AddText(ui::GetFont(), size * z, a, color, text.c_str(), nullptr, wrap ? width * z : 0, &clip);
        }
    };
