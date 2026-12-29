#include <engine/book.hpp>
#include <engine/component.hpp>
#include <algorithm>
#include <fstream>
#include <sstream>
namespace engine {
template <class T> static const T* named(const std::vector<T>& all, const std::string& name) {
    const auto it = std::ranges::find(all, name, &T::name);
    return it == all.end() ? nullptr : &*it;
}
const Book::Spot* Book::Item::spot(const std::string& n) const { return named(spots, n); }
const Book::Set* Book::set(const std::string& name) const { return named(sets, name); }
const Book::Item* Book::find(Kind kind, const std::string& name) const {
    for (auto& i : items)
        if (i.kind == kind && i.name == name)
            return &i;
    return nullptr;
}
Book Book::load(const std::filesystem::path& file) {
    Book out;
    std::istringstream all(readFile(file));
    Item* item = nullptr;
    Set* set = nullptr;
    int number = 0;
    const auto need = [&](bool good, const std::string& what) {
        if (!good)
            throw std::runtime_error(file.filename().string() + ", line " + std::to_string(number) + ": " + what);
    };
    const auto pair = [&](const std::string& s, char by) {
        const auto parts = splitNames(s.substr(0, s.find(by)), by), rest = splitNames(s.find(by) == s.npos ? "" : s.substr(s.find(by) + 1), '\n');
        need(!parts.empty() && !rest.empty(), std::string("write something before and after ") + by);
        return std::pair{parts[0], rest[0]};
    };
    for (std::string line; std::getline(all, line);) {
        number++;
        if (number == 1 && line.starts_with("\xef\xbb\xbf"))
            line.erase(0, 3);
        const auto from = line.find_first_not_of(" \t\r");
        if (from == line.npos || line[from] == '#')
            continue;
        line = line.substr(from, line.find_last_not_of(" \t\r") - from + 1);
        const auto word = line.substr(0, line.find(' ')), rest = word.size() == line.size() ? "" : line.substr(line.find_first_not_of(' ', word.size()));
        const std::array kinds{"person", "place", "paper", "entry"};
        if (const auto kind = std::ranges::find(kinds, word); kind != kinds.end()) {
            const auto k = Kind(kind - kinds.begin());
            need(!rest.empty(), "write a name after " + word), need(!out.find(k, rest), "there are two with the name " + rest);
            out.items.push_back({.kind = k, .name = rest}), item = &out.items.back(), set = nullptr;
            continue;
        }
        if (word == "group") {
            need(!rest.empty() && !out.set(rest), "write a name that no other group has");
            out.sets.push_back({.name = rest}), set = &out.sets.back(), item = nullptr;
            continue;
        }
        if (set) {
            auto* to = word == "ask" ? &set->ask : word == "miss" ? &set->miss : word == "right" ? &set->right : nullptr;
            need(to, "a group has ask, miss and right, and not " + word);
            *to = rest;
            continue;
        }
        need(item, "begin with person, place, paper, entry or group, and not with " + word);
        if (word == "words")
            item->words += (item->words.empty() ? "" : "\n") + rest;
        else if (word == "when")
            item->when = rest;
        else if (word == "found")
            item->found = rest;
        else if (word == "in")
            item->set = rest;
        else if (word == "wrong")
            item->wrong = true;
        else if (word == "picture") {
            need(!rest.empty() && item->picture.empty(), "write one picture for each page");
            item->picture = (file.parent_path() / std::filesystem::path(std::u8string(rest.begin(), rest.end()))).lexically_normal().generic_string();
        } else if (word == "shape") {
            std::istringstream in(rest);
            need(in >> item->wide >> item->high && item->wide > 0 && item->high > 0, "write how wide and how high the picture is, such as shape 3 2");
        } else if (word == "spot") {
            const auto [name, place] = pair(rest, '=');
            Spot s{.name = name};
            std::istringstream in(place);
            need(in >> s.x >> s.y >> s.w >> s.h && s.w > 0 && s.h > 0, "write left, top, width and height in percent of the picture");
            for (float* v : {&s.x, &s.y, &s.w, &s.h})
                *v /= 100;
            item->spots.push_back(std::move(s));
        } else if (word == "step") {
            const auto [where, says] = pair(rest, '=');
            const auto [paper, spot] = pair(where, '/');
            const auto [ask, miss] = pair(says, '|');
            item->steps.push_back({paper, spot, ask, miss});
        } else
            need(false, "nothing has the word " + word);
    }
    for (auto& i : out.items) {
        if (!i.set.empty() && !out.set(i.set))
            throw std::runtime_error(i.name + ": no group has the name " + i.set);
        for (auto& s : i.steps)
            if (const auto* paper = out.find(Kind::Paper, s.paper); !paper || !paper->spot(s.spot))
                throw std::runtime_error(i.name + ": no paper " + s.paper + " with a spot " + s.spot);
    }
    return out;
}
void Book::copy(const std::filesystem::path& from, const std::filesystem::path& to, const std::function<std::string(const std::filesystem::path&)>& place) {
    const auto pictures = load(from).pictures(); // In the order of their lines.
    std::ifstream in(from, std::ios::binary);
    std::ostringstream out;
    size_t next = 0;
    for (std::string l; std::getline(in, l);) {
        if (std::istringstream words(l); words >> l && l == "picture") {
            const auto name = std::filesystem::absolute(place(pictures.at(next++))).lexically_relative(std::filesystem::absolute(to).parent_path()).generic_u8string();
            out << "picture " << std::string(name.begin(), name.end()) << '\n';
        } else
            out << words.str() << '\n';
    }
    in.close();
    std::ofstream f(to, std::ios::binary);
    f.exceptions(std::ios::failbit | std::ios::badbit);
    f << out.str();
}
std::vector<std::string> Book::pictures() const {
    std::vector<std::string> out;
    for (auto& i : items)
        if (!i.picture.empty())
            out.push_back(i.picture);
    return out;
}
std::vector<std::string> Book::texts() const {
    std::vector<std::string> out{"People", "Places", "Papers", "Entries", "Close", "More", "Read as text", "See the paper", "Put another beside it", "Put it away", "Next", "Lay on top", "Side by side", "It does not belong", "It belongs", "Whole paper", "Lines that you cannot read yet", "You do not have the paper for this yet."};
    for (auto& i : items) {
        out.insert(out.end(), {i.name, i.words, i.found});
        for (auto& s : i.steps)
            out.insert(out.end(), {s.ask, s.miss});
        for (auto& s : i.spots)
            out.push_back(s.name);
    }
    for (auto& s : sets)
        out.insert(out.end(), {s.ask, s.miss, s.right});
    return out;
}
} // namespace engine
