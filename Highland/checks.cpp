#include "world.h"
#include <iostream>
using namespace highland;
#define CHECK(x) if(!(x)){std::cerr<<"Failed line "<<__LINE__<<"\n";return 1;}
int main(){
    Scene s;
    CHECK(Road(0).curvature>0 && Road(150).curvature<0)
    for(int id=-100;id<=100;id++){
        double z=id*length;
        CHECK(std::abs(Road(z-.001).angle-Road(z+.001).angle)<.00002)
    }
    Vehicle cruise;
    for(int j=0;j<120*90;j++){
        step(cruise,{1,0});
        CHECK(cruise.impacts==0 && std::abs(cruise.pos.x-1.9f)<.3f)
        for(int i=0;i<fleetSize;i++){
            CHECK(std::isfinite(cruise.traffic[i].z))
            for(int k=i+2;k<fleetSize;k+=2)
                CHECK(std::abs(cruise.traffic[i].z-cruise.traffic[k].z)>4.4)
        }
        if(j%1200==1199)std::cout<<"Travel "<<cruise.pos.z<<" x "<<cruise.pos.x<<" impacts "<<cruise.impacts<<"\n";
    }
    CHECK(cruise.pos.z>1400)
    Vehicle asphalt,gravel;
    gravel.pos.x=gravel.targetX=4;
    asphalt.motor.speed=gravel.motor.speed=20;
    for(int j=0;j<600;j++){
        drive(asphalt,{0,0,true});
        drive(gravel,{0,0,true});
    }
    std::cout<<"20 m/s stopping stations "<<asphalt.pos.z<<" and "<<gravel.pos.z<<"\n";
    CHECK(asphalt.motor.speed==0 && gravel.motor.speed==0)
    CHECK(asphalt.pos.z>18 && asphalt.pos.z<24 && gravel.pos.z>asphalt.pos.z*1.35)
    Vehicle manual;
    manual.assist=false;
    manual.motor.speed=12;
    for(int i=0;i<60;i++)drive(manual,{0,-1});
    CHECK(manual.motor.yaw<0 && manual.pos.x<1.6f && manual.motor.sideG<0)
    Vehicle backwards;
    for(int i=0;i<240;i++)drive(backwards,{-1,0});
    CHECK(backwards.pos.z<-5 && backwards.motor.speed<0)
    Vehicle collision;
    collision.assist=false;
    collision.motor.speed=23;
    collision.traffic[4]={4.5,4,false};
    step(collision,{1,0});
    CHECK(collision.impacts==1 && collision.motor.speed<16 && collision.traffic[4].speed>10)
    Vehicle parked;
    for(int i=0;i<2400;i++)step(parked,{});
    CHECK(parked.traffic[2].z<-4.5 && parked.traffic[2].speed<.1f && parked.impacts==0)
    Stream chunks;
    double reference=0;
    chunks.update(0);
    auto tree=chunks.cells.at(0).trees[4];
    for(int fps:{30,60,144,240}){
        Vehicle v;
        Clock clock;
        Recording tape;
        tape.begin(v);
        for(int i=0;i<fps*20;i++) clock.advance(1./fps,[&](){
            tape.run(v,{1,0}); chunks.update(v.pos.z);
        });
        CHECK(tape.inputs.size()==2400 && chunks.cells.size()==8 && !chunks.cells.contains(0))
        std::cout<<fps<<"fps: "<<v.pos.z<<" lateral "<<v.pos.x<<" speed "<<v.motor.speed<<" impacts "<<v.impacts<<"\n";
        if(!reference)reference=v.pos.z;
        CHECK(v.pos.z==reference && v.pos.z>350 && v.pos.z<420)
        auto end=v.pos;
        auto traffic=v.traffic;
        tape.replay(v);
        while(tape.playing)tape.run(v,{});
        CHECK(v.pos.z==end.z && v.pos.x==end.x)
        for(int i=0;i<fleetSize;i++)
            CHECK(traffic[i].z==v.traffic[i].z && traffic[i].speed==v.traffic[i].speed)
        chunks.update(-.1f);
        CHECK(chunks.center==-1 && chunks.cells.at(0).trees[4].x==tree.x)
    }
    Vehicle rough;
    Recording idle;
    idle.begin(rough);
    for(int i=0;i<20000;i++)idle.run(rough,{});
    CHECK(idle.inputs.empty())
    rough.pos.x=4;
    for(int i=0;i<900;i++)step(rough,{1,1});
    std::cout<<"rail "<<rough.pos.x<<" speed "<<rough.motor.speed<<"\n";
    CHECK(rough.pos.x<=edge && rough.pos.x>4 && rough.motor.speed>0)
    for(int i=0;i<900;i++)step(rough,{0,0,true});
    CHECK(rough.motor.speed==0)
    s.car=cruise; s.car.assist=false; s.paint.rgb[1]=.77f;
    auto file="highland-check.tmp.scene";
    CHECK(save(s,file))
    Scene copy;
    CHECK(load(copy,file)&&copy.car.pos.z==cruise.pos.z&&copy.paint.rgb[1]==.77f)
    CHECK(!copy.car.assist && copy.car.traffic[3].z==cruise.traffic[3].z && copy.car.motor.speed==0)
    std::ofstream(file)<<"HIGHLAND1 2 0 1 4";
    CHECK(!load(copy,file)&&copy.car.pos.z==cruise.pos.z)
    std::filesystem::remove(file);
    std::cout<<"Simulation, replay, streaming and scene checks passed\n";
}
