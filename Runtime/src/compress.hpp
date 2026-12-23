#pragma once
// Private to Engine::Runtime.
#include <engine/studio.hpp>
namespace engine {
// The BC7 blocks of a picture and its mipmaps, a quarter of the bytes. Empty when blocks do not fit its size.
std::vector<uint8_t> compress(const Image& image);
} // namespace engine
