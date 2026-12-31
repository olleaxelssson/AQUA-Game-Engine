#pragma once
#include <engine/edgedecals.hpp>

namespace engine {
void computeTangents(std::vector<LitVertex>&);

// Offset the supporting planes inward and roll a sphere over their intersection.
// Work in metres so a scaled parent does not turn a circular fillet into an ellipse.
inline std::vector<LitVertex> bevelMesh(std::span<const LitVertex> mesh, const Matrix& pose, float radius, int steps) {
    if (!(radius >= .0001f && radius <= 10) || steps < 1 || steps > 12 ||
        mesh.empty() || mesh.size()%3 || mesh.size()>12000)
        throw std::invalid_argument("Use a rigid mesh up to 4000 triangles, radius 0.0001 to 10 m and 1 to 12 segments");
    auto axis=[&](int i){ return Vec3{pose.m[i],pose.m[i+1],pose.m[i+2]}; };
    Vec3 x=axis(0), y=axis(4), z=axis(8);
    float det=dot(x,cross(y,z));
    if (std::abs(det)<1e-10f) throw std::runtime_error("Collapsed bevel transform");
    auto world=[&](Vec3 p){ return x*p.x+y*p.y+z*p.z; };
    auto local=[&](Vec3 p){ return Vec3{dot(p,cross(y,z)),dot(p,cross(z,x)),dot(p,cross(x,y))}*(1/det); };
    using Key=std::array<float,3>;
    auto key=[](Vec3 v)->Key {return {v.x,v.y,v.z};};
    struct Corner { Vec3 p{}, center{}; std::vector<int> faces; };
    struct Face { Vec3 n; int start; };
    std::map<Key,Corner> corners;
    std::map<std::pair<Key,Key>,std::vector<int>> edges;
    std::vector<Face> faces;
    std::vector<int> plane;
    auto invalid=[](){throw std::runtime_error("Bevel needs a closed convex solid with three distinct planes per corner");};
    for (int i=0;i<int(mesh.size());i+=3) {
        auto a=mesh[i].pos, b=mesh[i+1].pos-a, c=mesh[i+2].pos-a;
        Vec3 n=cross(world(b),world(c));
        if(length(n)<1e-7f) invalid();
        n=n*(1/length(n));
        if ((dot(cross(b,c),mesh[i].normal+mesh[i+1].normal+mesh[i+2].normal)<0) != (det<0)) n=-n;
        int f=0;
        while(f<int(faces.size()) && length(faces[f].n-n)>.0001f) ++f;
        if(f==int(faces.size())) faces.push_back({n,i});
        plane.push_back(f);
        for(int j=0;j<3;j++){
            auto p=mesh[i+j].pos;
            auto& v=corners[key(p)];
            v.p=world(p);
            if(std::ranges::find(v.faces,f)==v.faces.end()) v.faces.push_back(f);
            edges[std::minmax(key(p),key(mesh[i+(j+1)%3].pos))].push_back(i);
        }
    }
    for(auto& [k,v]:corners){
        if(v.faces.size()!=3) invalid();
        auto a=faces[v.faces[0]].n,b=faces[v.faces[1]].n,c=faces[v.faces[2]].n;
        float d=dot(a,cross(b,c));
        if(std::abs(d)<1e-5f) invalid();
        v.center=v.p-(cross(a,b)+cross(b,c)+cross(c,a))*(radius/d);
        for(auto f:faces){
            auto origin=world(mesh[f.start].pos);
            if(dot(v.p-origin,f.n)>1e-5f) invalid();
            if(dot(v.center-origin,f.n)>-radius+1e-5f)
                throw std::runtime_error("Bevel radius too large for adjacent faces");
        }
    }
    struct Sample { Vec3 p,n; };
    auto point=[&](const Corner& v,Vec3 dir){
        auto n=unit(dir);
        return Sample{v.center+n*radius,n};
    };
    std::vector<LitVertex> result;
    std::map<Key,Vec3> weights;
    auto emit=[&](Sample a,Sample b,Sample c,int source){
        Vec3 n=cross(b.p-a.p,c.p-a.p);
        if(dot(n,a.n+b.n+c.n)<0) std::swap(b,c),n=-n;
        float area=length(n);
        if(area<1e-12f) throw std::runtime_error("Degenerate bevel. Adjust the radius");
        n=n*(1/area);
        // Extend the chosen face's UV chart onto the roundover.
        auto& A=mesh[source]; auto& B=mesh[source+1]; auto& C=mesh[source+2];
        Vec3 u=world(B.pos-A.pos),v=world(C.pos-A.pos),w=cross(u,v);
        if(det<0) std::swap(b,c);
        auto triangle=std::array{a,b,c};
        for(int j=0;j<3;j++){
            auto s=triangle[j];
            auto p=triangle[(j+1)%3].p-s.p,q=triangle[(j+2)%3].p-s.p;
            float angle=std::atan2(area,dot(p,q));
            weights[key(local(s.p))]+=n*(angle*area);
            auto delta=s.p-world(A.pos);
            float h=dot(cross(delta,v),w)/dot(w,w), k=dot(cross(u,delta),w)/dot(w,w);
            LitVertex out{local(s.p),s.n,A.u+h*(B.u-A.u)+k*(C.u-A.u),A.v+h*(B.v-A.v)+k*(C.v-A.v)};
            for(int t=0;t<4;t++)
                out.color[t]=uint8_t(std::clamp(std::lround(A.color[t]+h*(B.color[t]-A.color[t])+k*(C.color[t]-A.color[t])),0L,255L));
            result.push_back(out);
        }
    };
    for(int i=0;i<int(mesh.size());i+=3){
        auto at=[&](int j){return point(corners.at(key(mesh[i+j].pos)),faces[plane[i/3]].n*float(steps));};
        emit(at(0),at(1),at(2),i);
    }
    for(auto& [pair,adj]:edges){
        if(adj.size()!=2) invalid();
        int f=plane[adj[0]/3],g=plane[adj[1]/3];
        if(f==g) continue;
        auto& a=corners.at(pair.first); auto& b=corners.at(pair.second);
        if(dot(b.center-a.center,b.p-a.p)<=0) throw std::runtime_error("Reduce bevel radius to avoid overlapping corners");
        auto dir=[&](int j){return faces[f].n*float(steps-j)+faces[g].n*float(j);};
        for(int j=0;j<steps;j++){
            auto p=point(a,dir(j)), q=point(b,dir(j)), r=point(b,dir(j+1)), s=point(a,dir(j+1));
            int src=adj[2*j>=steps];
            emit(p,q,r,src); emit(p,r,s,src);
        }
    }
    for(auto& [k,v]:corners){
        auto a=faces[v.faces[0]],b=faces[v.faces[1]],c=faces[v.faces[2]];
        auto at=[&](int i,int j){return point(v,a.n*float(steps-i-j)+b.n*float(i)+c.n*float(j));};
        for(int i=0;i<steps;i++) for(int j=0;i+j<steps;j++){
            int src=i>=j && i>=steps-i-j?b.start:j>=steps-i-j?c.start:a.start;
            emit(at(i,j),at(i+1,j),at(i,j+1),src);
            if(i+j+1<steps) emit(at(i+1,j),at(i+1,j+1),at(i,j+1),src);
        }
    }
    // Weld across UV splits. Retain the analytic radial direction on curved
    // patches so a long strip cannot overwhelm a small spherical end cap.
    for(auto& vertex:result){
        auto n=vertex.normal;
        auto weighted=unit(weights.at(key(vertex.pos)),n);
        n=unit(mix(n,weighted,.25f));
        vertex.normal=unit(Vec3{dot(x,n),dot(y,n),dot(z,n)});
    }
    computeTangents(result);
    return result;
}
} // namespace engine
