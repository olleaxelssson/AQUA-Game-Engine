    // Screens in the scene: Canvas, Button and the others. Part of class Studio, see interface.hpp.
    Interface screens;
    std::vector<std::pair<size_t, Control>> drafts; // While nothing plays.
    int canvasOf(int object) const { // The object with the Canvas above this one, or itself. -1: none.
        for (int i = object; i >= 0; i = level.objects[i].parent)
            for (auto& c : level.objects[i].components)
                if (c.type == "Canvas")
                    return i;
        return -1;
    }
    void screenFrame() {
        Interface::Controls controls;
        std::map<std::string, float> numbers;
        ScreenInput in;
        if (parts) {
            controls = parts->controls(), numbers = parts->kept();
            auto& io = ui::GetIO();
            if (!paused) {
                if (!io.WantCaptureMouse)
                    in.x = io.MousePos.x - vx, in.y = io.MousePos.y - vy, in.down = ui::IsMouseDown(0);
                auto key = [&](ImGuiKey k) { return int(!io.WantTextInput && ui::IsKeyPressed(k, false)); };
                in.across = key(ImGuiKey_RightArrow) - key(ImGuiKey_LeftArrow), in.along = key(ImGuiKey_DownArrow) - key(ImGuiKey_UpArrow);
                in.accept = key(ImGuiKey_Enter) | key(ImGuiKey_Space), in.back = key(ImGuiKey_Escape), in.screen = key(ImGuiKey_Tab);
            }
        } else {
            drafts = sim ? decltype(drafts){} : controlsOf(level);
            const int mine = selected < int(level.objects.size()) ? canvasOf(selected) : -1;
            for (auto& [object, c] : drafts) {
                if (c.kind == Control::Kind::Canvas)
                    c.open |= int(object) == mine; // Also one that is closed when play starts.
                if (c.kind == Control::Kind::Slider)
                    numbers[c.settings.text] = c.value;
                controls.emplace_back(object, &c);
            }
        }
        if (controls.empty()) {
            screens = {};
            return;
        }
        auto shapes = screens.frame(controls, [&](size_t i) { return level.objects[i].parent; }, numbers, in, float(vw), float(vh));
        canvas()->PushClipRect({float(vx), float(vy)}, {float(vx + vw), float(vy + vh)});
        drawInterface(*canvas(), shapes, *gpu, float(vx), float(vy));
        for (auto& p : screens.places()) {
            check.where["screen " + (p.control->loose ? p.control->settings.text : level.objects[p.object].name)] = {vx + p.x + p.w / 2, vy + p.y + p.h / 2};
            if (!sim && int(p.object) == selected)
                canvas()->AddRect({vx + p.x, vy + p.y}, {vx + p.x + p.w, vy + p.y + p.h}, 0xffdce676, 0, 2);
        }
        canvas()->PopClipRect();
    }
    float playSetting(const char* name, float otherwise) const { // From a Slider with this name, as Player does.
        return parts ? parts->kept(name, otherwise) : otherwise;
    }
