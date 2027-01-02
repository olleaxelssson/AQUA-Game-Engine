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
        if (s.kind == ScreenShape::Kind::Fade) {
            const auto clear=color & ~IM_COL32_A_MASK;
            const float edge=a.x+s.w*.28f;
            d.AddRectFilledMultiColor(a,{edge,b.y},clear,color,color,clear);
            d.AddRectFilled({edge,a.y},b,color);
        } else if (s.kind == ScreenShape::Kind::Gauge) {
            const float r=std::min(s.w,s.h)*.5f;
            if(r>1) {
                const ImVec2 center{a.x+s.w*.5f,a.y+s.h*.5f};
                auto at=[&](float x,float y){return ImVec2{center.x+r*x,center.y+r*y};};
                auto tint=[&](float red,float green,float blue,float alpha) {
                    return ImGui::ColorConvertFloat4ToU32({red,green,blue,s.opacity*alpha});
                };
                const auto ink=tint(.05f,.046f,.04f,.88f),ivory=tint(1,.95f,.81f,1);
                d.AddCircleFilled(at(0,.055f),r*1.04f,tint(0,0,0,.32f),48);
                d.AddCircleFilled(center,r,ink,48);
                d.AddCircle(center,r*.97f,tint(.94f,.84f,.63f,.45f),48,1);
                d.AddCircle(center,r*.65f,tint(1,.91f,.74f,.25f),48,1);
                const float start=2.04f,sweep=5.345f;
                auto arc=[&](float from,float to,ImU32 shade) {
                    if(to-from<.002f) return;
                    d.PathArcTo(center,r*.806f,from,to,std::max(2,int((to-from)*r*.45f)));
                    d.PathStroke(shade,std::max(1.f,r*.145f));
                };
                const int count=std::max(1,int(s.begin));
                const float step=sweep/count,gap=count==1?0.f:std::min(.062f,step*.3f);
                for(int k=0;k<count;++k) {
                    const float from=start+k*step+gap*.5f;
                    arc(from,from+step-gap,tint(.98f,.92f,.76f,.2f));
                    arc(from,from+(step-gap)*std::clamp(s.around*count-k,0.f,1.f),color);
                }
                d.AddQuadFilled(at(0,.68f),at(.105f,.8f),at(0,.92f),at(-.105f,.8f),color);
                if(s.align==1) {
                    // Heart with a hand-shaped point and two rounded lobes.
                    d.AddCircleFilled(at(-.18f,-.13f),r*.207f,ivory,24);
                    d.AddCircleFilled(at(.18f,-.13f),r*.207f,ivory,24);
                    d.AddTriangleFilled(at(-.354f,-.018f),at(.354f,-.018f),at(0,.365f),ivory);
                } else if(s.align==2) {
                    d.AddQuadFilled(at(.025f,-.43f),at(.28f,-.43f),at(0,.04f),at(-.32f,.04f),ivory);
                    d.AddTriangleFilled(at(-.067f,-.075f),at(.30f,-.075f),at(-.2f,.45f),ivory);
                } else if(s.align==3) {
                    d.AddQuadFilled(at(-.32f,-.32f),at(.32f,-.32f),at(.28f,.105f),at(-.28f,.105f),ivory);
                    d.AddTriangleFilled(at(-.28f,.09f),at(.28f,.09f),at(0,.4f),ivory);
                }
            }
        } else if (std::abs(s.around) < 1) {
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
