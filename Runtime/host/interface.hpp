#pragma once
// Draws the screens of engine::Interface over a picture at x, y. text: letters are this much larger, where their box has room.
#include <engine/interface.hpp>
#include <bgfx/bgfx.h>
#include "marks.hpp"
#include "picture_font.hpp"
namespace engine {
inline void drawInterface(ImDrawList& d, const std::vector<ScreenShape>& shapes, const Lighting& gpu, float x, float y, float text = 1) {
    for (auto& s : shapes) {
        d.PushClipRect({x + s.cut[0], y + s.cut[1]}, {x + s.cut[2], y + s.cut[3]}, true);
        const ImVec2 a{x + s.x, y + s.y}, b{a.x + s.w, a.y + s.h};
        const auto color = ImGui::ColorConvertFloat4ToU32({s.color.r, s.color.g, s.color.b, s.opacity});
        if (std::abs(s.around) < 1) {
            const auto dial = dialOf(s.around, s.begin);
            std::vector<ImVec2> points;
            for (auto& p : dial)
                points.emplace_back(a.x + s.w * p[0], a.y + s.h * p[1]);
            if (s.kind == ScreenShape::Kind::Box)
                d.AddConcavePolyFilled(points.data(), int(points.size()), color);
            else if (auto t = gpu.pictureOf(s.text); t != UINT16_MAX)
                for (size_t k = 1; k + 1 < points.size(); k++) {
                    auto uv = [&](size_t n) { return ImVec2(dial[n][0], dial[n][1]); };
                    d.AddImageQuad(host::uiPicture(bgfx::TextureHandle{t}), points[0], points[k], points[k + 1], points[k + 1], uv(0), uv(k), uv(k + 1), uv(k + 1), color);
                }
        } else if (s.kind == ScreenShape::Kind::Box)
            d.AddRectFilled(a, b, color, s.size);
        else if (s.kind == ScreenShape::Kind::Line)
            d.AddRect(a, b, color, s.size * 2, s.size);
        else if (s.kind == ScreenShape::Kind::Picture) {
            if (auto t = gpu.pictureOf(s.text); t != UINT16_MAX)
                d.AddImage(host::uiPicture(bgfx::TextureHandle{t}), a, b, {s.from[0], s.from[1]}, {s.from[2], s.from[3]}, color);
        } else {
            auto* own = pictureFont(s.font);
            auto* font = own ? own : ImGui::GetFont();
            const MarkedWords said(s.text, s.marks);
            auto& words = said.words;
            float size = own ? std::round(s.size * text) : s.size * text, wrap = 0; // Whole: else ImGui stretches the picture a little.
            auto fit = [&] {
                wrap = font->CalcTextSizeA(size, FLT_MAX, 0, words.c_str()).x > s.w ? s.w : 0;
                return font->CalcTextSizeA(size, FLT_MAX, wrap, words.c_str());
            };
            auto box = fit();
            for (; size > s.size && box.y > s.h; box = fit())
                size = std::max(s.size, size * .93f);
            said.draw(d, font, size, {a.x + (s.w - box.x) * s.align * .5f, a.y + (s.h - box.y) / 2}, color, wrap);
        }
        d.PopClipRect();
    }
}
} // namespace engine
