#pragma once
// The words of a game in other languages. A .csv file is a table that Excel and other programs open: the first row names the
// languages, and the first column has the words as the level has them. The component Language uses one.
#include "component.hpp"
namespace engine {
struct WordTable {
    char between = ','; // Or ; as Excel writes it where a comma belongs to numbers.
    std::vector<std::vector<std::string>> rows{{"Words"}};
    static WordTable parse(const std::string& text);
    static WordTable load(const std::filesystem::path& file);
    std::string text() const;
    void save(const std::filesystem::path& file) const; // Keeps the old file when it fails.
    size_t add(const std::vector<std::string>& words);  // A row for each that is not there yet. Returns how many.
    std::shared_ptr<const Components::Words> language(int column) const; // Null for 0, the words of the level, and for one that is not there.
};
// Which of the words for one and for more belongs to a number, from 0. language: "pl" or "pt-BR". Polish has three: 1 plik, 2 pliki, 5 plikow.
// place: of a place in a row. English has four: 1st, 2nd, 3rd, 4th.
size_t pluralOf(std::string_view language, double number, bool place = false);
// What the player can read in this level: screens, stories, cutscenes and the words of keys.
std::vector<std::string> wordsOf(const Level& level);
std::vector<std::string> menuWords(); // Of the menu that an exported game has.
} // namespace engine
