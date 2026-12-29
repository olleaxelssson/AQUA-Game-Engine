#include <engine/book.hpp>
#include <engine/component.hpp>
#include <engine/interface.hpp>
#include <functional>
using namespace engine;
namespace {
struct Rect {
    float x, y, w, h; // From the upper left corner of a screen of 1280 x 720.
};
struct Code : Behaviour {
    using Kind = Book::Kind;
    static constexpr float line = 1.06f, letter = .52f; // Of the size of the letters: how high a line is, and how wide a letter at most.
    std::string file;
    int channel, during, page = -1, from = 0, part_ = 0, near_ = -1; // page: a Kind. from: the first row of the list. part_: of a long text. near_: the ninth of the paper that is large.
    std::array<int, size_t(Kind::Count)> chosen{-1, -1, -1, -1};
    int beside = -1; // The paper at the left, while two are compared.
    bool plain = false, asked = false, top = false, was = false, wasOn = false, wanted = false; // wanted: the channel went on, maybe just before the first paper came.
    float letters = 0;
    size_t there = 0; // How many the player has.
    std::string answer, last;
    std::vector<int> known; // The papers that were there when the book opened before.
    Book book;
    std::vector<Control> parts;
    std::vector<std::pair<std::string, std::function<void()>>> acts; // Of each part: a name for the focus, and what a click does.
    explicit Code(const Component& c) : file(c.file), channel(int(c.values.at("channel"))), during(int(c.values.at("during"))) {}
    void start() override {
        if (file.empty())
            throw std::runtime_error("choose the .book file with its pages");
        book = Book::load(file), build(false);
    }
    bool has(const Book::Item& i) const { return i.when.empty() || world->kept(i.when) > 0; }
    std::vector<int> all(int kind) const { // What the player has, and can read.
        std::vector<int> out;
        for (size_t k = 0; k < book.items.size(); k++)
            if (auto& i = book.items[k]; int(i.kind) == kind && has(i) && !(i.words.empty() && i.picture.empty()))
                out.push_back(int(k));
        return out;
    }
    const Book::Item& item(int k) const { return book.items[size_t(k)]; }
    bool marked(const Book::Item& i) const { return world->kept("mark " + i.name) > 0; }
    size_t found(const Book::Item& i) const { return std::min(i.steps.size(), size_t(std::max(0.f, world->kept("entry " + i.name)))); }

    void update(float) override {
        size_t now = 0;
        for (int k = 0; k < int(Kind::Count); k++)
            now += all(k).size();
        const bool on = channel && world->on(channel);
        if (on && !std::exchange(wasOn, on))
            wanted = true;
        wasOn = on, wanted &= on || now > 0;
        if (now && std::exchange(wanted, false))
            parts[0].open = true, parts[0].closed = false;
        const bool open = parts[0].shown();
        std::function<void()> act;
        for (size_t k = 0; k < parts.size(); k++)
            if (std::exchange(parts[k].clicks, 0) && acts[k].second)
                act = acts[k].second, last = acts[k].first;
        if (act)
            act();
        if (open && !was) {
            if (!std::exchange(asked, true))
                plain = world->letters() > 1.3f;
            answer.clear(), near_ = -1, last.clear();
            const auto papers = all(int(Kind::Paper));
            for (int k : papers) // What is new. Else the page where the player was.
                if (!world->kept("read " + item(k).name) && std::ranges::find(known, k) == known.end()) {
                    page = int(Kind::Paper), choose(k);
                    break;
                }
            known = papers;
            sound();
        }
        if (act || open != was || (open && (now != there || letters != world->letters())))
            build(open);
        if (open != was && during)
            world->send(during, open);
        was = open, there = now;
    }
    void choose(int k) { chosen[size_t(page)] = k, part_ = 0, near_ = -1, beside = -1, top = false, answer.clear(); }

