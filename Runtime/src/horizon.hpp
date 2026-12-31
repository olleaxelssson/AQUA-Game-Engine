#pragma once
#include <engine/terrain.hpp>
#include <algorithm>
#include <cmath>

namespace engine {
// Perspective slopes in the dominant horizontal direction. Each bin records a
// complete strip of ridge and its depth. Never extrapolate across an empty bin.
class TerrainHorizon {
    static constexpr int bins = 256;
    struct Edge { float slope = -1e20f, depth = 1e20f; };
    Edge skyline[bins];
    Vec3 eye{};
    bool sideways = false;
    float sign = 0;
public:
    bool build(const Terrain& t, const Matrix& m, const Camera& cam, float error) {
        if (!t.holes.empty() || cam.above || cam.ortho || cam.fov > 100 ||
            m.m[0]!=1 || m.m[5]!=1 || m.m[10]!=1 || m.m[1] || m.m[2] || m.m[4] || m.m[6] || m.m[8] || m.m[9])
            return false;
        const float half = t.size*.5f, step = t.size/t.cells;
        const float x = cam.eye.x-m.m[12], z = cam.eye.z-m.m[14], y = cam.eye.y-m.m[13];
        const float margin = 4*cam.nearPlane;
        if (std::max(std::abs(x),std::abs(z))+margin >= half || y <= t.height(x,z)+error+margin)
            return false;
        auto at = [&](int a,int b) { return t.heights[size_t(b)*(t.cells+1)+a]; };
        // Require clearance over the near segment even on a steep face.
        for(int j=int((z+half-margin)/step); j<=std::min(t.cells,int((z+half+margin)/step)+1); ++j)
            for(int i=int((x+half-margin)/step); i<=std::min(t.cells,int((x+half+margin)/step)+1); ++i)
                if(at(i,j)+error+margin >= y) return false;
        float dx=cam.target.x-cam.eye.x, dz=cam.target.z-cam.eye.z;
        sideways=std::abs(dx)>std::abs(dz);
        sign=(sideways?dx:dz)>0 ? 1.f : -1.f;
        eye=cam.eye;
        float across=sideways?z:x, forward=sideways?x:z;
        bool any=false;
        for(int row=0; row<=t.cells; row+=std::max(1,t.cells/64)) {
            float depth=(row*step-half-forward)*sign;
            if(depth<=margin) continue;
            for(int i=0;i<bins;++i) {
                float a=(across+half+depth*(i-128)/128)/step;
                float b=a+depth/(128*step);
                if(a<0 || b>t.cells) continue;
                float low=1e20f;
                for(int k=int(a);k<=int(std::ceil(b));++k)
                    low=std::min(low,sideways?at(row,k):at(k,row));
                float slope=(low-y-error-.05f)/depth;
                if(slope>skyline[i].slope) skyline[i]={slope,depth}, any=true;
            }
        }
        return any;
    }
    bool hides(float x,float y,float z,float r) const {
        float d=sign*(sideways?x-eye.x:z-eye.z), a=sideways?z-eye.z:x-eye.x;
        if(d<=r+std::abs(a)+r) return false;
        float top=y-eye.y+r;
        float slope=top/(top>0?d-r:d+r);
        int first=int(128+128*(a-r)/(a>r?d+r:d-r));
        int last=int(128+128*(a+r)/(a<-r?d+r:d-r));
        if(first<0 || last>=bins) return false;
        for(int i=first;i<=last;++i)
            if(skyline[i].depth>=d-r || skyline[i].slope<=slope) return false;
        return true;
    }
};
}
