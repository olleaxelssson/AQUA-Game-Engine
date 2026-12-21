#include "rules.h"
#include <iostream>
using namespace firstlight;
#define CHECK(x)                                                                                                       \
    if (!(x)) {                                                                                                        \
        std::cerr << "Failed line " << __LINE__ << ": " #x "\n";                                                       \
        return 1;                                                                                                      \
    }
static bool near(double a, double b) { return std::abs(a - b) <= 1e-9 * std::max(1., std::abs(b)); }
int main(int argc, char** argv) {
    State s;
    CHECK(strike(s) == 1 && !buy(s, 0, 1) && s.count[0] == 0)
    s.light = 15;
    CHECK(affordable(s, 0) == 1 && buy(s, 0, 1) && s.light == 0 && near(rate(s), .2))
    // Ten at once cost the same as ten times one, and "max" never overdraws.
    State one, ten;
    one.light = ten.light = 1e6;
    for (int i = 0; i < 10; i++)
        CHECK(buy(one, 1, 1))
    CHECK(buy(ten, 1, 10) && near(one.light, ten.light))
    for (double v : {0., 14.99, 15., 1e3, 1e9, 1e60, 1e200}) {
        State m;
        m.light = v;
        int n = affordable(m, 0);
        CHECK((n == 0 || buy(m, 0, n)) && m.light >= 0 && (m.count[0] == most || !buy(m, 0, 1)))
    }
    // The 25th doubles all of its kind.
    State d;
    d.count[0] = 24;
    double before = kindRate(d, 0);
    d.count[0] = 25;
    CHECK(near(kindRate(d, 0), before / 24 * 25 * 2))
    // A surge gives five times for its own length only, for any step size.
    State a, b;
    a.count[2] = b.count[2] = 3;
    a.star = b.star = 5;
    CHECK(catchStar(a) && catchStar(b) && !catchStar(a))
    step(a, 30);
    for (int i = 0; i < 300; i++)
        step(b, .1f);
    CHECK(near(a.total, 36 * (30 + 4 * 20.)) && std::abs(a.total - b.total) < .5)
    // Away: half the income, eight hours at most, nothing for a clock that went back.
    State off;
    off.count[1] = 10;
    CHECK(near(away(off, 100), 800) && away(off, -5) == 0 && near(away(off, 1e9), 16 * 8 * 3600 * .5))
    CHECK(number(0) == "0" && number(1.25) == "1.2" && number(999) == "999" && number(1000) == "1.00K" && number(1.999e6) == "1.99M" && number(1e15) == "1.00Qa")
    // Dawn keeps the embers and starts over.
    State early;
    CHECK(!dawn(early))
    early.total = dawnAt * 4, early.count[3] = 9;
    CHECK(dawn(early) && early.embers == 8 && early.nights == 1 && early.count[3] == 0 && early.light == 0)
    // Files: a round trip, and damage is reported.
    std::filesystem::path file = std::filesystem::path(argc > 1 ? argv[1] : ".") / "firstlight-check.txt";
    State kept;
    autoplay(kept, 300);
    save(kept, 1234, file);
    save(kept, 1235, file); // Replaces the first.
    auto back = load(file);
    CHECK(back && back->when == 1235 && back->state.light == kept.light && back->state.count == kept.count && back->state.focus == kept.focus)
    for (const char* bad : {"", "FIRSTLIGHT1 5", "FIRSTLIGHT1 5 1 1 0 0 0 0 5 1 0 0 0 0 0", "FIRSTLIGHT1 5 nan 1 0 0 0 0 5 1 0 0 0 0 0 0 end", "FIRSTLIGHT1 5 1 1 0 0 0 0 5 1 -4 0 0 0 0 0 end"}) {
        std::ofstream(file) << bad;
        bool refused = false;
        try {
            load(file);
        } catch (const std::runtime_error&) {
            refused = true;
        }
        CHECK(refused)
    }
    std::filesystem::remove(file);
    CHECK(!load(file))
    // Pacing: an ordinary player's minutes to the first of each kind and to each dawn.
    State p;
    double lastDawn = 0, minutes[2]{};
    std::array<double, 6> first{};
    for (int night = 0; night < 2; night++) {
        double t = 0;
        for (; embersAtDawn(p) < 1 && t < 3 * 3600; t += 5) {
            autoplay(p, 5);
            for (int k = 0; k < 6 && !night; k++)
                if (p.count[k] && !first[k])
                    first[k] = (t + 5) / 60;
        }
        minutes[night] = t / 60;
        dawn(p);
    }
    std::cout << "Minutes to the first of each:";
    for (double m : first)
        std::cout << ' ' << m;
    std::cout << "\nMinutes to dawn: " << minutes[0] << ", then " << minutes[1] << "\n";
    CHECK(std::is_sorted(first.begin(), first.end()) && first[0] < 1 && first[5] > 0)
    CHECK(minutes[0] > 12 && minutes[0] < 35 && minutes[1] < minutes[0] * .8)
    std::cout << "Firstlight rules passed\n";
}
