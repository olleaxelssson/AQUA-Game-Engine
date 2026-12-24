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
    std::optional<Level> screenBefore; // While the mouse moves a part of a screen.
    ImVec2 screenGrab{};               // From the mouse to its x and y, in units of the Canvas.
    std::array<std::optional<float>, 2> screenLines; // Where the part snapped, across and down, in window pixels.
    // What a side or the middle of the selected part, which begins at `from`, must move to stand in line with its parent or another part.
    float screenSnap(const Interface::Place& part, int axis, float from) {
        const auto own = familyOf(level, selected); // These move with it.
        float best = 6 * scaleFactor();
        auto& line = screenLines[size_t(axis)];
        line.reset();
        float move = 0;
        for (auto& p : screens.places()) {
            if (canvasOf(int(p.object)) != canvasOf(selected) || std::binary_search(own.begin(), own.end(), int(p.object)))
                continue;
            for (float a : {0.f, .5f, 1.f})
                for (float b : {0.f, .5f, 1.f}) {
                    const float to = axis ? p.y + p.h * b : p.x + p.w * b, way = to - from - a * (axis ? part.h : part.w);
                    if (std::abs(way) < best)
                        best = std::abs(way), move = way, line = to + (axis ? vy : vx);
                }
        }
        return move;
    }
    // Moves the parts of the screen of the selected object with the mouse. True: the mouse is on one.
    bool dragScreen() {
        if (sim)
            screenBefore.reset();
        if (!screenBefore)
            screenLines = {};
        if (sim || (!screenBefore && (selected >= int(level.objects.size()) || canvasOf(selected) < 0)))
            return false;
        auto settings = [&](size_t object) -> Component* {
            for (auto& c : level.objects.at(object).components)
                if (auto kind = controlKind(c.type); kind && *kind != Control::Kind::Canvas)
                    return &c;
            return nullptr;
        };
        const auto at = ui::GetIO().MousePos;
        if (screenBefore) {
            auto* c = selected < int(level.objects.size()) ? settings(size_t(selected)) : nullptr;
            const auto place = std::find_if(screens.places().begin(), screens.places().end(), [&](auto& p) { return int(p.object) == selected; });
            if (c && place != screens.places().end() && ui::IsMouseDragging(0, 3))
                for (int axis : {0, 1}) {
                    const char* field = axis ? "y" : "x";
                    if (valueOf(*c, axis ? "fill_y" : "fill_x", 0) > 0)
                        continue;
                    float value = std::round(axis ? at.y / place->scale + screenGrab.y : at.x / place->scale + screenGrab.x);
                    screenLines[size_t(axis)].reset();
                    if (!ui::GetIO().KeyCtrl)
                        if (const float move = screenSnap(*place, axis, (axis ? place->y : place->x) + (value - valueOf(*c, field, 0)) * place->scale); screenLines[size_t(axis)])
                            value = std::round((value + move / place->scale) * 2) / 2; // Half a unit, for the middle of something odd.
                    c->values[field] = std::clamp(value, -10000.f, 10000.f);
                }
            if (!ui::IsMouseDown(0)) {
                if (c && screenBefore->objects.at(size_t(selected)).components != level.objects[selected].components)
                    history(std::move(*screenBefore));
                screenBefore.reset();
            }
            return true;
        }
        if (ui::GetIO().WantCaptureMouse)
            return false;
        const int mine = canvasOf(selected);
        for (auto it = screens.places().rbegin(); it != screens.places().rend(); ++it) { // The upper ones first.
            auto& p = *it;
            if (canvasOf(int(p.object)) != mine || at.x < vx + p.x || at.y < vy + p.y || at.x >= vx + p.x + p.w || at.y >= vy + p.y + p.h)
                continue;
            auto* c = settings(p.object);
            if (!c || (valueOf(*c, "fill_x", 0) > 0 && valueOf(*c, "fill_y", 0) > 0)) // A background.
                continue;
            ui::SetMouseCursor(ImGuiMouseCursor_ResizeAll);
            if (ui::IsMouseClicked(0)) {
                select(int(p.object)), screenBefore = level;
                screenGrab = {valueOf(*c, "x", 0) - at.x / p.scale, valueOf(*c, "y", 0) - at.y / p.scale};
            }
            return true;
        }
        return false;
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
                    in.x = io.MousePos.x - vx, in.y = io.MousePos.y - vy, in.down = ui::IsMouseDown(0), in.wheel = io.MouseWheel;
                if (screens.typing() && !io.WantTextInput) {
                    for (ImWchar c : io.InputQueueCharacters) {
                        char letter[5];
                        in.typed += ImTextCharToUtf8(letter, c);
                    }
                    if (ui::IsKeyPressed(ImGuiKey_Backspace))
                        in.typed += '\b';
                }
                auto key = [&](ImGuiKey k) { return int(!io.WantTextInput && ui::IsKeyPressed(k, false)); };
                in.across = key(ImGuiKey_RightArrow) - key(ImGuiKey_LeftArrow), in.along = key(ImGuiKey_DownArrow) - key(ImGuiKey_UpArrow);
                in.accept = key(ImGuiKey_Enter) || (!screens.typing() && key(ImGuiKey_Space)), in.back = key(ImGuiKey_Escape), in.screen = key(ImGuiKey_Tab);
            }
        } else {
            drafts = sim ? decltype(drafts){} : controlsOf(level);
            const int mine = selected < int(level.objects.size()) ? canvasOf(selected) : -1;
            for (auto& [object, c] : drafts) {
                if (c.kind == Control::Kind::Canvas)
                    c.open |= int(object) == mine; // Also one that is closed when play starts.
                if (c.kind == Control::Kind::Image)
                    c.settings.values["scroll"] = 0; // To see all of a list.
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
        if (screenBefore)
            for (int axis : {0, 1})
                if (auto at = screenLines[size_t(axis)])
                    canvas()->AddLine(axis ? ImVec2{float(vx), *at} : ImVec2{*at, float(vy)}, axis ? ImVec2{float(vx + vw), *at} : ImVec2{*at, float(vy + vh)}, IM_COL32(255, 120, 200, 255));
        canvas()->PopClipRect();
    }
    float playSetting(const char* name, float otherwise) const { // From a Slider with this name, as Player does.
        return parts ? parts->kept(name, otherwise) : otherwise;
    }
