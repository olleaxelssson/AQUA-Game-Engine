#pragma once
#include <algorithm>
#include <array>
#include <cmath>

namespace highland {
constexpr float tick=1.f/120;
constexpr int length=48;
constexpr float edge=4.46f; // Inside face of the guardrail minus mirror clearance.
constexpr float shoulder=3.65f;


// Station is the longitudinal world coordinate. Offset is measured normal to the road.
struct Road {
    double x, angle, metric, curvature;
    explicit Road(double station){
        double a=station/49, b=station/87;
        x=15*(1-std::cos(a))+8*std::sin(b);
        double slope=15./49*std::sin(a)+8./87*std::cos(b);
        metric=std::sqrt(1+slope*slope);
        angle=std::atan(slope);
        curvature=(15./(49*49)*std::cos(a)-8./(87*87)*std::sin(b))/(metric*metric*metric);
    }
    double scale(float offset) const {return metric*(1-curvature*offset);}
};
struct Input { int throttle=0, steer=0; bool brake=false; };
struct Transform { float x=1.9f; double z=0; };
struct Motor {
    float speed=0, lateral=0, yaw=0, rate=0, steer=0, accel=0, sideG=0;
    bool braking=false;
};
struct Driver {
    double z=0;
    float speed=0;
    bool braking=false;
};
constexpr int fleetSize=12;
constexpr float lane=2.12f;
inline int direction(int i){return i%2?-1:1;}
struct Vehicle {
    Transform pos;
    Motor motor;
    std::array<Driver,fleetSize> traffic{};
    bool assist=true;
    float targetX=1.9f;
    bool limiting=false;
    int impacts=0;
    void populate(){
        for(int i=0;i<fleetSize;i++){
            int slot=i/2;
            traffic[i]={pos.z+slot*69-106+(i%2? -12: 0),float(14+i%5),false};
        }
    }
    Vehicle(){populate();}
};

inline float approach(float a,float b,float delta){
    return a+std::clamp(b-a,-delta,delta);
}
// Dynamic bicycle model, SI units. Blend to rolling geometry near zero velocity.
inline void drive(Vehicle& v,Input u){
    auto& m=v.motor;
    auto& [x,z]=v.pos;
    const Road road(z);
    constexpr float mass=1480, front=1.18f,rear=1.52f, wheelbase=front+rear;
    constexpr float gravity=9.81f, inertia=2420;
    float speed=std::abs(m.speed);
    bool loose=std::abs(x)>shoulder;
    float mu=loose?.53f:1.04f;
    float grip=gravity*mu;
    float k=float(road.curvature/(1-road.curvature*x));
    float limit=.54f/(1+.012f*speed*speed);
    float command=u.steer*limit;
    if(u.steer || !v.assist)v.targetX=x;
    if(v.assist && !u.steer && speed>.3f){
        // Feed forward road curvature, then damp the direction of travel relative to the lane.
        float slip=std::atan2(m.lateral*(m.speed<0?-1:1),std::max(speed,1.f));
        float look=std::max(4.f,.52f*speed);
        float error=std::clamp(v.targetX-x,-2.f,2.f);
        float correction=2*error/(look*look)-2*(m.speed<0?-1.f:1.f)*(m.yaw+slip)/look;
        command=(k+correction)*(wheelbase+.0018f*speed*speed);
    }
    m.steer=approach(m.steer,std::clamp(command,-limit,limit),tick*(.4f+limit*3));
    float old=m.speed;
    m.braking=u.brake || u.throttle*old<0;
    float resistance=(loose?.51f:.15f)+.00031f*speed*speed;
    float engine=u.throttle>0?std::min(6.7f,138000.f/(mass*std::max(speed,1.f))):-3.6f;
    float thrust=m.braking||!u.throttle?0:engine;
    float braking=m.braking?std::min(9.4f,grip*.96f):0;
    v.limiting=false;
    if(v.assist && u.throttle>0 && !m.braking){
        // Anticipate curves and maintain a time gap to traffic under positive throttle.
        float allowed=42.f;
        for(float t:{0.f,.75f,1.5f,2.25f}){
            Road ahead(z+speed*t);
            allowed=std::min(allowed,float(std::sqrt(4.6/(.0001+std::abs(ahead.curvature))))+2*t);
        }
        for(int i=0;i<fleetSize;i++){
            const Driver& a=v.traffic[i];
            if(a.z<=z || std::abs(direction(i)*lane-x)>2.1f)continue;
            float distance=float(a.z-z)-7.f;
            float follow=direction(i)>0?a.speed:0;
            allowed=std::min(allowed,std::max(0.f,follow+(distance-1.15f*speed)*.65f));
        }
        float request=(allowed-speed)*1.8f+resistance;
        if(request<thrust){
            v.limiting=true;
            thrust=std::max(0.f,request);
            braking=std::clamp(-request,0.f,grip*.82f);
            m.braking=braking>.4f;
        }
    }
    // Use part of the available friction for longitudinal force; reserve the rest for cornering.
    float ax=std::clamp(thrust,-grip*.9f,grip*.9f);
    m.speed=approach(old+ax*tick,0,(resistance+braking)*tick);
    m.speed=std::clamp(m.speed,-12.f,54.f);
    m.accel=(m.speed-old)/tick;
    float remaining=std::sqrt(std::max(0.f,grip*grip-ax*ax-braking*braking));
    float frontWeight=std::clamp((rear-.54f*m.accel/gravity)/wheelbase,.25f,.8f);
    float denom=std::max(speed,4.f);
    float slipF=m.steer-std::atan2(m.lateral+front*m.rate,denom);
    float slipR=-std::atan2(m.lateral-rear*m.rate,denom);
    float ff=mass*frontWeight*remaining*std::tanh(12.f*slipF);
    float fr=mass*(1-frontWeight)*remaining*std::tanh(15.f*slipR);
    float side=(ff+fr)/mass;
    float dynamic=std::clamp((m.speed-3)/4,0.f,1.f);
    float rolling=m.speed*std::tan(m.steer)/wheelbase;
    m.rate=std::lerp(rolling,m.rate+tick*(front*ff-rear*fr)/inertia,dynamic);
    m.lateral=std::lerp(rear*rolling,m.lateral+tick*(side-m.rate*m.speed),dynamic);
    m.sideG=std::lerp(rolling*m.speed,side,dynamic)/gravity;
    float along=m.speed*std::cos(m.yaw)-m.lateral*std::sin(m.yaw);
    float across=m.speed*std::sin(m.yaw)+m.lateral*std::cos(m.yaw);
    double next=std::clamp(z+tick*along/road.scale(x),-100000.,100000.);
    m.yaw+=m.rate*tick-float(Road(next).angle-road.angle);
    z=next;
    x+=across*tick;
    float clearance=std::min(edge,5.57f-1.12f*std::abs(std::cos(m.yaw))-2.12f*std::abs(std::sin(m.yaw)));
    if(std::abs(x)>clearance){
        x=std::copysign(clearance,x);
        if(across*x>0){
            if(std::abs(across)>1.5f)v.impacts++;
            m.speed=along*(1-1.4f*tick);
            m.yaw=m.rate=m.lateral=0;
        }
    }
    if(std::abs(z)>=100000)m={};
}
// Drivers decide from a shared snapshot so update order cannot change following behavior.
inline void step(Vehicle& v,Input u){
    drive(v,u);
    auto previous=v.traffic;
    for(int i=0;i<fleetSize;i++){
        auto& a=v.traffic[i];
        int dir=direction(i);
        float offset=dir*lane;
        float desired=18.f+float((i*7)%10);
        float gap=999, lead=0;
        auto observe=[&](double z,float velocity){
            float d=float((z-a.z)*dir);
            if(d>0 && d<gap){gap=d;lead=velocity;}
        };
        for(int j=i%2;j<fleetSize;j+=2)if(i!=j)observe(previous[j].z,previous[j].speed);
        if(std::abs(v.pos.x-offset)<2.05f)observe(v.pos.z,dir*v.motor.speed);
        for(float t:{0.f,1.f,2.f}){
            Road ahead(a.z+dir*t*a.speed);
            desired=std::min(desired,float(std::sqrt(2.9/(.0001+std::abs(ahead.curvature)))));
        }
        // Time headway and relative-speed braking, with a hard minimum spacing.
        float safe=6.5f+1.35f*a.speed+std::max(0.f,a.speed*(a.speed-lead)/6);
        float accel=2.4f*(1-std::pow(a.speed/desired,4.f)-std::pow(safe/std::max(gap,.1f),2.f));
        a.braking=accel<-.8f;
        a.speed=std::clamp(a.speed+tick*std::max(accel,-9.f),0.f,30.f);
        double move=std::min(a.speed*tick/Road(a.z).scale(offset),double(std::max(0.f,gap-4.65f)));
        a.z+=dir*move;
        // Recycle outside the rendered region, beyond the last car in this lane.
        if(a.z<v.pos.z-135 || a.z>v.pos.z+300){
            double target=v.pos.z+(a.z<v.pos.z?285:-122);
            bool available=true;
            for(int j=i%2;j<fleetSize;j+=2)if(i!=j && std::abs(v.traffic[j].z-target)<15)available=false;
            if(available){a.z=target;a.speed=desired;}
            else {a.z=previous[i].z;a.speed=0;}
        }
    }
    // Resolve contact in road coordinates. The player can back away after a head-on stop.
    for(int i=0;i<fleetSize;i++){
        auto& a=v.traffic[i];
        int dir=direction(i);
        double dz=v.pos.z-a.z;
        float dx=v.pos.x-dir*lane;
        float width=2.04f+1.7f*std::abs(std::sin(v.motor.yaw));
        if(std::abs(dz)>=4.4 || std::abs(dx)>=width)continue;
        if(width-std::abs(dx)<4.4-std::abs(dz) && std::abs(dir*lane+std::copysign(width,dx))<edge){
            v.pos.x=dir*lane+std::copysign(width+.01f,dx);
            v.motor.lateral=v.motor.rate=v.motor.yaw=0;
            v.motor.speed*=.96f;
        }else{
            v.pos.z=std::clamp(a.z+std::copysign(4.41,dz),-100000.,100000.);
            if((v.motor.speed-dir*a.speed)*dz<0){
                if(std::abs(v.motor.speed-dir*a.speed)>1)v.impacts++;
                float shared=(v.motor.speed+dir*a.speed)*.5f;
                a.speed=std::max(0.f,dir*shared);
                v.motor.speed=dir*a.speed;
                a.braking=true;
            }
        }
    }
}
}
