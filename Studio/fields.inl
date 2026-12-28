    // The values of the selected objects in the Inspector. A mark at the left shows one that differs from its prefab (bright) or from a
    // new object (gray). "-" shows that the selected objects differ, and an edit gives them all the same. A right-click has a menu to
    // set one value back, copy it and paste it. Call shared before the item, and changed or fieldDone after it.
#define FIELD(name) [](auto& x) -> auto& { return x.name; }
    using FieldValue = std::variant<bool, int, float, Vec3, Color, std::string>;
    enum : int {
        fieldOwn = 1,      // Each object keeps its own: an edit is for the primary alone.
        fieldPlace = 2,    // A root always differs from its prefab in this.
        fieldMaterial = 4, // Follows Object::materialFile, when that is the one of the prefab.
        fieldPhysics = 8,  // The same with Object::physicsFile.
        fieldList = 16,    // The caller draws "-" itself, when shared returns true.
        fieldPath = 32,    // Of a file.
        fieldPart = 64,    // One number of a row: its row has the mark.
        fieldNoMenu = 128, // More than this value changes with it.
    };
    struct Field {
        std::function<std::optional<FieldValue>(const Object&)> get; // None: this object does not have it.
        std::function<void(Object&, const FieldValue&)> put;
        std::optional<FieldValue> plain; // Of a new object.
        int how = 0;
        float low = -FLT_MAX, high = FLT_MAX;
        bool mixed = false, fromPrefab = false, fromPlain = false;
        // Of a setting of the scene, in place of get and put.
        std::function<std::optional<FieldValue>(const Level&)> look;
        std::function<void(Level&, const FieldValue&)> change;
        std::optional<FieldValue> of(const Level& scene, int object) const {
            return look ? look(scene) : size_t(object) < scene.objects.size() ? get(scene.objects[size_t(object)]) : std::nullopt;
        }
    };
    std::optional<Field> fieldNow, fieldAsked;  // Between shared and fieldDone. With the menu.
    std::vector<Field> fieldsTyped;             // Those with "-" that got a value in this frame.
    const Object* fieldPrefab = nullptr;        // The primary as its prefab has it.
    bool fieldsOn = false, fieldAsking = false; // Whether the Inspector draws.
    template <class Get> static Field fieldOf(Get get, int how = 0) {
        using T = std::remove_cvref_t<decltype(get(std::declval<Object&>()))>;
        constexpr bool itself = std::is_same_v<T, bool> || std::is_same_v<T, float> || std::is_same_v<T, Vec3> || std::is_same_v<T, Color> || std::is_same_v<T, std::string>;
        using Kept = std::conditional_t<itself, T, int>;
        static const Object plain;
        return {[get](const Object& o) { return std::optional<FieldValue>(Kept(get(o))); }, [get](Object& o, const FieldValue& v) { get(o) = T(std::get<Kept>(v)); }, Kept(get(plain)), how};
    }
    // The same for a setting of the scene: call it before the item, and changed or fieldDone after it.
    template <class Get> void setting(Get get) {
        static const Level plain;
        settingOf([get](auto& scene) { return &get(scene); }, get(plain));
    }
    template <class Get> void lightSetting(size_t light, Get get, bool own = false) { // own: a new light has no usual value for it.
        static const Light plain;
        settingOf([light, get](auto& scene) { return light < scene.lights.size() ? &get(scene.lights[light]) : nullptr; }, get(plain));
        if (own && fieldNow)
            fieldNow->plain.reset(), fieldNow->fromPlain = false;
    }
    template <class Find, class T> void settingOf(Find find, const T& plain) {
        if (sim)
            return;
        using Kept = std::conditional_t<std::is_same_v<T, bool> || std::is_same_v<T, float> || std::is_same_v<T, Vec3> || std::is_same_v<T, Color>, T, int>;
        Field f;
        f.look = [find](const Level& scene) {
            auto* v = find(scene);
            return v ? std::optional<FieldValue>(Kept(*v)) : std::nullopt;
        };
        f.change = [find](Level& scene, const FieldValue& v) {
            if (auto* at = find(scene))
                *at = T(std::get<Kept>(v));
        };
        f.plain = Kept(plain);
        compareField(f);
        fieldNow = std::move(f);
    }
    template <class Get> bool shared(Get get, int how = 0) { return shared(fieldOf(get, how)); }
    template <class Get> bool sharedSound(Get get) { // Only objects with a sound have it.
        Field f = fieldOf([get](auto& o) -> auto& { return get(o.sound); });
        f.get = [inner = f.get](const Object& o) { return o.sound.file.empty() ? std::nullopt : inner(o); };
        return shared(std::move(f));
    }
    // A field of a component: read and write get the same one of each object, when it has it.
    bool sharedComponent(const Component& c, std::optional<FieldValue> plain, int how, std::function<FieldValue(const Component&)> read,
                         std::function<void(Component&, const FieldValue&)> write, float low = -FLT_MAX, float high = FLT_MAX) {
        if (!fieldsOn)
            return false;
        int nth = 0;
        for (auto& other : level.objects[selected].components) {
            if (&other == &c)
                break;
            nth += other.type == c.type;
        }
        auto find = [type = c.type, nth](auto& list) -> decltype(&list[0]) {
            int left = nth;
            for (auto& one : list)
                if (one.type == type && !left--)
                    return &one;
            return nullptr;
        };
        return shared(Field{[find, read](const Object& o) {
                                auto* one = find(o.components);
                                return one ? std::optional(read(*one)) : std::nullopt;
                            },
                            [find, write](Object& o, const FieldValue& v) {
                                if (auto* one = find(o.components))
                                    write(*one, v);
                            },
                            std::move(plain), how, low, high});
    }
    bool shared(Field f) {
        if (!fieldsOn)
            return false;
        compareField(f);
        if (f.mixed && !(f.how & fieldList))
            ui::PushItemFlag(ImGuiItemFlags_MixedValue, true);
        fieldNow = std::move(f);
        return fieldNow->mixed;
    }
    std::optional<FieldValue> prefabValue(const Field& f, const Object& o, const Object* file) const {
        if (!file || (f.how & fieldPlace && !o.prefab.empty()) || (f.how & fieldMaterial && !o.materialFile.empty() && o.materialFile == file->materialFile) ||
            (f.how & fieldPhysics && !o.physicsFile.empty() && o.physicsFile == file->physicsFile))
            return {};
        return f.get(*file);
    }
    void compareField(Field& f) const {
        if (f.look) {
            const auto now = f.look(level);
            f.fromPlain = now && f.plain && *f.plain != *now;
            return;
        }
        auto& o = level.objects[selected];
        const auto now = f.get(o);
        if (!now)
            return;
        if (!(f.how & fieldOwn) && selection.size() > 1)
            f.mixed = std::ranges::any_of(selection, [&](int i) {
                if (i == selected)
                    return false;
                const auto there = f.get(level.objects[i]);
                return there && *there != *now;
            });
        const auto file = prefabValue(f, o, fieldPrefab);
        f.fromPrefab = file && *file != *now, f.fromPlain = f.plain && *f.plain != *now;
    }
    void fieldDone() {
        if (!fieldNow)
            return;
        const Field f = std::move(*std::exchange(fieldNow, {}));
        if (f.mixed && !(f.how & fieldList))
            ui::PopItemFlag();
        if (f.mixed && ui::IsItemEdited())
            fieldsTyped.push_back(f);
        const ImRect item{ui::GetItemRectMin(), ui::GetItemRectMax()};
        if (f.mixed && f.get(level.objects[selected])->index() == 4) { // ImGui shows the color of the primary.
            const ImVec2 a{item.Max.x - ui::GetFrameHeight(), item.Min.y};
            ui::GetWindowDrawList()->AddRectFilled(a, item.Max, ui::GetColorU32(ImGuiCol_FrameBg), ui::GetStyle().FrameRounding);
            ui::GetWindowDrawList()->AddText({(a.x + item.Max.x - ui::CalcTextSize("-").x) / 2, a.y + ui::GetStyle().FramePadding.y}, ui::GetColorU32(ImGuiCol_TextDisabled), "-");
        }
        markField(f, item);
    }
    void markField(const Field& f, const ImRect& item) {
        const bool named = !(f.how & fieldPart) && rowLabel.Max.y > item.Min.y && rowLabel.Min.y < item.Max.y;
        if ((f.fromPrefab || (f.fromPlain && !(f.how & fieldOwn))) && !(f.how & fieldPart)) { // Every object has its own place.
            const float s = scaleFactor(), x = (named ? rowLabel.Min.x : item.Min.x) - 6 * s;
            auto* d = ui::GetWindowDrawList();
            const auto clip = ui::GetCurrentWindow()->ClipRect; // The mark is beside the rows, in the border.
            ui::PushClipRect({x, clip.Min.y}, clip.Max, false);
            d->AddRectFilled({x, item.Min.y + 2 * s}, {x + 3 * s, item.Max.y - 2 * s}, ui::GetColorU32(rgb(f.fromPrefab ? 0x63e1cf : 0x6f7d8f)), s);
            ui::PopClipRect();
        }
        const bool color = f.plain && f.plain->index() == 4; // Its item has a menu of its own.
        if (!(f.how & fieldNoMenu) && ui::IsMouseClicked(1) && ui::IsWindowHovered() &&
            ((!color && ui::IsMouseHoveringRect(item.Min, item.Max)) || (named && ui::IsMouseHoveringRect(rowLabel.Min, rowLabel.Max))))
            fieldAsked = f, fieldAsking = true;
    }
    static std::string fieldText(const FieldValue& v) { // Also for the clipboard.
        return std::visit([](auto& x) -> std::string {
            using T = std::remove_cvref_t<decltype(x)>;
            if constexpr (std::is_same_v<T, std::string>)
                return x;
            else if constexpr (std::is_same_v<T, bool>)
                return x ? "on" : "off";
            else if constexpr (std::is_same_v<T, Vec3>)
                return std::format("{}, {}, {}", x.x, x.y, x.z);
            else if constexpr (std::is_same_v<T, Color>)
            {
                if (std::max({x.r, x.g, x.b}) <= 1)
                    if (const unsigned hex = unsigned(std::lround(x.r * 255)) << 16 | unsigned(std::lround(x.g * 255)) << 8 | unsigned(std::lround(x.b * 255)); Color{hex} == x)
                        return std::format("#{:06x}", hex);
                return std::format("{}, {}, {}", x.r, x.g, x.b);
            } else
                return std::format("{}", x);
        }, v);
    }
    // The value in a text, of the same kind as like. None: it is no such value.
    static std::optional<FieldValue> fieldRead(std::string text, const FieldValue& like) {
        text.erase(0, std::min(text.find_first_not_of(" \t\r\n"), text.size()));
        text.erase(text.find_last_not_of(" \t\r\n") + 1);
        auto numbers = [&](size_t want) -> std::optional<std::vector<float>> {
            std::vector<float> all;
            const char *at = text.data(), *end = at + text.size();
            while (at < end) {
                float v;
                const auto [next, problem] = std::from_chars(at, end, v);
                if (problem != std::errc{} || !std::isfinite(v))
                    return {};
                all.push_back(v);
                for (at = next; at < end && (*at == ' ' || *at == ',');)
                    at++;
            }
            return all.size() == want ? std::optional(all) : std::nullopt;
        };
        if (like.index() == 5)
            return text;
        if (like.index() == 0)
            return text == "on" || text == "true" || text == "1" ? std::optional<FieldValue>(true) : text == "off" || text == "false" || text == "0" ? std::optional<FieldValue>(false) : std::nullopt;
        if (like.index() == 4)
            if (const auto rgb = readColor(text))
                return Color{*rgb};
        const auto n = numbers(like.index() >= 3 ? 3 : 1);
        if (!n)
            return {};
        switch (like.index()) {
        case 1: return (*n)[0] == std::round((*n)[0]) && std::abs((*n)[0]) < 1e6f ? std::optional<FieldValue>(int((*n)[0])) : std::nullopt;
        case 2: return (*n)[0];
        case 3: return Vec3{(*n)[0], (*n)[1], (*n)[2]};
        default: {
            Color c{0u};
            c.r = (*n)[0], c.g = (*n)[1], c.b = (*n)[2];
            return c;
        }
        }
    }
    // Gives the selected objects a value, in one undo step. value: for the object with this number. None: it stays as it is.
    void setField(const Field& f, const std::function<std::optional<FieldValue>(int)>& value) {
        attempt([&] {
            Level next = level;
            if (f.change) {
                if (auto v = value(selected))
                    f.change(next, *v);
                for (auto& l : next.lights)
                    l.inner = std::min(l.inner, l.outer);
            } else for (int i : f.how & fieldOwn ? std::vector{selected} : chosen())
                if (auto v = value(i); v && f.get(next.objects[i])) {
                    f.put(next.objects[i], *v);
                    next.objects[i].transform.scale = allowedScale(next.objects[i], next.objects[i].transform.scale);
                }
            next.validate();
            history(level);
            level = std::move(next);
            shareMaterials(); // Before another object can become the primary.
        });
    }
    void fieldMenu() {
        if (std::exchange(fieldAsking, false))
            ui::OpenPopup("Field menu");
        Menu menu("Field menu", Menu::Mouse);
        if (!menu)
            return;
        if (!fieldAsked || !fieldAsked->of(level, selected))
            return ui::CloseCurrentPopup();
        Field f = *fieldAsked;
        compareField(f);
        auto brief = [](const FieldValue& v) {
            auto text = fieldText(v);
            return text.empty() ? std::string("nothing") : text.size() > 40 ? text.substr(0, 37) + "..." : text;
        };
        const auto now = *f.of(level, selected);
        if (const auto file = f.look ? std::nullopt : prefabValue(f, level.objects[selected], fieldPrefab)) {
            if (ui::MenuItem("Reset to prefab", brief(*file).c_str(), false, f.fromPrefab || f.mixed))
                setField(f, [&](int i) { return prefabValue(f, level.objects[i], prefabPart(level, i)); });
            check.mark("field prefab");
        }
        if (f.plain) {
            if (ui::MenuItem("Reset to default", brief(*f.plain).c_str(), false, f.fromPlain || f.mixed))
                setField(f, [&](int) { return f.plain; });
            check.mark("field default");
        }
        if (now.index() == 4 && ui::BeginMenu("Warmth")) {
            for (auto [name, kelvin] : {std::pair{"Candle", 1900}, {"Light bulb", 2700}, {"Halogen lamp", 3200}, {"Fluorescent lamp", 4000}, {"Sun at noon", 5500}, {"Overcast sky", 6500}, {"Shade", 8000}, {"Blue sky", 10000}}) {
                if (ui::MenuItem(name, std::format("{} K", kelvin).c_str()))
                    setField(f, [&](int) { return FieldValue(warmth(float(kelvin))); });
                check.mark(name);
            }
            ui::EndMenu();
        }
        if (now.index() == 4)
            check.mark("field warmth");
        if (now.index() == 4 && ui::BeginMenu("Goes with it")) {
            const auto all = matching(std::get<4>(now));
            constexpr const char* names[]{"Opposite", "A third on", "A third back", "Next to it", "Next to it, back"};
            for (size_t k = 0; k < all.size(); k++) {
                const float side = ui::GetTextLineHeight();
                ui::ColorButton(names[k], {all[k].r, all[k].g, all[k].b, 1}, ImGuiColorEditFlags_NoTooltip, {side, side});
                ui::SameLine();
                if (ui::MenuItem(names[k]))
                    setField(f, [&](int) { return FieldValue(all[k]); });
                check.mark(names[k]);
            }
            ui::EndMenu();
        }
        if (now.index() == 4)
            check.mark("field matching");
        if (ui::MenuItem("Copy", brief(now).c_str(), false, !f.mixed))
            ui::SetClipboardText(fieldText(now).c_str());
        check.mark("field copy");
        if (ui::MenuItem("Paste")) {
            const char* text = ui::GetClipboardText();
            auto v = fieldRead(text ? text : "", now);
            const float number = !v ? 0 : v->index() == 1 ? float(std::get<int>(*v)) : v->index() == 2 ? std::get<float>(*v) : std::clamp(0.f, f.low, f.high);
            std::error_code ignored;
            if (!v || (f.how & fieldPath && !fs::is_regular_file(std::get<std::string>(*v), ignored)))
                message = "The clipboard has no value for this field";
            else if (!(number >= f.low && number <= f.high))
                message = std::format("This field takes {} to {}", f.low, f.high);
            else
                setField(f, [&](int) { return v; });
        }
        check.mark("field paste");
    }
