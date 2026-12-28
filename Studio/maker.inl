    // Sounds and textures from numbers, see make.hpp. Each has a window. What they show is not a file until one saves it.
    bool soundsOpen = false, texturesOpen = false;
    sounds::Recipe tone, tonePlayed;
    char toneName[64] = "Sound", patternName[64] = "Bricks";
    std::vector<short> toneWave;
    sounds::Recipe toneShown;
    unsigned toneSeed = 1;
    int natureKind = -1, natureTurn = 0; // One of sounds::nature() and not the sliders. The window makes it.
    bool natureShown = false;
    arcade::Voice toneVoice;
    textures::Recipe pattern;
    std::optional<textures::Recipe> patternShown;
    std::string toneFile, patternFile; // What is open, to save it again.
    bgfx::TextureHandle patternPicture = BGFX_INVALID_HANDLE;
    int patternSize = 1024;
    // One slider for each number.
    template <size_t N> void makerFields(const std::array<MakerField, N>& fields, std::array<float, N>& values) {
        for (size_t i = 0; i < N; i++) {
            auto& f = fields[i];
            ui::PushID(int(i));
            field(f.name, .42f);
            ui::SetNextItemWidth(-1);
            slider("##value", &values[i], f.low, f.high, f.format, f.high / std::max(f.low, .001f) > 100 && f.low > 0 ? ImGuiSliderFlags_Logarithmic : 0);
            if (*f.help)
                ui::SetItemTooltip("%s", f.help);
            ui::PopID();
        }
    }
    const std::vector<short>& toneNow() {
        if (toneWave.empty() || natureShown != (natureKind >= 0) || (natureKind < 0 && !(tone == toneShown)))
            toneWave = natureKind >= 0 ? sounds::natural(size_t(natureKind), natureTurn) : sounds::make(tone), toneShown = tone, natureShown = natureKind >= 0;
        return toneWave;
    }
    void playTone() { toneVoice.play(toneNow()); }
    void playNature(int kind, int turn) {
        const auto& n = sounds::nature().at(size_t(kind));
        natureKind = kind, natureTurn = std::max(turn, 0) % n.variants, toneWave.clear();
        snprintf(toneName, sizeof(toneName), "%s", n.name.c_str());
        playTone();
    }
    // A file that a maker made has its numbers, see keepRecipe.
    template <class Recipe> static Recipe madeFrom(const std::string& path, std::optional<Recipe> (*read)(const std::string&)) {
        if (auto r = read(keptRecipe(path)))
            return *r;
        throw std::runtime_error(fs::path(path).filename().string() + " was not made here, so its sliders are not known");
    }
    void openTone(const std::string& path) {
        int kind = -1, turn = 0;
        const bool natural = sscanf(keptRecipe(path).c_str(), "nature %d %d", &kind, &turn) == 2 && kind >= 0 && kind < int(sounds::nature().size());
        if (!natural)
            tone = madeFrom(path, &sounds::recipe), natureKind = -1;
        toneFile = path, soundsOpen = true;
        if (natural)
            playNature(kind, turn);
        snprintf(toneName, sizeof(toneName), "%s", fs::path(path).stem().string().c_str());
        if (!natural)
            playTone();
    }
    void openPattern(const std::string& path) {
        pattern = madeFrom(path, &textures::recipe), patternFile = path, texturesOpen = true;
        snprintf(patternName, sizeof(patternName), "%s", fs::path(path).stem().string().c_str());
    }
    void openMade(const std::string& path) { extension(path) == ".wav" ? openTone(path) : openPattern(path); }
    std::string saveTone(std::string path = {}) { // Its file. Empty: a new one.
        if (path.empty())
            path = newAsset("Audio", toneName, ".wav");
        writeFile(path, sounds::wav(toneNow()));
        keepRecipe(toneFile = path, natureKind >= 0 ? std::format("nature {} {}", natureKind, natureTurn) : sounds::text(tone));
        message = "Saved " + fs::path(path).filename().string();
        return path;
    }
    void soundPanel() {
        if (!soundsOpen)
            return;
        const float s = scaleFactor();
        ui::SetNextWindowPos({vx + 20 * s, vy + 20 * s}, ImGuiCond_FirstUseEver);
        ui::SetNextWindowSize({420 * s, 540 * s}, ImGuiCond_FirstUseEver);
        if (ui::Begin("Sound maker", &soundsOpen)) {
            for (size_t k = 0; k < sounds::kinds.size(); k++) {
                if (k % 3)
                    ui::SameLine();
                if (ui::Button(sounds::kinds[k], {(ui::GetContentRegionAvail().x - float(2 - k % 3) * ui::GetStyle().ItemSpacing.x) / float(3 - k % 3), 0}))
                    tone = sounds::some(k, toneSeed++), natureKind = -1, snprintf(toneName, sizeof(toneName), "%s", sounds::kinds[k]), playTone();
                check.mark(std::string("sound ") + sounds::kinds[k]);
                ui::SetItemTooltip("Makes a new one. Each time it is another.");
            }
            ui::SetNextItemWidth(-1);
            const auto& ready = sounds::nature();
            if (ui::BeginCombo("##nature", natureKind < 0 ? "Steps, animals, weather, tools..." : ready[size_t(natureKind)].name.c_str(), ImGuiComboFlags_HeightLarge)) {
                for (int i = 0; i < int(ready.size()); i++) {
                    if (ui::Selectable((ready[size_t(i)].name + (ready[size_t(i)].loop ? " (loop)" : "")).c_str(), i == natureKind))
                        playNature(i, 0);
                    check.mark("nature " + ready[size_t(i)].name);
                }
                ui::EndCombo();
            }
            check.mark("sound nature");
            ui::SetItemTooltip("Ready sounds. A loop goes on without a seam: turn on Loop at the object.");
            const bool several = natureKind < 0 || ready[size_t(natureKind)].variants > 1;
            ui::BeginDisabled(!several);
            if (ui::Button("A little different"))
                natureKind >= 0 ? playNature(natureKind, natureTurn + 1) : (tone = sounds::like(tone, toneSeed++), playTone());
            check.mark("sound like");
            ui::EndDisabled();
            ui::SameLine();
            if (button("Play", "play", Look::Filled))
                playTone();
            check.mark("sound play");
            toneNow();
            ui::PlotLines("##wave", [](void* data, int i) {
                auto& all = *static_cast<std::vector<short>*>(data);
                const size_t step = std::max<size_t>(1, all.size() / 120), from = size_t(i / 2) * step; // The highest and the lowest of each part.
                if (from >= all.size())
                    return 0.f;
                const auto part = std::ranges::minmax(std::span(all).subspan(from, std::min(step, all.size() - from)));
                return float(i % 2 ? part.min : part.max); }, &toneWave, 240, 0, std::format("{:.2f} s", float(toneWave.size()) / 44100).c_str(), -32768, 32767, {ui::GetContentRegionAvail().x, 70 * s});
            ui::BeginDisabled(natureKind >= 0);
            field("Wave", .42f);
            int wave = int(tone.wave);
            ui::SetNextItemWidth(-1);
            if (ui::Combo("##wave kind", &wave, "Square\0Saw\0Sine\0Triangle\0Noise\0"))
                tone.wave = sounds::Wave(wave), playTone();
            ui::BeginChild("sound fields", {0, -3 * ui::GetFrameHeightWithSpacing()});
            makerFields(sounds::fields, tone.values);
            if (ui::IsWindowFocused(ImGuiFocusedFlags_ChildWindows) && ui::IsMouseReleased(0) && !(tone == tonePlayed))
                playTone();
            if (!ui::IsMouseDown(0))
                tonePlayed = tone;
            ui::EndChild();
            ui::EndDisabled();
            field("Name", .42f);
            ui::SetNextItemWidth(-1);
            ui::InputText("##name", toneName, sizeof(toneName));
            if (ui::Button("Save"))
                attempt([&] { saveTone(); });
            check.mark("sound save");
            ui::SetItemTooltip("A WAV file in the folder Audio of the project");
            ui::SameLine();
            ui::BeginDisabled(sim || level.objects.empty());
            if (ui::Button("Save and use on the selected object"))
                attempt([&] { setSound(saveTone()); });
            check.mark("sound use");
            ui::EndDisabled();
            if (ui::Button("Open..."))
                if (auto from = pickFile("Sounds\0*.wav\0"); !from.empty())
                    attempt([&] { openTone(from); });
            ui::SetItemTooltip("A sound that was made here, with its sliders");
            if (!toneFile.empty()) {
                ui::SameLine();
                if (ui::Button(("Save over " + fs::path(toneFile).filename().string()).c_str()))
                    attempt([&] { saveTone(toneFile); });
                check.mark("sound over");
            }
        }
        ui::End();
    }
    // Three pictures and a material that uses them. Its file.
    std::string savePattern(std::string path = {}) { // Empty: a new one.
        if (path.empty())
            path = newAsset("Materials", patternName, ".material");
        const auto stem = path.substr(0, path.size() - 9);
        const auto maps = textures::make(pattern, patternSize);
        Material m = fs::exists(path) ? loadMaterial(path) : Material{}; // What else one changed in it stays.
        m.texture = stem + ".png", m.normal = stem + " normal.png", m.surface = stem + " surface.png", m.metallic = m.roughness = 1;
        for (auto& [image, file] : {std::pair{&maps.color, &m.texture}, {&maps.normal, &m.normal}, {&maps.surface, &m.surface}})
            savePng(*image, *file);
        saveMaterial(m, path);
        keepRecipe(patternFile = path, textures::text(pattern));
        message = "Saved " + fs::path(path).filename().string();
        return path;
    }
    void showPattern() { // The maps in one picture, with light from the upper left.
        if (patternShown && *patternShown == pattern)
            return;
        patternShown = pattern;
        constexpr int size = 256;
        auto maps = textures::make(pattern, size);
        auto& p = maps.color.pixels;
        const Vec3 sun = unit(Vec3{-.5f, .6f, .7f});
        for (size_t i = 0; i < p.size(); i += 4) {
            auto part = [&](size_t k) { return float(maps.normal.pixels[i + k]) / 127.5f - 1; };
            const float light = .35f + .85f * std::max(0.f, dot({part(0), part(1), part(2)}, sun));
            for (size_t k = 0; k < 3; k++)
                p[i + k] = uint8_t(std::min(255.f, float(p[i + k]) * light));
        }
        if (bgfx::isValid(patternPicture))
            bgfx::destroy(patternPicture);
        patternPicture = bgfx::createTexture2D(size, size, false, 1, bgfx::TextureFormat::RGBA8, 0, bgfx::copy(p.data(), uint32_t(p.size())));
    }
    void texturePanel() {
        if (!texturesOpen)
            return;
        const float s = scaleFactor();
        ui::SetNextWindowPos({vx + 40 * s, vy + 40 * s}, ImGuiCond_FirstUseEver);
        ui::SetNextWindowSize({720 * s, 520 * s}, ImGuiCond_FirstUseEver);
        if (ui::Begin("Texture maker", &texturesOpen)) {
            attempt([&] { showPattern(); });
            ui::BeginChild("texture fields", {320 * s, 0});
            const char* names[]{"Bricks", "Tiles", "Planks", "Cobbles", "Plaster"};
            field("Pattern", .42f);
            ui::SetNextItemWidth(-1);
            if (int kind = int(pattern.pattern); ui::Combo("##pattern", &kind, names, IM_ARRAYSIZE(names))) {
                pattern.pattern = textures::Pattern(kind), snprintf(patternName, sizeof(patternName), "%s", names[kind]);
                if (kind == 2)
                    pattern.values[textures::Across] = 1;
            }
            check.mark("texture pattern");
            makerFields(textures::fields, pattern.values);
            for (auto [name, color] : {std::pair{"Color", &pattern.color}, {"Gap color", &pattern.gap}}) {
                field(name, .42f);
                float now[]{std::pow(color->r, 1 / 2.2f), std::pow(color->g, 1 / 2.2f), std::pow(color->b, 1 / 2.2f)};
                ui::SetNextItemWidth(-1);
                if (ui::ColorEdit3(std::format("##{}", name).c_str(), now, ImGuiColorEditFlags_DisplayHex))
                    *color = Color{std::pow(now[0], 2.2f), std::pow(now[1], 2.2f), std::pow(now[2], 2.2f)};
            }
            if (ui::Button("Another by chance"))
                pattern.seed++;
            check.mark("texture other");
            for (int n : {512, 1024, 2048}) {
                ui::SameLine();
                ui::RadioButton(std::to_string(n).c_str(), &patternSize, n);
            }
            field("Name", .42f);
            ui::SetNextItemWidth(-1);
            ui::InputText("##name", patternName, sizeof(patternName));
            if (ui::Button("Save"))
                attempt([&] { savePattern(); });
            check.mark("texture save");
            ui::SetItemTooltip("A material and its three pictures in the folder Materials of the project");
            ui::SameLine();
            ui::BeginDisabled(sim || level.objects.empty());
            if (ui::Button("Save and use on the selection"))
                attempt([&] { importModel(savePattern()); });
            check.mark("texture use");
            ui::EndDisabled();
            if (ui::Button("Open..."))
                if (auto from = pickFile("Materials\0*.material\0"); !from.empty())
                    attempt([&] { openPattern(from); });
            ui::SetItemTooltip("A material that was made here, with its sliders");
            if (!patternFile.empty()) {
                ui::SameLine();
                if (ui::Button(("Save over " + fs::path(patternFile).filename().string()).c_str()))
                    attempt([&] { savePattern(patternFile); });
                check.mark("texture over");
            }
            ui::EndChild();
            ui::SameLine();
            if (bgfx::isValid(patternPicture)) { // Four times, so that one sees if it has a seam.
                const auto room = ui::GetContentRegionAvail();
                const float side = std::min(room.x, room.y);
                ui::Image(host::uiPicture(patternPicture, false), {side, side}, {0, 0}, {2, 2});
                check.mark("texture picture");
            }
        }
        ui::End();
    }
    void saveStl(const std::string& path) {
        const auto out = writeStl(level, chosen());
        writeFile(path, out.bytes);
        message = std::format("Saved {}, {:.0f} x {:.0f} x {:.0f} mm", fs::path(path).filename().string(), out.size.x * 1000, out.size.z * 1000, out.size.y * 1000);
        if (out.holes)
            message += std::format(". {} edges are open: a printer wants a closed shape", out.holes);
    }
    void saveGlb(const std::string& path) {
        if (level.objects.empty())
            throw std::runtime_error("Select an object first");
        writeFile(path, writeGlb(level, chosen()));
        message = "Saved " + fs::path(path).filename().string();
    }
