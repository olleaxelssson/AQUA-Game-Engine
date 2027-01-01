#include "timing.hpp"
#include <cassert>
#include <limits>
#include <bgfx/bgfx.h>

int main() {
    using namespace aqua_research;
    bgfx::Stats s{};
    s.gpuFrameNum=74;
    s.gpuTimeBegin=10'000'000'000'000'000LL;
    s.gpuTimeEnd=s.gpuTimeBegin+1500;
    s.gpuTimerFreq=1'000'000;
    auto ms=duration_ms(s.gpuTimeBegin,s.gpuTimeEnd,s.gpuTimerFreq);
    assert(ms && *ms==1.5);
    assert(!duration_ms(1,2,0) && !duration_ms(1,1,1) && !duration_ms(2,1,1));
    FrameLog frames;
    assert(frames.accept(s.gpuFrameNum,*ms));
    assert(!frames.accept(s.gpuFrameNum,2.0));
    assert(frames.accept(72,3.0));
    assert(!frames.accept(75,std::numeric_limits<double>::quiet_NaN()));
    assert(frames.samples().size()==2);
    assert(summarize({1,3,2,4}).median==2.5);
    std::vector<double> series;
    for(int i=100;i>0;--i) series.push_back(i);
    auto stats=summarize(series);
    assert(stats.count==100 && stats.p95==95 && stats.p99==99 && stats.median==50.5);
    try { (void)summarize({}); return 1; } catch(const std::invalid_argument&) {}
    return 0;
}
