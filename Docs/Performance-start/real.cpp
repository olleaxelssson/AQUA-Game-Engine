#include "check.hpp"
#include <algorithm>
#include <chrono>
#include <numeric>
#include <engine/brain.hpp>
using Clock = std::chrono::steady_clock;
static double since(Clock::time_point t) { return std::chrono::duration<double, std::milli>(Clock::now() - t).count(); }
int main(int argc, char** argv) {
    std::cout << std::unitbuf;
    if (argc == 1) {
        for (float hz : {60.f, 120.f}) {
            Level l{.objects = {thing("Floor", {0, -.5f, 0}, {100, 1, 100}, Body::Fixed)}};
            for (int k = 0; k < 200; k++) l.objects.push_back(thing("Man", {(k % 15 - 7) * 4.f, .9f, (k / 15 - 7) * 4.f}, {.6f, 1.8f, .6f}, Body::Fixed, {{"Team", {{"team", float(k % 2 + 3)}}}, {"Senses", {}}}));
            l.validate(); Physics sim(l); Components parts(sim); std::vector<double> t;
            for (int i = 0; i < 600; i++) { auto a = Clock::now(); parts.step(1 / hz); if (i >= 120) t.push_back(since(a)); }
            printf("%.0f Hz, 26 steps in a row:", hz); for (int i = 0; i < 26; i++) printf(" %.1f", t[i]);
            const double mean = std::accumulate(t.begin(), t.end(), 0.) / t.size(); auto idle = std::count_if(t.begin(), t.end(), [&](double v) { return v < mean / 3; });
            std::sort(t.begin(), t.end()); printf("\n  mean %.2f p50 %.2f p95 %.2f, steps below a third of the mean: %.0f %%\n", mean, t[t.size() / 2], t[t.size() * 95 / 100], 100. * idle / t.size());
        }
        return 0;
    }
    const auto home = fs::current_path();
    for (int k = 1; k < argc; k++) try {
        fs::current_path(home);
        auto l = Level::load(argv[k]);
        const auto start = playerStart(l);
        Physics sim(l); Components parts(sim);
        std::optional<Character> who; if (start) who.emplace(sim, start->position);
        std::vector<double> t; parts.measure(true);
        for (int i = 0; i < 600; i++) { auto a = Clock::now(); parts.step(1 / 120.f, who ? &*who : nullptr); if (i >= 120) t.push_back(since(a)); }
        const double mean = std::accumulate(t.begin(), t.end(), 0.) / t.size(); std::sort(t.begin(), t.end());
        const auto costs = parts.costs();
        printf("%-34s objects %5zu step mean %.3f p95 %.3f max %.3f ms  top: %s x%zu %.3f\n", fs::path(argv[k]).filename().string().c_str(), parts.size(), mean, t[t.size() * 95 / 100], t.back(), costs.empty() ? "-" : costs[0].type.c_str(), costs.empty() ? 0 : costs[0].count, costs.empty() ? 0.f : costs[0].mean);
    } catch (const std::exception& e) { printf("%s: skipped, %s\n", fs::path(argv[k]).filename().string().c_str(), e.what()); }
}
