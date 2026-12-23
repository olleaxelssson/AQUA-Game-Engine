#pragma once
#include "world.h"
namespace highland {
using engine::Color;
using engine::Mesh;
using enum engine::Mesh;
using engine::mix;

// Adapt road-relative coordinates to the runtime's Cartesian render queue.
struct Renderer {
    using Pass=engine::Layer;
    static constexpr Pass Background=Pass::Background,Landscape=Pass::Opaque,
        Shadows=Pass::Shadow,Detail=Pass::Detail;
    std::optional<engine::Renderer> gpu;
    engine::Stats stats;
    double origin=0;
    void init(){gpu.emplace("shaders");}
    void destroy(){gpu.reset();}
    void add(Pass pass,Mesh mesh,float x,float y,double z,float w,float h,float d,Color c,
             float yaw=0,float dx=0,float dz=0,bool ribbon=false,bool ground=false){
        double lateral=x,longitudinal=z-origin;
        if(pass!=Background && !ground){
            Road road(z);
            lateral=road.x+x*std::cos(road.angle);
            longitudinal-=x*std::sin(road.angle);
            yaw+=float(road.angle);
            if(ribbon)d=float(d*road.scale(x))+.09f;
        }
        float sn=std::sin(yaw),cs=std::cos(yaw);
        engine::Matrix model;
        model.m[0]=w*cs;model.m[2]=-w*sn;model.m[5]=h;
        model.m[8]=d*sn;model.m[10]=d*cs;
        model.m[12]=float(lateral)+dx*cs+dz*sn;
        model.m[13]=y;
        model.m[14]=float(longitudinal)+dz*cs-dx*sn;
        gpu->enqueue({mesh,c,pass},model);
    }
    void submit(uint16_t w,uint16_t h,float x,double z){
        Road road(z);
        float cs=float(std::cos(road.angle)),sn=float(std::sin(road.angle));
        float cx=float(road.x)+x*cs,cz=-x*sn;
        engine::Camera camera;
        camera.eye={cx-8.4f*sn,3.55f,cz-8.4f*cs};
        camera.target={cx+7*sn,1.35f,cz+7*cs};
        stats=gpu->submit(w,h,camera);
    }
};
}
