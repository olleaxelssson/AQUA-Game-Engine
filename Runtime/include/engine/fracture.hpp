#pragma once
#include <engine/flat.hpp>
#include <engine/bevel.hpp>

namespace engine {
// Refine only around the selected edge projectors. All distances are metres.
// Both sides of a UV seam make the same split decisions from positions alone.
inline std::vector<LitVertex> fractureMesh(std::span<const LitVertex> mesh, const Level& level,
                                          int object, float depth, int seed) {
    if (mesh.empty() || mesh.size()%3 || mesh.size()>12000 || !(depth>0 && depth<=2))
        throw std::runtime_error("Use a closed convex mesh up to 4000 triangles and depth up to 2 m");
    auto poses=level.matrices();
    auto column=[](const Matrix& m,int i){return Vec3{m.m[i],m.m[i+1],m.m[i+2]};};
    const auto& m=poses.at(object);
    auto world=[&](Vec3 p){return column(m,0)*p.x+column(m,4)*p.y+column(m,8)*p.z;};
    using Key=std::array<float,3>;
    auto key=[](Vec3 v)->Key{return {v.x,v.y,v.z};};
    std::map<Key,Vec3> unique;
    std::map<std::pair<Key,Key>,int> uses;
    for(size_t i=0;i<mesh.size();i+=3) for(int j=0;j<3;j++){
        Vec3 a=mesh[i+j].pos,b=mesh[i+(j+1)%3].pos;
        unique[key(a)]=a;
        ++uses[std::minmax(key(a),key(b))];
    }
    for(auto& [edge,count]:uses) if(count!=2)
        throw std::runtime_error("Displacement requires a closed manifold");
    Vec3 center{};
    for(auto& [k,p]:unique) center+=p;
    center=center*(1.f/unique.size());
    float extent=0;
    for(auto& [k,p]:unique) extent=std::max(extent,length(world(p-center)));
    for(size_t i=0;i<mesh.size();i+=3){
        Vec3 a=mesh[i].pos;
        Vec3 n=cross(world(mesh[i+1].pos-a),world(mesh[i+2].pos-a));
        if(length(n)<1e-10f) throw std::runtime_error("Collapsed triangle or transform");
        n=n*(1/length(n));
        if(dot(n,world(a-center))<0) n=-n;
        if(dot(n,world(a-center))<extent*1e-6f) throw std::runtime_error("Displacement requires a solid");
        for(auto& [k,p]:unique) if(dot(n,world(p-a))>extent*1e-5f)
            throw std::runtime_error("Use separate convex pieces for structural damage");
    }
    struct Strip {Vec3 mid,axis; float half,width,amount,variation,phase;};
    std::vector<Strip> strips;
    for(size_t i=0;i<poses.size();i++){
        auto& o=level.objects[i];
        if(o.parent!=object || !o.name.starts_with("Edge wear ")) continue;
        for(auto& c:o.components) if(c.type=="Decal" && valueOf(c,"edge",0)>.5f && valueOf(c,"damage",.5f)>0){
            auto& t=poses[i];
            Vec3 x=column(t,0),y=column(t,4),z=column(t,8);
            float denom=std::max(length(cross(x,y)),length(cross(x,z)));
            float width=.5f*std::abs(dot(x,cross(y,z)))/std::max(denom,1e-12f);
            if(width<.0001f) continue;
            strips.push_back({column(t,12)-column(m,12),unit(x),length(x)*.5f,width,
                valueOf(c,"damage",.5f),valueOf(c,"breakup",.65f),valueOf(c,"seed",0)+seed*13.7f});
        }
    }
    if(strips.empty()) throw std::runtime_error("Set damage above zero on at least one edge");
    auto noise=[](float x){
        auto hash=[](int i){
            uint32_t v=uint32_t(i)*0x9e3779b9u;
            v=(v^(v>>16))*0x7feb352du;
            v=(v^(v>>15))*0x846ca68bu;
            return float((v^(v>>16))&65535)/65535.f;
        };
        x=std::fmod(x,1000000.f);
        int i=int(std::floor(x));
        return mix(hash(i),hash(i+1),ease(x-i));
    };
    float maxCut=0;
    std::map<Key,Vec3> sums;
    auto displace=[&](LitVertex& v){
        Vec3 p=world(v.pos);
        float cut=0,stain=0;
        for(auto& s:strips){
            Vec3 delta=p-s.mid;
            float t=std::clamp(dot(delta,s.axis),-s.half,s.half);
            float d=length(delta-s.axis*t)/s.width;
            if(d>=1) continue;
            float u=t/s.width+s.phase;
            float block=noise(u*1.13f), fault=std::abs(noise(u*2.35f+d*.61f)-.5f)*2;
            float grain=noise(u*6.37f+d*5.2f);
            float reach=std::clamp(1.16f*s.amount-.12f+s.variation*((block-.5f)*.96f+
                (fault-.5f)*.23f+(grain-.5f)*.12f),0.f,.97f);
            float inside=std::clamp((reach-d)*4.f,0.f,1.f);
            float fracture=std::max(0.f,reach-d)*(.61f+.17f*fault)+.054f*grain*inside;
            cut=std::max(cut,std::min(depth,s.width*.72f)*fracture*std::min(1.f,s.amount*3));
            stain=std::max(stain,inside*(.22f+.2f*fault+.12f*grain));
        }
        // Positive radial scaling keeps each triangle inside its original
        // cone from the interior point, even when several strips overlap.
        float distance=length(world(v.pos-center));
        cut=std::min(cut,distance*.36f);
        maxCut=std::max(maxCut,cut);
        if(cut>0) v.pos=v.pos+(center-v.pos)*(cut/distance);
        if(cut>0) sums.try_emplace(key(v.pos),Vec3{});
        for(int i=0;i<3;i++) v.color[i]=uint8_t(std::lround(v.color[i]*(1-stain)));
    };
    std::vector<LitVertex> out;
    auto split=[&](auto& self,LitVertex a,LitVertex b,LitVertex c,int level_) -> void {
        if(level_>64 || out.size()>=900000) throw std::runtime_error("Too much fracture detail. Split the mesh into smaller pieces");
        LitVertex tri[]{a,b,c};
        float longest=0;
        int choice=-1;
        for(int i=0;i<3;i++){
            Vec3 p=world(tri[i].pos),q=world(tri[(i+1)%3].pos);
            float len=length(p-q);
            if(len<=longest || len<=extent/48) continue;
            for(auto& s:strips){
                auto delta=(p+q)*.5f-s.mid;
                float t=std::clamp(dot(delta,s.axis),-s.half,s.half);
                float dist=length(delta-s.axis*t);
                if(len>std::max(s.width/5,(dist-s.width)*1.5f)){
                    longest=len;choice=i;break;
                }
            }
        }
        if(choice>=0){
            auto& p=tri[choice];auto& q=tri[(choice+1)%3];auto& r=tri[(choice+2)%3];
            LitVertex mid{(p.pos+q.pos)*.5f,unit(p.normal+q.normal),(p.u+q.u)*.5f,(p.v+q.v)*.5f};
            for(int i=0;i<4;i++) mid.color[i]=uint8_t((int(p.color[i])+q.color[i])/2);
            self(self,p,mid,r,level_+1);self(self,mid,q,r,level_+1);
            return;
        }
        auto old=cross(b.pos-a.pos,c.pos-a.pos);
        bool flip=dot(old,a.normal+b.normal+c.normal)<0;
        displace(a);displace(b);displace(c);
        auto n=cross(b.pos-a.pos,c.pos-a.pos);
        if(length(n)<1e-13f) throw std::runtime_error("Degenerate fracture face");
        n=n*((flip?-1.f:1.f)/length(n));
        for(auto v:{a,b,c}){
            v.normal=n;
            for(float& f:v.tangent) f=0;
            out.push_back(v);
        }
    };
    for(size_t i=0;i<mesh.size();i+=3) split(split,mesh[i],mesh[i+1],mesh[i+2],0);
    if(maxCut==0) throw std::runtime_error("No displacement. Increase damage or strip width");
    // Blend nearby facets while retaining the original crease and fracture lips.
    for(auto& v:out) if(auto i=sums.find(key(v.pos));i!=sums.end()) i->second+=v.normal;
    for(auto& v:out){
        auto i=sums.find(key(v.pos));
        if(i==sums.end()) continue;
        auto avg=unit(i->second,v.normal);
        if(dot(avg,v.normal)>.78f) v.normal=unit(mix(v.normal,avg,.54f));
    }
    computeTangents(out);
    return out;
}
} // namespace engine
