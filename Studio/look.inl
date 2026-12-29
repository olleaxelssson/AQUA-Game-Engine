    // How the editor looks: line icons, buttons, rows of the Inspector and section headers.
    ImFont* strong = nullptr; // A heavier copy of the text font, for names and headers.
    void addStrongFont() {
        auto* fonts = ui::GetIO().Fonts;
        ImFontConfig config;
        config.FontData = fonts->Sources[0].FontData;
        config.FontDataSize = fonts->Sources[0].FontDataSize;
        config.FontDataOwnedByAtlas = false;
        config.SizePixels = fonts->Sources[0].SizePixels;
        config.RasterizerMultiply = 1.9f;
        strong = fonts->AddFont(&config);
        for (auto* font : {fonts->Fonts[0], strong})
            addWindowsLetters(font, config.SizePixels);
    }
    static void icon(ImDrawList* d, ImVec2 centre, std::string_view name, ImU32 color, float size) {
        struct Step {
            char kind;
            ImVec2 p[3];
        };
        static const auto icons = [] {
            std::map<std::string_view, std::vector<Step>> all;
            for (auto& [name, path] : iconPaths)
                for (const char* at = path; *at;) {
                    if (*at == ' ') {
                        ++at;
                        continue;
                    }
                    Step step{*at++};
                    for (int i = 0; i < (step.kind == 'C' ? 3 : step.kind == 'Z' ? 0 : 1); i++) {
                        char* end;
                        step.p[i].x = std::strtof(at, &end);
                        step.p[i].y = std::strtof(end, &end);
                        at = end;
                    }
                    all[name].push_back(step);
                }
            return all;
        }();
        const float k = size / 16, width = std::max(1.f, 1.33f * k);
        auto at = [&](ImVec2 p) { return ImVec2{centre.x + (p.x - 8) * k, centre.y + (p.y - 8) * k}; };
        for (auto& [kind, p] : icons.at(name)) {
            if (kind == 'M' && !d->_Path.empty())
                d->PathStroke(color, width);
            if (kind == 'Z')
                d->PathStroke(color, width, ImDrawFlags_Closed);
            else if (kind == 'C')
                d->PathBezierCubicCurveTo(at(p[0]), at(p[1]), at(p[2]));
            else
                d->PathLineTo(at(p[0]));
        }
        if (!d->_Path.empty())
            d->PathStroke(color, width);
    }
    enum class Look { Flat, Filled, On, Primary, Danger };
    // A button with an icon before its text. "##name" shows the icon alone, so give it a tooltip.
    bool button(const std::string& label, std::string_view picture, Look look = Look::Flat, float wide = 0) {
        const float s = scaleFactor(), high = ui::GetFrameHeight(), gap = 6 * s;
        const bool bare = label.starts_with("##");
        const float text = bare ? 0 : ui::CalcTextSize(label.c_str()).x, inside = 16 * s + (bare ? 0 : gap + text);
        const unsigned back = look == Look::Primary ? 0x63e1cf : look == Look::On ? 0x215157 : 0x303b4b;
        ui::PushStyleColor(ImGuiCol_Button, look == Look::Flat ? ImVec4{} : rgb(back));
        ui::PushStyleColor(ImGuiCol_ButtonHovered, rgb(look == Look::Primary ? 0x94f4e3 : 0x385566));
        ui::PushStyleColor(ImGuiCol_ButtonActive, rgb(look == Look::Primary ? 0x48bfaf : 0x21696d));
        const bool hit = ui::Button((bare ? label : "##" + label).c_str(), {wide ? wide * s : bare ? high : inside + 16 * s, high});
        ui::PopStyleColor(3);
        const auto a = ui::GetItemRectMin(), b = ui::GetItemRectMax();
        const auto ink = ui::GetColorU32(rgb(look == Look::Primary ? 0x092527 : 0xe4eaf2));
        const float x = std::floor((a.x + b.x - inside) / 2), y = (a.y + b.y) / 2;
        icon(ui::GetWindowDrawList(), {x + 8 * s, y}, picture, ink, 16 * s);
        if (!bare)
            ui::GetWindowDrawList()->AddText({x + 16 * s + gap, std::floor(y - ui::GetTextLineHeight() / 2)}, ink, label.c_str());
        return hit;
    }
    static bool flatButton(const char* label) {
        ui::PushStyleColor(ImGuiCol_Button, ImVec4{});
        const bool hit = ui::Button(label);
        ui::PopStyleColor();
        return hit;
    }
    // One of some pages or tools: filled when it is chosen.
    static bool page(const char* label, bool on, ImVec4 off = {}) {
        ui::PushStyleColor(ImGuiCol_Button, on ? rgb(0x215157) : off);
        const bool hit = ui::Button(label);
        ui::PopStyleColor();
        return hit;
    }
    static bool choice(const char* label, bool on) { return page(label, on, rgb(0x303b4b)); }
    static float wideOf(const char* label, bool picture = false) { // Of a button.
        return ui::CalcTextSize(label).x + (picture ? 38 * ui::GetStyle().FontScaleMain : 2 * ui::GetStyle().FramePadding.x);
    }
    static float tickWide(const char* label) { return ui::CalcTextSize(label).x + ui::GetTextLineHeight() + 12 * ui::GetStyle().FontScaleMain; }
    // The next item goes in the row of the last one when it has room there.
    static bool flow(float wide) {
        const bool fits = ui::GetItemRectMax().x + ui::GetStyle().ItemSpacing.x + wide <= ui::GetCursorScreenPos().x + ui::GetContentRegionAvail().x;
        if (fits)
            ui::SameLine();
        return fits;
    }
    static void atRight(float wide) { // The same, at the right end.
        const float right = ui::GetCursorPosX() + ui::GetContentRegionAvail().x;
        if (flow(wide))
            ui::SetCursorPosX(right - wide);
    }
    void hint(const std::string& text, unsigned color = 0xa1afbf) const {
        ui::PushTextWrapPos(0);
        smallText(text.c_str(), color);
        ui::PopTextWrapPos();
    }
    static void tableHead() { // Small names without a box.
        ui::PushStyleColor(ImGuiCol_TableHeaderBg, ImVec4{});
        ui::PushStyleColor(ImGuiCol_Text, ui::GetStyleColorVec4(ImGuiCol_TextDisabled));
        ui::PushFont(nullptr, ui::GetStyle().FontSizeBase * 11 / 13);
        ui::TableHeadersRow();
        ui::PopFont();
        ui::PopStyleColor(2);
    }
    // The name of what a side panel shows, and a button that deletes it.
    bool headTrash(const char* name, bool can = true) {
        ui::AlignTextToFramePadding();
        ui::PushFont(strong, 0);
        ui::TextUnformatted(name);
        ui::PopFont();
        if (!can)
            return false;
        atRight(ui::GetFrameHeight());
        const bool hit = button("##delete", "trash");
        ui::SetItemTooltip("Delete");
        return hit;
    }
    // A row of a list. Put other items on it with rowItem.
    static bool listRow(const char* id, bool on, float high = 0) {
        high = high ? high : ui::GetFrameHeight();
        const auto a = ui::GetCursorScreenPos();
        ui::GetWindowDrawList()->AddRectFilled(a, {a.x + ui::GetContentRegionAvail().x, a.y + high}, ui::GetColorU32(ImGuiCol_FrameBg), ui::GetStyle().FrameRounding);
        ui::SetNextItemAllowOverlap();
        return ui::Selectable(id, on, ImGuiSelectableFlags(ImGuiSelectableFlags_NoPadWithHalfSpacing), {0, high});
    }
    static void rowItem(float x) { // From the left end of the row, or from the right one below 0.
        ui::SameLine(x < 0 ? ui::GetCursorPosX() + ui::GetContentRegionAvail().x + x : ui::GetCursorStartPos().x + x);
    }
    // A thin line between the groups of a bar.
    void barLine() {
        ui::SameLine(0, 6 * scaleFactor());
        const auto p = ui::GetCursorScreenPos();
        const float high = ui::GetFrameHeight(), inset = high * .18f;
        ui::GetWindowDrawList()->AddLine({p.x, p.y + inset}, {p.x, p.y + high - inset}, ui::GetColorU32(ImGuiCol_Button));
        ui::Dummy({1, high});
        ui::SameLine(0, 6 * scaleFactor());
    }
    bool searchBox(const char* id, const char* hint, char* text, size_t size, ImGuiInputTextFlags flags = 0, const char* picture = "search", ImGuiInputTextCallback call = nullptr) {
        const float s = scaleFactor();
        ui::PushStyleVar(ImGuiStyleVar_FramePadding, {28 * s, ui::GetStyle().FramePadding.y});
        const bool edited = ui::InputTextWithHint(id, hint, text, size, flags, call, this);
        ui::PopStyleVar();
        const auto a = ui::GetItemRectMin(), b = ui::GetItemRectMax();
        icon(ui::GetWindowDrawList(), {a.x + 15 * s, (a.y + b.y) / 2}, picture, ui::GetColorU32(ImGuiCol_Text), 14 * s);
        return edited;
    }
    // The search of the Inspector marks the rows with these words. Only while the Inspector draws.
    static inline std::string rowQuery;
    static inline int rowHits = 0, rowAim = 0; // rowAim: the one that Enter reached.
    static inline bool rowJump = false;
    char rowText[64]{};
    std::map<ImGuiID, bool> sectionsBefore; // Of the search, which opens them all.
    static void findRow(std::string_view name) {
        if (rowQuery.empty() || !matches(std::string(name), rowQuery.c_str()))
            return;
        const bool here = rowHits++ == rowAim;
        const auto p = ui::GetCursorScreenPos();
        ui::GetWindowDrawList()->AddRectFilled({p.x - 4, p.y}, {p.x + ui::GetContentRegionAvail().x + 4, p.y + ui::GetFrameHeight()}, ui::GetColorU32(rgb(here ? 0x21696d : 0x215157)), 3);
        if (here && rowJump)
            ui::SetScrollFromPosY(p.y - ui::GetWindowPos().y, .3f);
    }
    // A row of the Inspector: its name at the left, and the next item in the rest of the row.
    inline static ImRect rowLabel; // Of the last one.
    static void field(const char* name, float share = .37f) {
        const float left = ui::GetCursorStartPos().x, right = ui::GetCursorPosX() + ui::GetContentRegionAvail().x;
        const float column = std::floor(left + (right - left) * share);
        const auto p = ui::GetCursorScreenPos();
        findRow(name);
        ui::AlignTextToFramePadding();
        ui::PushClipRect(p, {p.x + column - ui::GetCursorPosX() - 4, p.y + ui::GetFrameHeight()}, true);
        ui::TextDisabled("%s", name);
        ui::PopClipRect();
        rowLabel = {p, {p.x + column - ui::GetCursorStartPos().x, p.y + ui::GetFrameHeight()}};
        ui::SameLine(column);
        ui::SetNextItemWidth(-1);
    }
    // A row of three numbers, each after the letter of its axis. first and each: before and after every number.
    static bool axes(const char* name, float* v, float speed, float low = 0, float high = 0, const char* format = "%.2f", const std::function<void(int)>& each = {}, const std::function<void(int)>& first = {}) {
        field(name);
        ui::PushID(name);
        bool edited = false;
        const float s = ui::GetStyle().FontScaleMain, letter = ui::CalcTextSize("X").x + 4 * s;
        const float width = std::floor((ui::GetContentRegionAvail().x - 2 * ui::GetStyle().ItemSpacing.x) / 3) - letter;
        ui::PushStyleVar(ImGuiStyleVar_FramePadding, {4 * s, ui::GetStyle().FramePadding.y});
        for (int i = 0; i < 3; i++) {
            if (i)
                ui::SameLine();
            ui::PushID(i);
            ui::AlignTextToFramePadding();
            ui::TextDisabled("%c", "XYZ"[i]);
            ui::SameLine(0, 4 * s);
            ui::SetNextItemWidth(width);
            if (first)
                first(i);
            edited |= ui::DragFloat("##value", v + i, speed, low, high, format, low < high ? ImGuiSliderFlags_AlwaysClamp : 0);
            if (each)
                each(i);
            ui::PopID();
        }
        ui::PopStyleVar();
        ui::PopID();
        return edited;
    }
    // "Name  %.2f m" becomes the name of the row and the format of its value.
    static const char* named(const char* format) {
        const char* gap = std::strstr(format, "  ");
        if (!gap)
            return format;
        field(std::string(format, gap).c_str());
        return gap + std::strspn(gap, " ");
    }
    static bool tick(const char* label, bool* on) {
        findRow(std::string_view(label, size_t(ui::FindRenderedTextEnd(label) - label)));
        const float s = ui::GetStyle().FontScaleMain, drop = std::floor((ui::GetFrameHeight() - ui::GetTextLineHeight() - 2 * s) / 2);
        auto& at = ui::GetCurrentWindow()->DC;
        const bool first = !at.IsSameLine;
        ui::SetCursorPosY(ui::GetCursorPosY() + drop);
        ui::PushStyleVar(ImGuiStyleVar_FramePadding, {3 * s, s});
        ui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 1);
        ui::PushStyleColor(ImGuiCol_CheckMark, rgb(0x092527));
        ui::PushStyleColor(ImGuiCol_Border, rgb(*on ? 0x63e1cf : 0x34404e));
        const bool edited = ui::Checkbox(label, on);
        if (first) // The next item of the row starts at the top of the row.
            at.CursorPosPrevLine.y -= drop;
        ui::PopStyleColor(2);
        ui::PopStyleVar(2);
        return edited;
    }
    // A line with a knob, and the number in a field beside it. Without room for both, a field that fills up to its value.
    static bool filled(const char* id, ImGuiDataType type, void* value, const void* low, const void* high, const char* format, ImGuiSliderFlags flags) {
        const char* numbers = named(format);
        const float s = ui::GetStyle().FontScaleMain, whole = ui::CalcItemWidth(), box = std::max(48 * s, ui::CalcTextSize(numberOf(type, high, numbers).c_str()).x + 10 * s), gap = 8 * s;
        if (whole - box - gap < 60 * s)
            return bar(id, type, value, low, high, numbers, flags);
        const bool typing = ui::TempInputIsActive(ui::GetID(id));
        const float end = ui::GetCursorScreenPos().x + whole - box - gap;
        ui::BeginGroup();
        ui::SetNextItemWidth(whole - box - gap);
        for (auto c : {ImGuiCol_FrameBg, ImGuiCol_FrameBgHovered, ImGuiCol_FrameBgActive, ImGuiCol_SliderGrab, ImGuiCol_SliderGrabActive, ImGuiCol_Text})
            ui::PushStyleColor(c, typing ? ui::GetStyleColorVec4(c) : ImVec4{});
        bool edited = ui::SliderScalar(id, type, value, low, high, numbers, flags);
        ui::PopStyleColor(6);
        if (!typing && ui::IsItemVisible()) {
            const auto a = ui::GetItemRectMin(), b = ui::GetItemRectMax();
            const bool lit = ui::IsItemHovered() || ui::IsItemActive();
            ImRect grab;
            ui::SliderBehavior({a, b}, 1, type, value, low, high, numbers, flags, &grab); // Item 1 is never active: only the place of the grab.
            const float knob = (lit ? 6 : 5) * s, y = std::floor((a.y + b.y) / 2), x = std::clamp((grab.Min.x + grab.Max.x) / 2, a.x + knob, b.x - knob);
            auto* d = ui::GetWindowDrawList();
            d->AddRectFilled({a.x, y - s}, {b.x, y + s}, ui::GetColorU32(rgb(0x10151c)), s);
            if (!(ui::GetCurrentContext()->CurrentItemFlags & ImGuiItemFlags_MixedValue)) {
                d->AddRectFilled({a.x, y - 1.5f * s}, {x, y + 1.5f * s}, ui::GetColorU32(rgb(0x63e1cf)), s);
                d->AddCircleFilled({x, y}, knob, ui::GetColorU32(rgb(0xa1afbf)));
            }
        }
        ui::SameLine(0, gap);
        ui::SetNextItemWidth(box);
        ui::PushStyleVar(ImGuiStyleVar_FramePadding, {5 * s, ui::GetStyle().FramePadding.y});
        ui::PushID(id);
        if (ui::InputScalar("##number", type, value, nullptr, nullptr, numbers)) {
            if (flags & ImGuiSliderFlags_ClampOnInput)
                ui::DataTypeClamp(type, value, low, high);
            edited = true;
        }
        ui::PopID();
        ui::PopStyleVar();
        ui::EndGroup();
        ui::GetCurrentContext()->LastItemData.Rect.Max.x = end; // A test or a lesson that uses the slider goes to its line, not to the number.
        return edited;
    }
    static std::string numberOf(ImGuiDataType type, const void* value, const char* format) {
        char text[64];
        ui::DataTypeFormatString(text, sizeof(text), type, value, format);
        return text;
    }
    static bool bar(const char* id, ImGuiDataType type, void* value, const void* low, const void* high, const char* format, ImGuiSliderFlags flags) {
        const bool typing = ui::TempInputIsActive(ui::GetID(id)) || ui::GetCurrentContext()->CurrentItemFlags & ImGuiItemFlags_MixedValue; // Then "-" is all there is to show.
        for (auto c : {ImGuiCol_SliderGrab, ImGuiCol_SliderGrabActive, ImGuiCol_Text})
            ui::PushStyleColor(c, c == ImGuiCol_Text && typing ? ui::GetStyleColorVec4(c) : ImVec4{});
        const bool edited = ui::SliderScalar(id, type, value, low, high, format, flags);
        ui::PopStyleColor(3);
        if (typing || !ui::IsItemVisible())
            return edited;
        const auto a = ui::GetItemRectMin(), b = ui::GetItemRectMax();
        const float round = ui::GetStyle().FrameRounding, edge = std::max(2.f, 3 * ui::GetStyle().FontScaleMain);
        ImRect grab;
        ui::SliderBehavior({a, b}, 1, type, value, low, high, format, flags, &grab); // Item 1 is never active: only the place of the grab.
        const float x = std::clamp((grab.Min.x + grab.Max.x) / 2, a.x, b.x - edge);
        auto* d = ui::GetWindowDrawList();
        d->AddRectFilled(a, {x + edge, b.y}, ui::GetColorU32(rgb(0x215157)), round);
        d->AddRectFilled({x, a.y}, {x + edge, b.y}, ui::GetColorU32(rgb(0x63e1cf)), round / 2);
        const auto text = numberOf(type, value, format);
        const float wide = ui::CalcTextSize(text.c_str()).x, gap = 8 * ui::GetStyle().FontScaleMain;
        float left = b.x - wide - gap;
        if (x + edge > left - gap / 2 && x < b.x - gap / 2) // The edge would go through the number.
            left = x - wide - gap;
        d->AddText({std::max(left, a.x + 6), a.y + ui::GetStyle().FramePadding.y}, ui::GetColorU32(ImGuiCol_Text), text.c_str());
        return edited;
    }
    static bool slider(const char* id, float* v, float low, float high, const char* format, ImGuiSliderFlags flags = 0) {
        return filled(id, ImGuiDataType_Float, v, &low, &high, format, flags);
    }
    static bool slider(const char* id, int* v, int low, int high, const char* format, ImGuiSliderFlags flags = 0) {
        return filled(id, ImGuiDataType_S32, v, &low, &high, format, flags);
    }
    static bool drag(const char* id, float* v, float speed, float low, float high, const char* format, ImGuiSliderFlags flags = 0) {
        format = named(format);
        return ui::DragFloat(id, v, speed, low, high, format, flags);
    }
    static void foldArrow(ImDrawList* d, ImVec2 at, bool open, ImU32 color, float s) {
        if (open)
            d->AddTriangleFilled({at.x - 4 * s, at.y - 2 * s}, {at.x + 4 * s, at.y - 2 * s}, {at.x, at.y + 2.5f * s}, color);
        else
            d->AddTriangleFilled({at.x - 2 * s, at.y - 4 * s}, {at.x + 2.5f * s, at.y}, {at.x - 2 * s, at.y + 4 * s}, color);
    }
    // Lists to choose from look like buttons, and fields to type in are dark.
    static bool beginCombo(const char* label, const char* shown, ImGuiComboFlags flags = 0) {
        ui::PushStyleColor(ImGuiCol_FrameBg, ui::GetStyleColorVec4(ImGuiCol_Button));
        const bool open = ui::BeginCombo(label, shown, flags);
        ui::PopStyleColor();
        return open;
    }
    template <class... A> static bool combo(const char* label, int* now, A... all) {
        ui::PushStyleColor(ImGuiCol_FrameBg, ui::GetStyleColorVec4(ImGuiCol_Button));
        const bool edited = ui::Combo(label, now, all...);
        ui::PopStyleColor();
        return edited;
    }
    // A header that folds what is below it, with a line above.
    bool section(const char* name, bool open = false, ImGuiTreeNodeFlags flags = 0) {
        const float s = scaleFactor();
        auto* d = ui::GetWindowDrawList();
        ui::SetCursorPosY(ui::GetCursorPosY() + 3 * s); // No item here: it would take the SetNextItemOpen of the caller.
        const auto p = ui::GetCursorScreenPos();
        d->AddLine({ui::GetWindowPos().x, p.y - 3 * s}, {ui::GetWindowPos().x + ui::GetWindowWidth(), p.y - 3 * s}, ui::GetColorU32(ImGuiCol_Border));
        for (auto c : {ImGuiCol_Header, ImGuiCol_HeaderHovered, ImGuiCol_HeaderActive, ImGuiCol_Text})
            ui::PushStyleColor(c, ImVec4{});
        if (const auto id = ui::GetID(name); !rowQuery.empty()) {
            sectionsBefore.try_emplace(id, ui::GetStateStorage()->GetInt(id, open) != 0);
            ui::SetNextItemOpen(true);
            findRow(name);
        } else if (auto it = sectionsBefore.find(id); it != sectionsBefore.end()) {
            ui::SetNextItemOpen(it->second);
            sectionsBefore.erase(it);
        }
        const bool shown = ui::CollapsingHeader(name, flags | (open ? ImGuiTreeNodeFlags_DefaultOpen : 0));
        ui::PopStyleColor(4);
        const float middle = p.y + ui::GetFrameHeight() / 2;
        const bool lit = shown || ui::IsItemHovered();
        foldArrow(d, {p.x + 6 * s, middle}, shown, ui::GetColorU32(rgb(lit ? 0xe4eaf2 : 0xa1afbf)), s);
        d->AddText(strong, ui::GetFontSize(), {p.x + 20 * s, std::floor(middle - ui::GetTextLineHeight() / 2)}, ui::GetColorU32(ImGuiCol_Text), name, ui::FindRenderedTextEnd(name));
        return shown;
    }
    // The button at the right end of a section header.
    bool moreButton(const char* id, float right) {
        ui::SameLine(right - ui::GetFrameHeight());
        return button(id, "more");
    }
    // A menu: while (it) shows, its rows have the space of the design. Put its items in "if (Menu menu(...); menu)".
    struct Menu {
        enum Place { Below, Mouse, Inside }; // Below the item before it, at the mouse, or an item of another menu.
        bool open;
        Menu(const char* id, Place place = Below, float wide = 220) {
            const float s = ui::GetStyle().FontScaleMain;
            if (place == Below && ui::IsPopupOpen(id)) {
                auto& g = *ui::GetCurrentContext();
                g.OpenPopupStack[g.BeginPopupStack.Size].OpenPopupPos = {ui::GetItemRectMin().x, ui::GetItemRectMax().y + 3 * s};
            }
            ui::SetNextWindowSizeConstraints({wide * s, 0}, {FLT_MAX, FLT_MAX});
            ui::PushStyleVar(ImGuiStyleVar_WindowPadding, {14 * s, 10 * s});
            open = place == Inside ? ui::BeginMenu(id) : ui::BeginPopup(id);
            ui::PopStyleVar();
            if (open)
                ui::PushStyleVar(ImGuiStyleVar_ItemSpacing, {8 * s, 10.8f * s});
            inside = place == Inside;
        }
        Menu(const Menu&) = delete;
        ~Menu() {
            if (!open)
                return;
            ui::PopStyleVar();
            inside ? ui::EndMenu() : ui::EndPopup();
        }
        explicit operator bool() const { return open; }
    private:
        bool inside;
    };
    // An item that removes something.
    static bool dangerItem(const char* label, const char* key = nullptr) {
        ui::PushStyleColor(ImGuiCol_Text, rgb(0xff7066));
        const bool hit = ui::MenuItem(label, key);
        ui::PopStyleColor();
        return hit;
    }
    // For a title bar of 35 pixels. Whole pixels: a part of one would show a scrollbar.
    static ImVec2 titlePadding(float s) { return {12 * s, (std::floor(35 * s) - ui::GetFontSize()) / 2}; }
    struct Answer {
        const char *label, *mark; // mark: for the UI test.
        Look look = Look::Flat;
        bool off = false;
    };
    // A box that must be answered. The X answers as Cancel does.
    struct Dialog {
        bool open, cancelled = false;
        Dialog(const char* name, ImFont* font, float wide = 400, bool canCancel = true) {
            const float s = ui::GetStyle().FontScaleMain;
            const auto* view = ui::GetMainViewport();
            wide = std::min(wide * s, view->Size.x - 16);
            ui::SetNextWindowPos(view->GetCenter(), ImGuiCond_Always, {.5f, .5f});
            ui::SetNextWindowSizeConstraints({wide, 0}, {wide, view->Size.y - 16});
            ui::PushStyleVar(ImGuiStyleVar_WindowPadding, {14 * s, 14 * s});
            ui::PushStyleVar(ImGuiStyleVar_FramePadding, titlePadding(s));
            ui::PushStyleColor(ImGuiCol_PopupBg, rgb(0x191f28));
            ui::PushFont(font, 0);
            bool keep = true;
            open = ui::BeginPopupModal(name, canCancel ? &keep : nullptr, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoMove);
            ui::PopFont();
            ui::PopStyleColor();
            ui::PopStyleVar(2);
            cancelled = !keep;
        }
        Dialog(const Dialog&) = delete;
        ~Dialog() {
            if (open)
                ui::EndPopup();
        }
        explicit operator bool() const { return open; }
        // The buttons at the right end. Returns the number of the pressed one, or -1. Esc presses Cancel.
        int answers(Studio& studio, std::initializer_list<Answer> all) const {
            const auto& style = ui::GetStyle();
            float wide = -style.ItemSpacing.x;
            for (auto& a : all)
                wide += ui::CalcTextSize(a.label).x + 2 * style.FramePadding.x + style.ItemSpacing.x;
            ui::SetCursorPosX(std::max(style.WindowPadding.x, ui::GetCursorPosX() + ui::GetContentRegionAvail().x - wide)); // Also after a text that is too long.
            int hit = -1, i = 0;
            for (auto& a : all) {
                if (i)
                    ui::SameLine();
                ui::BeginDisabled(a.off);
                if (a.look == Look::Danger) {
                    ui::PushStyleColor(ImGuiCol_Button, rgb(0xa8323e));
                    ui::PushStyleColor(ImGuiCol_ButtonHovered, rgb(0xc4434f));
                    ui::PushStyleColor(ImGuiCol_ButtonActive, rgb(0x8c2833));
                }
                if (a.look == Look::Primary ? primary(a.label) : a.look == Look::Flat ? flatButton(a.label) : ui::Button(a.label))
                    hit = i;
                if (a.look == Look::Danger)
                    ui::PopStyleColor(3);
                ui::EndDisabled();
                studio.check.mark(a.mark);
                if (!std::strcmp(a.label, "Cancel") && ui::IsKeyPressed(ImGuiKey_Escape, false))
                    hit = i;
                i++;
            }
            return hit;
        }
    };
