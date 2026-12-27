#include <engine/flat.hpp>
#include <engine/interface.hpp>
#include <engine/log.hpp>
#include <engine/story.hpp>
#include <engine/words.hpp>
#include <algorithm>
#include <cmath>
namespace engine {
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
            (*out)[rows[k][0]] = rows[k][size_t(column)];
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
                            out.push_back(w.text);
                    if (n.kind == Kind::Goal)
                        out.push_back(n.text);
                }
                out.push_back("Continue");
            }
            if (c.type == "Cutscene")
                for (auto& line : Sequence::load(c.file).lines)
                    out.insert(out.end(), {line.speaker, line.text});
        }
    std::erase(out, "");
    return out;
}
std::vector<std::string> menuWords() {
    std::vector<std::string> out{"Resume", "Controls", "Settings", "Saved games", "New game", "Quit", "Back", "Begin again", "Begin again? This game's progress is lost.",
                                 "Empty: begin a new game", "First level", "(now)", "Save this place", "Remove", "There is no more room. Remove a save first.",
                                 "Default controls", "Press a key", "None", "Forward", "Left", "Right", "Run", "Jump", "Use", "Attack", "Dash", "Reload", "Aim", "Crouch",
                                 "Sound", "Mouse speed", "Field of view", "Vibration", "Quality: High", "Quality: Low", "Follow the screen's rate: On", "Follow the screen's rate: Off", "Full screen: On", "Full screen: Off",
                                 "Easier to see and play", "Size of texts", "Size of subtitles", "Dark behind subtitles", "Run, aim, crouch: Hold the key", "Run, aim, crouch: Press once", "Camera shake", "Listen with: Speakers", "Listen with: Headphones", "Motion blur: On", "Motion blur: Off", "Colors: As made", "Colors: Help for red", "Colors: Help for green", "Colors: Help for blue",
                                 "Graphics", "Graphics API: Direct3D 11", "Graphics API: Vulkan", "Graphics API: OpenGL", "Graphics API: Direct3D 12", "The new API starts the next time.", "Photo mode", "Save a picture", "The picture is saved", "The picture is not saved",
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
