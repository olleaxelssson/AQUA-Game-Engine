#include <engine/book.hpp>
#include <engine/flat.hpp>
#include <engine/interface.hpp>
#include <engine/log.hpp>
#include <engine/story.hpp>
#include <engine/words.hpp>
#include <algorithm>
#include <cmath>
namespace engine {
namespace {
enum class PluralCategory { Zero, One, Two, Few, Many, Other };
// From Fling, GetPluralCategory in Language.cpp, MIT, (c) 2019 Ben Hoffman. See Docs/Borrowed-code.md.
PluralCategory pluralCategory(std::string_view code, double number) {
    using enum PluralCategory;
    // The rules are those of the Unicode CLDR. whole: without its fraction.
    const double size = std::min(std::abs(number), 1e15);
    const auto whole = int64_t(size);
    const bool part = size != double(whole);
    const auto mod10 = whole % 10, mod100 = whole % 100;
    auto isOneOf = [&](std::initializer_list<std::string_view> codes) { return std::ranges::find(codes, code) != codes.end(); };
    auto inRange = [](int64_t v, int64_t low, int64_t high) { return v >= low && v <= high; };
    if (isOneOf({"zh", "ja", "ko", "th", "vi", "id", "ms", "lo", "my", "km"}))
        return Other;
    // Five languages that Fling does not have, by the same rules. Not Arabic and Hebrew: the texts of AQUA cannot show them.
    if (code == "sl")
        return part || inRange(mod100, 3, 4) ? Few : mod100 == 1 ? One : mod100 == 2 ? Two : Other;
    if (code == "cy")
        return part ? Other : whole == 0 ? Zero : whole == 1 ? One : whole == 2 ? Two : whole == 3 ? Few : whole == 6 ? Many : Other;
    if (code == "ga")
        return part ? Other : whole == 1 ? One : whole == 2 ? Two : inRange(whole, 3, 6) ? Few : inRange(whole, 7, 10) ? Many : Other;
    if (code == "mt")
        return part ? Other : whole == 1 ? One : whole == 2 ? Two : whole == 0 || inRange(mod100, 3, 10) ? Few : inRange(mod100, 11, 19) ? Many : Other;
    if (code == "is")
        return !part && mod10 == 1 && mod100 != 11 ? One : Other;
    if (isOneOf({"fr", "pt", "hi", "fa", "bn", "gu", "kn", "mr", "zu", "am"}))
        return whole <= 1 ? One : Other;
    if (isOneOf({"ru", "uk", "be"})) {
        if (part)
            return Other;
        if (mod10 == 1 && mod100 != 11)
            return One;
        return inRange(mod10, 2, 4) && !inRange(mod100, 12, 14) ? Few : Many;
    }
    if (isOneOf({"hr", "sr", "bs"})) {
        if (!part && mod10 == 1 && mod100 != 11)
            return One;
        return !part && inRange(mod10, 2, 4) && !inRange(mod100, 12, 14) ? Few : Other;
    }
    if (code == "pl") {
        if (part)
            return Other;
        if (whole == 1)
            return One;
        return inRange(mod10, 2, 4) && !inRange(mod100, 12, 14) ? Few : Many;
    }
    if (isOneOf({"cs", "sk"})) {
        if (part)
            return Many;
        return whole == 1 ? One : inRange(whole, 2, 4) ? Few : Other;
    }
    if (code == "ro") {
        if (!part && whole == 1)
            return One;
        return part || whole == 0 || inRange(mod100, 2, 19) ? Few : Other;
    }
    if (code == "lt") {
        if (part)
            return Many;
        if (mod10 == 1 && !inRange(mod100, 11, 19))
            return One;
        return inRange(mod10, 2, 9) && !inRange(mod100, 11, 19) ? Few : Other;
    }
    if (code == "lv") {
        if (!part && (mod10 == 0 || inRange(mod100, 11, 19)))
            return Zero;
        return !part && mod10 == 1 && mod100 != 11 ? One : Other;
    }
    return !part && whole == 1 ? One : Other;
}
// The word of a place in a row: 1st, 2nd, 3rd, 4th. By the rules of the CLDR too. A language without a code is taken as English.
PluralCategory ordinalCategory(std::string_view code, int64_t n) {
    using enum PluralCategory;
    const auto mod10 = n % 10, mod100 = n % 100;
    auto is = [&](std::initializer_list<std::string_view> codes) { return std::ranges::find(codes, code) != codes.end(); };
    if (is({"", "en"}))
        return mod10 == 1 && mod100 != 11 ? One : mod10 == 2 && mod100 != 12 ? Two : mod10 == 3 && mod100 != 13 ? Few : Other;
    if (code == "sv")
        return (mod10 == 1 || mod10 == 2) && mod100 != 11 && mod100 != 12 ? One : Other;
    if (is({"fr", "ga", "ms", "vi", "ro", "lo"}))
        return n == 1 ? One : Other;
    if (code == "it")
        return n == 8 || n == 11 || n == 80 || n == 800 ? Many : Other;
    if (code == "ca")
        return n == 1 || n == 3 ? One : n == 2 ? Two : n == 4 ? Few : Other;
    if (code == "hu")
        return n == 1 || n == 5 ? One : Other;
    if (code == "uk")
        return mod10 == 3 && mod100 != 13 ? Few : Other;
    if (code == "be")
        return (mod10 == 2 || mod10 == 3) && mod100 != 12 && mod100 != 13 ? Few : Other;
    return Other;
}
// "pl" for "Polski (pl)" and "pt-BR", and nothing for "Polski".
std::string codeOf(std::string name) {
    if (const auto from = name.rfind('('); from != name.npos)
        name = name.substr(from + 1, name.find(')', from) - from - 1);
    name = name.substr(0, name.find_first_of("-_"));
    std::ranges::transform(name, name.begin(), [](unsigned char c) { return char(std::tolower(c)); });
    return name.size() == 2 && std::ranges::all_of(name, [](unsigned char c) { return std::isalpha(c); }) ? name : std::string();
}
// "{coins|moneta|monety|monet}" gets the language that its forms follow: "{coins@pl|...".
std::string withCode(std::string text, const std::string& code) {
    for (size_t at = 0; !code.empty() && (at = text.find('{', at)) != text.npos; at++)
        if (const auto bar = text.find_first_of("|}@", at); bar != text.npos && text[bar] == '|')
            text.insert(bar, "@" + code);
    return text;
}
} // namespace
size_t pluralOf(std::string_view language, double number, bool place) {
    auto category = [&](double n) { return place ? ordinalCategory(language, int64_t(std::min(std::abs(n), 1e15))) : pluralCategory(language, n); };
    std::set<PluralCategory> used; // By whole numbers. A fraction can have another one, which gets the last word.
    for (int n = 0; n < 200; n++)
        used.insert(category(n));
    return size_t(std::distance(used.begin(), used.find(category(number))));
}
WordTable WordTable::parse(const std::string& text) {
    WordTable out;
    out.rows.clear();
    size_t at = text.starts_with("\xef\xbb\xbf") ? 3 : 0; // A mark that Excel needs to read UTF-8.
    const auto head = text.substr(at, text.find('\n', at) - at);
    out.between = std::count(head.begin(), head.end(), ';') > std::count(head.begin(), head.end(), ',') ? ';' : ',';
    std::vector<std::string> row(1);
    bool quoted = false;
    for (; at < text.size(); at++) {
        const char c = text[at];
        if (quoted) {
            if (c != '"')
                row.back() += c;
            else if (at + 1 < text.size() && text[at + 1] == '"')
                row.back() += c, at++;
            else
                quoted = false;
        } else if (c == '"' && row.back().empty())
            quoted = true;
        else if (c == out.between)
            row.emplace_back();
        else if (c == '\n')
            out.rows.push_back(std::exchange(row, std::vector<std::string>(1)));
        else if (c != '\r')
            row.back() += c;
    }
    if (quoted)
        throw std::runtime_error("a quote has no end");
    if (row.size() > 1 || !row[0].empty())
        out.rows.push_back(std::move(row));
    if (out.rows.empty())
        out.rows = {{"Words"}};
    for (size_t k = 1; k < out.rows.size(); k++)
        for (auto& cell : out.rows[k]) // A line break in Excel can be both.
            std::erase(cell, '\r');
    return out;
}
WordTable WordTable::load(const std::filesystem::path& file) {
    try {
        return parse(readFile(file));
    } catch (const std::exception& e) {
        throw std::runtime_error(file.filename().string() + ": " + e.what());
    }
}
std::string WordTable::text() const {
    std::string out = "\xef\xbb\xbf";
    for (auto& row : rows) {
        for (size_t k = 0; k < row.size(); k++) {
            if (k)
                out += between;
            if (row[k].find_first_of(",;\"\n") == std::string::npos) {
                out += row[k];
                continue;
            }
            out += '"';
            for (char c : row[k])
                out += c == '"' ? "\"\"" : std::string(1, c);
            out += '"';
        }
        out += "\r\n";
    }
    return out;
}
void WordTable::save(const std::filesystem::path& file) const {
    writeFile(file, text());
}
size_t WordTable::add(const std::vector<std::string>& words) {
    std::set<std::string> known;
    for (size_t k = 1; k < rows.size(); k++)
        known.insert(rows[k][0]);
    size_t count = 0;
    for (auto& w : words)
        if (!w.empty() && known.insert(w).second)
            rows.push_back(std::vector<std::string>(rows[0].size())), rows.back()[0] = w, count++;
    return count;
}
std::shared_ptr<const Components::Words> WordTable::language(int column) const {
    if (column < 1 || size_t(column) >= rows[0].size())
        return nullptr;
    auto out = std::make_shared<Components::Words>();
    for (size_t k = 1; k < rows.size(); k++)
        if (rows[k].size() > size_t(column) && !rows[k][size_t(column)].empty())
            (*out)[rows[k][0]] = withCode(rows[k][size_t(column)], codeOf(rows[0][size_t(column)]));
    return out;
}
std::vector<std::string> wordsOf(const Level& level) {
    std::vector<std::string> out;
    for (auto& o : level.objects)
        for (auto& c : o.components) {
            if (c.type == "Text" || c.type == "Button" || c.type == "Toggle" || c.type == "Press" || c.type == "Image")
                out.push_back(c.text);
            if (auto* type = findComponent(c.type))
                for (auto& f : type->fields)
                    if (f.kind == ComponentType::Field::Kind::Words) {
                        auto it = c.words.find(f.name);
                        out.push_back(it == c.words.end() ? f.words : it->second);
                    }
            if (c.file.empty())
                continue;
            if (c.type == "Story") {
                for (auto& n : Story::load(c.file).nodes) {
                    using Kind = Story::Kind;
                    if (n.kind == Kind::Say || n.kind == Kind::Choose)
                        out.insert(out.end(), {n.object, n.text});
                    if (n.kind == Kind::Choose)
                        for (auto& w : n.ways)
                            out.insert(out.end(), {w.text, w.reason});
                    if (n.kind == Kind::Goal)
                        out.push_back(n.text);
                }
                out.insert(out.end(), {"Continue", "Earlier"});
            }
            if (c.file.ends_with(".book")) {
                const auto book = Book::load(c.file).texts();
                out.insert(out.end(), book.begin(), book.end());
            }
            if (c.type == "Cutscene")
                for (auto& line : Sequence::load(c.file).lines)
                    out.insert(out.end(), {line.speaker, line.text});
        }
    std::erase(out, "");
    return out;
}
std::vector<std::string> menuWords() {
    std::vector<std::string> out{"Resume", "Controls", "Settings", "Saved games", "New game", "Main menu", "Quit", "Back", "Begin again", "Begin again? This game's progress is lost.",
                                 "Empty: begin a new game", "First level", "(now)", "Save this place", "Remove", "There is no more room. Remove a save first.",
                                 "Default controls", "Press a key", "None", "Forward", "Left", "Right", "Run", "Jump", "Use", "Attack", "Dash", "Reload", "Aim", "Crouch",
                                 "Sound", "Mouse speed", "Field of view", "Vibration", "Quality: High", "Quality: Low", "Follow the screen's rate: On", "Follow the screen's rate: Off", "Full screen: On", "Full screen: Off",
                                 "Easier to see and play", "Size of texts", "Size of subtitles", "Dark behind subtitles", "Run, aim, crouch: Hold the key", "Run, aim, crouch: Press once", "Camera shake", "Listen with: Speakers", "Listen with: Headphones", "Motion blur: On", "Motion blur: Off", "Colors: As made", "Colors: Help for red", "Colors: Help for green", "Colors: Help for blue",
                                 "Graphics", "Graphics API: Direct3D 11", "Graphics API: Vulkan", "Graphics API: OpenGL", "Graphics API: Direct3D 12", "The new API starts the next time.", "Photo mode", "Save a picture", "Save a picture all around", "The picture is saved", "The picture is not saved",
                                 "Play together", "Host this game", "Join", "Address", "Leave", "Players", "The others can join at", "Looking for games in this network",
                                 "Music", "Effects", "Voices", "Motion blur", "Colors", "Quality", "Textures", "On", "Off", "button", "slider", "switch", "line to write", "of", "Mods", "Up", "Play its level", "Open the folder", "Put files with the ending .mod in this folder", "Start the game again to use what you changed", "Start again now", "Speak menus: On", "Speak menus: Off", "Speak subtitles: On", "Speak subtitles: Off"};
    for (auto& t : textureQualities)
        out.push_back(std::string("Textures: ") + t.name);
    for (auto& o : graphicsOptions)
        for (auto* level : std::span(o.levels).first(size_t(o.highest()) + 1))
            out.push_back(std::string(o.label) + ": " + level);
    return out;
}
namespace {
struct Language : Behaviour {
    WordTable table;
    float first;
    int now = -1;
    explicit Language(const Component& c) : first(c.values.at("first")) {
        if (c.file.empty())
            throw std::runtime_error("Choose a .csv file, or press Add the words of this level.");
        table = WordTable::load(c.file);
    }
    void choose() {
        if (const int wanted = int(std::round(world->kept("setting.language", first))); wanted != now)
            world->speak(table.language(now = wanted));
    }
    void start() override {
        choose();
        world->keep("setting.language", float(now)); // For a Slider that shows it.
    }
    void update(float) override { choose(); }
};
} // namespace
std::vector<ComponentType> wordTypes() {
    return {{"Language",
             "The words of the game in other languages, from a table. One object does it for the whole level. The kept number setting.language chooses: 0 is the level's own words, 1 the second column of the table",
             {{"first", 0, 0, 63, true, "The language until the player chooses one"}},
             ComponentType::Needs::Nothing,
             makeBehaviour<Language>,
             ".csv"}};
}
} // namespace engine
