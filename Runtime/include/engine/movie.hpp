#pragma once
// Writes an .mp4 file, with the encoders of Windows: H.264 pictures, 60 each second, and AAC sound.
// A file with the name .gif becomes a GIF: at most 640 pixels wide, 20 pictures each second, no sound. It plays again and again.
#include "audio.hpp"
#include <cstdint>
#include <filesystem>
#include <memory>
namespace engine {
class Movie {
    struct Data;
    std::unique_ptr<Data> data;

  public:
    static constexpr int rate = 60; // Pictures in a second.
    // Even numbers of pixels. Throws when Windows has no encoder, as for the other functions when a write fails.
    Movie(const std::filesystem::path& file, uint32_t width, uint32_t height);
    ~Movie(); // Without finish, the file does not play.
    // The functions can be called from more than one thread. pitch: bytes of a row. Each pixel is blue, green, red and one byte that does not count.
    void picture(const void* pixels, uint32_t pitch, bool upsideDown = false);
    void sound(const float* samples, int frames); // Left and right in turn, at AudioStream::rate.
    size_t pictures() const;
    void finish();
};
} // namespace engine
