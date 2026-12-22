// Writes where the objects are, so that a test can compare AQUA with an exported game.
#pragma once
#include <engine/studio.hpp>
#include <fstream>
inline void writePoses(const std::string& file, const engine::Level& level, const std::vector<engine::Matrix>& poses) {
    std::ofstream f(file);
    for (size_t i = 0; i < level.objects.size(); i++) {
        f << std::quoted(level.objects[i].name);
        for (int k : {12, 13, 14, 0, 1, 2, 8, 9, 10}) // Place, side and front.
            f << " " << poses[i].m[k];
        f << "\n";
    }
    if (!f.flush())
        throw std::runtime_error("Cannot write " + file);
}
