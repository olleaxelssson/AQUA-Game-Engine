#pragma once
#include <algorithm>
#include <cmath>
#include <vector>

namespace engine::coast {
// The signed offshore distance is positive out to sea. A beach rises 1:8 along +X.
inline float ramp(float a, float b, float x) {
    const float t = std::clamp((x-a)/(b-a), 0.f, 1.f);
    return t*t*(3-2*t);
}
struct Sample { float height, breaking; };
struct Train {
    float h, k, phase[6];
    Train(float height, float length, double time) : h(height), k(6.2831853f / length) {
        for (int i=0; i<6; ++i)
            phase[i] = float(std::fmod(time*std::sqrt(9.81*k*ratio[i]),6.283185307179586));
    }
    static constexpr float ratio[]{1, .71f, 1.41f, 2.23f, 3.65f, 5.12f};
    struct Column {float angle[6],delta[6];};
    static constexpr float weight[]{.59f,.24f,.15f,.085f,.05f,.034f};
    Column column(float d) const {
        Column c{};
        const float shore=ramp(18,1,d);
        const float a=-k*d*(1+.34f*ramp(18,0,d));
        constexpr float across[]{.085f,-.21f,.31f,-.43f,.58f,-.64f};
        for(int i=0;i<6;i++){
            const float lateral=across[i]*(1-.45f*shore);
            c.angle[i]=ratio[i]*a*std::sqrt(1-lateral*lateral)-phase[i];
            c.delta[i]=ratio[i]*k*lateral;
        }
        return c;
    }
    Sample at(float d,float z) const {
        const auto c=column(d);
        float wave=0;
        for(int i=0;i<6;i++) wave+=weight[i]*std::sin(c.angle[i]+c.delta[i]*z);
        return shape(d,wave);
    }
    Sample shape(float d,float wave) const {
        const float shore=ramp(18,1,d);
        // Crest steepens, spills and loses energy on the shallow shelf.
        const float crest = ramp(.22f,.72f,wave);
        const float breaker = ramp(12,5,d)*ramp(-2,3,d);
        const float wash = ramp(-6,4,d);
        const float y = h*(wave*(1+.18f*shore)+(.19f+.35f*breaker)*(wave*wave-.22f))*wash;
        return {y, crest*breaker*ramp(.04f,.6f,h)};
    }
};
struct Pixel {float height, foam, wet, crest;};
struct Field {
    static constexpr int width=192, rows=256;
    static constexpr float step=.25f;
    std::vector<Pixel> pixels;
    std::vector<float> depths;
    double last=-1;
    float x=0,z=0;
    bool advance(double now,float shoreX,float centerZ,float height,float length,float speed) {
        const double elapsed=now-last;
        const bool reset=last<0 || elapsed<0 || elapsed>.5 || x!=shoreX || z!=centerZ;
        if(!reset && elapsed==0) return false;
        if(reset) pixels.assign(width*rows,{});
        last=now; x=shoreX; z=centerZ;
        const float dt=reset?0:float(elapsed);
        const float fade=std::exp(-dt*.72f),dry=std::exp(-dt*.19f);
        const Train waves(height,length,now*speed);
        // Move land to sea so the upstream sample still belongs to the previous frame.
        // Rotate the six phases down each column instead of evaluating 295k sines.
        for(int i=width-1;i>=0;i--){
            const float d=40-(i+.5f)*step;
            const auto c=waves.column(d);
            float sn[6],cs[6],ds[6],dc[6];
            for(int n=0;n<6;n++){
                const float t=c.angle[n]+c.delta[n]*(z+.5f*step-32);
                sn[n]=std::sin(t)*Train::weight[n]; cs[n]=std::cos(t)*Train::weight[n];
                ds[n]=std::sin(c.delta[n]*step); dc[n]=std::cos(c.delta[n]*step);
            }
            for(int j=0;j<rows;j++){
                auto* row=pixels.data()+j*width;
                float wave=0;
                for(int n=0;n<6;n++){
                    wave+=sn[n];
                    const float next=sn[n]*dc[n]+cs[n]*ds[n];
                    cs[n]=cs[n]*dc[n]-sn[n]*ds[n]; sn[n]=next;
                }
                auto a=waves.shape(d,wave);
                const float bed=depths.empty()?d*.125f:depths[j*width+i];
                if(!depths.empty()){
                    // Use the detected bed to place breakers, retaining the gameplay height.
                    const float near=ramp(1.7f,.65f,bed)*ramp(-.18f,.28f,bed);
                    a.breaking=near*ramp(.22f,.72f,wave)*ramp(.04f,.6f,height);
                }
                const float depth=a.height+bed;
                const float back=std::max(0.f,i-dt*speed*(1.2f+1.6f*a.breaking)/step);
                const int b=int(back);
                const float old=std::lerp(row[b].foam,row[std::min(b+1,width-1)].foam,back-b);
                const float edge=ramp(.36f,.02f,depth)*ramp(.625f,0,bed)*ramp(.02f,.3f,height);
                const float foam=std::max(old*fade,std::max(a.breaking,edge*.8f))*ramp(-.08f,.015f,depth);
                row[i]={a.height,foam,std::max(row[i].wet*dry,ramp(-.025f,.02f,depth)),a.breaking};
            }
        }
        return true;
    }
};
inline float blend(float d,float z){return ramp(40,28,d)*ramp(32,25,std::abs(z));}
}

