#pragma once
// Packages: parts of one project for another one, in one .aqua-pack file. Prefabs, levels, models, pictures and scripts, with all that they need. See Docs/Packages.md.
// A project has a list of what it took, in Packages/<id>.package. With the sums in it, AQUA knows what the user changed by hand.
#include "studio.hpp"
#include <functional>
#include <set>
namespace engine {
struct Package {
    std::string name, maker, about; // Of one line.
    int version = 1;                // 1 to 1,000,000. A higher one is newer.
    struct File {
        std::string name;    // As "Assets/Models/tree.glb" in the project, or "Door.cpp" in the folder of the scripts.
        bool script = false; // A program. See scripts().
        std::string id, sum; // id: see assetId. Empty for scripts and helpers.
        bool ours = true;    // In a project: it came with the package, and was not there before.
    };
    std::vector<File> files;
    std::filesystem::path from;
    std::string id() const; // Its name in small letters and digits.
    size_t scripts() const { return size_t(std::count_if(files.begin(), files.end(), [](auto& f) { return f.script; })); }
};
struct PackagePlaces {
    std::filesystem::path project, scripts; // The folders. Absolute.
};
// All that these files and scripts need, with them: the files that they refer to, other levels, and the scripts of their objects.
// Throws when something is missing, or is outside the project.
std::vector<Package::File> gather(const PackagePlaces& places, const std::vector<std::filesystem::path>& files, const std::vector<std::string>& scripts);
void exportPackage(const PackagePlaces& places, Package package, const std::filesystem::path& file); // With its files from gather.
Package readPackage(const std::filesystem::path& file); // Throws for a damaged file, a place that leads outside and a program that is not a script.
std::string readPackageFile(const Package& package, const Package::File& file); // Its bytes, such as the text of a script before it is let in.

std::vector<Package> packagesIn(const std::filesystem::path& project); // The lists of what it took. A damaged one is left out, with a warning.
struct PackageChange {
    enum What {
        New,     // Not there.
        Same,    // There, and equal.
        Newer,   // The user did not change the old one.
        Changed, // The user changed it by hand.
        Other,   // The project has another file with this name, from elsewhere.
        Gone,    // The new version does not have it.
    } what;
    Package::File file;
};
std::vector<PackageChange> comparePackage(const Package& package, const PackagePlaces& places);
using Discard = std::function<void(const std::filesystem::path&)>; // Takes a file away, such as to the Recycle Bin.
// Puts it into the project, or brings it to this version. Changed and Other files stay as they are, except those in replace. All or nothing.
void addPackage(const Package& package, const PackagePlaces& places, const std::set<std::string>& replace, const Discard& discard);
// Takes away what came with it, and gives the names that stay: those that the user changed. What another package also has goes over to that one.
std::vector<std::string> removePackage(const Package& taken, const PackagePlaces& places, bool scripts, const Discard& discard);
} // namespace engine
