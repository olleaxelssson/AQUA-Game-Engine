    // The Surface window: how an object looks, a .surface file (engine/shading.hpp), with a ball that shows it.
    Edited<SurfaceGraph> surfaceFile;
    GraphView surfaceView;
    bool surfaceOpen = false, surfaceFocused = false;
    int surfaceChosen = -1;
    std::pair<int, int> surfacePull{}; // The box and the output that the mouse pulls a line from.
    ImVec2 surfaceNew{};               // Where the menu puts a new box.
    static constexpr float surfaceWide = 170, surfaceRow = 20;
    struct {
        std::future<void> job;
        std::string file;
        fs::file_time_type time;
        std::map<std::string, std::pair<fs::file_time_type, std::string>> wrong; // Files that cannot be made, until they change.
    } surfaceMaking;
    bgfx::FrameBufferHandle surfaceBall = BGFX_INVALID_HANDLE;
    std::string surfaceBallOf; // What previewGpu has loaded for the ball. Empty: something else.
    std::map<std::string, std::pair<fs::file_time_type, std::array<std::string, 4>>> surfaceDials;
    static float surfaceHigh(const SurfaceGraph::Box& b) { return 28 + surfaceRow * float(std::max<size_t>({b.in.size(), b.kind->out.size(), 1})); }
    static ImVec2 surfaceIn(const SurfaceGraph::Box& b, size_t k) { return {b.x, b.y + 26 + surfaceRow * (float(k) + .5f)}; }
    static ImVec2 surfaceOut(const SurfaceGraph::Box& b, size_t k) { return {b.x + surfaceWide, b.y + 26 + surfaceRow * (float(k) + .5f)}; }
    static std::string surfaceName(const SurfaceGraph::Box& b) { return b.name.empty() ? !b.kind->choices.empty() && std::string_view(b.kind->key) == "math" ? b.kind->choices[size_t(b.choice)] : b.kind->name : b.name; }
    // The names of its changing numbers. Empty: it has no such number.
    const std::array<std::string, 4>& dialsOf(const std::string& path) {
        std::error_code ec;
        const auto time = fs::last_write_time(path, ec);
        auto [it, fresh] = surfaceDials.try_emplace(path);
        if (fresh || it->second.first != time) {
            it->second = {time, {}};
            try {
                const auto graph = SurfaceGraph::load(path);
                const auto boxes = graph.dial();
                for (size_t k = 0; k < boxes.size(); k++)
                    if (boxes[k])
                        it->second.second[k] = surfaceName(*boxes[k]);
            } catch (const std::exception&) { // The window and the console say it.
            }
        }
        return it->second.second;
    }
    void openSurface(const std::string& path) {
        surfaceOpen = true;
        if (path == surfaceFile.path)
            return;
        surfaceFile = {}, surfaceFile.path = path, surfaceChosen = -1, surfacePull = {};
        surfaceFile.now = SurfaceGraph::load(path), surfaceView.all = true;
    }
    void surfaceFollow() { // That of the selected object, else the one that is open.
        if (!surfaceFile.settled() || selected < 0 || selected >= int(level.objects.size()))
            return;
        if (const auto path = level.objects[selected].material.graph; !path.empty() && path != surfaceFile.path) {
            surfaceFile = {}, surfaceFile.path = path, surfaceChosen = -1, surfacePull = {};
            surfaceFile.now = SurfaceGraph::load(path), surfaceView.all = true;
        }
    }
    bool canHaveSurface() const {
        return selected >= 0 && selected < int(level.objects.size()) && !level.objects[selected].model.empty() && !level.objects[selected].terrain;
    }
    void useSurfaceFile(const std::string& path) { // On all selected objects.
        const auto file = fs::absolute(path).lexically_normal().string();
        SurfaceGraph::load(file);
        auto next = level;
        size_t n = 0;
        for (int i : chosen())
            if (auto& o = next.objects[i]; !o.model.empty() && !o.terrain)
                useSurface(o.material, file), n++;
        if (n) {
            const auto keep = selection;
            replace(std::move(next), selected);
            selection = keep;
        }
        openSurface(file);
        message = n ? std::format("{} object{} this surface", n, n == 1 ? " has" : "s have") : "Select an object and choose Put it on the object";
    }
    void newSurface() {
        const auto path = newAsset("Materials", canHaveSurface() ? level.objects[selected].name : "Surface", ".surface");
        SurfaceGraph::fresh().save(path);
        canHaveSurface() ? useSurfaceFile(path) : openSurface(path);
    }
    // Once in each frame: makes the shaders of surfaces that changed, one after the other, away from the picture.
    void makeSurfaces() {
        auto& m = surfaceMaking;
        std::error_code ec;
        if (automated && check.frame < int(check.steps.size()) * 10 + 8) // A test clicks faster than shaders can be made: only the last look.
            return;
        if (m.job.valid()) {
            if (m.job.wait_for(std::chrono::seconds(0)) != std::future_status::ready)
                return;
            try {
                m.job.get();
                m.wrong.erase(m.file);
                info("studio", "Made the surface {}", fs::path(m.file).filename().string());
            } catch (const std::exception& e) {
                m.wrong[m.file] = {m.time, e.what()};
                error("studio", "{}", e.what());
            }
            gpu->forgetSurface(m.file);
            if (previewGpu)
                previewGpu->forgetSurface(m.file);
        }
        auto wanted = gpu->oldSurfaces();
        if (previewGpu)
            wanted.merge(previewGpu->oldSurfaces());
        for (auto& file : wanted) {
            const auto time = fs::last_write_time(file, ec);
            if (auto it = m.wrong.find(file); ec || (it != m.wrong.end() && it->second.first == time))
                continue;
            m.file = file, m.time = time;
            m.job = jobs.run([file, shaders = engineRoot / "Runtime/shaders", engine = engineRoot] { makeSurface(file, shaders, engine); });
            if (automated)
                m.job.wait();
            return;
        }
    }
    // With the renderer of the previews, when that has nothing else to do.
    void surfacePreview() {
        if (!previewing.empty() || !previewGpu) {
            surfaceBallOf.clear();
            return;
        }
        if (!surfaceOpen || surfaceFile.path.empty() || surfaceFile.now.boxes.empty())
            return;
        Level scene;
        try {
            scene = previewLevel(surfaceFile.path);
            auto& m = scene.objects.at(0).material;
            if (selected >= 0 && selected < int(level.objects.size()) && level.objects[selected].material.graph == surfaceFile.path) // Its own colors, pictures and numbers.
                m = level.objects[selected].material;
        } catch (const std::exception&) { // A file from outside, for a moment.
            return;
        }
        if (const auto key = surfaceFile.path + "|" + scene.objects[0].material.texture + "|" + scene.objects[0].material.normal + "|" + scene.objects[0].material.surface + "|" + scene.objects[0].material.occlusion + "|" + scene.objects[0].material.emission; key != surfaceBallOf) {
            previewGpu->request(scene, jobs);
            surfaceBallOf = key;
        }
        if (previewGpu->pending())
            return;
        previewGpu->reload(scene, jobs);
        if (!bgfx::isValid(surfaceBall))
            surfaceBall = bgfx::createFrameBuffer(256, 256, bgfx::TextureFormat::RGBA8, BGFX_TEXTURE_RT | BGFX_SAMPLER_U_CLAMP | BGFX_SAMPLER_V_CLAMP);
        PostSettings post;
        post.ssao = false;
        Air air;
        air.seconds = ui::GetTime();
        previewGpu->air(air);
        previewGpu->render(scene, scene.matrices(), previewCamera(scene), 256, 256, post, 200, surfaceBall.idx);
        previewGpu->air({});
    }
    int addBox(const std::string& kind, float x, float y) {
        surfaceFile.change();
        auto& b = surfaceFile.now.add(kind, std::round(x), std::round(y));
        for (size_t k = 0; k + 1 < surfaceFile.now.boxes.size(); k++) // Not on another one: above it.
            if (auto& other = surfaceFile.now.boxes[k]; std::abs(b.x - other.x) < surfaceWide && b.y < other.y + surfaceHigh(other) && other.y < b.y + surfaceHigh(b))
                b.y = other.y - surfaceHigh(b) - 20, k = size_t(-1);
        return surfaceChosen = b.id;
    }
    void removeBox() {
        if (surfaceChosen > 0 && !surfaceFile.now.boxes.empty() && surfaceChosen != surfaceFile.now.boxes[0].id)
            surfaceFile.change(), surfaceFile.now.remove(surfaceChosen), surfaceChosen = -1;
    }
    void lineTo(SurfaceGraph::Box& to, size_t input) { // From surfacePull.
        if (to.kind->own)
            message = std::string(to.kind->name) + " takes no lines";
        else if (surfaceFile.now.below(to.id, surfacePull.first))
            message = "This line would make a ring";
        else
            surfaceFile.change(), to.in[input].box = surfacePull.first, to.in[input].out = surfacePull.second;
    }
    void boxMenu(bool showAll) {
        if (!ui::BeginPopup("new box"))
            return;
        for (auto& kind : SurfaceGraph::kinds()) {
            if (std::string_view(kind.key) == "surface")
                continue;
            if (ui::MenuItem(kind.name))
                attempt([&] {
                    const int id = addBox(kind.key, surfaceNew.x, surfaceNew.y);
                    if (surfacePull.first && !kind.own && !kind.in.empty())
                        lineTo(*surfaceFile.now.find(id), 0);
                    surfacePull = {}, surfaceView.all |= showAll;
                });
            check.mark(std::string("box ") + kind.key);
            if (*kind.help)
                ui::SetItemTooltip("%s", kind.help);
        }
        ui::EndPopup();
    }
    void surfaceGraph(float wide) {
        ui::BeginChild("surface graph", {wide, 0}, 0, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
        auto& g = surfaceFile.now;
        auto& v = surfaceView;
        auto* d = ui::GetWindowDrawList();
        ImVec2 low{g.boxes[0].x, g.boxes[0].y}, high = low;
        for (auto& b : g.boxes)
            low = {std::min(low.x, b.x), std::min(low.y, b.y)}, high = {std::max(high.x, b.x + surfaceWide), std::max(high.y, b.y + surfaceHigh(b))};
        v.ground(scaleFactor(), low, high);
        const float z = v.z;
        const auto mouse = v.mouse();
        const bool still = ui::GetIO().MouseDragMaxDistanceSqr[1] < 25;
        if (v.over && ui::IsMouseReleased(0) && ui::GetMouseDragDelta(0).x == 0 && ui::GetMouseDragDelta(0).y == 0)
            surfaceChosen = -1;
        if (v.over && ui::IsMouseReleased(1) && still && !sim)
            surfaceNew = mouse, surfacePull = {}, ui::OpenPopup("new box");
        v.grid();
        const ImU32 gold = IM_COL32(255, 214, 90, 255), pale = IM_COL32(222, 229, 238, 255), quiet = IM_COL32(160, 175, 194, 255);
        auto ink = [&](char type) { return type == 'n' ? IM_COL32(150, 214, 160, 255) : type == 'c' ? IM_COL32(120, 180, 250, 255) : pale; };
        auto line = [&](ImVec2 a, ImVec2 b, ImU32 color) {
            const float bend = std::max(std::abs(b.x - a.x) * .5f, 30.f);
            d->AddBezierCubic(v.at(a.x, a.y), v.at(a.x + bend, a.y), v.at(b.x - bend, b.y), v.at(b.x, b.y), color, 2.5f * z);
        };
        for (auto& b : g.boxes)
            for (size_t k = 0; k < b.in.size(); k++)
                if (auto* from = b.in[k].box ? g.find(b.in[k].box) : nullptr)
                    line(surfaceOut(*from, size_t(b.in[k].out)), surfaceIn(b, k), b.id == surfaceChosen || from->id == surfaceChosen ? gold : ink(from->kind->out[size_t(b.in[k].out)].type));
        std::pair<int, size_t> under{}; // The input that a line goes to when the button goes up here.
        bool let = false, onBox = false;
        for (auto& b : g.boxes) {
            const float tall = surfaceHigh(b);
            if (mouse.x >= b.x - 10 && mouse.x <= b.x + surfaceWide && mouse.y >= b.y && mouse.y <= b.y + tall) {
                onBox = true;
                if (!b.in.empty())
                    under = {b.id, size_t(std::clamp(int((mouse.y - b.y - 26) / surfaceRow), 0, int(b.in.size()) - 1))};
            }
            ui::PushID(b.id);
            ui::SetCursorScreenPos(v.at(b.x, b.y));
            ui::SetNextItemAllowOverlap();
            ui::InvisibleButton("box", {surfaceWide * z, tall * z});
            if (*b.kind->help)
                ui::SetItemTooltip("%s", b.kind->help);
            if (ui::IsItemActivated())
                surfaceChosen = b.id;
            if (ui::IsItemActive() && ui::IsMouseDragging(0, 3)) {
                surfaceFile.change();
                b.x += ui::GetIO().MouseDelta.x / z, b.y += ui::GetIO().MouseDelta.y / z;
            }
            const auto a = v.at(b.x, b.y), c = v.at(b.x + surfaceWide, b.y + tall);
            check.where["surface box " + std::to_string(b.id)] = {(a.x + c.x) / 2, a.y + 12 * z};
            d->AddRectFilled(a, c, IM_COL32(36, 44, 56, 255), 6 * z);
            d->AddRectFilled(a, {c.x, a.y + 24 * z}, &b == &g.boxes[0] ? IM_COL32(30, 88, 82, 255) : IM_COL32(48, 60, 78, 255), 6 * z, ImDrawFlags_RoundTopLeft | ImDrawFlags_RoundTopRight);
            if (surfaceChosen == b.id)
                d->AddRect(a, c, IM_COL32(255, 255, 255, 255), 6 * z, 2 * z);
            v.words(b.x + 10, b.y + 4, 14, surfaceWide - 16, 18, pale, surfaceName(b), false);
            for (size_t k = 0; k < b.in.size(); k++) {
                auto& in = b.in[k];
                auto& socket = b.kind->in[k];
                const auto pin = surfaceIn(b, k);
                if (!b.kind->own) {
                    ui::PushID(int(k));
                    ui::SetCursorScreenPos(v.at(pin.x - 9, pin.y - 9));
                    ui::InvisibleButton("in", {18 * z, 18 * z});
                    check.mark(std::format("surface in {} {}", b.id, k + 1));
                    if (ui::IsItemActivated() && in.box) // Pulls the line off.
                        surfaceFile.change(), surfacePull = {in.box, in.out}, in.box = in.out = 0;
                    let |= ui::IsItemDeactivated();
                    ui::PopID();
                    d->AddCircleFilled(v.at(pin.x, pin.y), 5 * z, in.box ? ink(g.find(in.box)->kind->out[size_t(in.out)].type) : IM_COL32(90, 104, 122, 255));
                }
                std::string text = socket.name;
                if (!in.box && !socket.open && socket.type != 'c')
                    text += std::format("  {:.3g}", in.value[0]);
                v.words(b.x + 12, pin.y - 8, 13, surfaceWide - 24, 18, quiet, text, false);
                if (!in.box && !socket.open && socket.type == 'c')
                    d->AddRectFilled(v.at(b.x + surfaceWide - 60, pin.y - 6), v.at(b.x + surfaceWide - 24, pin.y + 6), ui::GetColorU32(ImVec4(std::clamp(in.value[0], 0.f, 1.f), std::clamp(in.value[1], 0.f, 1.f), std::clamp(in.value[2], 0.f, 1.f), 1)), 3 * z);
            }
            for (size_t k = 0; k < b.kind->out.size(); k++) {
                const auto pin = surfaceOut(b, k);
                const std::string name = b.kind->out[k].name;
                ui::PushID(100 + int(k));
                ui::SetCursorScreenPos(v.at(pin.x - 9, pin.y - 9));
                ui::InvisibleButton("out", {18 * z, 18 * z});
                check.mark(std::format("surface out {} {}", b.id, k + 1));
                if (ui::IsItemActivated())
                    surfacePull = {b.id, int(k)};
                if (!ui::IsItemActive())
                    ui::SetItemTooltip("Pull it to an input, or to a free place for a new box");
                let |= ui::IsItemDeactivated() && ui::GetIO().MouseDragMaxDistanceSqr[0] > 25;
                d->AddCircleFilled(v.at(pin.x, pin.y), (ui::IsItemHovered() || ui::IsItemActive() ? 7.f : 5.f) * z, ink(b.kind->out[k].type));
                if (!name.empty())
                    v.words(b.x + surfaceWide - 62, pin.y - 8, 13, 52, 18, quiet, name, false);
                ui::PopID();
            }
            ui::PopID();
        }
        const bool menu = ui::IsPopupOpen("new box");
        if (auto* from = surfacePull.first && !menu ? g.find(surfacePull.first) : nullptr; from && ui::IsMouseDown(0))
            line(surfaceOut(*from, size_t(surfacePull.second)), mouse, gold);
        d->PopClipRect();
        if (let && !sim && surfacePull.first) { // After the loop, because this changes the list.
            if (auto* to = v.inside && under.first ? g.find(under.first) : nullptr)
                lineTo(*to, under.second), surfacePull = {};
            else if (v.inside && !onBox && !surfaceFile.before) // Not for a line that was pulled off.
                surfaceNew = mouse, ui::OpenPopup("new box");
            else
                surfacePull = {};
        } else if (!menu && !ui::IsMouseDown(0))
            surfacePull = {};
        ui::SetNextWindowPos(v.at(surfaceNew.x, surfaceNew.y), ImGuiCond_Appearing);
        boxMenu(false);
        ui::EndChild();
    }
    void boxFields(SurfaceGraph::Box& b) {
        const std::string key = b.kind->key;
        const bool top = &b == &surfaceFile.now.boxes[0];
        if (headTrash(b.kind->name, !top))
            return removeBox();
        if (!top)
            check.mark("surface delete");
        if (*b.kind->help)
            hint(b.kind->help);
        if (!b.kind->choices.empty()) {
            field(key == "math" ? "How" : key == "dial" ? "Which" : "Kind");
            if (ui::BeginCombo("##choice", b.kind->choices[size_t(b.choice)], ImGuiComboFlags_HeightLarge)) {
                for (int k = 0; k < int(b.kind->choices.size()); k++) {
                    if (ui::Selectable(b.kind->choices[size_t(k)], k == b.choice))
                        surfaceFile.change(), b.choice = k;
                    check.mark(std::format("choice {}", k + 1));
                }
                ui::EndCombo();
            }
            check.mark("surface choice");
        }
        if (key == "dial") {
            field("Name");
            char buffer[41];
            snprintf(buffer, sizeof(buffer), "%s", b.name.c_str());
            if (ui::InputText("##name", buffer, sizeof(buffer)))
                surfaceFile.change(), b.name = buffer;
            check.mark("surface name");
        }
        for (size_t k = 0; k < b.in.size(); k++) {
            auto& in = b.in[k];
            auto& socket = b.kind->in[k];
            ui::PushID(int(k));
            field(socket.name);
            if (auto* from = in.box ? surfaceFile.now.find(in.box) : nullptr) {
                if (ui::Button(("From " + surfaceName(*from)).c_str()))
                    surfaceChosen = from->id;
                ui::SameLine();
                if (flatButton("Clear"))
                    surfaceFile.change(), in.box = in.out = 0;
                check.mark(std::format("surface clear {}", k + 1));
            } else if (socket.open)
                ui::TextDisabled("%s", socket.open);
            else if (socket.type == 'c' ? ui::ColorEdit3("##value", in.value.data(), ImGuiColorEditFlags_Float | ImGuiColorEditFlags_HDR) : ui::DragFloat("##value", in.value.data(), .01f, -10000, 10000, "%.3g", ImGuiSliderFlags_AlwaysClamp)) {
                surfaceFile.change();
                for (auto& n : in.value)
                    n = std::isfinite(n) ? std::clamp(n, -10000.f, 10000.f) : 0;
            }
            check.mark(std::format("surface value {}", k + 1));
            ui::PopID();
        }
        if (key == "dial")
            hint("Objects that get this surface begin with this number. Change it for one object in its Inspector.");
    }
    void surfacePanel() {
        surfaceFocused = false;
        if (!surfaceOpen)
            return;
        attempt([&] { surfaceFollow(); });
        const auto kept = surfaceFile.now;
        const float s = scaleFactor(), bottom = ui::GetMainViewport()->WorkPos.y + ui::GetMainViewport()->WorkSize.y, high = std::max(bottom - vy - vh, 300 * s);
        ui::SetNextWindowPos({vx, bottom - high}, ImGuiCond_FirstUseEver); // As the Story window.
        ui::SetNextWindowSize({std::min(std::max(860 * s, vw), width - vx), high}, ImGuiCond_FirstUseEver);
        if (ui::Begin("Surface", &surfaceOpen)) {
            surfaceFocused = ui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows);
            auto& g = surfaceFile.now;
            if (surfaceFile.path.empty()) {
                ui::TextWrapped("A surface says how an object looks: colors that move, edges that glow, holes, waves. You put it together from boxes.");
                ui::BeginDisabled(sim.has_value());
                if (primary("New surface"))
                    attempt([&] { newSurface(); });
                check.mark("new surface");
                ui::EndDisabled();
            } else if (g.boxes.empty()) // Editing would write over a file that has an error.
                ui::TextWrapped("%s cannot be read. See the Console.", surfaceFile.path.c_str());
            else {
                ui::BeginDisabled(sim.has_value()); // The game makes no shaders.
                if (button("Box", "plus", Look::Filled)) {
                    surfaceNew = {g.boxes[0].x - 260, g.boxes[0].y - 140}, surfacePull = {};
                    ui::OpenPopup("new box");
                }
                check.mark("surface + Box");
                boxMenu(true); // It can be out of view.
                flow(wideOf("New"));
                if (ui::Button("New"))
                    attempt([&] { newSurface(); });
                check.mark("new surface");
                if (canHaveSurface() && level.objects[selected].material.graph != surfaceFile.path) {
                    flow(wideOf("Put it on the object"));
                    if (ui::Button("Put it on the object"))
                        attempt([&] { useSurfaceFile(surfaceFile.path); });
                    check.mark("surface use");
                }
                travelButtons(surfaceFile, "surface");
                ui::EndDisabled();
                const auto name = fs::path(surfaceFile.path).filename().string();
                atRight(ui::CalcTextSize(name.c_str()).x + ui::GetStyle().ItemSpacing.x + wideOf("Show all"));
                ui::AlignTextToFramePadding();
                ui::TextDisabled("%s", name.c_str());
                ui::SameLine();
                if (ui::Button("Show all"))
                    surfaceView.all = true;
                check.mark("surface show all");
                surfaceGraph(std::max(ui::GetContentRegionAvail().x - 268 * s - ui::GetStyle().ItemSpacing.x, 100.f));
                ui::SameLine();
                ui::BeginChild("surface fields", {0, 0});
                const float side = std::min(ui::GetContentRegionAvail().x, 150 * s);
                if (!bgfx::isValid(surfaceBall))
                    ui::Dummy({side, side});
                else {
                    const bool up = bgfx::getCaps()->originBottomLeft;
                    ui::Image(ImGui::toId(bgfx::getTexture(surfaceBall), IMGUI_FLAGS_ALPHA_BLEND, 0), {side, side}, {0, up ? 1.f : 0.f}, {1, up ? 0.f : 1.f});
                    check.mark("surface ball");
                }
                std::string wrong;
                try {
                    g.check();
                } catch (const std::exception& e) {
                    wrong = e.what();
                }
                if (auto it = surfaceMaking.wrong.find(surfaceFile.path); wrong.empty() && it != surfaceMaking.wrong.end())
                    wrong = it->second.second;
                if (!wrong.empty())
                    hint(wrong, 0xffcb76);
                else // Always a line, so that what is below it stays in its place.
                    hint(surfaceMaking.job.valid() && surfaceMaking.file == surfaceFile.path ? "The new look comes in a moment..." : "This is how it looks now.");
                ui::BeginDisabled(sim.has_value());
                if (auto* one = g.find(surfaceChosen))
                    boxFields(*one);
                else
                    ui::TextWrapped("Select a box to change it. Pull a dot at the right of a box to a dot at the left of another one. The right mouse button adds a box.");
                ui::EndDisabled();
                ui::EndChild();
            }
        }
        ui::End();
        if (sim) // The mouse can move boxes while it plays, but the file does not change.
            surfaceFile.now = kept, surfaceFile.before.reset();
    }
