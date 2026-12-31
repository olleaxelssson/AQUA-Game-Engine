#pragma once
#include <engine/studio.hpp>
#include <algorithm>
#include <cmath>
#include <fstream>

namespace engine {
struct VertexBrush {
    float target[4]{.28f,.46f,.19f,1};
    bool channel[4]{true,true,true,false};
    float radius=.35f, strength=.85f, falloff=.75f;
    bool dab(std::span<LitVertex> mesh, const Matrix& pose, Vec3 point, float amount, bool erase=false, bool smooth=false) const {
        auto weight=[&](Vec3 p) {
            auto m=pose.m;
            auto delta=[&](int i,float v){return p.x*m[i]+p.y*m[i+4]+p.z*m[i+8]+m[i+12]-v;};
            float x=delta(0,point.x), y=delta(1,point.y), z=delta(2,point.z);
            float d=std::sqrt(x*x+y*y+z*z);
            return std::clamp((radius-d)/std::max(.00001f,radius*falloff),0.f,1.f);
        };
        double average[4]{}, total=0;
        if(smooth) for(auto& v:mesh) {
            float w=weight(v.pos);
            total+=w;
            for(int i=0;i<4;i++) average[i]+=v.color[i]*w;
        }
        bool changed=false;
        for(auto& v:mesh) {
            float w=weight(v.pos)*std::clamp(strength*amount,0.f,1.f);
            if(w<=0) continue;
            for(int i=0;i<4;i++) if(channel[i]) {
                float to=erase?255.f:smooth?float(average[i]/total):target[i]*255;
                auto& c=v.color[i];
                auto next=uint8_t(std::clamp(std::lround(c+(to-c)*w),0L,255L));
                changed|=next!=c;
                c=next;
            }
        }
        return changed;
    }
};
// Immutable snapshots allow undo, redo and duplicated objects to share the source safely.
inline void savePaint(const std::filesystem::path& path, std::span<const LitVertex> mesh) {
    static_assert(sizeof(LitVertex)==52);
    if(mesh.empty() || mesh.size()%3 || mesh.size()>12000000 || std::filesystem::exists(path))
        throw std::runtime_error("Invalid paint snapshot or filename already taken");
    std::ofstream out(path,std::ios::binary);
    out.exceptions(std::ios::badbit|std::ios::failbit);
    out.write("AQUAVP01",8);
    out.write(reinterpret_cast<const char*>(mesh.data()),std::streamsize(mesh.size_bytes()));
    out.close();
}
}
