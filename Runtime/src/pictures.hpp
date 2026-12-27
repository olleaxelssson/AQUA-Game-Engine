#pragma once
// Private to Engine::Runtime.
#include <engine/studio.hpp>
#include <map>
#include <set>
#include <span>
namespace engine {
constexpr int smallestCompressed = 512; // Pixels of the longer side. Smaller ones save little.
constexpr double worstCompressed = 40;  // The mean of the squared difference of a color: a picture that blocks spoil stays as it is.
// The BC7 blocks of a picture and its mipmaps, a quarter of the bytes. Empty when blocks do not fit its size. error: of the largest size.
std::vector<uint8_t> compress(const Image& image, double* error = nullptr);
Image mipmaps(Image image);                                       // Followed by all smaller sizes, each half of the one before, as bgfx expects them.
std::vector<uint8_t> imageSource(const std::string& key);         // The bytes of the file, or of the part of a model.
Image decodeImage(std::span<const uint8_t> source, const std::string& key);
// A picture for the graphics card, in the largest size up to most.
struct Picture {
    struct Size {
        std::string key; // Read it with this one.
        size_t bytes;    // In the graphics card.
    };
    Image image; // With mipmaps.
    std::map<int, Size> sizes; // By the pixels of the longer side.
    bool blocks = false;       // The pixels are BC7.
    bool pixelArt = false;     // Stays sharp when it is near.
};
Picture readPicture(const std::string& key, int most, bool canCompress);
std::set<std::string> picturesOf(const Level& level); // Their keys: files and parts of models.
// Puts the prepared picture into folder, for a game. See pictureFolder.
void packPicture(const std::string& key, const std::filesystem::path& folder);
} // namespace engine