    // ---------------------------------------------------------------- the screen
    Control& add(const char* type, const Rect& r, std::string text, std::map<std::string, float> values = {}) {
        values.insert({{"x", r.x + r.w / 2 - 640}, {"y", r.y + r.h / 2 - 360}, {"width", r.w}, {"height", r.h}}); // From the middle, for windows of another shape.
        parts.push_back(part(type, std::move(text), std::move(values))), acts.push_back({});
        return parts.back();
    }
    static std::map<std::string, float> color(float r, float g, float b, float opacity = 1) { return {{"red", r}, {"green", g}, {"blue", b}, {"opacity", opacity}}; }
    void button(const Rect& r, const std::string& text, const std::string& id, std::function<void()> act, bool lit = false) {
        auto values = lit ? color(.2f, .5f, .62f) : color(.17f, .2f, .25f);
        values["size"] = 20;
        add("Button", r, text, values), acts.back() = {id, std::move(act)};
    }
    size_t across(float wide, float size) const { return std::max<size_t>(8, size_t(wide / (size * letters * letter))); }
    // Where each line begins, as the screen will about break it.
    static std::vector<size_t> linesOf(const std::string& s, size_t wide) {
        std::vector<size_t> out{0};
        size_t gap = 0, along = 0;
        for (size_t i = 0; i < s.size(); i++) {
            if (s[i] == '\n') {
                out.push_back(i + 1), along = 0, gap = 0;
                continue;
            }
            if (s[i] == ' ')
                gap = i + 1;
            if ((s[i] & 0xc0) != 0x80 && ++along > wide && gap > out.back())
                out.push_back(gap), along = size_t(std::count_if(s.begin() + ptrdiff_t(gap), s.begin() + ptrdiff_t(i) + 1, [](char c) { return (c & 0xc0) != 0x80; }));
        }
        return out;
    }
    float highOf(const std::string& s, float wide, float size) const { return float(linesOf(s, across(wide, size)).size()) * size * letters * line; }
    // Words on paper. What has no room is behind More.
    void words(const Rect& r, const std::string& english, float size = 22) {
        add("Image", r, "", color(.93f, .9f, .82f)).settings.values["corner"] = 4;
        const auto s = world->say(english);
        const auto lines = linesOf(s, across(r.w - 40, size));
        const float one = size * letters * line;
        size_t room = size_t(std::max(1.f, (r.h - 32) / one));
        const bool more = lines.size() > room;
        if (more)
            room = size_t(std::max(1.f, (r.h - 84) / one));
        const size_t pages = (lines.size() + room - 1) / room, now = size_t(part_) % pages, first = now * room, end = std::min(lines.size(), first + room);
        const auto to = end < lines.size() ? lines[end] : s.size();
        auto ink = color(.13f, .12f, .12f);
        ink["size"] = size;
        add("Text", {r.x + 20, r.y + 16, r.w - 40, float(end - first) * one}, s.substr(lines[first], to - lines[first]), ink);
        if (more)
            button({r.x + r.w - 170, r.y + r.h - 52, 160, 44}, world->say("More") + std::format("  {}/{}", now + 1, pages), "more", [this] { part_++; });
    }
    Rect fitted(const Rect& r, const Book::Item& i) const {
        const float scale = std::min(r.w / i.wide, r.h / i.high), w = i.wide * scale, h = i.high * scale;
        return {r.x + (r.w - w) / 2, r.y, w, h};
    }
    Rect picture(const Rect& room, const Book::Item& i, float opacity = 1) {
        const auto r = fitted(room, i);
        add("Image", r, "", {{"opacity", opacity}}).settings.file = i.picture;
        return r;
    }
    static Rect within(const Rect& r, const Book::Spot& s) { return {r.x + s.x * r.w, r.y + s.y * r.h, s.w * r.w, s.h * r.h}; }
    void paper(const Rect& r, const Book::Item& i) { // As a picture, or as text.
        world->keep("read " + i.name, 1);
        plain || i.picture.empty() ? words(r, i.words) : void(picture(r, i));
    }
    float message(const std::string& s, float x, float wide, float low) { // Its lower edge is at low. Gives the upper one.
        if (s.empty())
            return low;
        const float size = 20, high = highOf(s, wide - 32, size) + 14;
        add("Image", {x, low - high, wide, high}, "", color(.12f, .16f, .2f)).settings.values["corner"] = 6;
        add("Text", {x + 16, low - high + 7, wide - 32, high - 14}, s, {{"size", size}});
        return low - high - 8;
    }
    std::string sorting(const Book::Item& i) const { // What the player hears about the marks.
        const auto* set = book.set(i.set);
        if (!set)
            return {};
        if (world->kept("sorted " + set->name) > 0)
            return world->say(set->right);
        size_t marks = 0, wrong = 0;
        for (auto& o : book.items)
            if (o.set == i.set)
                marks += marked(o), wrong += o.wrong;
        return world->say(marks == wrong ? set->miss : set->ask) + (marks ? std::format("  (\xc3\x97 {})", marks) : "");
    }
    void mark(int k) {
        auto& i = item(k);
        world->keep("mark " + i.name, marked(i) ? 0.f : 1.f);
        if (std::ranges::all_of(book.items, [&](auto& o) { return o.set != i.set || (has(o) && marked(o) == o.wrong); }))
            world->keep("sorted " + i.set, 1), last.clear(); // The button is gone.
    }
    void marker(const Rect& r, int k) {
        if (auto& i = item(k); !i.set.empty() && !world->kept("sorted " + i.set))
            button(r, marked(i) ? "It belongs" : "It does not belong", "mark" + i.name, [this, k] { mark(k); }, marked(i));
    }

