// The light of real lamps, from IES files.
// From OGRE-Next, IesLoader::loadFromString and convertToImage1D, MIT, Copyright (c) 2000-present Torus Knot Software Ltd. See Docs/Borrowed-code.md.
#include "internal.hpp"
#include <algorithm>
#include <cmath>
#include <sstream>
namespace engine {
std::vector<float> loadBeam(const std::string& file) {
    auto need = [&](bool good, const char* why) {
        if (!good)
            throw std::runtime_error(why + (": " + file));
    };
    std::string text = readText(file);
    need(text.find("IESNA") != text.npos, "Not an IES file");
    need(text.find("TILT") != text.npos, "The IES file has no TILT line");
    const size_t tilt = text.find("TILT=NONE");
    need(tilt != text.npos, "Only IES files with TILT=NONE can be used");
    text.erase(0, tilt + 9);
    std::ranges::replace(text, ',', ' ');
    std::istringstream in(text);
    auto read = [&](std::vector<float>& numbers) {
        for (float& v : numbers)
            need(bool(in >> v) && std::isfinite(v), "The IES file is too short");
    };
    std::vector<float> header(13);
    read(header);
    need(header[0] == 1, "Only IES files with one lamp can be used");
    need(header[3] >= 2 && header[3] <= 10000 && header[4] >= 1 && header[4] <= 10000, "The IES file has a wrong number of angles");
    need(header[5] == 1, "Only IES files of photometric type C can be used");
    const auto down = size_t(header[3]), sides = size_t(header[4]);
    std::vector<float> angles(down), around(sides), candela(down);
    read(angles), read(around), read(candela); // As upstream: the first plane, for all sides.
    need(angles[0] == 0 && angles.back() <= 180, "Only IES files with angles from 0 to 180 can be used");
    need(std::ranges::adjacent_find(angles, std::greater_equal{}) == angles.end(), "The angles in the IES file do not rise");
    const float most = *std::ranges::max_element(candela);
    need(most > 0 && *std::ranges::min_element(candela) >= 0, "The IES file has no light");
    size_t last = angles.size() - 1;
    while (last > 1 && candela[last - 1] <= 0) // A narrow beam uses all steps.
        last--;
    std::vector<float> beam{angles[last] * 3.14159265f / 180};
    for (int x = 0; x < Light::beamSteps; x++) {
        const float angle = angles[last] * float(x) / float(Light::beamSteps - 1);
        const size_t next = std::clamp<size_t>(size_t(std::ranges::lower_bound(angles, angle) - angles.begin()), 1, last);
        const float w = (angle - angles[next - 1]) / (angles[next] - angles[next - 1]);
        beam.push_back(std::lerp(candela[next - 1], candela[next], w) / most);
    }
    return beam;
}
} // namespace engine
