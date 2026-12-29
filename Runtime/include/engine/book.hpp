#pragma once
// What the player finds out, as pages of a book: people, places, papers and entries that lead to a place. NotebookComponent shows it.
#include <array>
#include <filesystem>
#include <functional>
#include <string>
#include <vector>
namespace engine {
struct Book {
    enum class Kind : uint8_t { Person, Place, Paper, Entry, Count };
    struct Spot { // A part of the picture of a paper, such as a house on a map. 0 to 1, from its upper left corner.
        std::string name;
        float x = 0, y = 0, w = 0, h = 0;
    };
    struct Step { // Of an entry: the player finds this spot. miss: what another spot says.
        std::string paper, spot, ask, miss;
    };
    struct Item {
        Kind kind = Kind::Person;
        std::string name, when, picture, words, set, found; // when: it is there when this kept number is more than 0. Empty: always.
        float wide = 3, high = 2;                           // The shape of the picture.
        bool wrong = false;                                 // It does not belong in its set.
        std::vector<Spot> spots;
        std::vector<Step> steps;
        const Spot* spot(const std::string& name) const;
    };
    struct Set { // Papers of which some do not belong.
        std::string name, ask, miss, right;
    };
    std::vector<Item> items;
    std::vector<Set> sets;
    static Book load(const std::filesystem::path& file); // Throws, with the number of the line.
    static void copy(const std::filesystem::path& from, const std::filesystem::path& to, const std::function<std::string(const std::filesystem::path&)>& place); // place: where each picture goes.
    const Item* find(Kind kind, const std::string& name) const;
    const Set* set(const std::string& name) const;
    std::vector<std::string> pictures() const;
    std::vector<std::string> texts() const; // To translate.
};
} // namespace engine
