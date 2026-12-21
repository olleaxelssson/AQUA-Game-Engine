#pragma once
// The numbers of the game: income, prices, the falling star, dawn, saved games and time away. No graphics here, so the
// checks can play whole nights in a moment.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <optional>
#include <stdexcept>
#include <string>
namespace firstlight {
struct Kind {
    const char *name, *help;
    double cost, rate; // Of the first one, and light per second for each.
};
constexpr std::array<Kind, 6> kinds{{{"Firefly", "Circles the crystal", 15, .2},
                                     {"Lantern", "Lights the paths", 120, 1.6},
                                     {"Glowcap", "Drinks the dew, breathes light", 1500, 12},
                                     {"Windmill", "Grinds wind into light", 20000, 90},
                                     {"Lighthouse", "Stands on its own rock", 280000, 700},
                                     {"Moon", "Hung up by hand", 4.5e6, 6000}}};
constexpr double growth = 1.15, dawnAt = 5e7, longestAway = 8 * 3600., awayShare = .5;
constexpr int milestone = 25; // Every 25 of a kind doubles that kind.
constexpr float surgeTime = 20, starTime = 14;
constexpr double surgeFactor = 5;
constexpr int most = 2000; // Of one kind. Prices stay far inside a double.
struct State {
    double light = 0, total = 0; // total: made this night.
    double embers = 0;           // From earlier dawns.
    std::array<int, 6> count{};
    int focus = 0, nights = 0;
    double played = 0;
    float surge = 0, untilStar = 40, star = 0; // Seconds. star: how long the falling star stays.
    uint32_t seed = 1;
};
inline double emberBonus(const State& s) { return 1 + .25 * s.embers; }
inline double kindRate(const State& s, int k) {
    return s.count[k] * kinds[k].rate * std::exp2(s.count[k] / milestone) * emberBonus(s);
}
inline double steadyRate(const State& s) {
    double sum = 0;
    for (int k = 0; k < int(kinds.size()); k++)
        sum += kindRate(s, k);
    return sum;
}
inline double boost(const State& s) { return s.surge > 0 ? surgeFactor : 1; }
inline double rate(const State& s) { return steadyRate(s) * boost(s); }
// A strike grows with focus, and takes a share of the income so that it stays worth it.
inline double strikeValue(const State& s) {
    return (std::exp2(s.focus) * emberBonus(s) + steadyRate(s) * .02 * s.focus) * boost(s);
}
inline double focusCost(const State& s) { return 50 * std::pow(8., s.focus); }
inline double price(const State& s, int k, int n) {
    return kinds[k].cost * std::pow(growth, s.count[k]) * (std::pow(growth, n) - 1) / (growth - 1);
}
inline int affordable(const State& s, int k) {
    double first = kinds[k].cost * std::pow(growth, s.count[k]);
    int n = int(std::min(double(most), std::log1p(s.light * (growth - 1) / first) / std::log(growth)));
    n = std::min(n, most - s.count[k]);
    while (n > 0 && price(s, k, n) > s.light) // Rounding near an exact price.
        n--;
    return n;
}
inline void earn(State& s, double v) { s.light += v, s.total += v; }
inline double strike(State& s) {
    double v = strikeValue(s);
    earn(s, v);
    return v;
}
inline bool buy(State& s, int k, int n) {
    if (n < 1 || n > most - s.count[k] || price(s, k, n) > s.light)
        return false;
    s.light -= price(s, k, n);
    s.count[k] += n;
    return true;
}
inline bool buyFocus(State& s) {
    if (s.focus >= 30 || focusCost(s) > s.light)
        return false;
    s.light -= focusCost(s);
    s.focus++;
    return true;
}
inline void step(State& s, float dt) {
    // The part of the step inside the surge counts five times.
    float fast = std::min(dt, s.surge);
    earn(s, steadyRate(s) * (dt + fast * (surgeFactor - 1)));
    s.played += dt;
    s.surge = std::max(0.f, s.surge - dt);
    if (s.star > 0)
        s.star = std::max(0.f, s.star - dt);
    else if ((s.untilStar -= dt) <= 0) {
        s.star = starTime;
        s.seed = s.seed * 1664525u + 1013904223u;
        s.untilStar = 50 + float(s.seed >> 16) / 65536 * 50;
    }
}
inline bool catchStar(State& s) {
    if (s.star <= 0)
        return false;
    s.star = 0;
    s.surge = surgeTime;
    return true;
}
inline double embersAtDawn(const State& s) { return s.total < dawnAt ? 0 : std::floor(4 * std::sqrt(s.total / dawnAt)); }
inline bool dawn(State& s) {
    double won = embersAtDawn(s);
    if (won < 1)
        return false;
    State next;
    next.embers = s.embers + won;
    next.nights = s.nights + 1;
    next.played = s.played;
    next.seed = s.seed;
    s = next;
    return true;
}
// 0: deep night, 1: dawn can come.
inline float sky(const State& s) { return float(std::clamp(std::log10(1 + s.total / 200) / std::log10(1 + dawnAt / 200), 0., 1.)); }
// Light for the seconds away. A clock that went back gives nothing.
inline double away(State& s, double seconds) {
    double v = steadyRate(s) * std::clamp(seconds, 0., longestAway) * awayShare;
    earn(s, v);
    return v;
}
inline std::string number(double v) {
    char t[32];
    const char* names[] = {"", "K", "M", "B", "T", "Qa", "Qi"};
    if (v < 1000)
        std::snprintf(t, sizeof(t), v < 100 && v != std::floor(v) ? "%.1f" : "%.0f", std::floor(v * 10) / 10);
    else {
        int k = int(std::log10(v) / 3 + 1e-9);
        if (k > 6)
            std::snprintf(t, sizeof(t), "%.2e", v);
        else // Cut, not rounded: a price never looks payable before it is.
            std::snprintf(t, sizeof(t), "%.2f%s", std::floor(v / std::pow(1000., k) * 100 + 1e-6) / 100, names[k]);
    }
    return t;
}
struct Saved {
    State state;
    int64_t when = 0; // Seconds since 1970.
};
inline void save(const State& s, int64_t now, const std::filesystem::path& file) {
    if (file.has_parent_path())
        std::filesystem::create_directories(file.parent_path());
    auto part = file;
    part += ".part"; // A crash while writing leaves the earlier save.
    {
        std::ofstream out(part);
        out.precision(17);
        out << "FIRSTLIGHT1 " << now << '\n' << s.light << ' ' << s.total << ' ' << s.embers << ' ' << s.focus << ' ' << s.nights << ' ' << s.played << ' ' << s.untilStar << ' ' << s.seed;
        for (int n : s.count)
            out << ' ' << n;
        out << " end\n";
        if (!out.flush())
            throw std::runtime_error("Cannot write " + part.string());
    }
    std::filesystem::rename(part, file);
}
// No value without a file. Throws when the file is damaged.
inline std::optional<Saved> load(const std::filesystem::path& file) {
    if (!std::filesystem::exists(file))
        return {};
    std::ifstream in(file);
    std::string head, end;
    Saved v;
    State& s = v.state;
    in >> head >> v.when >> s.light >> s.total >> s.embers >> s.focus >> s.nights >> s.played >> s.untilStar >> s.seed;
    bool good = true;
    for (int& n : s.count) {
        in >> n;
        good &= n >= 0 && n <= most;
    }
    in >> end;
    for (double d : {s.light, s.total, s.embers, s.played})
        good &= std::isfinite(d) && d >= 0;
    if (!in || head != "FIRSTLIGHT1" || end != "end" || !good || s.focus < 0 || s.focus > 30 || s.nights < 0 || !(s.untilStar >= 0 && s.untilStar <= 100))
        throw std::runtime_error("The saved game is damaged: " + file.string());
    return v;
}
// An ordinary player, for the checks and for pictures: four strikes a second, catches stars, and buys what pays back first.
inline void autoplay(State& s, double seconds) {
    double strikes = 0;
    for (double t = 0; t < seconds; t += .25) {
        strike(s), strikes++;
        step(s, .25f);
        if (s.star > 0 && s.star < starTime - 3)
            catchStar(s);
        int best = -1;
        double quickest = 1e300;
        for (int k = 0; k < int(kinds.size()); k++) {
            double cost = price(s, k, 1), more = kinds[k].rate * std::exp2(s.count[k] / milestone) * emberBonus(s);
            double pays = std::max(0., cost - s.light) / std::max(1., steadyRate(s) + 4 * strikeValue(s)) + cost / more;
            if (pays < quickest)
                quickest = pays, best = k;
        }
        if (focusCost(s) < s.light * .5)
            buyFocus(s);
        buy(s, best, 1);
    }
}
} // namespace firstlight
