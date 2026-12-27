#pragma once
// Draws the letters of an engine::PictureFont as any other font of ImGui.
#include <engine/log.hpp>
#include <engine/picturefont.hpp>
#include <dear-imgui/imgui_internal.h>
#include <cmath>
namespace engine {
struct HeldFont {
    ImFont* font = nullptr;
    PictureFont of;
    std::map<int, Image> pictures;
    std::map<std::filesystem::path, std::filesystem::file_time_type> times; // Of its files, also when one could not be read.
    double next = 0;                                                      // When to look at them again.
};
inline const ImFontLoader* pictureFontLoader() {
    static const auto loader = [] {
        ImFontLoader l;
        l.Name = "pictures";
        l.FontSrcGetGlyphIndexFromCodepoint = [](ImFontAtlas*, ImFontConfig* src, ImWchar letter) { return static_cast<HeldFont*>(src->FontData)->of.letters.contains(letter) ? int(letter) : 0; };
        l.FontBakedInit = [](ImFontAtlas*, ImFontConfig* src, ImFontBaked* baked, void*) {
            auto& f = static_cast<HeldFont*>(src->FontData)->of;
            baked->Ascent = std::round(f.base * baked->Size / f.high), baked->Descent = baked->Ascent - baked->Size;
            return true;
        };
        l.FontBakedLoadGlyph = [](ImFontAtlas* atlas, ImFontConfig* src, ImFontBaked* baked, void*, int index, ImFontGlyph* glyph, float* advance) {
            auto& held = *static_cast<HeldFont*>(src->FontData);
            auto& c = held.of.letters.at(uint32_t(index));
            const float scale = baked->Size / held.of.high, step = std::round(c.advance * scale); // Whole pixels: a letter between two is not sharp.
            if (advance) {
                *advance = step;
                return true;
            }
            glyph->AdvanceX = step;
            if (!c.width || !c.height)
                return true;
            const float wide = std::max(1.f, std::round(c.width * scale)), high = std::max(1.f, std::round(c.height * scale));
            if (wide > 1024 || high > 1024)
                return false;
            const auto place = ImFontAtlasPackAddRect(atlas, int(wide), int(high));
            if (place == ImFontAtlasRectId_Invalid)
                return false;
            glyph->X0 = std::round(c.left * scale), glyph->Y0 = std::round(c.top * scale), glyph->X1 = glyph->X0 + wide, glyph->Y1 = glyph->Y0 + high;
            glyph->Visible = true, glyph->PackId = place;
            const auto pixels = drawLetter(held.pictures.at(c.page), c, int(wide), int(high));
            ImFontAtlasBakedSetFontGlyphBitmap(atlas, baked, src, glyph, ImFontAtlasPackGetRect(atlas, place), pixels.data(), ImTextureFormat_RGBA32, int(wide) * 4);
            return true;
        };
        return l;
    }();
    return &loader;
}
// The font of this .fnt file. Letters that it does not have come from the normal font. nullptr: no file, or it cannot be read.
// Call it before the text of the frame that uses it. Reads the files again when they change.
inline ImFont* pictureFont(const std::string& file) {
    if (file.empty())
        return nullptr;
    static std::map<std::string, HeldFont> all; // The fonts of ImGui point into it.
    auto& held = all[file];
    const double now = ImGui::GetTime();
    if (now < held.next)
        return held.font;
    held.next = now + 1;
    auto timeOf = [](const std::filesystem::path& p) {
        std::error_code none;
        const auto time = std::filesystem::last_write_time(p, none);
        return none ? std::filesystem::file_time_type::min() : time; // In an exported game: in the pack.
    };
    if (!held.times.empty() && std::ranges::all_of(held.times, [&](auto& t) { return timeOf(t.first) == t.second; }))
        return held.font;
    auto& atlas = *ImGui::GetIO().Fonts;
    if (held.font)
        atlas.RemoveFont(std::exchange(held.font, nullptr));
    held.times = {{file, timeOf(file)}};
    try {
        held.of = PictureFont::load(file);
        for (auto& [id, name] : held.of.pages) {
            const auto path = std::filesystem::path(file).parent_path() / name;
            held.times[path] = timeOf(path);
        }
        held.pictures = held.of.pictures(file);
    } catch (const std::exception& e) {
        error("assets", "Cannot use the font {}: {}", file, e.what());
        return nullptr;
    }
    ImFontConfig config;
    config.FontLoader = pictureFontLoader(), config.FontData = &held, config.FontDataSize = int(sizeof(held)), config.FontDataOwnedByAtlas = false;
    config.SizePixels = atlas.Fonts[0]->Sources[0]->SizePixels;
    held.font = atlas.AddFont(&config);
    for (int k = 0; k < atlas.Fonts[0]->Sources.Size; k++) {
        auto normal = *atlas.Fonts[0]->Sources[k];
        normal.MergeMode = true, normal.DstFont = held.font, normal.FontDataOwnedByAtlas = false, normal.FontLoaderData = nullptr;
        atlas.AddFont(&normal);
    }
    return held.font;
}
} // namespace engine
