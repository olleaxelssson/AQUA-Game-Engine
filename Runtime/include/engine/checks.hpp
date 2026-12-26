#pragma once
// Looks through a whole project for what would go wrong in the finished game.
#include "studio.hpp"
namespace engine {
struct ProjectProblem {
    bool serious = true; // Else the game runs, but something in it does nothing.
    std::filesystem::path file; // From the folder of the project.
    std::string object, text;   // object: its name, or empty.
};
// All levels, prefabs and materials: they load, their files exist, exits lead somewhere, and links between objects by name find one.
// play: also plays one second of each level that has a start, and takes what its components complain about. The working folder must be that
// of the project, and the scripts must be loaded. Not on a worker thread with play.
std::vector<ProjectProblem> checkProject(const Project& project, bool play);
struct CheckResult { // One line of a report.
    std::string name;
    std::vector<ProjectProblem> problems;
    double seconds = 0;
};
std::string checkText(const std::vector<CheckResult>& results);  // For a person. Each problem is one line, see readProblems.
std::string checkJunit(const std::vector<CheckResult>& results); // For build servers: JUnit XML. Only serious problems are failures.
std::vector<ProjectProblem> readProblems(const std::string& text); // Of checkText.
} // namespace engine
