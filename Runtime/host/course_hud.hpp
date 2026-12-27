// The clock, the pickups and the messages of a time trial, for AQUA and for exported games.
#pragma once
#include <engine/course.hpp>
#include <dear-imgui/imgui.h>
#include <format>
struct CourseWords {
    std::string course, name;                 // At the top left, and before the start.
    std::string retry, proceed, move, resume; // The keys, and what to do in a pause.
    float best = 0;                           // Seconds.
    bool paused = false, last = false;        // last: of a campaign.
};
// speed: of the ball, along the ground. s: the size, 1 for a picture of 1152 x 648.
inline void drawCourse(ImDrawList* draw, const engine::Course& run, const engine::Level& level, const CourseWords& words, float speed, float w, float h, float s) {
    namespace ui = ImGui;
    using engine::Course;
    auto ink = IM_COL32(10, 11, 34, 225), white = IM_COL32(246, 249, 255, 255),
         mint = IM_COL32(83, 248, 255, 255), amber = IM_COL32(255, 199, 66, 255),
         red = IM_COL32(255, 73, 118, 255);
    auto label = [&](float x, float y, float size, ImU32 c, const std::string& str, bool center = false) {
        auto* font = ui::GetFont();
        if (center)
            x -= font->CalcTextSizeA(size * s, FLT_MAX, 0, str.c_str()).x / 2;
        draw->AddText(font, size * s, {x, y}, c, str.c_str());
    };
    auto panel = [&](float x, float y, float dx, float dy) {
        draw->AddRectFilled({x, y}, {x + dx * s, y + dy * s}, ink, 10 * s);
    };
    panel(22 * s, 20 * s, 216, 73);
    label(39 * s, 31 * s, 16, mint,
          words.course);
    label(38 * s, 49 * s, 31, white, std::format("{:05.2f} s", run.elapsed));
    panel(w - 238 * s, 20 * s, 216, 73);
    label(w - 218 * s, 31 * s, 16, amber, std::format("CORES     {} / {}", run.collected, run.total));
    for (unsigned i = 0; i < std::min(10u, run.total); ++i) {
        float a = w - 210 * s + i * 19 * s, b = 68 * s, r = 7 * s;
        draw->AddQuadFilled({a, b - r}, {a + r, b}, {a, b + r}, {a - r, b},
                            i < run.collected ? amber : IM_COL32(82, 78, 111, 255));
    }
    bool ready = run.state == Course::State::Ready;
    bool lost = run.state == Course::State::Crashed;
    bool canContinue = run.canResume(), paused = words.paused;
    if (ready && !run.sweepers.empty() && !paused) {
        panel(w * .5f - 213 * s, h - 112 * s, 426, 37);
        label(w * .5f, h - 103 * s, 16, white, "Blue shield     /     Green boost     /     Cyan checkpoint",
              true);
    }
    if (!ready && !paused && !run.over()) {
        int r = 0;
        auto badge = [&](std::string text, ImU32 colour) {
            float top = (103 + 39 * r++) * s;
            panel(22 * s, top, 216, 34);
            label(36 * s, top + 7 * s, 17, colour, text);
        };
        if (run.checkpoint.index != SIZE_MAX)
            badge("CHECKPOINT  /  SAVED", mint);
        if (run.shieldLeft > 0)
            badge(std::format("SHIELD   {:.1f} s", run.shieldLeft), IM_COL32(105, 176, 255, 255));
        if (run.boostLeft > 0)
            badge(std::format("BOOST   {:.1f} s", run.boostLeft), IM_COL32(98, 255, 153, 255));
        if (run.noticeLeft > 0 && !run.flash) {
            panel(w * .5f - 149 * s, 32 * s, 298, 38);
            label(w * .5f, 39 * s, 20, mint, run.notice, true);
        }
    }
    if (ready || paused || run.over()) {
        float y = ready && !paused ? h * .055f : h * .24f;
        panel(w * .5f - 238 * s, y, 476, 124);
        auto heading = lost              ? "SIGNAL LOST"
                       : run.over()      ? (words.last ? "CAMPAIGN CLEAR" : "COURSE CLEAR")
                       : paused          ? "PAUSED"
                                         : words.name.c_str();
        auto fs = std::min(43.f, 430.f / std::max(1.f, ui::GetFont()->CalcTextSizeA(1.f, FLT_MAX, 0, heading).x));
        label(w * .5f, y + 14 * s, fs, lost ? red : mint, heading, true);
        label(w * .5f, y + 69 * s, 18, white,
              run.over() ? (lost ? "Avoid the red gates and stay on the track."
                                 : std::format("Best this session    {:.2f} s", words.best))
              : paused   ? words.resume
                         : "Collect every gold core. Avoid the red gates.",
              true);
        label(w * .5f, y + 94 * s, 16, amber,
              canContinue  ? std::format("{}   /   Continue       {}   /   Full retry", words.proceed, words.retry)
              : run.over() ? words.retry + "   /   Retry"
              : paused     ? std::string()
                           : words.move + "   /   Move to start",
              true);
    } else if (run.atFinish || run.flash > 0) {
        panel(w * .5f - 150 * s, 32 * s, 300, 38);
        label(w * .5f, 39 * s, 20, amber, run.atFinish ? "Collect the remaining cores" : "+1  CORE", true);
    }
    if (!ready && !run.over() && !paused) {
        panel(22 * s, h - 76 * s, 176, 54);
        label(37 * s, h - 68 * s, 19, white, std::format("{:.1f} m/s", speed));
        float fraction = std::min(1.f, speed / level.objects[run.player].driveSpeed);
        draw->AddRectFilled({37 * s, h - 39 * s}, {183 * s, h - 34 * s}, IM_COL32(57, 62, 93, 255), 2);
        draw->AddRectFilled({37 * s, h - 39 * s}, {(37 + 146 * fraction) * s, h - 34 * s}, mint, 2);
    }
}
