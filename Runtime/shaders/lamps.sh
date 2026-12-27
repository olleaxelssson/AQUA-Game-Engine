// The lights of a place, for s_lampList at a free slot. Up to 16 are uniforms. More are in a texture: the view is cut into blocks,
// and each has a list of the lights that reach it. See blockLights in lighting.cpp. After Olsson, Billeter and Assarsson,
// "Clustered Deferred and Forward Shading", 2012.
uniform vec4 u_lightCount;     // x lights of the uniforms, y Lighting::View, z pixels of a shadow map, w the part of the width that is drawn
uniform vec4 u_lightPos[16];   // xyz position, w type (0 directional, 1 point, 2 spot, 3 area)
uniform vec4 u_lightDir[16];   // xyz direction of travel, w range (0: unlimited)
uniform vec4 u_lightColor[16]; // rgb color times intensity, w the last angle of its beam (0: it has none)
uniform vec4 u_lightCone[16];  // x cos inner, y cos outer, z first shadow map + 1 (0: none), w reach of the shadows
uniform vec4 u_blocks[4];      // xyz of the first three: to the right, up and ahead of the eye. The last: the eye. Each w: two for the depth, 1 for a flat view, 1 + the lights that shine everywhere (0: use the uniforms)
uniform vec4 u_lightSide[32];  // Of an area light: half of its width and half of its height, as ways. Of a light with a beam: see beamOf
struct Lamp{vec4 pos;vec4 dir;vec4 color;vec4 cone;float at;}; // at: its number, for lampSide.
vec4 listed(float at){
    int i=int(at+0.5);
    return texelFetch(s_lampList,ivec2(i%1024,i/1024),0);
}
vec2 lampsAt(vec3 world){ // x where the list starts, y how many lights.
    if(u_blocks[3].w<0.5) return vec2(0.0,u_lightCount.x);
    vec3 away=world-u_blocks[3].xyz;
    float ahead_=dot(away,u_blocks[2].xyz),wide=u_blocks[2].w>0.5?1.0:max(ahead_,0.0001);
    vec2 at=clamp(floor((vec2(dot(away,u_blocks[0].xyz),dot(away,u_blocks[1].xyz))/wide*0.5+0.5)*vec2(32.0,18.0)),vec2_splat(0.0),vec2(31.0,17.0));
    float block=(clamp(floor(log2(max(ahead_,0.0001))*u_blocks[0].w+u_blocks[1].w),0.0,23.0)*18.0+at.y)*32.0+at.x,half_=floor(block*0.5);
    vec4 two=listed(6144.0+half_);
    vec2 one=block-half_*2.0<0.5?two.xy:two.zw;
    return vec2(one.x,one.y+u_blocks[3].w-1.0);
}
Lamp lampOf(int i,vec2 list){
    Lamp l;
    l.at=float(i);
    if(u_blocks[3].w<0.5){
        l.pos=u_lightPos[i%16],l.dir=u_lightDir[i%16],l.color=u_lightColor[i%16],l.cone=u_lightCone[i%16];
        return l;
    }
    float inside_=l.at-(u_blocks[3].w-1.0);
    if(inside_>-0.5){
        float k=list.x+inside_,four_=floor(k*0.25+0.01),r=k-4.0*four_;
        vec4 four=listed(four_);
        l.at=r<0.5?four.x:r<1.5?four.y:r<2.5?four.z:four.w;
    }
    float first=l.at*6.0;
    l.pos=listed(first),l.dir=listed(first+1.0),l.color=listed(first+2.0),l.cone=listed(first+3.0);
    return l;
}
vec4 sideOf(Lamp l,int i,int which){return u_blocks[3].w<0.5?u_lightSide[2*(i%16)+which]:listed(l.at*6.0+4.0+float(which));}
// Light::beam toward a place: 16 steps from the middle to the last angle. way: from the lamp to there.
float beamStep(vec4 one,vec4 two,float at){
    float pair=floor(at*0.5),k=pair<3.5?pair:pair-4.0;
    vec4 four=pair<3.5?one:two;
    float both=k<0.5?four.x:k<1.5?four.y:k<2.5?four.z:four.w,first=floor(both/4096.0);
    return (at-pair*2.0<0.5?first:both-first*4096.0)/4095.0;
}
float beamOf(Lamp l,int i,vec3 way){
    if(l.color.w<=0.0||l.pos.w>2.5) return 1.0;
    float at=acos(clamp(dot(way,l.dir.xyz),-1.0,1.0))/l.color.w*15.0;
    if(at>15.0) return 0.0;
    vec4 one=sideOf(l,i,0),two=sideOf(l,i,1);
    float low=min(floor(at),14.0);
    return mix(beamStep(one,two,low),beamStep(one,two,low+1.0),at-low);
}
