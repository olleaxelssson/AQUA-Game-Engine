    // The 2D side of the editor: the flat view, sprites, sheets and the Tiles panel.
    bool flatGrid = true;
    Level newScene() const { return level.plane == Plane::None ? Level{} : flatLevel(level.plane); } // Of the same kind as this one.
    void planeField() {
        int plane = int(level.plane);
        field("Kind");
        if (ui::Combo("##plane", &plane, "3D level\0002D level, from the side\0002D level, from above\0")) {
            history(level);
            level.plane = Plane(plane);
        }
        check.mark("plane");
        ui::SetItemTooltip("2D: a flat view, and things stay in one plane.\nFrom the side they fall down. From above they do not.");
    }
    // The view of a 2D level: drag with the right or the middle button to move it. The wheel zooms at the mouse.
    void flatView() {
        camera.target.z = 0;
        slide({1, 0, 0}, {0, 1, 0}, {0, 0, 1}, 200);
    }
    void slide(Vec3 right, Vec3 up, Vec3 ahead, float away) {
        auto& io = ui::GetIO();
        const float before = distance;
        if (!io.WantCaptureMouse) {
            if (ui::IsMouseDragging(1, 0) || ui::IsMouseDragging(2, 0))
                camera.target = camera.target - (right * io.MouseDelta.x - up * io.MouseDelta.y) * (distance / vh);
            distance *= std::exp(-io.MouseWheel * .12f);
        }
        distance = std::clamp(distance, .5f, 1000.f);
        const float k = (before - distance) / vh; // The point under the mouse stays there.
        if (k)
            camera.target += (right * (mouse.m_mx - vx - vw / 2) + up * (vy + vh / 2 - mouse.m_my)) * k;
        camera.eye = camera.target - ahead * away, camera.up = up;
        camera.ortho = distance;
        flatBack(level, camera);
    }
    // The 2D view of a 3D level: without perspective, along the axis that is nearest to where the 3D view looks. That one keeps its angles.
    bool flatLook = false;
    static constexpr float sideAway = 600; // Meters from the target to the camera.
    void sideView() {
        if (elevation > .8f)
            return slide({1, 0, 0}, {0, 0, 1}, {0, -1, 0}, sideAway);
        const float turn = std::round(angle / (pi / 2)) * pi / 2, c = std::round(std::cos(turn)), s = std::round(std::sin(turn));
        slide({c, 0, s}, {0, 1, 0}, {-s, 0, c}, sideAway);
    }
    void planeGrid() {
        const Vec3 ahead = unit(camera.target - camera.eye), up = camera.up, right = cross(up, ahead), on = ahead * dot(camera.target, ahead);
        const float step = distance < 40 ? 1.f : distance < 400 ? 10.f : 100.f, w = distance * vw / vh / 2 + step, h = distance / 2 + step;
        const float cx = dot(camera.target, right), cy = dot(camera.target, up);
        auto tint = [&](float at) { return at == 0 ? IM_COL32(255, 255, 255, 130) : std::fmod(at, step * 10) == 0 ? IM_COL32(255, 255, 255, 60) : IM_COL32(255, 255, 255, 24); };
        for (float x = std::floor((cx - w) / step) * step; x < cx + w; x += step)
            line(on + right * x + up * (cy - h), on + right * x + up * (cy + h), tint(x), 1);
        for (float y = std::floor((cy - h) / step) * step; y < cy + h; y += step)
            line(on + right * (cx - w) + up * y, on + right * (cx + w) + up * y, tint(y), 1);
    }
    static void flatBack(const Level& level, Camera& camera) {
        FlatView view;
        for (auto& o : level.objects)
            if (auto* c = findComponent(o, "Camera2D"))
                view.back = {valueOf(*c, "red", view.back.r), valueOf(*c, "green", view.back.g), valueOf(*c, "blue", view.back.b)}, view.light = valueOf(*c, "light", 1);
        view.paint(camera);
    }
    void rectangle(Vec3 low, Vec3 high, ImU32 color, float width = 1.5f) {
        line(low, {high.x, low.y, 0}, color, width), line({high.x, low.y, 0}, high, color, width);
        line(high, {low.x, high.y, 0}, color, width), line({low.x, high.y, 0}, low, color, width);
    }
    void flatOverlay(const std::vector<Matrix>& poses) {
        if (sim)
            return;
        if (flatGrid)
            planeGrid();
        for (size_t i = 0; i < poses.size() && i < level.objects.size(); i++)
            if (auto* c = findComponent(level.objects[i], "Camera2D")) { // What a wide screen shows at the start, and the edges.
                FlatView view{{poses[i].m[12] + valueOf(*c, "offset_x", 0), poses[i].m[13] + valueOf(*c, "offset_y", 1), 0}, valueOf(*c, "size", 12), valueOf(*c, "left", 0),
                              valueOf(*c, "right", 0),  valueOf(*c, "bottom", 0),  valueOf(*c, "top", 0)};
                const Vec3 at = view.centre(16 / 9.f), half{view.size * 8 / 9, view.size / 2, 0};
                rectangle(at - half, at + half, IM_COL32(255, 220, 110, 190));
                if (int(i) == selected && view.right > view.left && view.top > view.bottom)
                    rectangle({view.left, view.bottom, 0}, {view.right, view.top, 0}, IM_COL32(255, 130, 90, 220));
            }
        if (int(selection.size()) == 1 && selected < int(level.objects.size()))
            if (auto* c = findPicture(level.objects[selected]); c && c->type == "Sprite") {
                auto& m = poses[selected];
                const Vec3 p[]{along(m, {-.5f, -.5f, 0}), along(m, {.5f, -.5f, 0}), along(m, {.5f, .5f, 0}), along(m, {-.5f, .5f, 0})};
                for (int k = 0; k < 4; k++)
                    line(p[k], p[(k + 1) % 4], IM_COL32(117, 236, 218, 230));
            }
    }
    std::map<std::string, std::pair<int, int>> pictureSizes; // In pixels. 0: it cannot be read.
    std::pair<int, int> pictureSize(const std::string& path) {
        auto [it, fresh] = pictureSizes.try_emplace(path);
        if (fresh && !path.empty())
            try {
                auto image = readImage(path);
                it->second = {image.width, image.height};
            } catch (const std::exception& e) {
                error("studio", "{}", e.what());
            }
        return it->second;
    }
    // Pixel art has 16 pixels for each meter, so that it fits tiles of 1 m. Larger pictures are painted ones, with 100.
    static bool pixelArt(std::pair<int, int> size) { return std::max(size.first, size.second) <= 256; }
    void fitSprite(Object& o) {
        auto* c = findPicture(o);
        const auto size = pictureSize(o.material.texture);
        if (!c || size.first < 1)
            return;
        const float each = pixelArt(size) ? 16.f : 100.f;
        o.transform.scale = {size.first / valueOf(*c, "columns", 1) / each, size.second / valueOf(*c, "rows", 1) / each, 1};
    }
    void addFlat(const std::string& kind, const std::string& texture = {}, int parent = -1) {
        if (sim)
            return;
        Object o;
        o.name = texture.empty() ? kind : fs::path(texture).stem().string(), o.model = "@square", o.cast = false;
        o.material = {.metallic = 0, .roughness = 1, .texture = texture};
        o.transform.position = {camera.target.x, camera.target.y, 0};
        o.components.push_back({kind == "Tiles" ? "Tiles" : "Sprite", {}});
        if (!texture.empty() && !pixelArt(pictureSize(texture)))
            o.components[0].values["smooth"] = 1;
        if (kind == "Tiles")
            o.transform.position = {}, o.body = Body::Fixed;
        else
            fitSprite(o);
        if (kind == "Player") {
            if (std::any_of(level.objects.begin(), level.objects.end(), [](auto& other) { return findComponent(other, "Player2D"); }))
                throw std::runtime_error("This level has a player already");
            o.components[0].values["face"] = 1;
            o.transform.scale = {.8f, 1, 1};
            o.components.push_back({"Player2D", {}}), o.components.push_back({"Camera2D", {}});
        }
        put(std::move(o), parent);
    }
    // A sheet with its pictures. from and to: the chosen ones, as cells. True when the mouse chose others.
    std::pair<int, int> sheetFrom{};
    bool sheet(const std::string& texture, int columns, int rows, std::pair<int, int>& from, std::pair<int, int>& to, float room) {
        const auto [w, h] = pictureSize(texture);
        const auto handle = gpu->pictureOf(texture);
        const float wide = ui::GetContentRegionAvail().x, scale = w ? std::min(wide / w, room / h) : 0;
        const ImVec2 size = w ? ImVec2{w * scale, h * scale} : ImVec2{wide, std::min(room, wide * rows / columns)}, cell{size.x / columns, size.y / rows};
        const auto p = ui::GetCursorScreenPos();
        ui::InvisibleButton("sheet", {std::max(size.x, 1.f), std::max(size.y, 1.f)});
        check.mark("sheet");
        auto* d = ui::GetWindowDrawList();
        d->AddRectFilled(p, {p.x + size.x, p.y + size.y}, IM_COL32(44, 51, 62, 255));
        if (w && handle != UINT16_MAX)
            d->AddImage(ImGui::toId(bgfx::TextureHandle{handle}, IMGUI_FLAGS_ALPHA_BLEND, 0), p, {p.x + size.x, p.y + size.y});
        for (int i = 0; i <= columns; i++)
            d->AddLine({p.x + i * cell.x, p.y}, {p.x + i * cell.x, p.y + size.y}, IM_COL32(255, 255, 255, 45));
        for (int i = 0; i <= rows; i++)
            d->AddLine({p.x, p.y + i * cell.y}, {p.x + size.x, p.y + i * cell.y}, IM_COL32(255, 255, 255, 45));
        const auto m = ui::GetIO().MousePos;
        const std::pair at{std::clamp(int((m.x - p.x) / cell.x), 0, columns - 1), std::clamp(int((m.y - p.y) / cell.y), 0, rows - 1)};
        if (ui::IsItemActivated())
            sheetFrom = at;
        const bool chose = ui::IsItemActive();
        if (chose)
            from = {std::min(sheetFrom.first, at.first), std::min(sheetFrom.second, at.second)}, to = {std::max(sheetFrom.first, at.first), std::max(sheetFrom.second, at.second)};
        d->AddRect({p.x + from.first * cell.x, p.y + from.second * cell.y}, {p.x + (to.first + 1) * cell.x, p.y + (to.second + 1) * cell.y}, ui::GetColorU32(rgb(0x75ecda)), 0, 2.5f);
        return chose;
    }
    // Below the fields of Sprite, SpriteAnimation and Tiles.
    void pictureFields(Object& o, Component& c) {
        const bool animation = c.type == "SpriteAnimation";
        if (c.type == "Tiles" && ui::Button("Paint tiles...", {-1, 0}))
            tilesOpen = true;
        auto* picture = findComponent(o, "Sprite");
        if (!picture || (!animation && c.type != "Sprite"))
            return;
        if (!animation) {
            if (ui::Button("Size from the picture", {-1, 0})) {
                history(level);
                fitSprite(o);
            }
            check.mark("fit sprite");
            ui::SetItemTooltip("16 pixels of pixel art fill 1 m. For a picture with a side over 256 pixels it is 100.");
        }
        const int columns = std::max(1, int(valueOf(*picture, "columns", 1))), rows = std::max(1, int(valueOf(*picture, "rows", 1)));
        if (columns * rows < 2)
            return;
        const int first = std::min(int(valueOf(c, animation ? "first" : "frame", 0)), columns * rows - 1), last = animation ? std::clamp(int(valueOf(c, "last", 3)), first, columns * rows - 1) : first;
        std::pair from{first % columns, first / columns}, to{last % columns, last / columns};
        if (from.first > to.first) // It goes on in the next row: show all of these rows.
            from.first = 0, to.first = columns - 1;
        const float high = 150 * scaleFactor();
        if (sheet(o.material.texture, columns, rows, from, to, high)) {
            if (animation)
                c.values["first"] = float(from.second * columns + from.first), c.values["last"] = float(to.second * columns + to.first);
            else
                c.values["frame"] = float(to.second * columns + to.first);
        }
        if (ui::IsItemActivated())
            before = frameStart;
        if (ui::IsItemDeactivated()) // One step for the drag. changed() knows only fields with a value.
            history(before);
        ui::SetItemTooltip(animation ? "Drag over its pictures" : "Choose the picture");
        const auto handle = gpu->pictureOf(o.material.texture);
        if (!animation || handle == UINT16_MAX)
            return;
        const int frame = first + int(ui::GetTime() * valueOf(c, "speed", 8)) % (last - first + 1);
        const auto [w, h] = pictureSize(o.material.texture);
        const float tall = 64 * scaleFactor(), x = float(frame % columns) / columns, y = float(frame / columns) / rows;
        ui::Image(ImGui::toId(bgfx::TextureHandle{handle}, IMGUI_FLAGS_ALPHA_BLEND, 0), {h ? tall * w / columns * rows / h : tall, tall}, {x, y}, {x + 1.f / columns, y + 1.f / rows});
        ui::SetItemTooltip("How it looks");
    }

    // --- Tiles: paints the cells of the selected Tiles object in the 3D view.
    bool tilesOpen = false, tilesShown = false;
    enum class TileTool { Paint, Erase, Box, Fill, Pick } tileTool = TileTool::Paint;
    std::pair<int, int> stampFrom{}, stampTo{}; // Cells of the sheet.
    std::optional<Level> tileStroke;            // The level before the stroke.
    int tileX = 0, tileY = 0, tileX0 = 0, tileY0 = 0, tilePixels = 16; // The last cell of the stroke, and its first.
    Component* selectedTiles() {
        if (level.objects.empty())
            return nullptr;
        auto& list = level.objects.at(selected).components;
        auto it = std::find_if(list.begin(), list.end(), [](auto& c) { return c.type == "Tiles"; });
        return it == list.end() ? nullptr : &*it;
    }
    void endTiles() {
        if (!tileStroke)
            return;
        auto before = std::move(*tileStroke);
        tileStroke.reset();
        if (selected < int(before.objects.size()) && selectedTiles())
            if (auto* old = findComponent(before.objects[selected], "Tiles"); !old || old->text != selectedTiles()->text)
                history(std::move(before));
    }
    // True while it takes the place of picking and the gizmo.
    bool paintTiles(const std::vector<Matrix>& poses) {
        auto* c = selectedTiles();
        if (sim || !tilesShown || !c || !level.objects[selected].visible) {
            endTiles();
            return false;
        }
        auto ray = mouseRay();
        Matrix inverse;
        bx::mtxInverse(inverse.m, poses[selected].m);
        int x = tileX, y = tileY;
        bool over = false;
        if (ray) {
            const auto eye = along(inverse, mouseEye()), way = along(inverse, *ray, 0);
            if (std::abs(way.z) > 1e-6f) {
                const auto at = eye + way * (-eye.z / way.z);
                if (std::max(std::abs(at.x), std::abs(at.y)) < TileMap::most)
                    x = int(std::floor(at.x)), y = int(std::floor(at.y)), over = true;
            }
        }
        const int columns = std::max(1, int(valueOf(*c, "columns", 1))), rows = std::max(1, int(valueOf(*c, "rows", 1)));
        const auto tool = ui::GetIO().KeyShift ? TileTool::Erase : ui::GetIO().KeyAlt ? TileTool::Pick : tileTool;
        const int wide = stampTo.first - stampFrom.first + 1, high = stampTo.second - stampFrom.second + 1;
        auto tile = [&](int dx, int dy) { // Of the stamp, from its upper left corner. Repeats.
            const int a = stampFrom.first + (dx % wide + wide) % wide, b = stampFrom.second + (dy % high + high) % high;
            return a < columns && b < rows ? b * columns + a + 1 : 0;
        };
        attempt([&] {
            if (over && ui::IsMouseClicked(0)) {
                const TileMap map(c->text);
                if (tool == TileTool::Pick) {
                    if (int t = map.at(x, y))
                        stampFrom = stampTo = {(t - 1) % columns, (t - 1) / columns}, tileTool = TileTool::Paint;
                } else {
                    tileStroke = level;
                    tileX = tileX0 = x, tileY = tileY0 = y;
                    if (tool == TileTool::Fill)
                        c->text = fitted(filled(map, x, y, tile(0, 0)), *c);
                }
            }
            if (!tileStroke)
                return;
            if (tool == TileTool::Box) { // From the map before the stroke, because the box can get smaller again.
                TileMap map(findComponent(tileStroke->objects[selected], "Tiles")->text);
                if ((int64_t(std::abs(x - tileX0)) + 1) * (std::abs(y - tileY0) + 1) > TileMap::most)
                    throw std::runtime_error("This box is too large");
                for (int b = std::min(y, tileY0); b <= std::max(y, tileY0); b++)
                    for (int a = std::min(x, tileX0); a <= std::max(x, tileX0); a++)
                        map.set(a, b, tile(a - std::min(x, tileX0), std::max(y, tileY0) - b));
                c->text = fitted(std::move(map), *c);
            } else if (tool == TileTool::Paint || tool == TileTool::Erase) {
                TileMap map(c->text);
                const int steps = std::max({std::abs(x - tileX), std::abs(y - tileY), 1}); // The mouse can jump over cells.
                for (int k = 0; k <= steps; k++) {
                    const int a = tileX + int(std::lround(float(x - tileX) * k / steps)), b = tileY + int(std::lround(float(y - tileY) * k / steps));
                    if (tool == TileTool::Erase)
                        map.set(a, b, 0);
                    else
                        for (int dy = 0; dy < high; dy++)
                            for (int dx = 0; dx < wide; dx++)
                                map.set(a + dx, b - dy, tile(a - tileX0 + dx, b == tileY0 || high == 1 ? dy : tileY0 - b + dy));
                }
                c->text = fitted(std::move(map), *c);
            }
            tileX = x, tileY = y;
        });
        if (!ui::IsMouseDown(0))
            endTiles();
        if (over) {
            aim(camera);
            canvas()->PushClipRect({vx, vy}, {vx + vw, vy + vh});
            int x0 = x, y0 = y, x1 = x + 1, y1 = y + 1;
            if (tool == TileTool::Paint)
                x1 = x + wide, y0 = y + 1 - high;
            if (tool == TileTool::Box && tileStroke)
                x0 = std::min(x, tileX0), x1 = std::max(x, tileX0) + 1, y0 = std::min(y, tileY0), y1 = std::max(y, tileY0) + 1;
            const Vec3 p[]{along(poses[selected], {float(x0), float(y0), 0}), along(poses[selected], {float(x1), float(y0), 0}), along(poses[selected], {float(x1), float(y1), 0}),
                           along(poses[selected], {float(x0), float(y1), 0})};
            for (int k = 0; k < 4; k++)
                line(p[k], p[(k + 1) % 4], tool == TileTool::Erase ? IM_COL32(255, 130, 90, 255) : IM_COL32(117, 236, 218, 255), 2);
            canvas()->PopClipRect();
        }
        return true;
    }
    static std::string fitted(TileMap map, const Component& c) { return map.fitEdges(c), map.text(); }
    // All cells of one kind that touch each other. An empty area must be closed: it is filled inside the edges of the map.
    static TileMap filled(TileMap map, int x, int y, int tile) {
        const int old = map.at(x, y);
        const int x0 = map.left, x1 = map.left + map.width, y0 = map.bottom, y1 = map.bottom + map.height;
        if (old == tile)
            return map;
        if (x < x0 || y < y0 || x >= x1 || y >= y1) {
            map.set(x, y, tile);
            return map;
        }
        std::vector<std::pair<int, int>> open{{x, y}};
        while (!open.empty()) {
            auto [a, b] = open.back();
            open.pop_back();
            if (a < x0 || b < y0 || a >= x1 || b >= y1 || map.at(a, b) != old)
                continue;
            map.set(a, b, tile);
            open.insert(open.end(), {{a + 1, b}, {a - 1, b}, {a, b + 1}, {a, b - 1}});
        }
        return map;
    }
    struct TileShape { // What a block of pictures means, and its size on the sheet.
        const char *name, *field;
        int wide, high;
        const char* help;
    };
    static constexpr TileShape tileShapes[]{
        {"Square", nullptr, 0, 0, "The chosen tile is solid as a whole"},
        {"Slope up", "rises", 1, 1, "The chosen tile goes up to the right. A map has one such tile"},
        {"Slope down", "falls", 1, 1, "The chosen tile goes down to the right. A map has one such tile"},
        {"Edges", "edges", 3, 3, "First drag over 3 x 3 tiles: corners, sides and the middle. Then the map chooses the right one of them where you paint"},
        {"Gentle up", "gentle_rises", 2, 1, "First drag over 2 tiles side by side. Together they go up to the right by one tile"},
        {"Gentle down", "gentle_falls", 2, 1, "First drag over 2 tiles side by side. Together they go down to the right by one tile"},
        {"Corners", "corners", 2, 2, "First drag over 2 x 2 tiles around a hole. Edges uses them where the ground goes around a corner"}};
    static bool hasShape(const Component& c, const TileShape& shape, std::pair<int, int> at) {
        const int first = shape.field ? int(valueOf(c, shape.field, -1)) : -1, columns = std::max(1, int(valueOf(c, "columns", 1)));
        const int x = at.first - first % columns, y = at.second - first / columns;
        return first >= 0 && x >= 0 && x < shape.wide && y >= 0 && y < shape.high;
    }
    // Earth with edges, corners, slopes, bricks and a plank, as a picture of the game.
    void suppliedTiles(Object& o, Component& c) {
        auto file = engineRoot / "Runtime/assets/flat/Soil.png";
        if (project) {
            const auto own = project->folder / "Assets/Textures" / file.filename();
            fs::create_directories(own.parent_path());
            fs::copy_file(file, own, fs::copy_options::skip_existing);
            file = own;
        }
        history(level);
        o.material.texture = file.generic_string();
        for (auto [name, value] : {std::pair{"columns", 7.f}, {"rows", 3.f}, {"edges", 0.f}, {"rises", 3.f}, {"falls", 4.f}, {"corners", 5.f}, {"gentle_rises", 10.f}, {"gentle_falls", 17.f}})
            c.values[name] = value;
        stampFrom = stampTo = {1, 1}, tilePixels = 16;
        gpu->request(level, jobs);
    }
    void tilesPanel() {
        tilesShown = false;
        if (!tilesOpen)
            return;
        const float s = scaleFactor();
        openBeside("Inspector");
        ui::SetNextWindowSize({304 * s, 520 * s}, ImGuiCond_FirstUseEver);
        if (!ui::Begin("Tiles", &tilesOpen)) {
            ui::End();
            return;
        }
        ui::BeginDisabled(sim.has_value());
        auto* c = selectedTiles();
        if (!c) {
            title("No tiles are selected");
            ui::TextWrapped("Select a Tiles object, or make one. It holds a map of tiles from one picture.");
            if (button("New tiles", "tiles", Look::Primary, ui::GetContentRegionAvail().x / s))
                attempt([&] { addFlat("Tiles"); });
            check.mark("new tiles");
        } else {
            tilesShown = !sim;
            auto& o = level.objects[selected];
            const auto size = pictureSize(o.material.texture);
            field("Picture");
            if (button(o.material.texture.empty() ? "Choose..." : fs::path(o.material.texture).filename().string(), "folder", Look::Filled, ui::GetContentRegionAvail().x / s))
                if (auto path = pickFile(images); !path.empty()) {
                    history(level);
                    o.material.texture = path;
                    gpu->request(level, jobs);
                }
            check.mark("tiles picture");
            if (ui::BeginDragDropTarget()) {
                if (auto path = droppedAsset(true); path && assetKind(extension(*path)) && std::string(assetKind(extension(*path))) == "image") {
                    history(level);
                    o.material.texture = *path;
                    gpu->request(level, jobs);
                }
                ui::EndDragDropTarget();
            }
            if (o.material.texture.empty()) {
                if (button("Use the supplied tiles", "tiles", Look::Primary, ui::GetContentRegionAvail().x / s))
                    attempt([&] { suppliedTiles(o, *c); });
                check.mark("supplied tiles");
            }
            if (size.first) {
                field("Tile size");
                ui::SetNextItemWidth(-wideOf("Cut again") - ui::GetStyle().ItemSpacing.x);
                ui::InputInt("##pixels", &tilePixels, 0);
                tilePixels = std::clamp(tilePixels, 1, 1024);
                ui::SetItemTooltip("In pixels");
                ui::SameLine();
                if (ui::Button("Cut again")) {
                    history(level);
                    c->values["columns"] = float(std::clamp(size.first / tilePixels, 1, 64)), c->values["rows"] = float(std::clamp(size.second / tilePixels, 1, 64));
                }
                check.mark("cut tiles");
                ui::SetItemTooltip("Cut the picture into tiles of this size");
            }
            bool solid = o.body == Body::Fixed;
            if (tick("Solid", &solid)) {
                history(level);
                setBody(o, solid ? Body::Fixed : Body::None);
            }
            check.mark("tiles solid");
            ui::SetItemTooltip("Things stand on these tiles. Use a second Tiles object for what is only to look at.");
            ui::SameLine();
            tick("Grid", &flatGrid);
            const char *names[]{"Paint", "Erase", "Box", "Fill", "Pick"}, *helps[]{"Draw with the chosen tiles", "Or hold Shift", "Drag from one corner to the other", "Fill a closed area", "Take a tile from the map. Or hold Alt"};
            for (int i = 0; i < 5; i++) {
                if (i)
                    ui::SameLine(0, 3);
                if (page(names[i], tileTool == TileTool(i)))
                    tileTool = TileTool(i);
                check.mark(std::string("tiles ") + names[i]);
                ui::SetItemTooltip("%s", helps[i]);
            }
            const int columns = std::max(1, int(valueOf(*c, "columns", 1))), rows = std::max(1, int(valueOf(*c, "rows", 1)));
            stampTo = {std::min(stampTo.first, columns - 1), std::min(stampTo.second, rows - 1)};
            stampFrom = {std::min(stampFrom.first, stampTo.first), std::min(stampFrom.second, stampTo.second)};
            const float chosen = float(stampFrom.second * columns + stampFrom.first);
            int shape = 0;
            for (int i = 1; i < int(std::size(tileShapes)); i++)
                if (!shape && hasShape(*c, tileShapes[i], stampFrom))
                    shape = i;
            for (int i = 0; i < int(std::size(tileShapes)); i++) {
                auto& t = tileShapes[i];
                if (i % 4)
                    ui::SameLine(0, 3);
                const bool block = t.wide * t.high <= 1 || (stampTo.first - stampFrom.first == t.wide - 1 && stampTo.second - stampFrom.second == t.high - 1);
                ui::BeginDisabled(shape != i && !block);
                if (page(t.name, shape == i) && shape != i) {
                    history(level);
                    if (shape)
                        c->values[tileShapes[shape].field] = -1;
                    if (i)
                        c->values[t.field] = chosen;
                    if (t.high > 1) // Edges and corners.
                        c->text = fitted(TileMap(c->text), *c);
                    if (t.high == 3) // One of them is enough to paint with.
                        stampFrom = stampTo = {stampFrom.first + 1, stampFrom.second + 1};
                }
                ui::EndDisabled();
                check.mark(std::string("tile ") + t.name);
                if (ui::IsItemHovered(ImGuiHoveredFlags_ForTooltip | ImGuiHoveredFlags_AllowWhenDisabled))
                    ui::SetTooltip("%s", t.help);
            }
            if (sheet(o.material.texture, columns, rows, stampFrom, stampTo, std::max(60 * s, ui::GetContentRegionAvail().y - 50 * s)) && (tileTool == TileTool::Erase || tileTool == TileTool::Pick))
                tileTool = TileTool::Paint;
            hint("Drag over the picture to choose more than one tile. Hold Shift to erase, Alt to take a tile.");
        }
        ui::EndDisabled();
        ui::End();
    }
