#pragma once
// The black and the words of a cutscene, over a picture at x, y with size w, h.
#include <engine/sequence.hpp>
#include "marks.hpp"
#include <algorithm>
namespace engine {
inline void drawFilm(ImDrawList& d, const Sequence::Frame& frame, float x, float y, float w, float h, const std::string& hint = {}, float text = 1, float plate = .67f) { // plate: how dark it is behind the words.
    if (frame.black > 0 && frame.black < 1 && frame.shape == Sequence::Circle) {
        constexpr int sides = 128;
        const auto stops = frame.stops(w, h);
        const auto middle = frame.middle(w, h);
        d.PushClipRect({x, y}, {x + w, y + h}, true);
        d.PrimReserve(int(stops.size() - 1) * sides * 6, int(stops.size()) * (sides + 1));
        const auto begin = d._VtxCurrentIdx;
        for (auto& s : stops)
            for (int k = 0; k <= sides; k++) {
                const float a = k * 2 * pi / sides, r = s.at * 1.001f; // A little more: between two of its corners a circle is nearer.
                d.PrimWriteVtx({x + middle[0] + r * std::cos(a), y + middle[1] + r * std::sin(a)}, ImGui::GetFontTexUvWhitePixel(), IM_COL32(0, 0, 0, int(s.black * 255)));
            }
        for (int s = 0; s + 1 < int(stops.size()); s++)
            for (int k = 0; k < sides; k++)
                for (int i : {0, 1, sides + 2, 0, sides + 2, sides + 1})
                    d.PrimWriteIdx(ImDrawIdx(begin + s * (sides + 1) + k + i));
        d.PopClipRect();
    } else if (frame.black > 0 && frame.black < 1 && frame.shape != Sequence::Even) {
        const auto stops = frame.stops(w, h);
        d.PushClipRect({x, y}, {x + w, y + h}, true);
        for (size_t k = 1; k < stops.size(); k++) {
            auto a = stops[k - 1], b = stops[k];
            const bool down = frame.side >= Sequence::Top;
            if (frame.side == Sequence::Right || frame.side == Sequence::Bottom)
                a.at = (down ? h : w) - a.at, b.at = (down ? h : w) - b.at, std::swap(a, b);
            const auto from = IM_COL32(0, 0, 0, int(a.black * 255)), to = IM_COL32(0, 0, 0, int(b.black * 255));
            down ? d.AddRectFilledMultiColor({x, y + a.at}, {x + w, y + b.at}, from, from, to, to) : d.AddRectFilledMultiColor({x + a.at, y}, {x + b.at, y + h}, from, to, to, from);
        }
        d.PopClipRect();
    } else if (frame.black > 0)
        d.AddRectFilled({x, y}, {x + w, y + h}, IM_COL32(0, 0, 0, int(frame.black * 255)));
    auto* font = ImGui::GetFont();
    const float size = std::max(ImGui::GetFontSize(), h / 32) * text, wrap = w * .7f;
    if (frame.line) {
        const MarkedWords said(frame.line->speaker + ": " + frame.line->text);
        auto& words = said.words;
        auto box = font->CalcTextSizeA(size, FLT_MAX, wrap, words.c_str());
        ImVec2 at{x + (w - box.x) / 2, y + h * .92f - box.y};
        d.AddRectFilled({at.x - 10, at.y - 5}, {at.x + box.x + 10, at.y + box.y + 5}, IM_COL32(0, 0, 0, int(plate * 255)), 4);
        if (plate < .5f)
            d.AddText(font, size, {at.x + size / 14, at.y + size / 14}, IM_COL32(0, 0, 0, 220), words.c_str(), nullptr, wrap);
        said.draw(d, font, size, at, IM_COL32(255, 255, 255, 255), wrap);
    }
    if (!hint.empty()) {
        auto box = font->CalcTextSizeA(size * .75f, FLT_MAX, 0, hint.c_str());
        d.AddText(font, size * .75f, {x + w - box.x - 20, y + h - box.y - 14}, IM_COL32(255, 255, 255, 150), hint.c_str());
    }
}
} // namespace engine
