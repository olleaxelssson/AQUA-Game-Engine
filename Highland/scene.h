#pragma once
#include "render.h"
namespace highland {
inline void compose(Renderer& r,const Scene& s,const Stream& stream){
    const auto [px,pz]=s.car.pos;
    r.origin=pz;
    const float power=.32f+.68f*s.light;
    Color haze=mix(0x655987,0xffd5a5,s.light);
    auto sky=[&](Mesh m,float x,float y,float z,float w,float h,float d,Color c){
        r.add(Renderer::Background,m,x,y,pz+z,w,h,d,c);
    };
    sky(Sky,0,-12,500,1800,390,1,haze);
    sky(Disc,65,21+s.light*23,410,27,27,1,mix(0xff8664,0xfff6cf,s.light));
    for(int i=-18;i<=18;i++){
        float height=25+31*std::abs(std::sin(i*4.32f+.3f));
        sky(Peak,i*39.f,-4,310+float(i%3)*12,66,height,38,mix(0x726684,haze,.28f));
        sky(Peak,i*39.f,-4+height*.76f,310+float(i%3)*12,16,height*.25f,9,Color(0xffeee0)*power);
        sky(Peak,i*35.f+12,-6,248,53,height*.62f,27,mix(0x434d67,haze,.15f));
    }
    auto put=[&](Mesh m,float x,float y,double z,float w,float h,float d,Color c,bool detail=false){
        float fog=std::clamp(float(z-pz-15)/215,0.f,.95f);
        r.add(detail?Renderer::Detail:Renderer::Landscape,m,x,y,z,w,h,d,mix(c*power,haze,fog));
    };
    for(auto& [id,cell]:stream.cells){
        float base=float(id*length),mid=base+24;
        if(base+48<pz-10)continue;
        r.add(Renderer::Landscape,Box,0,-.55f,mid,650,1,48,Color(0x899957)*power,0,0,0,false,true);
        // Small overlapping tangent sections keep the same spacing on both sides of bends.
        for(int j=0;j<24;j++){
            float z=base+2*j+1;
            float fog=std::clamp(float(z-pz-15)/215,0.f,.95f);
            auto strip=[&](float x,float y,float width,float height,Color color){
                r.add(Renderer::Landscape,Box,x,y,z,width,height,2,mix(color*power,haze,fog),0,0,0,true);
            };
            strip(0,-.1f,14,.2f,0xaba08b);
            strip(0,.01f,9,.04f,s.road);
            for(int side:{-1,1}){
                strip(side*4.25f,.04f,.12f,.018f,0xffefcf);
                strip(side*5.7f,.58f,.14f,.22f,0xacb6bd);
            }
        }
        for(int side:{-1,1}){
            for(int j=0;j<6;j++){
                put(Box,side*5.7f,.32f,base+8*j,.18f,.7f,.18f,0x434052);
                put(Box,side*5.6f,.68f,base+8*j,.12f,.13f,.19f,0xff933f);
            }
            put(Peak,side*65.f,-2,mid,38,19+7*std::sin(mid),34,0x4f7062);
        }
        for(int i=0;i<8;i++)put(Box,0,.041f,base+6*i,.13f,.02f,3,0xffca63);
        // Each fifth section has a rest stop. Reserve the lot before placing trees.
        bool cabin=id%5==0;
        if(cabin){
            put(Box,-13,1.58f,mid,7,3.2f,6,0xb46042);
            put(Box,-13,3.32f,mid,7.8f,.42f,6.7f,0x354153);
            put(Box,-15,3.9f,mid,.8f,1.4f,.8f,0x713e39);
            for(float offset:{-2.f,0.f,2.f}){
                put(Box,-9.45f,1.72f,mid+offset,.12f,1.17f,1.28f,0xffd996);
                put(Box,-13+offset,1.72f,mid-3,.12f+1,1.17f,.12f,0xffd996);
            }
        }
        for(auto t:cell.trees){
            if(cabin && t.x>-19 && t.x<0 && std::abs(t.z-mid)<6)continue;
            float distance=float(t.z-pz);
            if(t.rank>s.density||distance<-8||std::abs(t.x-px)>(distance+10)*1.6f+4)continue;
            float a=t.size;
            Color leaves=Color(s.pine)*(.77f+t.rank*.54f);
            if(distance>75){
                put(Peak,t.x,0,t.z,a*.34f,a,a*.34f,leaves);
            }else{
                put(Box,t.x,a*.21f,t.z,.36f,a*.44f,.36f,0x684b43);
                put(Peak,t.x,a*.19f,t.z,a*.34f,a*.54f,a*.34f,leaves);
                put(Peak,t.x,a*.44f,t.z,a*.25f,a*.56f,a*.25f,leaves*1.17f);
                if(s.shadows)r.add(Renderer::Shadows,Box,t.x-a*.2f,-.04f,t.z,a*.65f,.012f,a*.35f,Color(0x566746)*power);
            }
        }
    }
    auto car=[&](float x,double z,Color paint,float yaw,bool braking,bool player){
        float fog=std::clamp(float(z-pz-15)/215,0.f,.95f);
        auto part=[&](float dx,float y,float dz,float w,float h,float d,Color c){
            if(player)y-=.035f*s.car.motor.sideG*dx+.004f*s.car.motor.accel*(-dz);
            r.add(Renderer::Detail,Box,x,y,z,w,h,d,mix(c*power,haze,fog),yaw,dx,dz);
        };
        if(s.shadows)r.add(Renderer::Shadows,Box,x,.062f,z,2.24f,.014f,4.35f,Color(0x191929)*power,yaw);
        part(0,.52f,0,1.96f,.54f,4.08f,paint);
        part(0,.82f,0,1.93f,.17f,3.98f,paint);
        part(0,1.08f,.1f,1.64f,.47f,2.25f,0x263345);
        part(0,1.33f,.1f,1.72f,.09f,2.32f,paint);
        part(0,.32f,-2.05f,1.98f,.15f,.12f,0x242434);
        part(0,.63f,-2.06f,1.94f,.26f,.08f,0x292131);
        part(0,.6f,-2.11f,.48f,.16f,.03f,0xffe4ba);
        if(player)part(0,.99f,-1.69f,2.05f,.08f,.29f,0x242331);
        for(int side:{-1,1}){
            for(float axle:{-1.32f,1.32f})part(side*.89f,.38f,axle,.33f,.64f,.63f,0x191927);
            part(side*.65f,.63f,-2.11f,.49f,.13f,.04f,braking?0xff6542:0xb62024);
            part(side*.64f,.64f,2.055f,.48f,.15f,.05f,0xfff1b3);
            if(player)part(side*.68f,.9f,-1.69f,.09f,.15f,.17f,0x292131);
            if(player)part(side*.17f,1.38f,.1f,.14f,.015f,2.32f,0xfff0cc);
            if(player)part(side*.17f,.916f,-1.52f,.14f,.018f,.91f,0xfff0cc);
            part(side*.99f,1,.75f,.25f,.13f,.18f,paint);
        }
    };
    car(px,pz,s.paint,s.car.motor.yaw,s.car.motor.braking,true);
    constexpr unsigned paints[]={0x46a6cb,0xffcb58,0xefe9dc,0x4478a8,0x953c58,0x77b899,0xd18c45};
    for(int i=0;i<fleetSize;i++){
        const auto& a=s.car.traffic[i];
        if(a.z<pz-4 || a.z>pz+194)continue;
        car(direction(i)*lane,a.z,paints[i%7],direction(i)<0?3.141593f:0,a.braking,false);
    }
    // Persistent roadside landmark at a fixed world coordinate.
    if(pz<105 && pz>-110){
        for(int side:{-1,1})put(Box,side*5.95f,3,96,.28f,6,.28f,0xe06b44,true);
        put(Box,0,5.9f,96,12.25f,1,.48f,0xff9752,true);
        for(int i=-5;i<=5;i+=2)put(Box,float(i),5.9f,95.74f,.85f,.85f,.05f,0x292f43,true);
    }
}
}
