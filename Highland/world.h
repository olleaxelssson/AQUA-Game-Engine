#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <map>
#include <vector>

#include "driving.h"
#include <engine/runtime.hpp>
#include <engine/simulation.hpp>
namespace highland {
struct Material {
    float rgb[3];
    operator engine::Color()const{return {rgb[0],rgb[1],rgb[2]};}
};
struct Scene {
    Vehicle car;
    Material paint{{1,.24f,.08f}}, pine{{.09f,.39f,.32f}}, road{{.24f,.255f,.32f}};
    float light=.92f, density=.8f;
    bool shadows=true;
    auto materials(){return std::array<Material*,3>{&paint,&pine,&road};}
};
inline bool save(Scene s, std::filesystem::path path){
    auto temp=path; temp+=".tmp";
    std::ofstream out(temp);
    out<<std::setprecision(17)<<"HIGHLAND2 "<<s.car.pos.x<<" "<<s.car.pos.z<<" "
       <<s.light<<" "<<s.density<<" "<<s.shadows;
    for(auto m:s.materials()) for(float v:m->rgb) out<<" "<<v;
    out<<" "<<s.car.assist;
    for(auto a:s.car.traffic)out<<" "<<a.z<<" "<<a.speed;
    out.close();
    if(!out) return false;
    std::error_code err;
    std::filesystem::rename(temp,path,err);
    return !err;
}
inline bool load(Scene& scene,const std::filesystem::path& path){
    Scene s;
    std::ifstream in(path);
    std::string tag;
    if(!(in>>tag>>s.car.pos.x>>s.car.pos.z>>s.light>>s.density>>s.shadows)
       || (tag!="HIGHLAND1" && tag!="HIGHLAND2") || !(std::abs(s.car.pos.x)<=edge && std::abs(s.car.pos.z)<=100000
       && s.light>=0 && s.light<=1 && s.density>=0 && s.density<=1)) return false;
    for(auto m:s.materials()) for(float& v:m->rgb)
        if(!(in>>v) || !(v>=0 && v<=1)) return false;
    s.car.targetX=s.car.pos.x;
    s.car.populate();
    if(tag=="HIGHLAND2"){
        if(!(in>>s.car.assist))return false;
        for(auto& a:s.car.traffic)
            if(!(in>>a.z>>a.speed) || !(std::abs(a.z-s.car.pos.z)<600 && a.speed>=0 && a.speed<=60))return false;
    }
    if(in>>tag) return false;
    scene=s;
    return true;
}
using Clock=engine::FixedClock<120>;
struct Tree {float x,z,size,rank;};
struct Cell {
    std::array<Tree,70> trees;
    explicit Cell(int index){
        uint32_t seed=uint32_t(index)*2654435761u+413;
        auto unit=[&](){seed=1664525u*seed+1013904223u;return (seed>>8)/16777216.f;};
        for(auto& t:trees) t={(unit()>.5f?1:-1)*(8+unit()*34), (index+unit())*length,3+unit()*7,unit()};
    }
};
using Stream=engine::CellWindow<Cell,length,2,5>;
struct Recording {
    Vehicle start;
    std::vector<Input> inputs;
    size_t cursor=0;
    bool playing=false;
    void begin(const Vehicle& v){start=v;inputs.clear();playing=false;cursor=0;}
    void replay(Vehicle& v){if(!inputs.empty()){v=start;cursor=0;playing=true;}}
    void run(Vehicle& v,Input u){
        if(playing){
            u=inputs[cursor++];
            if(cursor==inputs.size())playing=false;
        }else {
            if(inputs.empty() && !u.throttle && v.motor.speed==0 && v.motor.lateral==0){
                step(v,u);
                start=v;
                return;
            }
            if(inputs.size()>=120*120) begin(v);
            inputs.push_back(u);
        }
        step(v,u);
    }
};
}
