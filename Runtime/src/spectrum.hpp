#pragma once
#include <array>
#include <cmath>
#include <complex>
#include <algorithm>
#include <cstdint>

namespace engine::coast {
// A deterministic deep-water spectrum. Render and buoyancy share the same periodic tile.
struct Spectrum {
    static constexpr int n=64;
    static constexpr float tau=6.28318530718f, period=48.f;
    using C=std::complex<float>;
    struct Texel {float height,dx,dz,steep;};
    std::array<Texel,n*n> map{};
    std::array<C,n*n> seed{},work{};
    std::array<float,n*n> omega{};
    std::array<C,n/2> roots{};
    double time=-1;
    Spectrum(){
        uint32_t state=91373;
        auto uniform=[&](){state=1664525u*state+1013904223u;return ((state>>8)+1.f)/16777217.f;};
        for(int i=0;i<n/2;i++) roots[i]=std::polar(1.f,tau*i/n);
        float power=0;
        for(int y=0;y<n;y++) for(int x=0;x<n;x++){
            const int i=y*n+x;
            const float kx=(x<n/2?x:x-n)*tau/period,kz=(y<n/2?y:y-n)*tau/period;
            const float k2=kx*kx+kz*kz;
            if(k2==0||x==n/2||y==n/2) continue;
            const float k=std::sqrt(k2), wind=(.94f*kx+.34f*kz)/k;
            const float density=std::exp(-.19f/k2-.09f*k2)*wind*wind*(wind<0?.08f:1.f)/(k2*k2);
            const float amplitude=std::sqrt(-std::log(uniform())*density);
            seed[i]=std::polar(amplitude,tau*uniform());
            power+=std::norm(seed[i]);
            omega[i]=std::sqrt(9.81f*k);
        }
        // Normalize here instead of scaling each inverse transform.
        for(auto& h:seed) h*=.28f/std::sqrt(2*power);
    }
    void inverse(C* a,int stride){
        for(int i=1,j=0;i<n;i++){
            int bit=n/2;
            for(;j&bit;bit>>=1) j^=bit;
            j^=bit;
            if(i<j) std::swap(a[i*stride],a[j*stride]);
        }
        for(int m=2;m<=n;m*=2) for(int b=0;b<n;b+=m) for(int i=0;i<m/2;i++){
            auto& lo=a[(b+i)*stride]; auto& hi=a[(b+i+m/2)*stride];
            C p=hi*roots[i*n/m];
            hi=lo-p; lo+=p;
        }
    }
    void update(double seconds){
        if(time==seconds) return;
        time=seconds;
        for(int y=0;y<n;y++) for(int x=0;x<n;x++){
            int i=y*n+x,j=((n-y)%n)*n+(n-x)%n;
            if(i>j) continue;
            C p=std::polar(1.f,float(std::remainder(-omega[i]*seconds,6.283185307179586)));
            work[i]=seed[i]*p+std::conj(seed[j]*p);
            work[j]=std::conj(work[i]);
        }
        for(int i=0;i<n;i++) inverse(work.data()+i*n,1);
        for(int i=0;i<n;i++) inverse(work.data()+i,n);
        auto h=[&](int x,int y){return work[((y+n)%n)*n+(x+n)%n].real();};
        for(int y=0;y<n;y++) for(int x=0;x<n;x++){
            float a=h(x,y),l=h(x-1,y),r=h(x+1,y),b=h(x,y-1),t=h(x,y+1);
            map[y*n+x]={a,(r-l)*n/(2*period),(t-b)*n/(2*period),4*a-l-r-b-t};
        }
    }
    float at(float x,float z) const {
        x*=n/period; z*=n/period;
        int i=int(std::floor(x)),j=int(std::floor(z));
        auto h=[&](int a,int b){return map[((b%n+n)%n)*n+(a%n+n)%n].height;};
        return std::lerp(std::lerp(h(i,j),h(i+1,j),x-i),std::lerp(h(i,j+1),h(i+1,j+1),x-i),z-j);
    }
};
inline Spectrum& ocean(double seconds){
    thread_local Spectrum cache[2];
    thread_local int recent=0;
    if(cache[recent].time!=seconds){
        recent^=1;
        cache[recent].update(seconds);
    }
    return cache[recent];
}
}

