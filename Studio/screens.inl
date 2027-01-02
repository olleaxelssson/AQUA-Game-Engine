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
                    c.open = int(object) == mine || (mine < 0 && c.open && c.of("menu") == 0 && c.of("loading") == 0), c.seen = float(c.open); // A menu would cover the scene, so only while it is selected.
                if (c.kind == Control::Kind::Image)
                    c.settings.values["scroll"] = 0; // To see all of a list.
                if (const auto by = c.settings.words.find("filled_by"); by != c.settings.words.end() && !by->second.empty())
                    numbers.try_emplace(by->second, (c.kind==Control::Kind::ProgressBar || c.kind==Control::Kind::RadialMeter) ? c.of("value") : c.of("full") * .6f); // To see where it begins.
                if (c.kind == Control::Kind::Slider)
                    numbers[c.settings.text] = c.value;
                controls.emplace_back(object, &c);
            }
        }
        if (controls.empty()) {
            screens = {};
            return;
        }
        std::optional<ScreenTouches> before;
        if (playRecord)
            before.emplace(controls);
        auto shapes = screens.frame(controls, [&](size_t i) { return level.objects[i].parent; }, numbers, in, float(vw), float(vh));
        if (before)
            for (auto& t : before->take(in.typed))
                playTouches.push_back(std::move(t));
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
    // --- Ready-made screens, from the same parts that one makes by hand.
    static constexpr std::pair<const char*, const char*> gameScreens[]{{"Main menu", "Play, Settings. It shows when the level begins"},
                                                                       {"Pause menu", "Tab, or Back on a gamepad, opens it"},
                                                                       {"Settings screen", "Sound, mouse, view and vibration. A channel opens it"},
                                                                       {"Gameplay HUD", "Health, stamina, score and a crosshair. Edit each child under the Canvas"},
                                                                       {"Health and score", "The kept numbers health and score, over the game"},
                                                                       {"You win", "A channel opens it, for example of a Switch"},
                                                                       {"Game over", "A channel opens it. This level anew, or quit"},
                                                                       {"Loading screen", "In the exported game, while this level loads"}};
    int freeChannel(const Level& in) const {
        std::set<int> used;
        for (auto& o : in.objects)
            for (auto& c : o.components)
                for (auto& [name, value] : c.values)
                    if (name.find("channel") != name.npos)
                        used.insert(int(value));
        for (int k = 1; k <= 64; k++)
            if (!used.contains(k))
                return k;
        throw std::runtime_error("All 64 channels are in use");
    }
    // Returns the channel that opens it, or 0.
    int buildScreen(Level& next, std::string_view kind) const {
        using Values = std::map<std::string, float>;
        auto put = [&](int parent, const char* type, std::string name, Values values, std::string text = {}) {
            Object o;
            o.name = std::move(name), o.model = "", o.parent = parent;
            o.components = {{type, std::move(values), "", std::move(text)}};
            next.objects.push_back(std::move(o));
            return int(next.objects.size()) - 1;
        };
        const auto dark = [&](int screen, float opacity) { put(screen, "Image", "Background", {{"width", 0}, {"height", 0}, {"fill_x", 1}, {"fill_y", 1}, {"red", .04f}, {"green", .06f}, {"blue", .09f}, {"opacity", opacity}}); };
        const auto title = [&](int in, float y, float size, const char* text) { put(in, "Text", "Title", {{"width", 1000}, {"height", size * 1.4f}, {"anchor_y", 0}, {"y", y}, {"size", size}, {"align", 1}}, text); };
        const auto list = [&](int in, float y, float wide, float high) { return put(in, "Image", "List", {{"width", wide}, {"height", high}, {"anchor_y", 0}, {"y", y}, {"opacity", 0}, {"arrange", 1}, {"gap", 12}}); };
        const auto press = [&](int in, const char* text, Values values) {
            values.insert({{"width", 0}, {"fill_x", 1}});
            put(in, "Button", text, std::move(values), text);
        };
        if (kind == "Gameplay HUD") {
            const int hud=put(-1,"Canvas","Gameplay HUD",{});
            auto meter=[&](const char* name,const char* key,float x,int icon,Color tint,float segments) {
                const int bar=put(hud,"RadialMeter",name,{{"anchor_x",0},{"anchor_y",1},{"x",x},{"y",-36},
                    {"red",tint.r},{"green",tint.g},{"blue",tint.b},{"segments",segments},{"icon",float(icon)}});
                next.objects[bar].components[0].words["filled_by"]=key;
            };
            meter("Health","health",38,1,{1,.42f,.31f},10);
            meter("Stamina","stamina",108,2,{.99f,.8f,.42f},1);
            const int score=put(hud,"Image","Score panel",{{"anchor_x",1},{"anchor_y",0},{"y",30},{"width",186},{"height",42},
                {"red",.035f},{"green",.03f},{"blue",.02f},{"opacity",.8f},{"fade_left",1}});
            put(score,"Text","Score label",{{"width",79},{"height",20},{"x",-7},{"size",14},{"red",.99f},{"green",.84f},{"blue",.57f}},"SCORE");
            put(score,"Text","Score value",{{"width",82},{"height",32},{"x",18},{"size",24},{"align",2}},"{score}");
            put(score,"Image","Gold rule",{{"width",2},{"height",20},{"x",69},{"red",.99f},{"green",.81f},{"blue",.49f}});
            put(hud,"Crosshair","Crosshair",{{"width",18},{"height",18},{"gap",5},{"thickness",1.3f},{"dot",2},{"opacity",.84f}});
            return 0;
        }
        if (kind == "Health and score") {
            const int screen = put(-1, "Canvas", "Health and score", {});
            const int list = put(screen, "Image", "List", {{"width", 260}, {"height", 100}, {"anchor_x", 0}, {"anchor_y", 0}, {"x", 20}, {"y", 20}, {"corner", 10}, {"red", .04f}, {"green", .06f}, {"blue", .09f}, {"opacity", .6f}, {"arrange", 1}, {"gap", 6}});
            put(list, "Text", "Health", {{"width", 16}, {"fill_x", 1}}, "Health  {health}");
            put(list, "Text", "Score", {{"width", 16}, {"fill_x", 1}}, "Score  {score}");
            return 0;
        }
        if (kind == "Settings screen") {
            for (auto& o : next.objects) // One is enough for all menus.
                if (o.name == "Settings screen")
                    for (auto& c : o.components)
                        if (c.type == "Canvas" && c.values.contains("channel"))
                            return int(c.values.at("channel"));
            const int channel = freeChannel(next);
            const int screen = put(-1, "Canvas", "Settings screen", {{"channel", float(channel)}, {"stays", 1}, {"menu", 1}, {"order", 10}, {"fade", .2f}});
            dark(screen, 1), title(screen, 90, 44, "Settings");
            const int rows = list(screen, 180, 460, 460);
            for (auto [name, text, low, high, value] : {std::tuple{"setting.sound", "Sound   {setting.sound%}", 0.f, 1.f, 1.f}, {"setting.mouse", "Mouse   {setting.mouse%}", .1f, 4.f, 1.f},
                                                        {"setting.view", "Field of view   {setting.view}", 50.f, 110.f, 70.f}, {"setting.vibration", "Vibration   {setting.vibration%}", 0.f, 1.f, 1.f}}) {
                put(rows, "Text", text, {{"width", 0}, {"fill_x", 1}, {"height", 30}, {"size", 20}}, text);
                put(rows, "Slider", name, {{"width", 0}, {"fill_x", 1}, {"low", low}, {"high", high}, {"value", value}}, name);
            }
            press(rows, "Back", {{"closes", 1}});
            return channel;
        }
        if (kind == "Loading screen") {
            const int screen = put(-1, "Canvas", std::string(kind), {{"loading", 1}, {"order", 100}});
            dark(screen, 1), title(screen, 260, 56, "My game");
            put(screen, "Text", "How far", {{"width", 600}, {"anchor_y", 0}, {"y", 370}, {"size", 24}, {"align", 1}}, "Loading  {loading%}");
            return 0;
        }
        const bool over = kind == "Game over", pause = kind == "Pause menu", win = kind == "You win" || over;
        const int settings = win ? 0 : buildScreen(next, "Settings screen"), channel = win ? freeChannel(next) : 0;
        const int screen = put(-1, "Canvas", std::string(kind), {{"menu", 1}, {"key", float(pause)}, {"channel", float(channel)}, {"stays", float(win)}, {"fade", win ? .6f : .25f}});
        dark(screen, pause || win ? .75f : 1.f), title(screen, 150, 72, pause ? "Pause" : over ? "Game over" : win ? "You win!" : "My game");
        if (win)
            put(screen, "Text", "Score", {{"width", 600}, {"anchor_y", 0}, {"y", 270}, {"size", 28}, {"align", 1}}, "Score  {score}");
        const int buttons = list(screen, 340, 320, 200);
        if (over) {
            press(buttons, "Try again", {{"does", 1}}), press(buttons, "Quit", {{"does", 3}});
            return channel;
        }
        press(buttons, pause || win ? "Continue" : "Play", {{"closes", 1}});
        if (pause)
            press(buttons, "Begin again", {{"does", 1}});
        if (!win)
            press(buttons, "Settings", {{"channel", float(settings)}});
        return channel;
    }
    void addScreen(const std::string& kind) {
        if (sim)
            return;
        Level next = level;
        const int channel = buildScreen(next, kind), at = int(std::ranges::find(next.objects, kind, &Object::name) - next.objects.begin());
        if (next.objects.size() == level.objects.size())
            throw std::runtime_error("The scene has this screen already");
        next.validate();
        replace(std::move(next), at);
        message = channel ? std::format("Added {}. Channel {} opens it", kind, channel) : "Added " + kind;
    }
