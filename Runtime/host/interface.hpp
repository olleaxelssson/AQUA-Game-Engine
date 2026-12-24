#pragma once
// Draws the screens of engine::Interface over a picture at x, y.
#include <engine/interface.hpp>
#include <bgfx/bgfx.h>
#include <imgui/imgui.h>
namespace engine {
inline void drawInterface(ImDrawList& d, const std::vector<ScreenShape>& shapes, const Lighting& gpu, float x, float y) {
    for (auto& s : shapes) {
        d.PushClipRect({x + s.cut[0], y + s.cut[1]}, {x + s.cut[2], y + s.cut[3]}, true);
        const ImVec2 a{x + s.x, y + s.y}, b{a.x + s.w, a.y + s.h};
        const auto color = ImGui::ColorConvertFloat4ToU32({s.color.r, s.color.g, s.color.b, s.opacity});
        if (s.kind == ScreenShape::Kind::Box)
            d.AddRectFilled(a, b, color, s.size);
        else if (s.kind == ScreenShape::Kind::Line)
            d.AddRect(a, b, color, s.size * 2, s.size);
        else if (s.kind == ScreenShape::Kind::Picture) {
            if (auto t = gpu.pictureOf(s.text); t != UINT16_MAX)
                d.AddImage(ImGui::toId(bgfx::TextureHandle{t}, IMGUI_FLAGS_ALPHA_BLEND, 0), a, b, {0, 0}, {1, 1}, color);
        } else {
            auto* font = ImGui::GetFont();
            const float wide = font->CalcTextSizeA(s.size, FLT_MAX, 0, s.text.c_str()).x, wrap = wide > s.w ? s.w : 0;
            auto box = font->CalcTextSizeA(s.size, FLT_MAX, wrap, s.text.c_str());
            d.AddText(font, s.size, {a.x + (s.w - box.x) * s.align * .5f, a.y + (s.h - box.y) / 2}, color, s.text.c_str(), nullptr, wrap);
        }
        d.PopClipRect();
    }
}
} // namespace engine
