#pragma once
// Draws words with the marks of readMarks. The lines break as in ImDrawList::AddText.
#include <engine/interface.hpp>
#include "ui.hpp"
#include <algorithm>
namespace engine {
struct MarkedWords {
    std::vector<ColoredWords> colored; // Before words, which fills it.
    std::string words;                 // Measure these.
    explicit MarkedWords(const std::string& text, bool marks = true) : words(marks ? readMarks(text, &colored) : text) {}
    void draw(ImDrawList& d, ImFont* font, float size, ImVec2 at, ImU32 color, float wrap) const {
        if (colored.empty())
            return d.AddText(font, size, at, color, words.c_str(), nullptr, wrap);
        const char *const all = words.c_str(), *const end = all + words.size();
        auto mark = colored.begin();
        for (const char* s = all; s < end; at.y += size) {
            const char* stop = std::find(s, end, '\n');
            if (wrap > 0)
                stop = std::min(stop, font->CalcWordWrapPosition(size, s, end, wrap));
            float x = at.x;
            for (const char* from = s; from < stop;) {
                while (mark != colored.end() && all + mark->to <= from)
                    ++mark;
                const bool in = mark != colored.end() && all + mark->from <= from;
                const char* to = mark == colored.end() ? stop : std::min(stop, all + (in ? mark->to : mark->from));
                ImU32 now = color;
                if (in) {
                    auto c = ImGui::ColorConvertU32ToFloat4(color);
                    now = ImGui::ColorConvertFloat4ToU32({mark->color.r, mark->color.g, mark->color.b, mark->opacity * c.w});
                }
                d.AddText(font, size, {x, at.y}, now, from, to);
                x += font->CalcTextSizeA(size, FLT_MAX, 0, from, to).x;
                from = to;
            }
            s = stop;
            if (wrap > 0)
                while (s < end && (*s == ' ' || *s == '\t'))
                    s++;
            if (s < end && *s == '\n')
                s++;
        }
    }
};
} // namespace engine
