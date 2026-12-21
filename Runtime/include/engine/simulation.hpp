#pragma once
#include <algorithm>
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
