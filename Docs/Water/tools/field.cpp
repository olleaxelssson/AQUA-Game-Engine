/* Compile with cl /std:c++20 /EHsc /O2 /I Runtime/src Docs/Water/tools/field.cpp */
#include "coast.hpp"
#include <chrono>
#include <cstdio>
#include <cstdlib>
using namespace engine::coast;
int main() {
    using Clock = std::chrono::steady_clock;
    for (int hz : {30,60,120}) {
        Field beach;
        std::vector<double> times;
        for (int frame=0; frame<=hz*6; frame++) {
            const double t=double(frame)/hz;
            const auto start=Clock::now();
            beach.advance(t,14,15,1.15f,19,1);
            if(frame>=hz) times.push_back(std::chrono::duration<double,std::milli>(Clock::now()-start).count());
        }
        std::sort(times.begin(),times.end());
        int foam=0,wet=0;
        float maxError=0;
        Train wave(1.15f,19,6);
        for(int j=0;j<Field::rows;j++){
            for(int i=0;i<Field::width;i++){
                const auto p=beach.pixels[j*Field::width+i];
                const float d=40-(i+.5f)*Field::step;
                const auto actual=wave.at(d,15+(j+.5f)*Field::step-32);
                maxError=std::max(maxError,std::abs(actual.height-p.height));
                if(!(p.foam>=0 && p.foam<=1 && p.wet>=0 && p.wet<=1)) return 1;
                foam+=p.foam>.1f && p.crest==0 && d>3;
                wet+=p.wet>.1f && p.wet<1 && p.height+d*.125f<-.05f;
            }
        }
        std::printf("%d Hz | CPU median %.3f ms | p95 %.3f ms | foam cells after crest %d | drying cells %d | maximum height error %.6f m\n",
            hz,times[times.size()/2],times[times.size()*95/100],foam,wet,maxError);
        if (!foam || !wet || maxError>.0001f) return 2;
    }
}
