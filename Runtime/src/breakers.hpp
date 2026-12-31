#pragma once
#include "coast.hpp"
#include <bx/math.h>
#include "spectrum.hpp"
#include <engine/terrain.hpp>
#include <engine/studio.hpp>

namespace engine::coast {
// Rasterize fixed banks in world space. A vertical line through an oriented box
// becomes a local ray. The last intersection is the bed elevation.
inline std::vector<float> depths(const Level& level,std::span<const Matrix> poses,float x,float z,float sea){
    std::vector<float> bed(Field::width*Field::rows,20.f);
    for(size_t id=0;id<level.objects.size();++id){
        const auto& o=level.objects[id];
        const auto* t=o.terrain.get();
        if(!o.visible || (!t && (o.model!="@box" || o.body!=Body::Fixed || o.trigger))) continue;
        const auto& m=poses[id].m;
        if(!t && (std::hypot(m[0],m[2])<2 || std::hypot(m[8],m[10])<2)) continue;
        Matrix inverse;
        bx::mtxInverse(inverse.m,m);
        const auto& a=inverse.m;
        for(int j=0;j<Field::rows;j++) for(int i=0;i<Field::width;i++){
            const float X=x-40+(i+.5f)*Field::step,Z=z-32+(j+.5f)*Field::step;
            float p[3];
            for(int k=0;k<3;k++) p[k]=a[k]*X+a[8+k]*Z+a[12+k];
            float top=-1e9f;
            if(t){
                if(std::abs(p[0])>t->size*.5f || std::abs(p[2])>t->size*.5f) continue;
                top=m[13]+m[5]*t->height(p[0],p[2]);
            }else{
                float low=-1e9f;top=1e9f;
                for(int k=0;k<3;k++){
                    if(std::abs(a[4+k])<1e-7f){
                        if(std::abs(p[k])>.5f) {top=-1e9f;break;}
                    }else{
                        float l=(-.5f-p[k])/a[4+k],h=(.5f-p[k])/a[4+k];
                        low=std::max(low,std::min(l,h));top=std::min(top,std::max(l,h));
                    }
                }
                if(top<low || low>sea) continue;
            }
            auto& depth=bed[j*Field::width+i];
            depth=std::min(depth,sea-top);
        }
    }
    return bed;
}

// Follow local crest maxima. Join adjacent transects only while the crest is continuous.
struct Breakers {
    std::vector<LitVertex> sheet,mist;
    void generate(const Field& f,float sea,float curl,float spray){
        sheet.clear();mist.clear();
        if(curl<=0 && spray<=0) return;
        struct Lip {float x,y,z,p;};
        std::vector<Lip> prev,row;
        auto vertex=[](Lip p,float t){
            const float angle=-1.45f+(3.5f+.96f*p.p)*t;
            float radius=.56f*p.p;
            const float x=p.x+radius*(1-std::cos(angle)),y=p.y+radius*(-.17f+std::sin(angle));
            return LitVertex{{x,y,p.z},{-std::cos(angle),std::sin(angle),0},t,p.p};
        };
        for(int j=1;j<Field::rows-1;j++){
            row.clear();
            const auto* r=f.pixels.data()+j*Field::width;
            for(int i=3;i<Field::width-4;i++){
                if(r[i].crest<.08f || r[i].height<r[i-1].height || r[i].height<=r[i+1].height) continue;
                const float offset=.5f*(r[i+1].height-r[i-1].height)/std::max(.00001f,2*r[i].height-r[i-1].height-r[i+1].height);
                float z=(j+.5f)*Field::step-32;
                const float group=.69f+.21f*std::sin(z*.77f+f.z)+.1f*std::sin(z*1.61f);
                const float strength=ramp(.08f,.9f,r[i].crest)*ramp(25,21,std::abs(z))*group;
                if(strength<=.001f) continue;
                Lip p{f.x-40+(i+.5f+offset)*Field::step,sea+r[i].height-.065f,f.z+z,strength*curl};
                row.push_back(p);
                for(auto q:prev){
                    if(curl<=0 || std::abs(q.x-p.x)>.7f || sheet.size()>54000) continue;
                    for(int k=0;k<14;k++){
                        float a=k/14.f,b=(k+1)/14.f;
                        auto v=vertex(p,a),w=vertex(q,a),u=vertex(p,b),t=vertex(q,b);
                        sheet.insert(sheet.end(),{v,w,u,w,t,u});
                    }
                    break;
                }
                if(spray>0 && j%2==0){
                    for(int corner:{0,1,2,2,1,3}){
                        LitVertex v{{p.x+.52f*strength,p.y+.53f*strength,p.z},{0,1,0},float(corner&1),float(corner>>1)};
                        v.tangent[0]=strength*spray;
                        mist.push_back(v);
                    }
                }
            }
            prev.swap(row);
        }
    }
};
}

