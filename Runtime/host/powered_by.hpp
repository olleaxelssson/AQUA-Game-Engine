// The screen "Powered by AQUA", which an exported game shows while a level loads.
#pragma once
#include <dear-imgui/imgui.h>
#include <algorithm>
#include <vector>
// loaded: 0 to 1. mark: how much the words show, and cover: how much the ground hides the game. Take mark to 0 before cover:
// the holes in the letters have the color of the ground, so they would show through a ground that is half clear.
inline void drawPoweredBy(ImDrawList& d, float w, float h, float loaded, float mark = 1, float cover = 1) {
    const ImVec4 ground{.035f, .09f, .1f, cover};
    const auto over = [&](float r, float g, float b, float part) { // Mixed here, so that it stays solid.
        part *= mark;
        return ImGui::ColorConvertFloat4ToU32({ground.x + (r - ground.x) * part, ground.y + (g - ground.y) * part, ground.z + (b - ground.z) * part, 1});
    };
    const auto back = ImGui::ColorConvertFloat4ToU32(ground);
    d.AddRectFilled({0, 0}, {w, h}, back);
    if (mark <= 0)
        return;
    const auto paper = over(1, .973f, .918f, 1);
    const float s = std::min(w / 1280, h / 720), middle = w / 2, top = h / 2 - 190 * s, size = .3f * s;
    // Points of Docs/Brand/Concepts/Cube.png, clockwise. 627 is the middle of the cube.
    const auto fill = [&](std::vector<ImVec2> points, ImU32 color, float down, float right = 0) {
        for (auto& p : points)
            p = {middle + (p.x + right - 627) * size, top + down * s + p.y * size};
        d.AddConcavePolyFilled(points.data(), int(points.size()), color);
    };
    const float cube = -169 * .3f, letters = 236 - 853 * .3f;
    fill({{627, 169}, {896, 323}, {896, 628}, {851, 657}, {975, 741}, {1015, 772}, {851, 772}, {762, 714}, {623, 803}, {358, 643}, {360, 323}}, paper, cube);
    fill({{627, 246}, {803, 348}, {627, 450}, {451, 348}}, back, cube);
    fill({{441, 430}, {610, 528}, {610, 698}, {441, 600}}, back, cube);
    fill({{628, 534}, {811, 429}, {811, 628}, {717, 577}, {628, 628}}, back, cube);
    fill({{628, 628}, {694, 668}, {628, 706}}, back, cube);
    for (float right : {0.f, 620.f}) {
        fill({{285, 853}, {360, 853}, {434, 1013}, {376, 1013}, {365, 988}, {279, 988}, {268, 1013}, {210, 1013}}, paper, letters, right);
        fill({{320, 896}, {327, 896}, {349, 947}, {297, 947}}, back, letters, right);
    }
    fill({{462, 853}, {602, 853}, {627, 876}, {627, 985}, {609, 1004}, {627, 1029}, {561, 1029}, {549, 1013}, {462, 1013}, {439, 985}, {439, 876}}, paper, letters);
    fill({{487, 896}, {576, 896}, {576, 969}, {487, 969}}, back, letters);
    fill({{653, 853}, {700, 853}, {700, 969}, {778, 969}, {778, 853}, {828, 853}, {828, 985}, {803, 1013}, {676, 1013}, {653, 985}}, paper, letters);
    auto* font = ImGui::GetFont();
    const char words[] = "POWERED BY";
    const float high = 19 * s, gap = 5 * s;
    const auto wide = [&](const char* c) { return font->CalcTextSizeA(high, FLT_MAX, 0, c, c + 1).x + gap; };
    float x = middle + gap / 2;
    for (auto* c = words; *c; c++)
        x -= wide(c) / 2;
    for (auto* c = words; *c; x += wide(c++))
        d.AddText(font, high, {x, top + 204 * s}, over(1, .973f, .918f, .7f), c, c + 1);
    const ImVec2 a{middle - 126 * s, top + 322 * s}, b{middle + 126 * s, a.y + std::max(2.f, 3 * s)};
    d.AddRectFilled(a, b, over(1, .973f, .918f, .16f));
    d.AddRectFilled(a, {a.x + (b.x - a.x) * std::clamp(loaded, 0.f, 1.f), b.y}, over(.388f, .882f, .812f, 1)); // The color of project files.
}
