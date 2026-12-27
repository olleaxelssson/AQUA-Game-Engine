    // Help: the guides of the folder Docs, with search and links. It knows the part of Markdown that they use.
    bool helpOpen = false;
    struct HelpWord {
        std::string text, link;
        bool bold = false, code = false, space = false; // space: before it.
    };
    struct HelpBlock {
        enum Kind { Text, Head, Item, Row, Code } kind = Text;
        int level = 0; // Of a heading, or how far an item is to the right.
        std::string mark; // Before an item.
        std::vector<std::vector<HelpWord>> cells;
        std::string plain;
        float high = 0; // As drawn last, for the parts that are out of sight.
    };
    struct HelpPage {
        std::string title, file;
        std::vector<HelpBlock> blocks;
    };
    static constexpr const char* helpFiles[]{"Studio-tools", "Components", "Terrain", "Effects", "Sound", "Input", "Export", "Packages", "LowPoly", "Textures", "Distance-detail", "Aqua-files", "Studio-developer", "Studio", "Editor-UI"};
    std::vector<HelpPage> helpPages;
    int helpPage = 0, helpGoTo = -1, helpLit = -1; // The block to show, and the one that stays marked.
    float helpWide = 0;
    char helpQuery[64]{};
    static std::vector<HelpWord> helpWords(std::string_view s) {
        std::vector<HelpWord> out;
        bool bold = false, code = false, space = false;
        std::string now, link;
        auto flush = [&] {
            if (!now.empty())
                out.push_back({std::exchange(now, {}), link, bold, code, std::exchange(space, false)});
        };
        for (size_t i = 0; i < s.size(); i++) {
            if (s[i] == '`')
                flush(), code = !code;
            else if (!code && s.substr(i).starts_with("**"))
                flush(), bold = !bold, i++;
            else if (!code && s[i] == '[' && link.empty()) {
                const auto mid = s.find("](", i), end = mid == s.npos ? mid : s.find(')', mid);
                if (end == s.npos) {
                    now += s[i];
                    continue;
                }
                flush();
                for (auto& w : helpWords(s.substr(i + 1, mid - i - 1)))
                    w.link = std::string(s.substr(mid + 2, end - mid - 2)), w.space |= std::exchange(space, false), out.push_back(w);
                i = end;
            } else if (s[i] == ' ')
                flush(), space = true;
            else
                now += s[i];
        }
        flush();
        return out;
    }
    static HelpPage readHelp(const fs::path& path) {
        HelpPage page{path.stem().string(), path.filename().string()};
        std::istringstream in(readText(path));
        bool code = false, more = false; // more: the next line goes on with this paragraph.
        auto put = [&](HelpBlock b) {
            for (auto& cell : b.cells)
                for (auto& w : cell)
                    b.plain += (w.space || b.plain.empty() ? " " : "") + w.text;
            page.blocks.push_back(std::move(b));
        };
        for (std::string line; std::getline(in, line);) {
            if (line.ends_with('\r'))
                line.pop_back();
            const size_t from = line.find_first_not_of(' ');
            const auto rest = from == line.npos ? std::string() : line.substr(from);
            if (rest.starts_with("```")) {
                code = !code, more = false;
                continue;
            }
            if (code) {
                HelpBlock b{HelpBlock::Code};
                b.cells = {{{line.empty() ? " " : line, "", false, true}}};
                put(std::move(b));
            } else if (rest.empty())
                more = false;
            else if (rest[0] == '#') {
                const int depth = int(rest.find_first_not_of('#'));
                HelpBlock b{HelpBlock::Head, depth};
                b.cells = {helpWords(rest.substr(size_t(depth)))};
                if (depth == 1 && page.blocks.empty())
                    page.title = rest.substr(2);
                put(std::move(b));
                more = false;
            } else if (rest[0] == '|') {
                HelpBlock b{HelpBlock::Row};
                std::string cell;
                bool quoted = false;
                for (size_t i = 1; i < rest.size(); i++) {
                    quoted ^= rest[i] == '`';
                    if (rest[i] == '|' && !quoted)
                        b.cells.push_back(helpWords(std::exchange(cell, {})));
                    else
                        cell += rest[i];
                }
                if (rest.find_first_not_of("|-: ") != rest.npos)
                    put(std::move(b));
                more = false;
            } else {
                const size_t digits = rest.find_first_not_of("0123456789");
                const bool dot = rest.starts_with("- "), count = digits && digits != rest.npos && rest.substr(digits).starts_with(". ");
                if (!dot && !count && more) { // The same paragraph.
                    auto words = helpWords(rest);
                    if (!words.empty())
                        words[0].space = true;
                    for (auto& w : words)
                        page.blocks.back().plain += (w.space ? " " : "") + w.text, page.blocks.back().cells[0].push_back(w);
                    continue;
                }
                HelpBlock b{dot || count ? HelpBlock::Item : HelpBlock::Text, int(from / 2)};
                b.mark = count ? rest.substr(0, digits + 1) : dot ? "\xE2\x80\xA2" : "";
                b.cells = {helpWords(rest.substr(dot ? 2 : count ? digits + 2 : 0))};
                put(std::move(b));
                more = true;
            }
        }
        return page;
    }
    void loadHelp() {
        if (!helpPages.empty())
            return;
        std::error_code ec;
        for (auto* name : helpFiles)
            if (auto path = engineRoot / "Docs" / (std::string(name) + ".md"); fs::exists(path, ec))
                helpPages.push_back(readHelp(path));
    }
    void openHelp(const std::string& words, const std::string& file = {}) { // At the first place with these words: a row of a table or a heading that begins with them wins.
        loadHelp();
        helpOpen = true;
        for (bool begins : {true, false})
            for (int p = 0; p < int(helpPages.size()); p++)
                for (int b = 0; b < int(helpPages[size_t(p)].blocks.size()); b++) {
                    auto& block = helpPages[size_t(p)].blocks[size_t(b)];
                    if ((!file.empty() && helpPages[size_t(p)].file != file) || (begins && block.kind != HelpBlock::Row && block.kind != HelpBlock::Head))
                        continue;
                    if (begins ? block.plain.starts_with(" " + words) : matches(block.plain, words.c_str())) {
                        helpPage = p, helpGoTo = helpLit = b, helpQuery[0] = 0;
                        return;
                    }
                }
    }
    void followHelp(const std::string& link) {
        if (link.starts_with("http"))
            return void(ShellExecuteA(nullptr, "open", link.c_str(), nullptr, nullptr, SW_SHOWNORMAL));
        const auto hash = link.find('#');
        const auto file = fs::path(link.substr(0, hash)).filename().string();
        for (int p = 0; p < int(helpPages.size()); p++) {
            if (file.empty() ? p != helpPage : helpPages[size_t(p)].file != file)
                continue;
            helpPage = p, helpGoTo = 0, helpLit = -1;
            auto& blocks = helpPages[size_t(p)].blocks;
            for (int b = 0; hash != link.npos && b < int(blocks.size()); b++) {
                std::string id;
                for (char c : blocks[size_t(b)].plain.substr(blocks[size_t(b)].plain.empty() ? 0 : 1))
                    if (std::isalnum(uint8_t(c)) || c == ' ' || c == '-')
                        id += c == ' ' ? '-' : char(std::tolower(uint8_t(c)));
                if (blocks[size_t(b)].kind == HelpBlock::Head && id == link.substr(hash + 1))
                    helpGoTo = helpLit = b;
            }
            return;
        }
        message = "Help does not have " + link;
    }
    void helpFlow(const std::vector<HelpWord>& words, float left, float right, bool head, std::string& clicked) { // Words from left to right, in window units.
        const float gap = ui::CalcTextSize(" ").x, high = ui::GetTextLineHeightWithSpacing(), s = scaleFactor();
        auto p = ui::GetCursorScreenPos();
        const float x0 = ui::GetWindowPos().x + left, x1 = ui::GetWindowPos().x + right;
        p.x = x0;
        auto* d = ui::GetWindowDrawList();
        for (auto& w : words) {
            ui::PushFont(w.bold || head ? strong : nullptr, 0);
            const float wide = ui::CalcTextSize(w.text.c_str()).x;
            if (w.space && p.x > x0)
                p.x += gap;
            if (p.x + wide > x1 && p.x > x0)
                p = {x0, p.y + high};
            const ImVec2 b{p.x + wide, p.y + ui::GetTextLineHeight()};
            const bool over = !w.link.empty() && ui::IsWindowHovered() && ui::IsMouseHoveringRect(p, b);
            if (w.code)
                d->AddRectFilled({p.x - 2 * s, p.y}, {b.x + 2 * s, b.y}, ui::GetColorU32(ImGuiCol_FrameBg), 3 * s);
            d->AddText(p, ui::GetColorU32(!w.link.empty() || head ? rgb(0x63e1cf) : w.code ? rgb(0xffcb76) : ui::GetStyleColorVec4(ImGuiCol_Text)), w.text.c_str());
            if (over) {
                d->AddLine({p.x, b.y}, b, ui::GetColorU32(rgb(0x63e1cf)));
                ui::SetMouseCursor(ImGuiMouseCursor_Hand);
                if (ui::IsMouseReleased(0))
                    clicked = w.link;
            }
            p.x = b.x;
            ui::PopFont();
        }
        ui::SetCursorScreenPos({ui::GetWindowPos().x + left, p.y + high});
    }
    void helpPanel() {
        if (!helpOpen)
            return;
        loadHelp();
        const float s = scaleFactor();
        ui::SetNextWindowSize({760 * s, 560 * s}, ImGuiCond_FirstUseEver);
        ui::SetNextWindowPos(ui::GetMainViewport()->GetCenter(), ImGuiCond_FirstUseEver, {.5f, .5f});
        if (!ui::Begin("Help", &helpOpen, ImGuiWindowFlags_NoCollapse))
            return ui::End();
        if (helpPages.empty()) {
            ui::TextWrapped("The guides are not here. They are in the folder Docs, beside AQUA.");
            return ui::End();
        }
        helpPage = std::clamp(helpPage, 0, int(helpPages.size()) - 1);
        ui::BeginChild("Guides", {210 * s, 0});
        ui::SetNextItemWidth(-1);
        searchBox("##help", "Search all guides", helpQuery, sizeof(helpQuery));
        check.mark("find help");
        ui::BeginChild("Places");
        if (std::strlen(helpQuery) > 1) {
            int found = 0;
            for (int p = 0; p < int(helpPages.size()) && found < 100; p++) {
                std::string head;
                for (int b = 0; b < int(helpPages[size_t(p)].blocks.size()) && found < 100; b++) {
                    auto& block = helpPages[size_t(p)].blocks[size_t(b)];
                    if (block.kind == HelpBlock::Head)
                        head = block.plain;
                    if (!matches(block.plain, helpQuery))
                        continue;
                    ui::PushID(found++);
                    const auto top = ui::GetCursorPos();
                    if (ui::Selectable("##place", helpPage == p && helpLit == b, 0, {0, 2 * ui::GetTextLineHeight()}))
                        helpPage = p, helpGoTo = helpLit = b;
                    check.mark("help " + std::to_string(found));
                    const auto after = ui::GetCursorPos();
                    ui::SetCursorPos(top);
                    ui::TextUnformatted((block.kind == HelpBlock::Head || block.kind == HelpBlock::Row ? block.plain.substr(0, 60) : head).c_str());
                    ui::SetCursorPos({top.x + 6 * s, top.y + ui::GetTextLineHeight()});
                    smallText(helpPages[size_t(p)].title.c_str());
                    ui::SetCursorPos(after);
                    ui::PopID();
                }
            }
            if (!found)
                ui::TextDisabled("Nothing found");
        } else
            for (int p = 0; p < int(helpPages.size()); p++) {
                if (ui::Selectable(helpPages[size_t(p)].title.c_str(), helpPage == p))
                    helpPage = p, helpGoTo = 0, helpLit = -1;
                if (helpPage == p)
                    for (int b = 0; b < int(helpPages[size_t(p)].blocks.size()); b++)
                        if (auto& block = helpPages[size_t(p)].blocks[size_t(b)]; block.kind == HelpBlock::Head && block.level == 2) {
                            ui::PushID(b);
                            ui::Indent(12 * s);
                            ui::PushStyleColor(ImGuiCol_Text, ui::GetStyleColorVec4(ImGuiCol_TextDisabled));
                            if (ui::Selectable(block.plain.c_str() + 1))
                                helpGoTo = helpLit = b;
                            ui::PopStyleColor();
                            ui::Unindent(12 * s);
                            ui::PopID();
                        }
            }
        ui::EndChild();
        ui::EndChild();
        ui::SameLine();
        ui::PushStyleVar(ImGuiStyleVar_WindowPadding, {14 * s, 6 * s});
        ui::BeginChild("Guide", {}, ImGuiChildFlags_AlwaysUseWindowPadding);
        ui::PopStyleVar();
        auto& blocks = helpPages[size_t(helpPage)].blocks;
        const float left = ui::GetCursorPosX(), wide = left + ui::GetContentRegionAvail().x;
        if (std::exchange(helpWide, wide) != wide)
            for (auto& page : helpPages)
                for (auto& b : page.blocks)
                    b.high = 0;
        std::string clicked;
        const bool goes = helpGoTo >= 0;
        for (int i = 0; i < int(blocks.size()); i++) {
            auto& b = blocks[size_t(i)];
            if (b.kind == HelpBlock::Head)
                ui::Dummy({0, (b.level > 2 ? 2 : 8) * s});
            const auto top = ui::GetCursorScreenPos();
            if (helpGoTo == i)
                ui::SetScrollFromPosY(top.y - ui::GetWindowPos().y, 0);
            if (b.high > 0 && !goes && !ui::IsRectVisible(top, {top.x + wide, top.y + b.high})) {
                ui::Dummy({1, std::max(0.f, b.high - ui::GetStyle().ItemSpacing.y)});
                continue;
            }
            if (helpLit == i && b.high > 0)
                ui::GetWindowDrawList()->AddRectFilled({top.x - 8 * s, top.y - 2 * s}, {ui::GetWindowPos().x + wide, top.y + b.high - 2 * s}, ui::GetColorU32(rgb(0x215157)), 3 * s);
            if (b.kind == HelpBlock::Head)
                ui::PushFont(strong, ui::GetStyle().FontSizeBase * (b.level == 1 ? 1.5f : b.level == 2 ? 1.2f : 1.f));
            if (b.kind == HelpBlock::Row) {
                const size_t n = b.cells.size();
                float bottom = top.y;
                for (size_t c = 0; c < n; c++) { // The names at the left are short.
                    const float share = n == 1 ? 1 : n == 2 ? (c ? .72f : .28f) : c ? .8f / float(n - 1) : .2f, from = n == 1 ? 0 : n == 2 ? (c ? .28f : 0) : c ? .2f + share * float(c - 1) : 0;
                    ui::SetCursorScreenPos(top);
                    helpFlow(b.cells[c], left + (wide - left) * from, left + (wide - left) * (from + share) - 8 * s, false, clicked);
                    bottom = std::max(bottom, ui::GetCursorScreenPos().y);
                }
                ui::GetWindowDrawList()->AddLine({top.x, bottom}, {ui::GetWindowPos().x + wide, bottom}, ui::GetColorU32(ImGuiCol_Border));
                ui::SetCursorScreenPos({top.x, bottom + 4 * s});
            } else {
                const float in = b.kind == HelpBlock::Item ? left + float(b.level * 8 + 22) * s : left + float(b.level * 8) * s;
                if (b.kind == HelpBlock::Item)
                    ui::GetWindowDrawList()->AddText({ui::GetWindowPos().x + in - 18 * s, top.y}, ui::GetColorU32(ImGuiCol_TextDisabled), b.mark.c_str());
                helpFlow(b.cells[0], in, wide, b.kind == HelpBlock::Head, clicked);
                ui::SetCursorScreenPos({top.x, ui::GetCursorScreenPos().y + (b.kind == HelpBlock::Code ? 0 : 3 * s)});
            }
            if (b.kind == HelpBlock::Head)
                ui::PopFont();
            b.high = ui::GetCursorScreenPos().y - top.y;
        }
        ui::Dummy({1, 1});
        if (goes)
            helpGoTo = -1;
        ui::EndChild();
        ui::End();
        if (!clicked.empty())
            followHelp(clicked);
    }
