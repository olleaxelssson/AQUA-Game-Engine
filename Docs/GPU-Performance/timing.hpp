#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <optional>
#include <stdexcept>
#include <unordered_map>
#include <vector>

namespace aqua_research {
// See bgfx::Stats and bgfx::ViewStats. Pass the GPU frequency, not the CPU clock.
inline std::optional<double> duration_ms(std::int64_t start, std::int64_t finish,
                                         std::int64_t ticks_per_second) noexcept {
    if (ticks_per_second <= 0 || finish <= start) return std::nullopt;
    const auto ticks = std::uint64_t(finish) - std::uint64_t(start);
    return 1000.0 * double(ticks) / double(ticks_per_second);
}

// One bounded capture, one device session, no frame counter wrap.
// Use one instance per frame stream, not one shared among individual views.
// Reset on session change. Keep route matching and warmup exclusion in the caller.
class FrameLog {
    std::unordered_map<std::uint32_t, double> frames_;
public:
    explicit FrameLog(std::size_t estimated = 4096) { frames_.reserve(estimated); }
    bool accept(std::uint32_t frame_id, double ms) {
        if (!std::isfinite(ms) || ms <= 0) return false;
        return frames_.try_emplace(frame_id, ms).second;
    }
    const auto& samples() const noexcept { return frames_; }
};

struct Summary { std::size_t count; double median, p95, p99; };
// Median averages the middle pair. Tail percentiles use nearest rank.
// Call after recording, outside timed sections.
inline Summary summarize(std::vector<double> x) {
    if (x.empty() || !std::ranges::all_of(x, [](double v){return std::isfinite(v) && v > 0;}))
        throw std::invalid_argument("Need finite positive durations");
    std::ranges::sort(x);
    auto n=x.size();
    auto rank=[&](double p){return x[std::size_t(std::ceil(p*double(n)))-1];};
    return {n, x[(n-1)/2]*0.5+x[n/2]*0.5, rank(.95), rank(.99)};
}
} // namespace aqua_research
