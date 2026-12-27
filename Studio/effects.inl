    // The Effect window: an effect of many parts, a .effect file (engine/effect.hpp), with a picture that plays it.
    Edited<Effect> effectFile;
    bool effectOpen = false, effectFocused = false, effectPlaying = true;
    int effectPart = 0, effectCurve = 0, effectPoint = 0, effectColor = 0;
    float effectTime = 0, effectAt = 0; // What the picture should show, and what its player shows.
    std::optional<EffectPlayer> effectPlayer;
    Effect effectShown; // What the player has.
    std::string effectWrong;
    std::array<float, 3> effectEye{.6f, .25f, 7}; // Of the picture: turn, up and meters away.
    bgfx::FrameBufferHandle effectPicture = BGFX_INVALID_HANDLE;
    static constexpr uint16_t effectWide = 640, effectHigh = 480;
    static constexpr const char *effectKinds[]{"Particles", "Light", "Sound"}, *effectStarts[]{"Point", "Ball", "Box", "Ring", "Surface of a model"},
        *effectBorn[]{"the effect", "when it is born", "on its way", "when it hits", "at its end"};
    float effectSpan() const { // Of the time bar: one that repeats also shows how it goes on.
        auto once = effectFile.now;
        once.loop = false;
        return once.length() + (effectFile.now.loop ? effectFile.now.seconds : .2f);
    }
    void openEffect(const std::string& path) {
        effectOpen = true;
        if (path == effectFile.path)
            return;
        auto loaded = Effect::load(path);
        effectFile = {}, effectFile.path = path, effectFile.now = std::move(loaded);
        effectPart = effectPoint = effectColor = 0, effectTime = 0, effectPlayer.reset();
    }
    Component* effectOf(int object) {
        if (object >= 0 && object < int(level.objects.size()))
            for (auto& c : level.objects[object].components)
                if (c.type == "Effect")
                    return &c;
        return nullptr;
    }
    void useEffect(const std::string& name, bool fresh = false) { // On the selected object that has one, or on a new object.
        const auto path = name.starts_with('@') ? name : fs::absolute(name).lexically_normal().string();
        Effect::of(path);
        if (!fresh && effectOf(selected)) {
            history(level);
            effectOf(selected)->file = path;
        } else {
            Object o;
            o.name = path[0] == '@' ? path.substr(1) : fs::path(path).stem().string(), o.model = "";
            o.transform.position = surfaceBelow(level, level.matrices(), camera.target);
            o.components = {{"Effect", {}}};
            o.components[0].file = path;
            put(std::move(o), -1);
        }
        gpu->request(level, jobs);
        if (path[0] != '@')
            openEffect(path);
    }
    void newEffect(const std::string& ready) { // Empty: one part.
        Effect e;
        if (ready.empty())
            e.parts.emplace_back(), e.loop = true, e.seconds = 1;
        else
            e = Effect::of("@" + ready);
        const auto path = newAsset("Effects", ready.empty() ? "Effect" : ready, ".effect");
        e.save(path);
        openEffect(path);
        if (auto* c = effectOf(selected); c && (c->file.empty() || c->file == "@" + ready)) // It becomes the object's own.
            useEffect(path);
        message = "Made " + fs::path(path).filename().string();
    }
    void removeEffectPart() {
        if (effectPart < int(effectFile.now.parts.size()))
            effectFile.change(), effectFile.now.remove(effectPart), effectPart = std::max(0, effectPart - 1);
    }
    // With the renderer of the previews, when that has nothing else to do.
    // shortcut: while this window is open, the ball of the Surface window stands still. Give each its own renderer when somebody needs both.
    bool effectPreview() {
        if (!effectOpen || effectFile.path.empty())
            return false;
        if (!previewing.empty() || !previewGpu) {
            surfaceBallOf.clear();
            return true;
        }
        const auto& now = effectFile.now;
        Level scene;
        scene.objects = {{.name = "Ground", .model = "@box", .transform = {{0, -.05f, 0}, {}, {60, .1f, 60}}}, {.name = "Effect", .model = "", .components = {{"Effect", {}}}}};
        scene.objects[0].material.color = 0x5a6068, scene.objects[0].material.metallic = 0, scene.objects[0].material.roughness = 1;
        scene.objects[1].components[0].file = effectFile.path;
        scene.zenith = 0x20262f, scene.horizon = 0x39424f, scene.sunlight = 1.2f, scene.shadows = false, scene.lights.clear();
        std::string key = "effect"; // Its pictures.
        for (auto& p : now.parts)
            key += "|" + p.file;
        if (!effectFile.before && key != surfaceBallOf)
            previewGpu->request(scene, jobs), surfaceBallOf = key;
        if (previewGpu->pending())
            return true;
        previewGpu->reload(scene, jobs);
        const float span = effectSpan();
        if (effectPlaying)
            effectTime += automated ? 1 / 60.f : std::min(ui::GetIO().DeltaTime, .05f);
        if (effectTime > span && (!now.loop || !effectPlaying))
            effectTime = effectPlaying ? 0 : span;
        const bool changed = !(effectShown == now);
        if (changed)
            effectTime = std::fmod(effectTime, span);
        if (!effectPlayer || changed || effectTime < effectAt - .001f) {
            effectShown = now, effectAt = 0, effectWrong.clear(), effectPlayer.reset();
            try {
                now.check();
                effectPlayer.emplace(std::make_shared<const Effect>(now), 1, 1.f, "@sphere");
            } catch (const std::exception& e) {
                effectWrong = e.what();
            }
        }
        const Emitter::Wall ground = [](Vec3 from, Vec3 way, float most) -> std::optional<std::pair<Vec3, Vec3>> {
            const float part = way.y < 0 ? -from.y / way.y : -1;
            return part >= 0 && part * length(way) <= most ? std::optional(std::pair{from + way * part, Vec3{0, 1, 0}}) : std::nullopt;
        };
        constexpr Matrix place{{1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, .02f, 0, 1}};
        std::vector<Particles> shown;
        std::vector<Light> lights;
        if (effectPlayer) {
            for (; effectAt + 1 / 120.f <= effectTime + 1e-4f; effectAt += 1 / 120.f)
                effectPlayer->step(1 / 120.f, place, true, ground);
            effectPlayer->particles(shown), effectPlayer->lights(lights);
        }
        if (!bgfx::isValid(effectPicture))
            effectPicture = bgfx::createFrameBuffer(effectWide, effectHigh, bgfx::TextureFormat::RGBA8, BGFX_TEXTURE_RT | BGFX_SAMPLER_U_CLAMP | BGFX_SAMPLER_V_CLAMP);
        auto [turn, up, away] = effectEye;
        Camera eye;
        eye.target = {0, away * .16f, 0}, eye.eye = eye.target + Vec3{std::sin(turn) * std::cos(up), std::sin(up), -std::cos(turn) * std::cos(up)} * away;
        PostSettings post;
        post.ssao = false;
        previewGpu->particles(std::move(shown)), previewGpu->lamps(std::move(lights));
        previewGpu->render(scene, scene.matrices(), eye, effectWide, effectHigh, post, 200, effectPicture.idx);
        previewGpu->particles({}), previewGpu->lamps({});
        return true;
    }
    void effectPictureAndTime(float wide) {
        const float s = scaleFactor(), high = std::min(wide * effectHigh / effectWide, std::max(ui::GetContentRegionAvail().y - 3 * ui::GetFrameHeightWithSpacing(), 90 * s));
        wide = high * effectWide / effectHigh;
        if (bgfx::isValid(effectPicture)) {
            const auto p = ui::GetCursorScreenPos();
            const bool up = bgfx::getCaps()->originBottomLeft;
            ui::InvisibleButton("effect picture", {wide, high});
            check.mark("effect picture");
            ui::GetWindowDrawList()->AddImage(host::uiPicture(bgfx::getTexture(effectPicture)), p, {p.x + wide, p.y + high}, {0, up ? 1.f : 0.f}, {1, up ? 0.f : 1.f});
            ui::SetItemTooltip("Drag to look around, scroll to go nearer");
            if (ui::IsItemActive())
                effectEye[0] += ui::GetIO().MouseDelta.x * .01f, effectEye[1] = std::clamp(effectEye[1] + ui::GetIO().MouseDelta.y * .01f, -.1f, 1.5f);
            if (ui::IsItemHovered() && ui::GetIO().MouseWheel != 0)
                effectEye[2] = std::clamp(effectEye[2] * std::exp(-ui::GetIO().MouseWheel * .12f), .5f, 80.f);
        } else
            ui::Dummy({wide, high});
        if (button("##play effect", effectPlaying ? "pause" : "play"))
            effectPlaying = !effectPlaying;
        check.mark("effect play");
        ui::SetItemTooltip("%s", effectPlaying ? "Stop" : "Play");
        ui::SameLine();
        const float span = effectSpan(), row = ui::GetFrameHeight(), bar = std::max(wide - row - ui::GetStyle().ItemSpacing.x, 40 * s);
        const auto p = ui::GetCursorScreenPos();
        auto* d = ui::GetWindowDrawList();
        d->AddRectFilled(p, {p.x + bar, p.y + row}, IM_COL32(16, 21, 28, 255), 3);
        ruler(p, 0, bar, row, span);
        ui::InvisibleButton("effect time", {bar, row});
        for (float part : {.25f, .5f, .75f})
            check.where[std::format("effect time {:g}", part)] = {p.x + bar * part, p.y + row / 2};
        if (ui::IsItemActive())
            effectTime = std::clamp((ui::GetIO().MousePos.x - p.x) / bar, 0.f, 1.f) * span, effectPlaying = false;
        const float x = p.x + std::fmod(effectTime, span + .001f) / span * bar;
        d->AddLine({x, p.y}, {x, p.y + row}, IM_COL32(255, 255, 255, 255), 2);
        size_t all = 0;
        for (size_t k = 0; effectPlayer && k < effectShown.parts.size(); k++)
            all += effectPlayer->count(k);
        hint(effectWrong.empty() ? std::format("{:.2f} s, {} particles", std::fmod(effectTime, span + .001f), all) : effectWrong, effectWrong.empty() ? 0xa1afbf : 0xffcb76);
    }
    void effectList() {
        auto& parts = effectFile.now.parts;
        const float s = scaleFactor();
        auto row = [&](auto& row, int parent, int deep) -> void { // Each below the part that makes it.
            for (int k = 0; k < int(parts.size()); k++)
                if (parts[size_t(k)].parent == parent) {
                    auto& p = parts[size_t(k)];
                    ui::PushID(k);
                    const auto at = ui::GetCursorScreenPos();
                    if (listRow("##part", k == effectPart))
                        effectPart = k, effectPoint = effectColor = 0;
                    check.mark("part " + p.name);
                    const float x = at.x + float(8 + 14 * deep) * s, y = at.y + ui::GetFrameHeight() / 2;
                    icon(ui::GetWindowDrawList(), {x + 7 * s, y}, p.kind == Effect::Kind::Particles ? "sphere" : p.kind == Effect::Kind::Light ? "star" : "sound", ui::GetColorU32(ImGuiCol_Text), 14 * s);
                    ui::GetWindowDrawList()->AddText({x + 20 * s, y - ui::GetTextLineHeight() / 2}, ui::GetColorU32(ImGuiCol_Text), p.name.c_str());
                    ui::PopID();
                    row(row, k, deep + 1);
                }
        };
        row(row, -1, 0);
        if (button("Part", "plus", Look::Filled))
            ui::OpenPopup("new part");
        check.mark("effect + Part");
        if (Menu menu("new part"); menu)
            for (int k = 0; k < 3; k++) {
                if (ui::MenuItem(effectKinds[k]) && parts.size() < 32) {
                    effectFile.change();
                    Effect::Part p;
                    p.name = effectKinds[k], p.kind = Effect::Kind(k);
                    if (k == 1)
                        p.rate = 0, p.burst = 1, p.speed = 0, p.opacities = {{{0, 1}, {1, 0}}};
                    if (k == 2)
                        p.rate = 0, p.burst = 1, p.file = "@Explosion", p.reach = 30;
                    parts.push_back(std::move(p)), effectPart = int(parts.size()) - 1;
                }
                check.mark(std::string("new ") + effectKinds[k]);
            }
        flow(ui::GetFrameHeight());
        ui::BeginDisabled(parts.empty() || parts.size() >= 32);
        if (button("##copy part", "copy")) {
            effectFile.change();
            parts.push_back(parts[size_t(effectPart)]), parts.back().name += " 2", effectPart = int(parts.size()) - 1;
        }
        ui::EndDisabled();
        check.mark("copy part");
        ui::SetItemTooltip("One more like it");
        ui::Spacing();
        auto& e = effectFile.now;
        bool loop = e.loop;
        if (tick("Repeats", &loop))
            effectFile.change(), e.loop = loop;
        check.mark("effect loop");
        if (e.loop) {
            float seconds = e.seconds;
            if (drag("##round", &seconds, .02f, .05f, 600, "Round  %.2f s", ImGuiSliderFlags_AlwaysClamp))
                effectFile.change(), e.seconds = seconds;
            check.mark("effect round");
        }
    }
    void effectFileField(const char* name, std::string& value, const char* types, bool sound) {
        field(name);
        const auto now = value.empty() ? sound ? "None" : "Soft dot" : value == "@puffs" ? "Puffs of the engine" : value[0] == '@' ? value.substr(1) : fs::path(value).filename().string();
        if (ui::BeginCombo((std::string("##") + name).c_str(), now.c_str())) {
            if (ui::IsWindowAppearing())
                findFiles(types);
            auto one = [&](const std::string& words, const std::string& to) {
                if (ui::Selectable(words.c_str(), value == to) && value != to) {
                    effectFile.change(), value = to;
                    if (to == "@puffs")
                        effectFile.now.parts[size_t(effectPart)].columns = effectFile.now.parts[size_t(effectPart)].rows = 4;
                }
                check.mark("choose " + words);
            };
            if (sound)
                for (auto* kind : sounds::kinds)
                    one(kind, std::string("@") + kind);
            else if (types == std::string_view(".png"))
                one("Soft dot", ""), one("Puffs of the engine", "@puffs");
            else
                one("The object with the effect", "");
            for (auto& path : fileChoices)
                one(fs::path(path).lexically_relative(filesBase()).generic_string(), path);
            ui::EndCombo();
        }
        check.mark(std::string("effect ") + name);
    }
    // A curve over the life: a click makes a point, a drag moves it or its handle, the right button takes it away.
    void curveField(Curve& c, float high) {
        const float s = scaleFactor(), wide = std::max(ui::GetContentRegionAvail().x - 8 * s, 60 * s);
        auto& points = c.points;
        const auto p = ui::GetCursorScreenPos();
        static float most = 1; // The top of the picture: it stays while the mouse holds something.
        if (!ui::IsMouseDown(0)) {
            most = 1;
            for (auto& at : points)
                most = std::max(most, at.value);
            most *= most > 1 ? 1.15f : 1;
        }
        auto* d = ui::GetWindowDrawList();
        auto at = [&](float t, float v) { return ImVec2{p.x + t * wide, p.y + high - v / most * high}; };
        const auto mouse = ui::GetIO().MousePos;
        const float t = std::clamp((mouse.x - p.x) / wide, 0.f, 1.f), v = std::clamp((p.y + high - mouse.y) / high, 0.f, 1.f) * most;
        d->AddRectFilled(p, {p.x + wide, p.y + high}, IM_COL32(16, 21, 28, 255), 4 * s);
        d->AddLine(at(0, 1), at(1, 1), IM_COL32(90, 104, 122, 255));
        ui::PushClipRect({p.x - 6 * s, p.y - 6 * s}, {p.x + wide + 6 * s, p.y + high + 6 * s}, true);
        for (int k = 0; k <= 96; k++)
            d->PathLineTo(at(float(k) / 96, c.at(float(k) / 96)));
        d->PathStroke(IM_COL32(255, 203, 118, 255), 2 * s);
        effectPoint = std::clamp(effectPoint, 0, int(points.size()) - 1);
        ui::SetNextItemAllowOverlap();
        ui::InvisibleButton("curve", {wide, high});
        for (float x : {.25f, .5f, .75f})
            for (float y : {.25f, .5f, .75f})
                check.where[std::format("curve {:g} {:g}", x, y)] = {p.x + x * wide, p.y + (1 - y) * high};
        if (ui::IsItemActivated() && points.size() < 32) {
            const auto it = std::ranges::find_if(points, [&](auto& one) { return one.at > t; });
            const size_t k = size_t(it - points.begin());
            if ((!k || t - points[k - 1].at > .01f) && (k == points.size() || points[k].at - t > .01f))
                effectFile.change(), points.insert(it, {t, v}), effectPoint = int(k);
        }
        static bool held = false; // The point that the click made follows the mouse.
        held = ui::IsItemActive();
        const float r = 7 * s;
        int gone = -1;
        for (int k = 0; k < int(points.size()); k++) {
            auto& one = points[size_t(k)];
            const auto middle = at(one.at, one.value);
            ui::PushID(k);
            ui::SetCursorScreenPos({middle.x - r, middle.y - r});
            ui::SetNextItemAllowOverlap();
            ui::InvisibleButton("point", {2 * r, 2 * r});
            check.mark("curve point " + std::to_string(k));
            if (ui::IsItemActivated())
                effectPoint = k;
            if ((ui::IsItemActive() && ui::IsMouseDragging(0, 1)) || (held && k == effectPoint && ui::IsMouseDragging(0, 1))) {
                effectFile.change();
                const float low = k ? points[size_t(k - 1)].at + .01f : 0, top = k + 1 < int(points.size()) ? points[size_t(k + 1)].at - .01f : 1;
                one.at = std::round(std::clamp(t, low, std::max(low, top)) * 100) / 100, one.value = std::round(v * 100) / 100;
            }
            if (ui::IsItemClicked(1) && points.size() > 1)
                gone = k;
            ui::SetItemTooltip("%.0f %% of its life: %.2f. The right button takes the point away", one.at * 100, one.value);
            if (k == effectPoint) { // Its handle, a fixed way to the right, or to the left at the end.
                const float reach = one.at > .85f ? -.12f : .12f;
                const float slope = one.slope ? *one.slope : (c.at(one.at + reach * .1f) - one.value) / (reach * .1f);
                auto end = at(one.at + reach, one.value + slope * reach);
                end.y = std::clamp(end.y, p.y, p.y + high);
                ui::SetCursorScreenPos({end.x - r, end.y - r});
                ui::SetNextItemAllowOverlap();
                ui::InvisibleButton("handle", {2 * r, 2 * r});
                check.mark("curve handle");
                if (ui::IsItemActive() && ui::IsMouseDragging(0, 1))
                    effectFile.change(), one.slope = std::round((v - one.value) / reach * 100) / 100;
                if (ui::IsItemClicked(1) && one.slope)
                    effectFile.change(), one.slope.reset();
                ui::SetItemTooltip("Drag to bend the curve. The right button makes it straight again");
                d->AddLine(middle, end, IM_COL32(127, 208, 255, 200), 1.5f * s);
                d->AddCircleFilled(end, 4 * s, one.slope ? IM_COL32(127, 208, 255, 255) : IM_COL32(127, 208, 255, 110));
            }
            d->AddCircleFilled(middle, (k == effectPoint ? 5.5f : 4.f) * s, IM_COL32(255, 203, 118, 255));
            ui::PopID();
        }
        if (gone >= 0)
            effectFile.change(), points.erase(points.begin() + gone), effectPoint = std::max(0, gone - 1);
        ui::PopClipRect();
        ui::SetCursorScreenPos({p.x, p.y + high});
        ui::Dummy({wide, 4 * s});
    }
    void colorsField(Effect::Part& part) {
        const float s = scaleFactor(), wide = std::max(ui::GetContentRegionAvail().x - 8 * s, 60 * s), high = 20 * s;
        auto& colors = part.colors;
        const auto p = ui::GetCursorScreenPos();
        auto* d = ui::GetWindowDrawList();
        auto ink = [&](Color c) { return ui::GetColorU32(ImVec4{std::min(c.r, 1.f), std::min(c.g, 1.f), std::min(c.b, 1.f), 1}); };
        constexpr int steps = 48;
        for (int k = 0; k < steps; k++) {
            const auto a = ink(part.color(float(k) / steps)), b = ink(part.color(float(k + 1) / steps));
            d->AddRectFilledMultiColor({p.x + wide * float(k) / steps, p.y}, {p.x + wide * float(k + 1) / steps, p.y + high}, a, b, b, a);
        }
        const float t = std::clamp((ui::GetIO().MousePos.x - p.x) / wide, 0.f, 1.f);
        ui::InvisibleButton("colors", {wide, high});
        check.mark("effect colors");
        ui::SetItemTooltip("The color over the life. Click to add one");
        if (ui::IsItemActivated() && colors.size() < 32) {
            const auto it = std::ranges::find_if(colors, [&](auto& one) { return one.at > t; });
            const size_t k = size_t(it - colors.begin());
            if ((!k || t - colors[k - 1].at > .01f) && (k == colors.size() || colors[k].at - t > .01f))
                effectFile.change(), colors.insert(it, {t, part.color(t)}), effectColor = int(k);
        }
        effectColor = std::clamp(effectColor, 0, int(colors.size()) - 1);
        int gone = -1;
        const float r = 7 * s;
        for (int k = 0; k < int(colors.size()); k++) {
            auto& one = colors[size_t(k)];
            const float x = p.x + one.at * wide, y = p.y + high + r;
            ui::PushID(k);
            ui::SetCursorScreenPos({x - r, y - r});
            ui::InvisibleButton("color", {2 * r, 2 * r});
            check.mark("effect color " + std::to_string(k));
            if (ui::IsItemActivated())
                effectColor = k;
            if (ui::IsItemActive() && ui::IsMouseDragging(0, 1)) {
                effectFile.change();
                const float low = k ? colors[size_t(k - 1)].at + .01f : 0, top = k + 1 < int(colors.size()) ? colors[size_t(k + 1)].at - .01f : 1;
                one.at = std::round(std::clamp(t, low, std::max(low, top)) * 100) / 100;
            }
            if (ui::IsItemClicked(1) && colors.size() > 1)
                gone = k;
            ui::SetItemTooltip("Drag it to another time. The right button takes it away");
            d->AddCircleFilled({x, y}, 6 * s, ink(one.color));
            d->AddCircle({x, y}, 6 * s, k == effectColor ? IM_COL32(255, 255, 255, 255) : IM_COL32(120, 134, 152, 255), 0, 1.5f * s);
            ui::PopID();
        }
        ui::SetCursorScreenPos({p.x, p.y + high + 2 * r});
        ui::Dummy({wide, 2 * s});
        if (gone >= 0)
            effectFile.change(), colors.erase(colors.begin() + gone), effectColor = std::max(0, gone - 1);
        auto c = colors[size_t(effectColor)].color;
        field("Color");
        if (ui::ColorEdit3("##color", &c.r, ImGuiColorEditFlags_Float))
            effectFile.change(), colors[size_t(effectColor)].color = {std::clamp(c.r, 0.f, 100.f), std::clamp(c.g, 0.f, 100.f), std::clamp(c.b, 0.f, 100.f)};
        check.mark("effect color");
        ui::BeginDisabled(effectColor + 1 >= int(colors.size()) || colors.size() >= 32);
        if (ui::Button("Mix without grey"))
            effectFile.change(), part.mixColors(size_t(effectColor));
        check.mark("effect mix");
        ui::SetItemTooltip("Adds colors between this one and the next, around the color wheel.\nA plain mix of red and green or blue and orange is grey in the middle");
        ui::EndDisabled();
    }
    void effectFields(int index) {
        using Kind = Effect::Kind;
        using Start = Effect::Start;
        using Born = Effect::Born;
        auto& parts = effectFile.now.parts;
        if (headTrash(parts[size_t(index)].name.c_str()))
            return removeEffectPart();
        check.mark("delete part");
        auto& p = parts[size_t(index)];
        field("Name");
        char name[61];
        snprintf(name, sizeof(name), "%s", p.name.c_str());
        if (ui::InputText("##name", name, sizeof(name)))
            effectFile.change(), p.name = name;
        check.mark("part name");
        if (p.kind == Kind::Particles)
            effectFileField("Picture", p.file, ".png", false);
        if (p.kind == Kind::Sound)
            effectFileField("Sound", p.file, ".wav.ogg.mp3.m4a.flac", true);
        field("Made by");
        if (ui::BeginCombo("##maker", p.parent < 0 ? effectBorn[0] : parts[size_t(p.parent)].name.c_str())) {
            if (ui::Selectable("the effect", p.parent < 0))
                effectFile.change(), p.parent = -1, p.born = Born::Effect;
            check.mark("by the effect");
            for (int k = 0; k < index; k++)
                if (parts[size_t(k)].kind != Kind::Sound) {
                    ui::PushID(k);
                    if (ui::Selectable(parts[size_t(k)].name.c_str(), p.parent == k)) {
                        effectFile.change(), p.parent = k;
                        if (p.born == Born::Effect)
                            p.born = Born::End, p.burst = std::max(p.burst, 1.f);
                    }
                    check.mark("by " + parts[size_t(k)].name);
                    ui::PopID();
                }
            ui::EndCombo();
        }
        check.mark("effect made by");
        ui::SetItemTooltip("The effect makes them, or each particle of another part above this one");
        if (p.parent >= 0) {
            field("When");
            int born = int(p.born) - 1;
            if (ui::Combo("##born", &born, effectBorn + 1, 4)) {
                effectFile.change(), p.born = Born(born + 1);
                if (p.born == Born::Way && p.rate <= 0)
                    p.rate = 10;
                if (p.born != Born::Way && p.burst <= 0)
                    p.burst = 1;
            }
            check.mark("effect when");
            if (p.born == Born::Hit && parts[size_t(p.parent)].solid <= 0)
                hint("Switch solid on in " + parts[size_t(p.parent)].name + ". Else it hits nothing.", 0xffcb76);
        }
        field("Begins in a");
        int start = int(p.start);
        if (ui::Combo("##start", &start, effectStarts, int(std::size(effectStarts))))
            effectFile.change(), p.start = Start(start);
        check.mark("effect start");
        if (p.start == Start::Model)
            effectFileField("Model", p.model, ".obj.stl.glb.gltf.fbx", false);
        auto shows = [&](std::string_view n) {
            if (n == "delay" || n == "seconds")
                return p.parent < 0 && (n == "delay" || p.rate > 0);
            if (n == "rate")
                return p.parent < 0 || p.born == Born::Way;
            if (n == "burst")
                return p.born != Born::Way;
            if (n == "wide")
                return p.start == Start::Ball || p.start == Start::Box || p.start == Start::Ring;
            if (n == "high" || n == "deep")
                return p.start == Start::Box;
            return n == "inherit" ? p.parent >= 0 : n == "bounce" ? p.solid > 0 : n == "rounds" ? p.columns * p.rows > 1 : n == "columns" || n == "rows" ? !p.file.empty() : true;
        };
        const char kind = "pls"[int(p.kind)];
        for (auto& f : Effect::fields()) {
            if (!std::strchr(f.kinds, kind) || !shows(f.name))
                continue;
            float v = p.*f.value;
            bool edited;
            field(f.name);
            ui::PushID(f.name);
            if (f.whole && f.high == 1) {
                bool on = v > 0;
                edited = tick("##value", &on), v = on;
            } else
                edited = ui::DragFloat("##value", &v, f.whole ? .2f : std::clamp((f.high - f.low) / 2000, .002f, .05f), f.low, f.high, f.whole ? "%.0f" : "%.3g", ImGuiSliderFlags_AlwaysClamp);
            check.mark(std::string("effect ") + f.name);
            ui::SetItemTooltip("%s", f.help);
            if (edited)
                effectFile.change(), p.*f.value = f.whole ? std::round(v) : v;
            ui::PopID();
        }
    }
    void effectLife(Effect::Part& p) {
        static constexpr const char* names[]{"Size", "Opacity", "Speed"};
        const bool light = p.kind == Effect::Kind::Light;
        if (light && !effectCurve)
            effectCurve = 1;
        for (int k = light; k < 3; k++) {
            if (k > light)
                ui::SameLine();
            if (choice(light && k == 1 ? "Brightness" : names[k], effectCurve == k))
                effectCurve = k, effectPoint = 0;
            check.mark(std::string("curve of ") + names[k]);
        }
        hint("From its birth at the left to its end at the right. The line in the picture is 1.");
        curveField(effectCurve == 0 ? p.sizes : effectCurve == 1 ? p.opacities : p.speeds, 104 * scaleFactor());
        colorsField(p);
    }
    void effectPanel() {
        effectFocused = false;
        if (!effectOpen)
            return;
        attempt([&] { // That of the selected object, else the one that is open.
            if (auto* c = effectOf(selected); c && !c->file.empty() && c->file[0] != '@' && c->file != effectFile.path && effectFile.settled())
                openEffect(c->file);
        });
        const auto kept = effectFile.now;
        const auto pictures = effectFile.now.files().size();
        const float s = scaleFactor(), bottom = ui::GetMainViewport()->WorkPos.y + ui::GetMainViewport()->WorkSize.y, high = std::max(bottom - vy - vh, 330 * s);
        ui::SetNextWindowPos({vx, bottom - high}, ImGuiCond_FirstUseEver); // As the Story window.
        ui::SetNextWindowSize({std::min(std::max(980 * s, vw), width - vx), high}, ImGuiCond_FirstUseEver);
        if (ui::Begin("Effect", &effectOpen)) {
            effectFocused = ui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows);
            ui::BeginDisabled(sim.has_value());
            if (button("New", "plus", effectFile.path.empty() ? Look::Primary : Look::Filled))
                ui::OpenPopup("new effect");
            check.mark("new effect");
            if (Menu menu("new effect"); menu) {
                if (ui::MenuItem("Empty"))
                    attempt([&] { newEffect({}); });
                check.mark("new effect Empty");
                for (auto& name : Effect::ready()) {
                    if (ui::MenuItem(name.c_str()))
                        attempt([&] { newEffect(name); });
                    check.mark("new effect " + name);
                }
            }
            if (auto* c = effectOf(selected); c && c->file.starts_with('@')) {
                flow(wideOf("Change that of the object"));
                if (ui::Button("Change that of the object"))
                    attempt([&, name = c->file.substr(1)] { newEffect(name); });
                check.mark("effect own");
                ui::SetItemTooltip("Makes a file of %s for this project, and gives it to the object", c->file.substr(1).c_str());
            }
            if (!effectFile.path.empty()) {
                if (auto* c = effectOf(selected); !c || c->file != effectFile.path) {
                    const char* words = c ? "Give it to the object" : "Put it in the level";
                    flow(wideOf(words));
                    if (ui::Button(words))
                        attempt([&] { useEffect(effectFile.path); });
                    check.mark("effect use");
                }
                travelButtons(effectFile, "effect");
            }
            ui::EndDisabled();
            if (effectFile.path.empty())
                ui::TextWrapped("An effect has parts: fire, smoke, sparks, a light, a sound. Each part can begin later, and the particles of one can make those of another. Begin with one that is ready, and change it.");
            else {
                const auto name = fs::path(effectFile.path).filename().string();
                atRight(ui::CalcTextSize(name.c_str()).x);
                ui::AlignTextToFramePadding();
                ui::TextDisabled("%s", name.c_str());
                const float gap = ui::GetStyle().ItemSpacing.x, wide = ui::GetContentRegionAvail().x, list = 150 * s, side = std::clamp((wide - list - 3 * gap) / 3.6f, 150 * s, 260 * s);
                ui::BeginDisabled(sim.has_value());
                ui::BeginChild("effect parts", {list, 0});
                effectList();
                ui::EndChild();
                ui::SameLine();
                effectPart = std::clamp(effectPart, 0, std::max(0, int(effectFile.now.parts.size()) - 1));
                const bool some = !effectFile.now.parts.empty();
                ui::BeginChild("effect fields", {side, 0});
                if (some)
                    ui::PushID(effectPart), effectFields(effectPart), ui::PopID();
                else
                    ui::TextWrapped("Add a part.");
                ui::EndChild();
                ui::SameLine();
                ui::BeginChild("effect life", {side, 0});
                if (some && effectPart < int(effectFile.now.parts.size()) && effectFile.now.parts[size_t(effectPart)].kind != Effect::Kind::Sound)
                    effectLife(effectFile.now.parts[size_t(effectPart)]);
                ui::EndChild();
                ui::EndDisabled();
                ui::SameLine();
                ui::BeginChild("effect look", {0, 0});
                effectPictureAndTime(ui::GetContentRegionAvail().x);
                ui::EndChild();
            }
        }
        ui::End();
        if (sim)
            effectFile.now = kept, effectFile.before.reset();
        const auto undone = effectFile.undo.size();
        if (effectFile.settled() && (effectFile.undo.size() != undone || effectFile.now.files().size() != pictures) && effectOf(selected))
            gpu->request(level, jobs); // It can have another picture now.
    }
