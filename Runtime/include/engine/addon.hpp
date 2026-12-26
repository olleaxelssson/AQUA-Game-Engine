#pragma once
// Files that go over the data.pack of a released game. A patch holds what is different in a newer export. A mod is from a player: a level
// of its own, and pictures, sounds and models in place of those of the game. Both have only data, never programs.
#include "studio.hpp"
namespace engine {
std::string versionOf(const std::filesystem::path& folder); // Of the files of an export, before they are packed. The same files give the same one.
// from and to: the folders of two exports of the same game. Throws when their programs are different: a patch cannot change those.
// shortcut: a file that changed is in the patch as a whole, store the differences inside it when large files change a little.
void exportPatch(const std::filesystem::path& from, const std::filesystem::path& to, const std::filesystem::path& file);
// The patches in a folder that fit the open pack, one after the other. Gives a line for each that does not work: the game goes on without it.
// Anybody can make one, so players must get it from the maker of the game.
std::vector<std::string> applyPatches(const std::filesystem::path& folder);

struct Mod {
    std::string name, maker, about; // Of one line.
    std::string level;              // Where it begins, as "mod-forest.level". Empty: it has none. Set by exportMod.
    std::string sum;                // Of all its bytes, from readMod.
    std::filesystem::path file;
    std::string id() const; // Its name in small letters and digits.
};
// level: with all that its exits lead to. replace: a folder whose files take the place of those in the game with the same name. Each can be missing.
void exportMod(std::optional<Level> level, const std::filesystem::path& levelFile, Mod mod, const std::filesystem::path& replace, const std::filesystem::path& file);
Mod readMod(const std::filesystem::path& file); // Throws for a damaged file, a path that leads outside, a program and too much data.
// Puts it over the open pack. Throws, without a change, when the game does not have what its levels need. Gives the names that it replaces nothing with.
// Call keepInside before it.
std::vector<std::string> addMod(const Mod& mod);

std::string sumOf(const std::vector<Mod>& mods); // The same mods in the same order give the same one.
struct ModList { // What the player chose: the files in their order, a later one over the others.
    struct One {
        std::string file;
        bool on = false;
        bool operator==(const One&) const = default;
    };
    std::vector<One> mods;
    static ModList load(const std::filesystem::path& file, const std::filesystem::path& folder); // With new files at the end, off. Without those that are gone.
    void save(const std::filesystem::path& file) const;
};
} // namespace engine
