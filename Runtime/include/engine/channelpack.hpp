#pragma once
#include <engine/studio.hpp>
#include <algorithm>
#include <cmath>
#include <map>
#include <stdexcept>

namespace engine {
struct MaskChannel {
    std::string file;
    int source = 0, constant = 255;
    bool invert = false;
};

// Masks are linear data. Match the first file's dimensions and sample at texel centers.
inline Image packChannels(const std::array<MaskChannel, 4>& channels) {
    std::map<std::string, Image> sources;
    Image out{1, 1, {}};
    for (auto& ch : channels) {
        if (ch.source < 0 || ch.source > 3 || ch.constant < 0 || ch.constant > 255)
            throw std::invalid_argument("Invalid mask channel or constant");
        if (ch.file.empty() || sources.contains(ch.file))
            continue;
        auto& img = sources.emplace(ch.file, readImage(ch.file)).first->second;
        if (img.width <= 0 || img.height <= 0 || img.pixels.size() != size_t(img.width) * img.height * 4)
            throw std::runtime_error("Invalid image: " + ch.file);
        if (sources.size() == 1)
            out.width = img.width, out.height = img.height;
    }
    out.pixels.resize(size_t(out.width) * out.height * 4);
    for (size_t c = 0; c < channels.size(); ++c) {
        auto& ch = channels[c];
        auto src = ch.file.empty() ? nullptr : &sources.at(ch.file);
        auto sample = [&](int x, int y) {
            if (!src)
                return ch.constant;
            auto at = [&](int i, int j) { return int(src->pixels[4 * (size_t(j) * src->width + i) + ch.source]); };
            if (src->width == out.width && src->height == out.height)
                return at(x, y);
            double u = std::clamp((x + .5) * src->width / out.width - .5, 0., src->width - 1.);
            double v = std::clamp((y + .5) * src->height / out.height - .5, 0., src->height - 1.);
            int i = int(u), j = int(v), right = std::min(i + 1, src->width - 1), bottom = std::min(j + 1, src->height - 1);
            return int(std::round(std::lerp(std::lerp(double(at(i,j)), double(at(right,j)), u-i),
                                            std::lerp(double(at(i,bottom)), double(at(right,bottom)), u-i), v-j)));
        };
        size_t index = c;
        for (int y = 0; y < out.height; ++y)
            for (int x = 0; x < out.width; ++x, index += 4) {
                int value = sample(x, y);
                out.pixels[index] = uint8_t(ch.invert ? 255 - value : value);
            }
    }
    return out;
}
} // namespace engine
