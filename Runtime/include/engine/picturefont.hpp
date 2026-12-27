#pragma once
// A font made of pictures: a .fnt file of BMFont in its text form, with its pictures beside it. A Canvas uses it, see host/picture_font.hpp.
#include "studio.hpp"
#include <map>
namespace engine {
struct PictureFont {
    struct Letter {
        int x, y, width, height; // In its picture.
        int left, top, advance;  // From the left end and the top of the line, and to the next letter.
        int page;
    };
    int high = 0, base = 0;           // Pixels from line to line, and from the top of a line to the foot of its letters.
    std::map<uint32_t, Letter> letters; // By their number in Unicode.
    std::map<int, std::string> pages; // The pictures, from the folder of the file.
    static PictureFont load(const std::filesystem::path& file); // Throws when it is damaged. Does not open the pictures.
    std::map<int, Image> pictures(const std::filesystem::path& file) const; // Throws when one is missing, or a letter is outside of it.
};
std::vector<uint8_t> drawLetter(const Image& page, const PictureFont::Letter& letter, int width, int height); // RGBA, at this size.
} // namespace engine
