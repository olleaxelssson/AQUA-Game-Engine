#include <engine/interface.hpp>
#include <engine/words.hpp>
#include <algorithm>
#include <cmath>
#include <format>
#include <map>
#include <set>
namespace engine {
static constexpr const char* kinds[]{"Canvas", "Image", "Text", "Button", "Slider", "Toggle", "Entry", "ProgressBar", "Crosshair", "RadialMeter"};
std::optional<Control::Kind> controlKind(const std::string& name) {
    auto it = std::find(std::begin(kinds), std::end(kinds), name);
    return it == std::end(kinds) ? std::nullopt : std::optional(Control::Kind(it - std::begin(kinds)));
}
Control::Control(const Component& full) : kind(*controlKind(full.type)), settings(full) {
    if (kind == Kind::Canvas)
        open = of("channel") == 0 && of("key") == 0;
    if (kind == Kind::Slider)
        value = std::clamp(of("value"), std::min(of("low"), of("high")), std::max(of("low"), of("high")));
    if (kind == Kind::Toggle)
        value = of("on");
}
std::vector<std::pair<size_t, Control>> controlsOf(const Level& level) {
    std::vector<std::pair<size_t, Control>> out;
    for (size_t i = 0; i < level.objects.size(); i++)
        for (auto& c : level.objects[i].components)
            if (controlKind(c.type)) {
                auto full = c;
                for (auto& f : findComponent(c.type)->fields)
                    full.values[f.name] = std::clamp(c.values.contains(f.name) ? c.values.at(f.name) : f.value, f.low, f.high);
                out.emplace_back(i, Control(full));
            }
    return out;
}
bool hasSlider(const Level& level, const std::string& name) {
    return std::any_of(level.objects.begin(), level.objects.end(), [&](auto& o) {
        return std::any_of(o.components.begin(), o.components.end(), [&](auto& c) { return c.type == "Slider" && c.text == name; });
    });
}
static size_t lettersIn(const std::string& s) {
    return size_t(std::count_if(s.begin(), s.end(), [](char c) { return (c & 0xc0) != 0x80; }));
}
std::vector<std::pair<size_t, Control*>> loadingScreen(std::vector<std::pair<size_t, Control*>> all, const std::function<int(size_t)>& parent) {
    std::set<int> screens;
    for (auto& [i, c] : all)
        if (c->kind == Control::Kind::Canvas && c->of("loading") > 0)
            screens.insert(int(i)), c->open = true, c->seen = 1;
    std::erase_if(all, [&](auto& one) {
        int at = one.second->loose ? -1 : int(one.first);
        while (at >= 0 && !screens.contains(at))
            at = parent(size_t(at));
        return at < 0;
    });
    return all;
}
std::string keptWords(const std::map<std::string, float>& kept, const std::string& name) {
    std::string out;
    for (int i = 0;; i++) {
        auto it = kept.find(name + "." + std::to_string(i));
        const auto c = it == kept.end() || !(it->second >= 1 && it->second < 0x110000) ? 0u : uint32_t(it->second);
        if (!c)
            return out;
        constexpr uint32_t lead[]{0, 0xc0, 0xe0, 0xf0};
        const int more = c < 0x80 ? 0 : c < 0x800 ? 1 : c < 0x10000 ? 2 : 3;
        out += char(lead[more] | (c >> 6 * more));
        for (int k = more - 1; k >= 0; k--)
            out += char(0x80 | (c >> 6 * k & 0x3f));
    }
}
std::string fillText(const std::string& text, const std::map<std::string, float>& kept) {
    std::string out;
    for (size_t at = 0; at < text.size();) {
        auto end = text[at] == '{' ? text.find('}', at) : text.npos;
        if (end == text.npos) {
            out += text[at++];
            continue;
        }
        auto name = text.substr(at + 1, end - at - 1);
        if (const auto bar = name.find('|'); bar != name.npos) { // One of these words, by the number.
            auto forms = name.substr(bar + 1);
            name.resize(bar);
            const auto sign = name.find('@');
            const auto code = sign == name.npos ? std::string() : name.substr(sign + 1);
            name.resize(std::min(sign, bar));
            const bool place = name.ends_with('#'); // {place#|st|nd|rd|th}
            if (place)
                name.pop_back();
            const auto it = kept.find(name); // As the text shows it.
            for (auto n = pluralOf(code, it == kept.end() ? 0 : std::round(double(it->second) * 100) / 100, place); n && forms.find('|') != forms.npos; n--)
                forms.erase(0, forms.find('|') + 1);
            out += forms.substr(0, forms.find('|')), at = end + 1;
            continue;
        }
        const bool percent = name.ends_with('%');
        if (percent)
            name.pop_back();
        if (kept.contains(name + ".0")) {
            out += keptWords(kept, name), at = end + 1;
            continue;
        }
        auto it = kept.find(name);
        const float v = it == kept.end() ? 0 : it->second;
        out += percent ? std::format("{:.0f}%", v * 100) : std::format("{:g}", std::round(double(v) * 100) / 100);
        at = end + 1;
    }
    return out;
}
// From GlistEngine, gGUIBBCodeParser::parse and parseColor, MIT-style, (c) 2014 Nitra Games Ltd. See Docs/Borrowed-code.md.
// Changed: only the mark for a color.
static std::string trimmed(const std::string& s) {
    const auto from = s.find_first_not_of(" \t");
    return from == s.npos ? "" : s.substr(from, s.find_last_not_of(" \t") - from + 1);
}
static bool parseColor(const std::string& value, Color& color, float& opacity) {
    if (value.empty())
        return false;
    if (value[0] == '#') { // #RGB, #RGBA, #RRGGBB, #RRGGBBAA
        const auto hex = value.substr(1);
        const bool one = hex.size() == 3 || hex.size() == 4;
        if ((!one && hex.size() != 6 && hex.size() != 8) || hex.find_first_not_of("0123456789abcdef") != hex.npos)
            return false;
        auto part = [&](size_t i) { return float(one ? std::stoi(hex.substr(i, 1), nullptr, 16) * 17 : std::stoi(hex.substr(i * 2, 2), nullptr, 16)) / 255.f; };
        color = {part(0), part(1), part(2)}, opacity = hex.size() % 4 ? 1 : part(3);
        return true;
    }
    static const std::map<std::string, Color> named{
        {"red", {1, 0, 0}}, {"green", {0, .50196f, 0}}, {"lime", {0, 1, 0}}, {"blue", {0, 0, 1}}, {"cyan", {0, 1, 1}}, {"aqua", {0, 1, 1}}, {"magenta", {1, 0, 1}},
        {"yellow", {1, 1, 0}}, {"black", {0, 0, 0}}, {"white", {1, 1, 1}}, {"gray", {.5f, .5f, .5f}}, {"grey", {.5f, .5f, .5f}}, {"orange", {1, .5f, 0}},
        {"pink", {1, .69f, .773f}}, {"violet", {.5f, 0, 1}}, {"purple", {.50196f, 0, .50196f}}, {"brown", {.647f, .165f, .165f}}, {"gold", {1, .843f, 0}},
        {"silver", {.753f, .753f, .753f}}, {"navy", {0, 0, .50196f}}, {"teal", {0, .50196f, .50196f}}, {"maroon", {.50196f, 0, 0}}, {"olive", {.50196f, .50196f, 0}}};
    const auto it = named.find(value);
    if (it == named.end())
        return false;
    color = it->second, opacity = 1;
    return true;
}
std::string readMarks(const std::string& text, std::vector<ColoredWords>* colored) {
    std::string out;
    std::vector<ColoredWords> open; // The last one counts.
    auto add = [&](const std::string& words) {
        if (words.empty())
            return;
        const size_t from = out.size();
        out += words;
        if (!colored || open.empty())
            return;
        auto now = open.back();
        now.from = from, now.to = out.size();
        colored->push_back(now);
    };
    for (size_t at = 0; at < text.size();) {
        const auto begin = text.find('[', at);
        add(text.substr(at, begin == text.npos ? begin : begin - at));
        if (begin == text.npos)
            break;
        const auto end = text.find_first_of("[]\n\r", begin + 1);
        if (end == text.npos || text[end] != ']') {
            add("["), at = begin + 1;
            continue;
        }
        auto mark = text.substr(begin + 1, end - begin - 1);
        std::ranges::transform(mark, mark.begin(), [](unsigned char c) { return char(std::tolower(c)); });
        ColoredWords next{};
        if (const auto is = mark.find('='); is != mark.npos && trimmed(mark.substr(0, is)) == "color" && parseColor(trimmed(mark.substr(is + 1)), next.color, next.opacity))
            open.push_back(next);
        else if (trimmed(mark) == "/color" && !open.empty())
            open.pop_back();
        else
            add(text.substr(begin, end - begin + 1));
        at = end + 1;
    }
    return out;
}
size_t Interface::focused() const {
    for (auto& p : shown)
        if (focus && p.control == focus)
            return p.object;
    return SIZE_MAX;
}
static std::string textOf(const Control& c, const std::map<std::string, float>& kept) { return readMarks(fillText(c.said.empty() ? c.settings.text : c.said, kept)); }
std::string nameOf(const std::vector<Interface::Place>& all, const Interface::Place& one, const std::map<std::string, float>& kept) {
    using Kind = Control::Kind;
    const bool own = one.control->kind == Kind::Button || one.control->kind == Kind::Toggle;
    if (auto text = textOf(*one.control, kept); own && !text.empty())
        return text;
    std::string best;
    float least = INFINITY;
    for (auto& p : all) {
        if (p.canvas != one.canvas || (p.control->kind != Kind::Text && p.control->kind != Kind::Image))
            continue;
        const auto text = textOf(*p.control, kept);
        if (text.empty())
            continue;
        const float x = p.x + p.w / 2, y = p.y + p.h / 2, away = one.x - p.x, up = one.y - p.y;
        float far_ = INFINITY;
        if (x >= one.x && x <= one.x + one.w && y >= one.y && y <= one.y + one.h)
            far_ = 0;
        else if (one.control->kind == Kind::Button)
            continue;
        else if (y >= one.y - one.h / 2 && y <= one.y + one.h * 1.5f && away > 0) // Beside it.
            far_ = 1 + away;
        else if (up > 0 && up < 3 * std::max(one.h, p.h) && p.x < one.x + one.w && p.x + p.w > one.x) // Above it.
            far_ = 10000 + up;
        if (far_ < least)
            least = far_, best = text;
    }
    return best;
}
MenuWords Interface::words(const std::map<std::string, float>& kept, const std::function<std::string(const std::string&)>& say) const {
    using Kind = Control::Kind;
    MenuWords out;
    if (!top)
        return out;
    std::vector<const Place*> all;
    for (auto& p : shown)
        if (p.canvas == top)
            all.push_back(&p);
        else if (p.control == top)
            out.page = std::to_string(p.object);
    std::ranges::stable_sort(all, [](auto* a, auto* b) { return a->y != b->y ? a->y < b->y : a->x < b->x; });
    if (out.page.empty())
        out.page = "menu";
    std::set<std::string> names; // They are said with their parts.
    for (auto* p : all) {
        if (!p->control->interactive())
            continue;
        auto name = nameOf(shown, *p, kept);
        names.insert(name), out.of++;
        if (p->control != focus)
            continue;
        auto& c = *p->control;
        const auto& text = c.settings.text;
        out.at = out.of;
        const char* kinds[]{"", "", "", "button", "slider", "switch", "line to write"};
        out.kind = say(kinds[size_t(c.kind)]);
        out.name = !name.empty() ? name : text.starts_with("setting.") ? text.substr(8) : c.kind != Kind::Button && !text.empty() ? text : std::exchange(out.kind, {}); // Better than nothing.
        if (c.kind == Kind::Slider)
            out.value = std::max(std::abs(c.of("low")), std::abs(c.of("high"))) <= 1 ? std::format("{:.0f} %", c.value * 100) : std::format("{:g}", std::round(double(c.value) * 100) / 100);
        if (c.kind == Kind::Toggle)
            out.value = say(c.value > 0 ? "On" : "Off");
        if (c.kind == Kind::Entry)
            out.value = c.typed;
    }
    for (auto* p : all)
        if (!p->control->interactive() && p->x < p->cut[2] && p->y < p->cut[3] && p->x + p->w > p->cut[0] && p->y + p->h > p->cut[1])
            if (auto text = textOf(*p->control, kept); !text.empty() && !names.contains(text))
                out.texts.push_back(std::move(text));
    return out;
}
std::vector<std::string> Interface::hints(const std::map<std::string, float>& kept) const {
    std::vector<std::string> out;
    for (auto& p : shown)
        if (p.control->loose && p.canvas != top && p.control->kind == Control::Kind::Text)
            if (auto text = textOf(*p.control, kept); std::ranges::any_of(withoutDigits(text), [](unsigned char c) { return c >= 128 || std::isalpha(c); }))
                out.push_back(std::move(text));
    return out;
}
Control part(const char* type, std::string text, std::map<std::string, float> values) {
    Component c{type, {}};
    for (auto& f : findComponent(type)->fields)
        c.values[f.name] = f.value;
    for (auto& [name, value] : values)
        c.values.at(name) = value;
    c.text = std::move(text);
    Control out(c);
    out.loose = true;
    return out;
}
// From Little Engine Vulkan, ui::InputText, MIT License, Copyright (c) 2023 Karn Kaul and contributors. See Docs/Borrowed-code.md.
// Changed: letters of more than one byte, and the cursor counts from the end.
void Control::type(const std::string& letters) {
    bool cut = false;
    caret = std::min(caret, typed.size()); // A script can write in it too.
    const auto inside = [&](size_t at) { return at < typed.size() && (typed[at] & 0xc0) == 0x80; }; // Of a letter that begins before.
    const auto before = [&](size_t at) { // Where the letter before this place begins.
        while (at && inside(--at)) {
        }
        return at;
    };
    const auto after = [&](size_t at) {
        while (at < typed.size() && inside(++at)) {
        }
        return at;
    };
    for (char c : letters) {
        const bool begins = (c & 0xc0) != 0x80;
        const size_t position = typed.size() - caret;
        if (c == '\b')
            typed.erase(before(position), position - before(position)), changed = true;
        else if (c == Delete) {
            const size_t end = after(position);
            typed.erase(position, end - position), caret = typed.size() - position, changed = true;
        } else if (c == Left)
            caret = typed.size() - before(position);
        else if (c == Right)
            caret = typed.size() - after(position);
        else if (c == Home)
            caret = typed.size();
        else if (c == End)
            caret = 0;
        else if (uint8_t(c) >= 32 && (begins ? lettersIn(typed) < size_t(of("most")) : !cut))
            typed.insert(position, 1, c), changed = true, cut = false;
        else if (begins)
            cut = true; // The rest of this letter does not fit either.
    }
}
ScreenTouches::ScreenTouches(std::vector<std::pair<size_t, Control*>> all) : controls(std::move(all)) {
    for (auto& [object, c] : controls)
        before.push_back({c->value, c->clicks, c->changed, c->open, c->closed, c->typed, c->caret});
}
std::vector<ScreenTouch> ScreenTouches::take(const std::string& letters) {
    std::vector<ScreenTouch> out;
    for (size_t i = 0; i < controls.size(); i++) {
        auto& [object, c] = controls[i];
        auto& b = before[i];
        if (c->settings.text.starts_with("setting.") || (c->value == b.value && c->clicks == b.clicks && c->open == b.open && c->closed == b.closed && c->typed == b.typed && c->caret == b.caret)) // Settings are of this player alone.
            continue;
        ScreenTouch t{.object = object, .clicks = c->clicks - b.clicks, .value = c->value, .open = c->open, .closed = c->closed};
        t.typed = c->typed == b.typed && c->caret == b.caret ? "" : letters;
        for (size_t k = i; k-- > 0 && controls[k].first == object;)
            t.place += 1;
        out.push_back(std::move(t));
        c->value = b.value, c->clicks = b.clicks, c->changed = b.changed, c->open = b.open, c->closed = b.closed, c->typed = b.typed, c->caret = b.caret;
    }
    return out;
}
void touch(const std::vector<std::pair<size_t, Control*>>& controls, const ScreenTouch& t) {
    auto it = std::ranges::find(controls, t.object, [](auto& c) { return c.first; });
    if (it == controls.end() || size_t(controls.end() - it) <= t.place || it[ptrdiff_t(t.place)].first != t.object)
        return; // It went away in the meantime.
    auto& c = *it[ptrdiff_t(t.place)].second;
    c.clicks += t.clicks;
    if (c.kind == Control::Kind::Slider && t.value != c.value)
        c.value = std::clamp(t.value, std::min(c.of("low"), c.of("high")), std::max(c.of("low"), c.of("high"))), c.changed = true;
    if (c.kind == Control::Kind::Toggle)
        c.value = t.value > 0 ? 1.f : 0.f;
    if (c.kind == Control::Kind::Canvas)
        c.open = t.open, c.closed = t.closed;
    if (c.kind == Control::Kind::Entry)
        c.type(t.typed);
}
static std::map<std::string, std::array<float, 2>> borderSizes; // Of pictures with a border, in pixels. 0: it cannot be read.
void forgetBorders() { borderSizes.clear(); }
// From Axmol, Sprite::updatePoly, MIT, (c) Ricardo Quesada, cocos2d-x.org, Zynga, Chukong, Xiamen Yaji and Simdsoft. See Docs/Borrowed-code.md.
static void framed(std::vector<ScreenShape>& out, const ScreenShape& whole, float border, float scale) {
    std::array<float, 2> pixels{};
    if (border > 0) {
        const auto [it, fresh] = borderSizes.try_emplace(whole.text);
        if (fresh)
            try {
                const auto image = readImage(whole.text);
                it->second = {float(image.width), float(image.height)};
            } catch (const std::exception&) { // The renderer says that it is absent.
            }
        pixels = it->second;
    }
    if (pixels[0] <= 0 || pixels[1] <= 0)
        return out.push_back(whole);
    const float cx = std::min(border / pixels[0], .5f), cy = std::min(border / pixels[1], .5f); // The corner as a part of the picture.
    float w0 = pixels[0] * cx * scale, h0 = pixels[1] * cy * scale;
    if (whole.w < 2 * w0) // Too narrow for both sides.
        w0 = whole.w / 2;
    if (whole.h < 2 * h0)
        h0 = whole.h / 2;
    const float xs[]{whole.x, whole.x + w0, whole.x + whole.w - w0, whole.x + whole.w}, ys[]{whole.y, whole.y + h0, whole.y + whole.h - h0, whole.y + whole.h};
    const float us[]{0, cx, 1 - cx, 1}, vs[]{0, cy, 1 - cy, 1};
    for (int k = 0; k < 9; k++) {
        const int i = k % 3, j = k / 3;
        auto piece = whole;
        piece.x = xs[i], piece.y = ys[j], piece.w = xs[i + 1] - xs[i], piece.h = ys[j + 1] - ys[j], piece.from = {us[i], vs[j], us[i + 1], vs[j + 1]};
        if (piece.w > 0 && piece.h > 0)
            out.push_back(std::move(piece));
    }
}
// The part of an Image that shows, by a kept number.
static float filledPart(const Component& c, const std::map<std::string, float>& kept) {
    const auto name = c.words.find("filled_by");
    if (name == c.words.end() || name->second.empty())
        return 1;
    const auto it = kept.find(name->second);
    return it == kept.end() ? 0 : std::clamp(it->second / c.values.at("full"), 0.f, 1.f);
}
// From Thunder Engine, ProgressBar::draw, Apache License 2.0, (c) 2008-2026 Evgeniy Prikazchikov. Changed: from all sides and from the middle. See Docs/Borrowed-code.md.
static std::array<float, 4> filledRegion(std::array<float, 4> clip, const Interface::Place& p, int orientation, float part) {
    enum { Left, Bottom, Around, Right, Top, Middle }; // As the choices of the field.
    const float none = 1 - part;
    if (orientation == Bottom || orientation == Top)
        orientation == Top ? clip[3] = std::min(clip[3], p.y + p.h * part) : clip[1] = std::max(clip[1], p.y + p.h * none);
    if (orientation == Left || orientation == Middle)
        clip[2] = std::min(clip[2], p.x + p.w * (orientation == Left ? part : 1 - none / 2));
    if (orientation == Right || orientation == Middle)
        clip[0] = std::max(clip[0], p.x + p.w * (orientation == Right ? none : none / 2));
    return clip;
}
// After Axmol, ProgressTimer::updateRadial, MIT, (c) Lam Pham, cocos2d-x.org, Chukong, Xiamen Yaji and Simdsoft. See Docs/Borrowed-code.md.
// Changed: it begins at any angle, and goes both ways.
std::vector<std::array<float, 2>> dialOf(float around, float begin) {
    if (around < 0) // The same part, from its other end.
        begin += around, around = -around;
    around = std::min(around, 1.f), begin -= std::floor(begin);
    auto edge = [](float turn) { // Where a hand that points there meets the edge of the square.
        const float x = std::sin(turn * 2 * pi), y = -std::cos(turn * 2 * pi), far_ = .5f / std::max(std::abs(x), std::abs(y));
        return std::array{.5f + x * far_, .5f + y * far_};
    };
    std::vector<std::array<float, 2>> out{{.5f, .5f}, edge(begin)};
    for (int k = 0; k < 8; k++) // The corners between the ends.
        if (const float corner = .125f + .25f * float(k); corner > begin && corner < begin + around)
            out.push_back(edge(corner));
    out.push_back(edge(begin + around));
    return out;
}
std::vector<ScreenShape> Interface::frame(const Controls& controls, const std::function<int(size_t)>& parent, const std::map<std::string, float>& kept,
                                          const ScreenInput& in, float width, float height) {
    using Kind = Control::Kind;
    for (auto& [object, c] : controls)
        if (in.screen && c->kind == Kind::Canvas && c->of("key") > 0)
            c->shown() ? void((c->open = false, c->closed = true)) : void(c->open = true);
    // The place of each control: its canvas, its box, and the objects from the canvas down to it for the order.
    struct Box {
        Control* canvas = nullptr;
        float x = 0, y = 0, w = 0, h = 0, scale = 1;
        std::vector<size_t> path;
        std::array<float, 4> cut{};
        Control* list = nullptr; // The nearest box around it that scrolls, and the place of that box.
        float top = 0, high = 0;
    };
    std::map<size_t, Box> boxes; // Of the first control on each object. Those below are inside it.
    std::map<size_t, Control*> first;
    std::map<size_t, int> loose; // The canvas of each.
    int canvas = -1;
    for (auto& [object, c] : controls) {
        first.emplace(object, c);
        if (c->loose)
            c->kind == Kind::Canvas ? canvas = int(object) : loose[object] = canvas;
    }
    auto above = [&](size_t object) { // The object with the control around it. -1: none.
        int up = loose.contains(object) ? loose.at(object) : parent(object);
        while (up >= 0 && !first.contains(size_t(up)))
            up = parent(size_t(up));
        return up;
    };
    std::map<int, std::vector<size_t>> rows; // What is in each control, in order.
    for (auto& [object, c] : first)
        if (c->kind != Kind::Canvas)
            rows[above(object)].push_back(object);
    // An Image with arrange gives each thing in it a place: from its corner, and how long it is, in units. -1: as it says itself.
    struct Slot {
        float x = 0, y = 0, w = -1, h = -1;
        bool down = false, right = false;
    };
    auto slotOf = [&](const Control& box, const std::vector<size_t>& all, size_t object, float wide, float high) {
        Slot out;
        const int way = int(box.of("arrange"));
        const float gap = box.of("gap");
        if (way == 3) {
            const int columns = std::max(1, int(box.of("columns")));
            out.w = std::max(0.f, (wide - gap * float(columns + 1)) / float(columns)), out.y = gap, out.down = out.right = true;
            float row = 0;
            for (size_t k = 0; k < all.size(); k++) {
                if (k && int(k) % columns == 0)
                    out.y += std::exchange(row, 0.f) + gap;
                out.x = gap + float(int(k) % columns) * (out.w + gap);
                if (all[k] == object)
                    return out;
                row = std::max(row, first.at(all[k])->of("height"));
            }
            return out;
        }
        const bool down = way == 1;
        const char *own = down ? "height" : "width", *fill = down ? "fill_y" : "fill_x";
        float rest = (down ? high : wide) - gap * float(all.size() + 1), at = gap;
        int fills = 0;
        for (size_t o : all)
            first.at(o)->of(fill) > 0 ? void(fills++) : void(rest -= first.at(o)->of(own));
        const float share = fills ? std::max(0.f, rest / float(fills)) : 0; // What fills gets the same part of the rest.
        for (size_t o : all) {
            const bool full = first.at(o)->of(fill) > 0;
            if (o == object) {
                (down ? out.y : out.x) = at, (down ? out.down : out.right) = true;
                if (full)
                    (down ? out.h : out.w) = share;
                break;
            }
            at += (full ? share : first.at(o)->of(own)) + gap;
        }
        return out;
    };
    std::function<const Box&(size_t)> boxOf;
    auto inside = [&](size_t object, const Control& c) {
        Box out;
        if (c.kind == Kind::Canvas) {
            const float scale = std::min(width / c.of("width"), height / c.of("height"));
            return Box{const_cast<Control*>(&c), 0, 0, width, height, scale, {object}, {0, 0, width, height}};
        }
        const int up = above(object);
        if (up < 0)
            return out;
        auto p = boxOf(size_t(up));
        if (!p.canvas)
            return out;
        auto* box = first.at(size_t(up));
        if (box->kind == Kind::Image && box->of("scroll") > 0) {
            p.list = box, p.top = p.y, p.high = p.h;
            p.cut = {std::max(p.cut[0], p.x), std::max(p.cut[1], p.y), std::min(p.cut[2], p.x + p.w), std::min(p.cut[3], p.y + p.h)};
            p.y -= box->scrolled * p.scale;
        }
        out = p;
        auto span = [&](float from, float size, const char* fill, const char* own, const char* anchor, const char* offset, float& at, float& length) {
            const bool fills = c.of(fill) > 0;
            length = fills ? std::max(0.f, size - 2 * c.of(own) * p.scale) : c.of(own) * p.scale;
            at = from + c.of(offset) * p.scale + (fills ? c.of(own) * p.scale : c.of(anchor) * (size - length));
        };
        span(p.x, p.w, "fill_x", "width", "anchor_x", "x", out.x, out.w);
        span(p.y, p.h, "fill_y", "height", "anchor_y", "y", out.y, out.h);
        if (box->kind == Kind::Image && box->of("arrange") > 0) {
            const auto slot = slotOf(*box, rows.at(up), object, p.w / p.scale, p.h / p.scale);
            auto put = [&](bool set, float from, float at, float length, const char* own, const char* offset, float& to, float& size) {
                if (set)
                    to = from + (at + c.of(offset)) * p.scale, size = (length >= 0 ? length : c.of(own)) * p.scale;
            };
            put(slot.right, p.x, slot.x, slot.w, "width", "x", out.x, out.w);
            put(slot.down, p.y, slot.y, slot.h, "height", "y", out.y, out.h);
        }
        out.path.push_back(object);
        return out;
    };
    boxOf = [&](size_t object) -> const Box& {
        if (auto it = boxes.find(object); it != boxes.end())
            return it->second;
        auto made = inside(object, *first.at(object));
        return boxes[object] = std::move(made);
    };
    std::vector<std::pair<Box, Place>> all;
    for (auto& [object, c] : controls)
        if (auto b = first[object] == c ? boxOf(object) : inside(object, *c); b.canvas && b.canvas->strength() + float(b.canvas->shown()) > 0)
            all.push_back({b, {object, c, b.x, b.y, b.w, b.h, b.scale, b.cut, b.canvas}});
    std::stable_sort(all.begin(), all.end(), [](auto& a, auto& b) {
        const float x = a.first.canvas->of("order"), y = b.first.canvas->of("order");
        return x != y ? x < y : a.first.path < b.first.path;
    });
    shown.clear();
    top = nullptr;
    for (auto& [b, p] : all) {
        shown.push_back(p);
        if (b.canvas->of("menu") > 0 && b.canvas->shown())
            top = b.canvas;
    }
    closable = top && (top->of("channel") > 0 || top->of("key") > 0);
    // Only the menu in front takes input.
    std::vector<Place*> list;
    for (size_t i = 0; i < all.size(); i++)
        if (all[i].first.canvas == top && top && shown[i].control->interactive())
            list.push_back(&shown[i]);
    auto has = [&](Control* c) { return std::any_of(list.begin(), list.end(), [&](auto* p) { return p->control == c; }); };
    Place* over = nullptr;
    for (auto* p : list)
        if (in.x >= std::max(p->x, p->cut[0]) && in.x < std::min(p->x + p->w, p->cut[2]) && in.y >= std::max(p->y, p->cut[1]) && in.y < std::min(p->y + p->h, p->cut[3]))
            over = p;
    // Where what is in each list ends. Before a list moves: the places are of its old scroll.
    std::map<Control*, float> ends;
    for (auto& [b, p] : all)
        if (b.list)
            ends[b.list] = std::max(ends[b.list], (b.y + b.h - b.top) / b.scale + b.list->scrolled);
    if (!in.down)
        this->list = nullptr;
    Control* held = nullptr;
    for (auto& [b, p] : all) { // The bars of lists.
        auto& c = *p.control;
        if (b.canvas != top || c.longer <= 0)
            continue;
        const float page = p.h / p.scale, whole = page + c.longer, at = (in.y - p.y) / p.h * whole;
        if (in.down && !wasDown && in.x >= p.x + p.w - 16 * p.scale && in.x < p.x + p.w && in.y >= p.y && in.y < p.y + p.h)
            this->list = &c, grab = at >= c.scrolled && at < c.scrolled + page ? at - c.scrolled : page / 2;
        if (this->list == &c)
            held = &c, c.scrolled = std::clamp(at - grab, 0.f, c.longer);
    }
    if (this->list = held; held)
        over = nullptr;
    std::stable_sort(list.begin(), list.end(), [](auto* a, auto* b) { return a->y != b->y ? a->y < b->y : a->x < b->x; });
    if (!has(active))
        active = nullptr;
    if (!has(focus))
        focus = list.empty() ? nullptr : list.front()->control;
    for (auto* p : list)
        if (std::exchange(p->control->begins, false))
            focus = p->control;
    if (over && !active && (in.x != lastX || in.y != lastY || in.down))
        focus = over->control;
    lastX = in.x, lastY = in.y;
    if (in.down && !wasDown)
        active = over ? over->control : nullptr;
    auto click = [&](Control& c) {
        if (c.kind == Kind::Slider)
            return;
        c.clicks++;
        if (c.kind == Kind::Toggle)
            c.value = c.value > 0 ? 0.f : 1.f;
        else if (c.of("closes") > 0)
            top->open = false, top->closed = true;
    };
    auto whole = [](Control& c) { return c.settings.text == "setting.language"; }; // Nothing is between two languages.
    auto slide = [&](Control& c, float to) {
        const float low = std::min(c.of("low"), c.of("high")), high = std::max(c.of("low"), c.of("high"));
        to = std::clamp(whole(c) ? std::round(to) : to, low, high);
        c.changed |= to != c.value, c.value = to;
    };
    auto step = [&](int by) {
        auto it = std::find_if(list.begin(), list.end(), [&](auto* p) { return p->control == focus; });
        if (it != list.end())
            focus = list[size_t(it - list.begin() + by + int(list.size())) % list.size()]->control;
    };
    auto move = [&](int along, int across) { // To the nearest one in that direction. Without one, to the next in the order of reading.
        const auto it = std::find_if(list.begin(), list.end(), [&](auto* p) { return p->control == focus; });
        if (it == list.end())
            return;
        // For a direction: where one begins and ends in it, and across it.
        const auto sides = [&](const auto& p) {
            const float a = along ? p.y : p.x, l = along ? p.h : p.w, by = float(along ? along : across);
            return std::array{by > 0 ? a : -a - l, by > 0 ? a + l : -a, along ? p.x : p.y, along ? p.x + p.w : p.y + p.h};
        };
        const auto from = sides(**it);
        Control* best = nullptr;
        float least = 0;
        for (auto* p : list) {
            const auto to = sides(*p);
            if (p == *it || (to[0] + to[1]) / 2 <= from[1] || to[0] <= (from[0] + from[1]) / 2)
                continue;
            const float far = std::max(0.f, to[0] - from[1]) + 3 * std::max({0.f, to[2] - from[3], from[2] - to[3]}) + .1f * std::abs(to[2] + to[3] - from[2] - from[3]);
            if (!best || far < least)
                best = p->control, least = far;
        }
        best ? void(focus = best) : step(along + across);
    };
    if (active && active->kind == Kind::Slider && in.down)
        for (auto* p : list)
            if (p->control == active && p->w > 0)
                slide(*active, active->of("low") + (in.x - p->x) / p->w * (active->of("high") - active->of("low")));
    if (!in.down && wasDown) {
        if (active && over && over->control == active)
            click(*active);
        active = nullptr;
    }
    wasDown = in.down;
    if (focus && focus->kind == Kind::Entry)
        focus->type(in.typed);
    if (in.along)
        move(in.along, 0);
    if (in.across && focus)
        focus->kind == Kind::Slider ? slide(*focus, focus->value + float(in.across) * (whole(*focus) ? 1.f : (focus->of("high") - focus->of("low")) * .05f)) : move(0, in.across);
    if (in.accept && focus)
        focus->kind == Kind::Entry ? step(1) : click(*focus);
    // Lists show their new place in the next frame.
    std::set<Control*> turned; // One wheel moves each list one time.
    for (auto& [b, p] : all) {
        if (!b.list)
            continue;
        auto& l = *b.list;
        const float high = b.high / b.scale;
        l.longer = ends[&l] > high + .5f ? ends[&l] + 8 - high : 0.f;
        if (b.canvas == top && in.wheel != 0 && in.x >= b.cut[0] && in.x < b.cut[2] && in.y >= b.cut[1] && in.y < b.cut[3] && turned.insert(&l).second)
            l.scrolled -= in.wheel * 60;
        if (p.control == focus && (in.along || in.across)) {
            const float from = (b.y - b.top) / b.scale + b.list->scrolled, to = from + b.h / b.scale;
            l.scrolled = std::max(std::min(l.scrolled, from - 8), to + 8 - high);
        }
    }
    for (auto& [l, end] : ends)
        l->scrolled = std::clamp(l->scrolled, 0.f, l->longer);
    if (in.back && closable)
        top->open = false, top->closed = true;

    std::vector<ScreenShape> out;
    for (size_t place = 0; place < shown.size(); place++) {
        auto& p = shown[place];
        auto& c = *p.control;
        if (c.kind == Kind::Canvas)
            continue;
        if (p.x >= p.cut[2] || p.y >= p.cut[3] || p.x + p.w <= p.cut[0] || p.y + p.h <= p.cut[1])
            continue;
        const size_t begin = out.size();
        const Color color{c.of("red"), c.of("green"), c.of("blue")};
        const float opacity = c.of("opacity"), line = 2 * p.scale;
        const bool lit = &c == focus, held = &c == active;
        auto cut = p.cut;
        auto box = [&](float x, float y, float w, float h, Color k, float alpha, float corner) {
            out.push_back({ScreenShape::Kind::Box, x, y, w, h, k, alpha, corner * p.scale});
        };
        auto ring = [&](float x, float y, float w, float h) {
            if (lit)
                out.push_back({ScreenShape::Kind::Line, x - line, y - line, w + 2 * line, h + 2 * line, {1, 1, 1}, .9f, line});
        };
        auto words = [&](float x, float w, int align, Color k) {
            out.push_back({ScreenShape::Kind::Text, x, p.y, w, p.h, k, opacity, c.of("size") * p.scale, align, fillText(c.said.empty() ? c.settings.text : c.said, kept)});
            out.back().marks = true;
        };
        switch (c.kind) {
        case Kind::Image:
            if (const float part = filledPart(c.settings, kept), turns = c.of("dial_wide") / 360; part < 1 || (c.of("filled") == 2 && std::abs(turns) < 1)) {
                if (const int filled = int(c.of("filled")); filled != 2)
                    cut = filledRegion(cut, p, filled, part);
                else {
                    if (part * turns != 0)
                        out.push_back({.kind = c.settings.file.empty() ? ScreenShape::Kind::Box : ScreenShape::Kind::Picture, .x = p.x, .y = p.y, .w = p.w, .h = p.h, .color = color, .opacity = opacity, .text = c.settings.file, .around = part * turns, .begin = c.of("dial_from") / 360});
                    break;
                }
            }
            if (c.settings.file.empty() && c.of("fade_left")>0)
                out.push_back({ScreenShape::Kind::Fade,p.x,p.y,p.w,p.h,color,opacity});
            else if (c.settings.file.empty())
                box(p.x, p.y, p.w, p.h, color, opacity, c.of("corner"));
            else
                framed(out, {.kind = ScreenShape::Kind::Picture, .x = p.x, .y = p.y, .w = p.w, .h = p.h, .color = color, .opacity = opacity, .text = c.settings.file, .from = c.from}, c.of("border"), p.scale);
            if (c.longer > 0) { // Where the list is.
                const float whole = p.h / p.scale + c.longer, wide = 5 * p.scale;
                box(p.x + p.w - wide - 2 * p.scale, p.y + p.h * c.scrolled / whole, wide, p.h * p.h / p.scale / whole, {1, 1, 1}, .5f, 2);
            }
            break;
        case Kind::RadialMeter:
        case Kind::ProgressBar: {
            const auto key=c.settings.words.find("filled_by");
            const auto it=key==c.settings.words.end()?kept.end():kept.find(key->second);
            const float value=it==kept.end()?c.of("value"):it->second;
            const float part=std::clamp(value/c.of("full"),0.f,1.f);
            if(c.kind==Kind::RadialMeter) {
                const Color fill=part<=c.of("warning") ? colorOf(c.settings,"low") : color;
                out.push_back({.kind=ScreenShape::Kind::Gauge,.x=p.x,.y=p.y,.w=p.w,.h=p.h,
                    .color=fill,.opacity=opacity,.align=int(c.of("icon")),.around=part,.begin=c.of("segments")});
                break;
            }
            const int direction=int(c.of("direction"));
            const bool vertical=direction==1 || direction==3;
            const float radius=c.of("corner");
            box(p.x,p.y,p.w,p.h,colorOf(c.settings,"track"),opacity,radius);
            const int count=int(c.of("segments"));
            const float span=vertical?p.h:p.w;
            const float gap=std::min(c.of("gap")*p.scale,span/(2*count));
            const float unit=(span-gap*(count-1))/count;
            const auto tint=part<=c.of("warning")?colorOf(c.settings,"low"):color;
            for(int j=0;j<count;++j) {
                const float length=unit*std::clamp(part*count-j,0.f,1.f);
                if(length<=0) break;
                float start=j*(unit+gap);
                if(direction==1 || direction==2) start=span-start-length;
                if(vertical) box(p.x,p.y+start,p.w,length,tint,opacity,radius);
                else box(p.x+start,p.y,length,p.h,tint,opacity,radius);
            }
            break;
        }
        case Kind::Crosshair: {
            // Snap narrow strokes to pixels. A subpixel crosshair can disappear
            // between samples in a small Studio viewport.
            const float t=std::min({p.w,p.h,std::max(1.f,std::round(c.of("thickness")*p.scale))});
            const float cx=std::round(p.x+(p.w-t)*.5f)+t*.5f;
            const float cy=std::round(p.y+(p.h-t)*.5f)+t*.5f;
            const float gap=c.of("gap")*p.scale;
            const float dx=p.w*.5f-gap,dy=p.h*.5f-gap;
            auto draw=[&](float pad,Color ink) {
                auto stroke=[&](float x,float y,float w,float h) {
                    if(w>0 && h>0) box(x-pad,y-pad,w+2*pad,h+2*pad,ink,opacity,0);
                };
                stroke(p.x,cy-t*.5f,dx,t);
                stroke(cx+gap,cy-t*.5f,dx,t);
                stroke(cx-t*.5f,p.y,t,dy);
                stroke(cx-t*.5f,cy+gap,t,dy);
                const float dot=c.of("dot")==0 ? 0 : std::min({p.w,p.h,std::max(1.f,std::round(c.of("dot")*p.scale))});
                stroke(cx-dot*.5f,cy-dot*.5f,dot,dot);
            };
            if(c.of("outline")>0) draw(std::max(1.f,std::round(c.of("outline")*p.scale)),{.01f,.015f,.02f});
            draw(0,color);
            break;
        }
        case Kind::Text: words(p.x, p.w, int(c.of("align")), color); break;
        case Kind::Button: {
            const float more = held ? -.08f : lit ? .1f : 0;
            auto shade = [&](float v) { return std::clamp(v + more, 0.f, 1.f); };
            box(p.x, p.y, p.w, p.h, {shade(color.r), shade(color.g), shade(color.b)}, opacity, 6);
            ring(p.x, p.y, p.w, p.h);
            const bool light = color.r * .3f + color.g * .6f + color.b * .1f > .6f;
            words(p.x, p.w, 1, light ? Color{0, 0, 0} : Color{1, 1, 1});
            break;
        }
        case Kind::Entry: {
            box(p.x, p.y, p.w, p.h, {.09f, .1f, .13f}, opacity, 4);
            ring(p.x, p.y, p.w, p.h);
            const float edge = 10 * p.scale;
            auto words = c.typed;
            if (lit)
                words.insert(words.size() - std::min(c.caret, words.size()), "|");
            out.push_back({ScreenShape::Kind::Text, p.x + edge, p.y, std::max(0.f, p.w - 2 * edge), p.h, color, opacity, c.of("size") * p.scale, 0, words});
            break;
        }
        case Kind::Slider: {
            const float range = c.of("high") - c.of("low"), part = range != 0 ? (c.value - c.of("low")) / range : 0, thick = p.h * .3f;
            box(p.x, p.y + (p.h - thick) / 2, p.w, thick, {.2f, .22f, .26f}, opacity, 3);
            box(p.x, p.y + (p.h - thick) / 2, p.w * part, thick, color, opacity, 3);
            const float knob = p.h * .5f, at = p.x + part * p.w - knob / 2;
            box(at, p.y, knob, p.h, {1, 1, 1}, opacity, 4);
            ring(at, p.y, knob, p.h);
            break;
        }
        case Kind::Toggle:
            box(p.x, p.y, p.h, p.h, c.value > 0 ? color : Color{.2f, .22f, .26f}, opacity, 4);
            if (c.value > 0)
                box(p.x + p.h * .3f, p.y + p.h * .3f, p.h * .4f, p.h * .4f, {1, 1, 1}, opacity, 2);
            ring(p.x, p.y, p.h, p.h);
            words(p.x + p.h * 1.4f, std::max(0.f, p.w - p.h * 1.4f), 0, {1, 1, 1});
            break;
        default: break;
        }
        for (size_t k = begin; k < out.size(); k++)
            out[k].font = p.canvas->settings.file, out[k].cut = cut, out[k].opacity *= all[place].first.canvas->strength();
    }
    return out;
}
namespace {
struct Screen : Behaviour {
    Control c;
    int channel;
    bool sends = false; // Holds its channel on.
    explicit Screen(const Component& full) : c(full), channel(full.values.contains("channel") ? int(full.values.at("channel")) : 0) {}
    void hold(bool on) {
        if (channel && on != sends)
            world->send(channel, sends = on);
    }
    void start() override {
        if (c.kind == Control::Kind::Toggle)
            hold(c.value > 0);
        if (c.kind == Control::Kind::Slider && !c.settings.text.empty() && c.settings.text != "setting.language") // The Language keeps that one.
            c.value = world->kept(c.settings.text, c.value), world->keep(c.settings.text, c.value);
        if (c.kind == Control::Kind::Entry) {
            if (c.settings.text.empty())
                throw std::runtime_error("Write the name for its words");
            c.typed = keptWords(world->kept(), c.settings.text);
            write();
        }
    }
    void write() {
        int n = 0;
        for (size_t i = 0; i < c.typed.size();) {
            const auto lead = uint8_t(c.typed[i++]);
            uint32_t letter = lead < 0x80 ? lead : lead < 0xe0 ? lead & 0x1f : lead < 0xf0 ? lead & 0xf : lead & 7;
            while (i < c.typed.size() && (c.typed[i] & 0xc0) == 0x80)
                letter = letter << 6 | uint32_t(c.typed[i++] & 0x3f);
            world->keep(c.settings.text + "." + std::to_string(n++), float(letter));
        }
        world->keep(c.settings.text + "." + std::to_string(n), 0);
        world->keep(c.settings.text, float(n)); // How many, for conditions.
    }
    void update(float dt) override {
        const int clicks = std::exchange(c.clicks, 0);
        switch (c.kind) {
        case Control::Kind::Canvas:
            if (c.of("loading") > 0) {
                c.open = c.powered = false, c.seen = 0;
                break;
            }
            if (const bool on = channel && world->on(channel); on != std::exchange(c.powered, on) && on && c.of("stays") > 0)
                c.open = true;
            if (c.of("stays") > 0 && !c.open)
                c.closed = true; // Something closed it: the channel must go off and on.
            c.closed &= c.powered;
            if (const float fade = c.of("fade"); fade > 0)
                c.seen = std::clamp(c.seen + (c.shown() ? dt : -dt) / fade, 0.f, 1.f);
            break;
        case Control::Kind::Button:
            hold(c.of("stays") > 0 ? sends != (clicks % 2 == 1) : clicks > 0); // Else on for one step.
            if (clicks > 0 && c.of("does") > 0)
                world->ask(Components::Ask(int(c.of("does"))));
            if (clicks > 0 && !c.settings.file.empty())
                world->leave(c.settings.file, 0, false, int(c.of("game")));
            break;
        case Control::Kind::Entry:
            if (std::exchange(c.changed, false))
                write();
            break;
        case Control::Kind::Toggle: hold(c.value > 0); break;
        case Control::Kind::Slider:
            if (c.settings.text.empty())
                break;
            if (std::exchange(c.changed, false))
                world->keep(c.settings.text, c.value);
            else
                c.value = world->kept(c.settings.text, c.value); // Something else can change it too.
            break;
        default: break;
        }
    }
    Control* control() override { return &c; }
    std::vector<float> save() const override { return {c.value, float(c.open), float(c.closed), float(sends)}; }
    void load(const std::vector<float>& v) override {
        if (c.kind == Control::Kind::Toggle)
            c.value = v.at(0);
        c.open = v.at(1) > 0, c.closed = v.at(2) > 0;
        if (c.kind == Control::Kind::Button && c.of("stays") > 0)
            hold(v.at(3) > 0);
    }
};
} // namespace
std::vector<ComponentType> screenTypes() {
    using Fields = std::vector<ComponentType::Field>;
    auto with = [](float w, float h, Fields own, Color color = {1, 1, 1}) {
        Fields all{{"anchor_x", .5f, 0, 1, false, "The place in the parent: 0 is its left side, 1 its right side"},
                   {"anchor_y", .5f, 0, 1, false, "The place in the parent: 0 is its top, 1 its bottom"},
                   {"x", 0, -10000, 10000, false, "To the right of that place, in units of the Canvas"},
                   {"y", 0, -10000, 10000, false, "Down from that place, in units of the Canvas"},
                   {"width", w, 0, 10000, false, "In units of the Canvas. With fill_x: the space at each side."},
                   {"height", h, 0, 10000, false, "In units of the Canvas. With fill_y: the space above and below."},
                   {"fill_x", 0, 0, 1, true, "As wide as the parent"},
                   {"fill_y", 0, 0, 1, true, "As high as the parent"},
                   {"red", color.r, 0, 1, false, ""}, {"green", color.g, 0, 1, false, ""}, {"blue", color.b, 0, 1, false, ""},
                   {"opacity", 1, 0, 1, false, ""}};
        all.insert(all.end(), own.begin(), own.end());
        return all;
    };
    const ComponentType::Field size{"size", 24, 4, 400, false, "The height of the letters, in units of the Canvas"};
    const Color blue{.13f, .45f, .62f};
    auto make = makeBehaviour<Screen>;
    using Needs = ComponentType::Needs;
    return {{"Canvas", "A screen over the picture. Objects below it can have an Image, Text, ProgressBar, Crosshair, Button, Slider, Toggle or Entry. Their letters can come from a picture: choose a .fnt file.",
             {{"width", 1280, 100, 10000, false, "Units across a window of the same shape. All below it grows and shrinks with the window."},
              {"height", 720, 100, 10000, false, "Units down"},
              {"channel", 0, 0, 64, true, "Shows while this channel is on. 0 and no key: always."},
              {"key", 0, 0, 1, true, "Tab, or Back on a gamepad, opens and closes it"},
              {"menu", 0, 0, 1, true, "The player stands still and uses it with the mouse, the arrow keys, Enter or a gamepad. Esc closes it."},
              {"order", 0, -100, 100, true, "Those with a higher number are in front"},
              {"stays", 0, 0, 1, true, "When its channel goes on, it stays until something closes it. Else it goes with the channel."},
              {"fade", 0, 0, 10, false, "Seconds to come and to go"},
              {"loading", 0, 0, 1, true, "Only shows in the exported game, while this level loads. {loading%} in a Text below it is how far that is"},
              {"title", 0, 0, 1, true, "The first level is the title screen: the exported game always begins there, does not save it, and its menu has Main menu. {saved 1|Continue|Begin} in a Text says if there is a saved game 1"}},
             Needs::Nothing, make, ".fnt"},
            {"Image", "A picture, or a colored box without a file. Below a Canvas.", with(400, 300, {{"corner", 0, 0, 1000, false, "Round corners, for a box"}, {"arrange", 0, 0, 3, true, "Puts what is in it in order. 0 no, 1 one below the other, 2 side by side, 3 in columns. What fills shares the rest."},
                                                                          {"gap", 8, 0, 1000, false, "With arrange: between them and at the edge"}, {"columns", 3, 1, 50, true, "With arrange 3"}, {"border", 0, 0, 1000, false, "For the picture of a frame: so many of its pixels at each side keep their size, and only the middle stretches"},
                                                                          {"scroll", 0, 0, 1, true, "A list: what is below it is cut at its edges, and moves with the wheel and the arrow keys. While you edit, all of it shows"},
                                                                          ComponentType::Field::text("filled_by", "", "The name of a kept number that says how much of the picture shows, such as health. Empty: all of it"),
                                                                          {"full", 1, .001f, 1000000, false, "The number at which all of it shows"},
                                                                          {"filled", 0, 0, 5, true, "Where it begins. Around: for a round one, use a round picture", "From the left\0From the bottom\0Around, as a clock\0From the right\0From the top\0From the middle to both sides\0"},
                                                                          {"fade_left",0,0,1,true,"Fade a solid panel to transparent at its left edge"},
                                                                          {"dial_from", 0, -360, 360, false, "With Around: the degrees where it begins. 0: at the top, 90: at the right. A speedometer: -135"},
                                                                          {"dial_wide", 360, -360, 360, false, "With Around: the degrees that it covers when it is full. Below 0: against the clock. A speedometer: 270"}}), Needs::Nothing, make, ".png", true},
            {"RadialMeter", "Circular HUD gauge. Use a square below a Canvas.",
             with(60,60,{ComponentType::Field::text("filled_by","health","Kept number to display"),
                {"value",100,0,1000000,false,"Value when the number is missing"},
                {"full",100,.001f,1000000,false,"Maximum value"},
                {"icon",1,0,3,true,"Center symbol","None\0Heart\0Lightning\0Shield\0"},
                {"segments",1,1,32,true,"Number of sections"},
                {"warning",.2f,0,1,false,"Fraction that changes the ring color"},
                ComponentType::Field::color("low",0xff3120,"Low value fill")},{1,.45f,.34f}),Needs::Nothing,make},
            {"ProgressBar", "A meter driven by a kept number. Add below a Canvas.",
             with(240,14,{ComponentType::Field::text("filled_by","health","Kept number to display"),
                {"value",100,0,1000000,false,"Value when the number is missing"},
                {"full",100,.001f,1000000,false,"Maximum value"},
                {"direction",0,0,3,true,"Fill direction","Right\0Up\0Left\0Down\0"},
                {"segments",1,1,100,true,"Number of sections"},{"gap",2,0,100,false,"Space between sections"},
                {"corner",2,0,100,false,"Corner radius"},{"warning",.2f,0,1,false,"Fraction that changes the fill to the low color"},
                ComponentType::Field::color("low",0xff654b,"Low value fill"),
                ComponentType::Field::color("track",0x29333b,"Empty background")},{.22f,.8f,.64f}),Needs::Nothing,make},
            {"Crosshair", "An aiming mark. Add below a Canvas and use center anchors.",
             with(28,28,{{"gap",5,0,500,false,"Distance from center to each arm"},
                         {"thickness",2,.1f,100,false,"Arm thickness"},{"dot",2,0,100,false,"Center dot size. Zero hides it"},
                         {"outline",1,0,10,false,"Dark border width"}}),Needs::Nothing,make},
            {"Text", "Words. {coins} shows the kept number coins, {coins|coin|coins} the word that belongs to it, {place}{place#|st|nd|rd|th} a place in a race, and {setting.sound%} shows one in percent. Below a Canvas.",
             with(400, 40, {size, {"align", 0, 0, 2, true, "0 left, 1 middle, 2 right"}}), Needs::Nothing, make, "", true},
            {"Button", "Turns a channel on when the player clicks it. In a Canvas with menu on. With a .level file, it goes to that level.",
             with(240, 48, {size, {"channel", 0, 0, 64, true, "Goes on"}, {"stays", 0, 0, 1, true, "On until the next click. Else only for a moment."},
                            {"closes", 0, 0, 1, true, "Also closes the menu"},
                            {"does", 0, 0, 3, true, "What else it does. This level anew: also the kept numbers are as they were when the player came here", "Only its channel\0This level anew\0A new game\0Quit the game\0"},
                            {"game", 0, 0, 3, true, "With a .level: go on with this saved game, or begin it in the level when it is empty. For a title screen with more than one game. 0: only go to the level"}}, blue), Needs::Nothing, make, ".level", true},
            {"Slider", "Changes the kept number with the name in its text. setting.sound, setting.mouse, setting.view, setting.vibration and setting.language are settings of the game. In a Canvas with menu on.",
             with(240, 28, {{"low", 0, -10000, 10000, false, "At the left end"}, {"high", 1, -10000, 10000, false, "At the right end"}, {"value", .5f, -10000, 10000, false, "When nothing kept the number yet"}}, blue),
             Needs::Nothing, make, "", true},
            {"Toggle", "Keeps a channel on or off. In a Canvas with menu on.",
             with(240, 32, {size, {"channel", 0, 0, 64, true, "On while this is on"}, {"on", 0, 0, 1, true, "From the start"}}, blue), Needs::Nothing, make, "", true},
            {"Entry", "A line that the player writes, such as a name. Its text is the name that keeps it: {name} shows it, and the number name is how many letters it has. In a Canvas with menu on.",
             with(320, 44, {size, {"most", 20, 1, 100, true, "Letters"}}), Needs::Nothing, make, "", true}};
}
} // namespace engine
