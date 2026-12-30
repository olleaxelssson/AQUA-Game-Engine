#pragma once
// Private to Engine::Runtime.
#include <engine/studio.hpp>
#include <engine/terrain.hpp>
#include <map>
#include <set>
#include <span>
namespace engine {
constexpr int smallestCompressed = 512; // Pixels of the longer side. Smaller ones save little.
constexpr double worstCompressed = 40;  // The mean of the squared difference of a color: a picture that blocks spoil stays as it is.
// The BC7 blocks of a picture and its mipmaps, a quarter of the bytes. Empty when blocks do not fit its size. error: of the largest size.
std::vector<uint8_t> compress(const Image& image, double* error = nullptr);
// The blocks of a picture with only red and green, half the bytes of RGBA blocks (BC5). For its smaller sizes too.
std::vector<uint8_t> compressTwo(const Image& image);
// What a picture is for, which decides how its smaller sizes are made. Plain: the mean of the bytes, right for roughness and other numbers.
// Color: the mean of the light, as a checker of black and white looks from afar. Cut: the same without what is see-through.
enum class Role : char { Plain = 0, Color = 'c', Cut = 'a', Leaf = 'l' }; // Leaf: as Cut, and as much of it is there in each size, see PostSettings::lively.
Image mipmaps(Image image, Role role = Role::Plain); // Followed by all smaller sizes, each half of the one before, as bgfx expects them.
// A key can end with its role, so that one file can be both a color and numbers. Keys of files never have a new line.
std::string withRole(const std::string& key, Role role); // Those of pictures made in code stay.
std::pair<std::string, Role> roleOf(const std::string& key);
std::vector<uint8_t> imageSource(const std::string& key);         // The bytes of the file, or of the part of a model.
void imageExtent(const std::string& key, int& width, int& height); // Without decoding it.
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
// The normal maps of the four layers of a terrain, then their roughness (red) and shade (green), all with one size. See Terrain::Layer.
struct LayerMaps {
    int size = 0;
    std::array<std::vector<uint8_t>, 8> slices; // With their smaller sizes: BC5, or RG8 without blocks.
    bool blocks = false;
    size_t bytes() const;
};
bool hasMaps(const Terrain& t);
LayerMaps layerMaps(const std::array<Terrain::Layer, 4>& layers, int most, bool canCompress);
void packLayerMaps(const std::array<Terrain::Layer, 4>& layers, const std::filesystem::path& folder);
} // namespace engine
