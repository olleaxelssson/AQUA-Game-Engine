    // Pixel art: small PNG pictures for textures and for objects of blocks. Each stroke is saved at once, and the scene shows it.
    static constexpr int artLimit = 64;
    Image art;
    std::string artPath; // Empty: no picture is open.
    std::vector<Image> artUndo, artRedo;
    enum class Brush { Pencil, Eraser, Fill, Pick } brush = Brush::Pencil;
    std::array<uint8_t, 4> artColor{0xff, 0x5d, 0x5d, 255};
    int artSize = 16;
    bool artOpen = false, artFocused = false, artGrid = true, artMirror = false, artStroke = false, artClear = false; // artClear: the right mouse button draws.
    int artX = 0, artY = 0; // The last pixel of the stroke.
    void artSave() {
        auto temp = artPath + ".tmp";
        bx::FileWriter out;
        bx::Error problem;
        if (!bx::open(&out, temp.c_str(), false, &problem))
            throw std::runtime_error("Cannot write " + artPath);
        bimg::imageWritePng(&out, uint32_t(art.width), uint32_t(art.height), uint32_t(art.width) * 4, art.pixels.data(), bimg::TextureFormat::RGBA8, false, &problem);
        bx::close(&out);
        if (!problem.isOk())
            throw std::runtime_error("Cannot write " + artPath);
        fs::rename(temp, artPath);
    }
    void newArt() {
        artPath = newAsset("Pictures", "Picture", ".png");
        art = {artSize, artSize, std::vector<uint8_t>(size_t(artSize) * artSize * 4)};
        artUndo.clear(), artRedo.clear(), artOpen = true;
        artSave();
        message = "New picture " + fs::path(artPath).filename().string();
    }
    void openArt(const std::string& path) {
        auto image = readImage(path);
        if (std::max(image.width, image.height) > artLimit)
            throw std::runtime_error(std::format("Pixel art has {} x {} pixels at most. This picture has {} x {}.", artLimit, artLimit, image.width, image.height));
        art = std::move(image);
        artUndo.clear(), artRedo.clear(), artOpen = true;
        artPath = fs::absolute(path).lexically_normal().string();
        if (extension(path) != ".png") { // The other formats lose clear pixels: go on in a copy.
            artPath = newAsset("Pictures", fs::path(path).stem().string(), ".png");
            artSave();
        }
    }
    void artTravel(std::vector<Image>& from, std::vector<Image>& to) {
        if (from.empty() || artStroke)
            return;
        to.push_back(std::move(art));
        art = std::move(from.back());
        from.pop_back();
        artSave();
    }
    uint8_t* artPixel(int x, int y) { return &art.pixels[(size_t(y) * art.width + x) * 4]; }
    void artPut(int x, int y) {
        for (int k = 0; k <= int(artMirror); k++) {
            std::array<uint8_t, 4> clear{};
            std::copy_n((brush == Brush::Eraser || artClear ? clear : artColor).data(), 4, artPixel(k ? art.width - 1 - x : x, y));
        }
    }
    void artFill(int x, int y) {
        std::array<uint8_t, 4> old;
        std::copy_n(artPixel(x, y), 4, old.data());
        if (old == artColor)
            return;
        std::vector<std::pair<int, int>> open{{x, y}};
        while (!open.empty()) {
            auto [a, b] = open.back();
            open.pop_back();
            if (a < 0 || b < 0 || a >= art.width || b >= art.height || !std::equal(old.begin(), old.end(), artPixel(a, b)))
                continue;
            std::copy_n(artColor.data(), 4, artPixel(a, b));
            open.insert(open.end(), {{a + 1, b}, {a - 1, b}, {a, b + 1}, {a, b - 1}});
        }
    }
    void artCanvas() {
        auto room = ui::GetContentRegionAvail();
        const float cell = std::max(2.f, std::floor(std::min(room.x / art.width, room.y / art.height)));
        const ImVec2 size{cell * art.width, cell * art.height};
        auto p = ui::GetCursorScreenPos();
        p = {std::floor(p.x + std::max(0.f, (room.x - size.x) / 2)), std::floor(p.y)};
        ui::SetCursorScreenPos(p);
        ui::InvisibleButton("canvas", size, ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonRight);
        check.mark("canvas");
        const auto mouseAt = ui::GetIO().MousePos;
        const int x = std::clamp(int(std::floor((mouseAt.x - p.x) / cell)), 0, art.width - 1), y = std::clamp(int(std::floor((mouseAt.y - p.y) / cell)), 0, art.height - 1);
        if (ui::IsItemActivated()) {
            artClear = ui::IsMouseDown(1);
            if (!artClear && (brush == Brush::Pick || ui::GetIO().KeyAlt)) {
                if (artPixel(x, y)[3])
                    std::copy_n(artPixel(x, y), 4, artColor.data()), artColor[3] = 255;
                brush = Brush::Pencil;
            } else {
                artUndo.push_back(art), artStroke = true;
                if (artUndo.size() > 100)
                    artUndo.erase(artUndo.begin());
                artX = x, artY = y;
                if (brush == Brush::Fill && !artClear)
                    artFill(x, y);
            }
        }
        if (artStroke && ui::IsItemActive() && (brush != Brush::Fill || artClear)) { // A line, because the mouse can jump over pixels.
            const int steps = std::max({std::abs(x - artX), std::abs(y - artY), 1});
            for (int k = 0; k <= steps; k++)
                artPut(artX + int(std::lround(float(x - artX) * k / steps)), artY + int(std::lround(float(y - artY) * k / steps)));
            artX = x, artY = y;
        }
        if (artStroke && !ui::IsItemActive()) {
            artStroke = false;
            if (artUndo.back().pixels == art.pixels)
                artUndo.pop_back();
            else {
                artRedo.clear();
                attempt([&] { artSave(); });
            }
        }
        auto* d = ui::GetWindowDrawList();
        for (int b = 0; b < art.height; b++)
            for (int a = 0; a < art.width; a++) {
                auto* c = artPixel(a, b);
                ImVec2 from{p.x + a * cell, p.y + b * cell}, to{from.x + cell, from.y + cell};
                if (c[3] < 255)
                    d->AddRectFilled(from, to, (a + b) % 2 ? IM_COL32(58, 66, 78, 255) : IM_COL32(44, 51, 62, 255));
                if (c[3])
                    d->AddRectFilled(from, to, IM_COL32(c[0], c[1], c[2], c[3]));
            }
        if (artGrid && cell >= 6) {
            for (int a = 0; a <= art.width; a++)
                d->AddLine({p.x + a * cell, p.y}, {p.x + a * cell, p.y + size.y}, IM_COL32(0, 0, 0, a % 8 ? 50 : 130));
            for (int b = 0; b <= art.height; b++)
                d->AddLine({p.x, p.y + b * cell}, {p.x + size.x, p.y + b * cell}, IM_COL32(0, 0, 0, b % 8 ? 50 : 130));
        }
        if (ui::IsItemHovered() || artStroke)
            d->AddRect({p.x + x * cell, p.y + y * cell}, {p.x + (x + 1) * cell, p.y + (y + 1) * cell}, IM_COL32(255, 255, 255, 230), 0, 1.5f);
    }
    void artTools() {
        const float s = scaleFactor();
        const char *names[]{"Pencil", "Eraser", "Fill", "Pick"}, *pictures[]{"brush", "eraser", "bucket", "dropper"};
        const char* helps[]{"Draw. The right mouse button makes pixels clear.", "Make pixels clear", "Fill an area of one color", "Take a color from the picture. Or hold Alt."};
        for (int i = 0; i < 4; i++) {
            if (i)
                ui::SameLine();
            if (button(std::string("##") + names[i], pictures[i], brush == Brush(i) ? Look::On : Look::Filled))
                brush = Brush(i);
            check.mark(std::string("brush ") + names[i]);
            ui::SetItemTooltip("%s: %s", names[i], helps[i]);
        }
        atRight(2 * ui::GetFrameHeight() + ui::GetStyle().ItemSpacing.x);
        ui::BeginDisabled(artUndo.empty());
        if (button("##Undo", "undo"))
            attempt([&] { artTravel(artUndo, artRedo); });
        check.mark("art undo");
        ui::SetItemTooltip("Undo");
        ui::EndDisabled();
        ui::SameLine();
        ui::BeginDisabled(artRedo.empty());
        if (button("##Redo", "redo"))
            attempt([&] { artTravel(artRedo, artUndo); });
        ui::SetItemTooltip("Redo");
        ui::EndDisabled();
        float rgbNow[]{artColor[0] / 255.f, artColor[1] / 255.f, artColor[2] / 255.f};
        ui::SetNextItemWidth(-1);
        if (ui::ColorEdit3("##color", rgbNow, ImGuiColorEditFlags_DisplayHex))
            for (int c = 0; c < 3; c++)
                artColor[c] = uint8_t(std::lround(rgbNow[c] * 255));
        static constexpr unsigned swatches[]{0x000000, 0x2b2f3a, 0x5a6472, 0x97a3b0, 0xd3dbe2, 0xffffff, 0x5c2b2b, 0xb0303c, 0xff5d5d, 0xff9a5c, 0xffc95c, 0xfff2a0,
                                             0x2a4d32, 0x3f8f4f, 0x79d06a, 0xc4ee8e, 0x1f3a6e, 0x2f6fd0, 0x58b8ff, 0xa8ecff, 0x4b2a6b, 0x8c4fd1, 0xe07ad8, 0xffc2dc,
                                             0x3d2618, 0x754a2c, 0xb57b4a, 0xe5b98a, 0xffdfc0, 0x0f5c5c, 0x21a69a, 0x7df0d8};
        const float gap = 2 * s, side = std::floor((ui::GetContentRegionAvail().x - 7 * gap) / 8);
        ui::PushStyleVar(ImGuiStyleVar_ItemSpacing, {gap, gap});
        for (int i = 0; i < int(std::size(swatches)); i++) {
            if (i % 8)
                ui::SameLine();
            ui::PushID(i);
            if (ui::InvisibleButton("swatch", {side, side})) {
                artColor = {uint8_t(swatches[i] >> 16), uint8_t(swatches[i] >> 8), uint8_t(swatches[i]), 255};
                if (brush == Brush::Eraser || brush == Brush::Pick)
                    brush = Brush::Pencil;
            }
            check.mark("swatch " + std::to_string(i));
            auto a = ui::GetItemRectMin(), b = ui::GetItemRectMax();
            const bool now = artColor == std::array<uint8_t, 4>{uint8_t(swatches[i] >> 16), uint8_t(swatches[i] >> 8), uint8_t(swatches[i]), 255};
            ui::GetWindowDrawList()->AddRectFilled(a, b, ui::GetColorU32(rgb(swatches[i])), 2 * s);
            ui::GetWindowDrawList()->AddRect(a, b, now || ui::IsItemHovered() ? IM_COL32(255, 255, 255, 255) : IM_COL32(255, 255, 255, 35), 2 * s, now ? 2 * s : 1.f);
            ui::PopID();
        }
        ui::PopStyleVar();
        tick("Grid", &artGrid);
        tick("Mirror", &artMirror);
        ui::SetItemTooltip("Draw the same on the other side");
        const bool empty = std::none_of(art.pixels.begin(), art.pixels.end(), [k = 0](uint8_t v) mutable { return k++ % 4 == 3 && v >= 128; });
        const auto path = fs::path(artPath).lexically_proximate(fs::current_path()).generic_string();
        ui::BeginDisabled(empty || sim.has_value());
        if (primary("Add to scene", {-1, 0}))
            attempt([&] { add(path); });
        check.mark("art add");
        ui::SetItemTooltip(level.plane == Plane::None ? "A new object: each pixel becomes a small block, and clear pixels are left out" : "A new sprite");
        ui::EndDisabled();
        ui::BeginDisabled(sim.has_value() || level.objects.empty());
        if (ui::Button("Use on selected object", {-1, 0}))
            attempt([&] { setTexture(path); });
        check.mark("art use");
        ui::SetItemTooltip("As its texture. Clear pixels are black there.");
        ui::EndDisabled();
        hint("Left: draw. Right: make clear. Alt: take a color.");
    }
    void pixelPanel() {
        artFocused = false;
        if (!artOpen)
            return;
        const float s = scaleFactor();
        ui::SetNextWindowPos({vx + 20 * s, vy + 20 * s}, ImGuiCond_FirstUseEver);
        ui::SetNextWindowSize({680 * s, 510 * s}, ImGuiCond_FirstUseEver);
        const auto name = artPath.empty() ? std::string("Pixel art") : fs::path(artPath).filename().string() + " - Pixel art";
        if (ui::Begin((name + "###Pixel art").c_str(), &artOpen)) {
            artFocused = ui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows);
            if (button("New", "plus", Look::Filled))
                attempt([&] { newArt(); });
            check.mark("art new");
            ui::SameLine();
            ui::AlignTextToFramePadding();
            ui::TextDisabled("Size");
            for (int n : {8, 16, 32, 64}) {
                ui::SameLine();
                ui::RadioButton(std::to_string(n).c_str(), &artSize, n);
                check.mark("art size " + std::to_string(n));
                ui::SetItemTooltip("Pixels on each side of the next new picture");
            }
            atRight(wideOf("Open..."));
            if (ui::Button("Open..."))
                if (auto path = pickFile(images); !path.empty())
                    attempt([&] { openArt(path); });
            if (artPath.empty())
                ui::TextWrapped("Draw a small picture. Use it as the texture of an object, or add it to the scene as an object of blocks. It saves itself.");
            else {
                ui::BeginChild("art tools", {228 * s, 0});
                artTools();
                ui::EndChild();
                if (!artPath.empty()) {
                    ui::SameLine();
                    ui::BeginChild("art", {0, 0}, 0, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
                    artCanvas();
                    ui::EndChild();
                }
            }
        }
        ui::End();
    }