    void build(bool open) {
        const Control old = parts.empty() ? part("Canvas", "", {{"menu", 1}, {"key", 1}, {"order", 44}}) : parts[0];
        parts.assign(1, old), acts.assign(1, {}), letters = world->letters();
        parts[0].clicks = 0;
        if (!open)
            return;
        if (page < 0 || all(page).empty())
            for (page = 0; page + 1 < int(Kind::Count) && all(page).empty();)
                page++;
        const auto list = all(page);
        add("Image", {10, 8, 1260, 704}, "", color(.05f, .07f, .1f, .97f)).settings.values["corner"] = 12;
        const char* names[]{"People", "Places", "Papers", "Entries"};
        float x = 30;
        for (int k = 0; k < int(Kind::Count); k++)
            if (!all(k).empty())
                button({x, 22, 180, 44}, names[k], names[k], [this, k] { page = k, from = 0, choose(chosen[size_t(k)]); }, k == page), x += 188;
        add("Button", {1110, 22, 140, 44}, "Close", color(.17f, .2f, .25f)).settings.values["closes"] = 1;
        parts.back().settings.values["size"] = 20;
        if (list.empty())
            return;
        int& now = chosen[size_t(page)];
        if (std::ranges::find(list, now) == list.end())
            now = list[0];
        if (page == int(Kind::Paper) && beside >= 0)
            compare(list);
        else {
            rows(list);
            page == int(Kind::Paper) ? single(list) : page == int(Kind::Entry) ? entry(item(now)) : person(item(now));
        }
        for (size_t k = 0; k < parts.size(); k++) // The focus stays where the player was.
            if (acts[k].first == (last.empty() ? "row" + item(now).name : last))
                parts[k].begins = true;
    }
    void rows(const std::vector<int>& list) {
        const int most = 12, many = int(list.size()), fits = many > most ? most - 1 : most;
        if (last.empty()) // It just opened.
            from = int(std::ranges::find(list, chosen[size_t(page)]) - list.begin()) / fits * fits;
        for (int k = from; k < std::min(many, from + fits); k++) {
            const int one = list[size_t(k)];
            auto& i = item(one);
            std::string name = world->say(i.name);
            if (i.kind == Kind::Paper && marked(i))
                name = "\xc3\x97 " + name;
            else if (i.kind == Kind::Paper && !world->kept("read " + i.name) && one != chosen[size_t(page)])
                name = "\xe2\x80\xa2 " + name;
            else if (!i.steps.empty() && found(i) == i.steps.size())
                name = "\xe2\x9c\x93 " + name;
            button({30, 84 + 48 * float(k - from), 300, 44}, name, "row" + i.name, [this, one] { choose(one); }, one == chosen[size_t(page)]);
        }
        if (many > most)
            button({30, 84 + 48 * float(fits), 300, 44}, world->say("More") + std::format("  {}/{}", from / fits + 1, (many + fits - 1) / fits), "more rows", [this, many, fits] { from = from + fits < many ? from + fits : 0; });
        const auto closed = std::ranges::count_if(book.items, [&](auto& i) { return int(i.kind) == page && has(i) && i.words.empty() && i.picture.empty(); });
        if (closed && many < most - 1)
            add("Text", {30, 90 + 48 * float(many), 300, 60}, world->say("Lines that you cannot read yet") + std::format(": {}", closed), {{"size", 18}, {"red", .7f}, {"green", .74f}, {"blue", .8f}});
    }
    void person(const Book::Item& i) {
        float left = 350;
        if (!i.picture.empty())
            left += picture({350, 84, 280 * i.wide / i.high, 280}, i).w + 16;
        words({left, 84, 1250 - left, 608}, i.words);
    }
    void single(const std::vector<int>& list) {
        const int k = chosen[size_t(page)];
        auto& i = item(k);
        const float low = message(sorting(i), 350, 900, 640);
        const Rect room{350, 84, 900, low - 84};
        paper(room, i);
        if (!plain && !i.picture.empty()) { // A click on a part of it makes that part large.
            const auto r = fitted(room, i);
            if (near_ >= 0)
                parts.back().from = {float(near_ % 3) / 4, float(near_ / 3) / 4, float(near_ % 3) / 4 + .5f, float(near_ / 3) / 4 + .5f};
            for (int n = 0; n < (near_ < 0 ? 9 : 1); n++) {
                const Rect ninth = near_ < 0 ? Rect{r.x + float(n % 3) * r.w / 3, r.y + float(n / 3) * r.h / 3, r.w / 3, r.h / 3} : r;
                add("Button", ninth, "", {{"opacity", 0}}), acts.back() = {near_ < 0 ? "near" + std::to_string(n) : "far", [this, n] { last = near_ < 0 ? "far" : "near" + std::to_string(near_), near_ = near_ < 0 ? n : -1; }};
            }
        }
        x_ = 350;
        if (near_ >= 0 && !plain)
            below(180, "Whole paper", [this] { near_ = -1; });
        reads(i);
        if (list.size() > 1)
            below(240, "Put another beside it", [this, list, k] { beside = k, near_ = -1, part_ = 0, last = "Next", next(list); });
        marker({x_, 648, 230, 44}, k);
    }
    float x_ = 350; // Where the next button of the lowest row goes.
    void below(float wide, const std::string& text, std::function<void()> act) { button({x_, 648, wide, 44}, text, text, std::move(act)), x_ += wide + 8; }
    void reads(const Book::Item& i) {
        if (!i.picture.empty() && !i.words.empty())
            below(180, plain ? "See the paper" : "Read as text", [this] { plain = !plain, part_ = 0, near_ = -1, top = false, last = plain ? "See the paper" : "Read as text"; });
    }
    void next(const std::vector<int>& list) { // The next paper at the right.
        int& now = chosen[size_t(page)];
        auto at = size_t(std::ranges::find(list, now) - list.begin());
        do
            now = list[++at % list.size()];
        while (now == beside);
    }
    void compare(const std::vector<int>& list) {
        const int k = chosen[size_t(page)];
        auto &a = item(beside), &b = item(k);
        const bool can = !plain && !a.picture.empty() && !b.picture.empty();
        float low = message(sorting(b).empty() ? sorting(a) : sorting(b), 30, 1220, 640);
        const auto title = [&](float x, float wide, const Book::Item& i) { add("Text", {x, 80, wide, 30}, (marked(i) ? "\xc3\x97 " : "") + world->say(i.name), {{"size", 20}, {"align", 1}}); };
        world->keep("read " + b.name, 1);
        if (top && can) {
            title(30, 1220, b);
            picture({30, 112, 1220, low - 112}, b), picture({30, 112, 1220, low - 112}, a, .5f);
        } else {
            if (!a.set.empty() || !b.set.empty())
                low -= 48;
            int n = 0;
            for (auto* i : {&a, &b}) {
                const float x = 30 + 615 * float(n++);
                title(x, 605, *i), paper({x, 112, 605, low - 112}, *i);
                marker({x + 187, low + 4, 230, 40}, i == &a ? beside : k);
            }
        }
        x_ = 30;
        below(160, "Next", [this, list] { part_ = 0, next(list); });
        if (can)
            below(180, top ? "Side by side" : "Lay on top", [this] { top = !top, last = top ? "Side by side" : "Lay on top"; });
        reads(b);
        below(180, "Put it away", [this] { chosen[size_t(page)] = std::exchange(beside, -1), top = false, part_ = 0, last = "Put another beside it"; });
    }
    void entry(const Book::Item& i) {
        const float high = highOf(i.words, 860, 26) + 20;
        if (i.steps.empty())
            return words({350, 84, 900, 608}, i.words, 26);
        words({350, 84, 900, high + 12}, i.words, 26);
        const size_t done = found(i), k = std::min(done, i.steps.size() - 1);
        auto& step = i.steps[k];
        const auto& map = *book.find(Kind::Paper, step.paper);
        const auto* before = k ? book.find(Kind::Paper, i.steps[k - 1].paper) : nullptr;
        if (before && !before->picture.empty()) { // Only when the two places lie on each other, as on two maps.
            const auto &a = *before->spot(i.steps[k - 1].spot), &b = *map.spot(step.spot);
            if (before == &map || a.x >= b.x + b.w || b.x >= a.x + a.w || a.y >= b.y + b.h || b.y >= a.y + a.h)
                before = nullptr;
        } else
            before = nullptr;
        const bool can = has(map) && !map.picture.empty();
        const auto says = done == i.steps.size() ? world->say(i.found) : !can ? world->say("You do not have the paper for this yet.") : (answer.empty() ? "" : world->say(answer) + "\n") + world->say(step.ask);
        const float up = 84 + high + 20, low = message(says, 350, 900, 640);
        if (!can)
            return;
        const auto r = picture({350, up, 900, low - up}, map);
        const auto ring = [&](const Book::Item& of, const Rect& at) { // What was found on it.
            for (size_t n = 0; n < done; n++)
                if (i.steps[n].paper == of.name)
                    add("Image", within(at, *of.spot(i.steps[n].spot)), "", color(.85f, .16f, .1f, .45f));
        };
        if (before && top)
            ring(*before, picture({350, up, 900, low - up}, *before, .5f));
        ring(map, r);
        if (done < i.steps.size())
            for (auto& s : map.spots)
                add("Button", within(r, s), s.name, {{"opacity", 0}, {"size", 4}}), acts.back() = {"spot" + s.name, [this, &i, &step, name = s.name, done] {
                    if (name != step.spot)
                        return void(answer = step.miss);
                    world->keep("entry " + i.name, float(done + 1)), answer.clear(), top = false, last = done + 1 < i.steps.size() ? "next" : "row" + i.name;
                }};
        if (last == "next") // A step was found: the focus goes on to the next one.
            last = before || map.spots.empty() ? "lay" : "spot" + map.spots[0].name;
        if (x_ = 350; before)
            button({x_, 648, 420, 44}, top ? world->say("Put it away") : world->say("Lay on top") + ": " + world->say(before->name), "lay", [this] { top = !top; });
    }
    std::vector<Control*> screen() override { return there || was ? pointers(parts) : std::vector<Control*>{}; }
    void inspect(Values& v) override { v("page", page), v("asked", asked), v("plain", plain); }
};
Script script({.name = "NotebookComponent",
               .help = "A book on the screen with people, places, papers and entries. Tab, or Back on a gamepad, opens it. The player reads papers as pictures or as text, puts two beside each other or on top of each other, marks those that do not belong, and finds the place "
                       "of an entry on them. The .book file has the pages, see A notebook with papers in Components.md. It sets the kept numbers read, mark and the name of a paper, sorted and the name of a group, and entry and the name of an entry: how many of its steps are found",
               .fields = {{"channel", 0, 0, 64, true, "Also opens it, when it goes on. 0: none"},
                          {"during", 0, 0, 64, true, "On while the book is open, so that a story can wait. 0: none"}},
               .make = makeBehaviour<Code>,
               .file = ".book"});
}
