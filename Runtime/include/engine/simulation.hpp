#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <stdexcept>

namespace engine {
template <unsigned Hz = 120> struct FixedClock {
    static_assert(Hz > 0);
    static constexpr double step = 1.0 / Hz;
    double remaining = 0;
    template <class Fn> void advance(double dt, Fn fn) {
        if (!std::isfinite(dt))
            return;
        remaining += std::clamp(dt, 0., .25);
        while (remaining + 1e-10 >= step) {
            remaining = std::max(0., remaining - step);
            fn();
        }
    }
    double alpha() const { return remaining / step; }
};

// From Crown, DeltaTimeFilter::filter, MIT, (c) Daniele Bartolini et al. See Docs/Borrowed-code.md.
// The time of a frame without the jitter of the clock, so that motion looks even. What it leaves out or adds comes back within a few frames.
class FrameFilter {
    std::array<double, 12> last{};
    size_t count = 0;
    double before = 0, ahead = 0, cost = 0; // ahead: how much more time it gave than there was.
    int left = 0;

  public:
    double filter(double dt) {
        last[count++ % last.size()] = dt;
        const size_t size = std::min(count, last.size()), out = size > 4 ? 2 : 0; // Without the two shortest and the two longest.
        auto sorted = last;
        std::sort(sorted.begin(), sorted.begin() + std::ptrdiff_t(size));
        double sum = 0;
        for (size_t i = out; i < size - out; i++)
            sum += sorted[i];
        double now = sum / double(size - 2 * out);
        if (size > 1)
            now = std::lerp(before, now, .1);
        before = now, ahead += now - dt;
        if (!left && std::abs(ahead) >= .01)
            left = 8, cost = ahead / 8;
        if (left)
            left--, now -= cost, ahead -= cost;
        if (now < 0)
            ahead -= now, now = 0;
        return now;
    }
};
// Only construct entering cells. Departing cells release their resources through RAII.
template <class Cell, int Size, int Behind, int Ahead> struct CellWindow {
    static_assert(Size > 0 && Behind >= 0 && Ahead >= 0);
    std::map<int, Cell> cells;
    int center = 0;
    void update(double position) {
        double id = std::floor(position / Size);
        if (!std::isfinite(id) || id < -2147483647. + Behind || id > 2147483646. - Ahead)
            throw std::out_of_range("Cell coordinate");
        if (center == int(id) && !cells.empty())
            return;
        int next = int(id);
        for (int i = next - Behind; i <= next + Ahead; i++)
            cells.try_emplace(i, i);
        std::erase_if(cells, [next](auto& p) { return p.first < next - Behind || p.first > next + Ahead; });
        center = next;
    }
};
} // namespace engine
