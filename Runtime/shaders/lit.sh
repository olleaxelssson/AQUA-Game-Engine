#include <bgfx_shader.sh>
#include "coast.sh"
#ifndef AIR // It writes to this place.
SAMPLER2D(s_base,0);
#endif
SAMPLER2D(s_depth,1);
#ifdef LAYERED // The bumps of the four layers of the ground, then their roughness and shade. In place of the normal map of the whole field.
SAMPLER2DARRAY(s_layerMaps,2);
uniform mat4 u_normalMtx; // From the field to the world: its corners have no tangents.
#if BGFX_SHADER_LANGUAGE_HLSL||BGFX_SHADER_LANGUAGE_SPIRV||BGFX_SHADER_LANGUAGE_PSSL||BGFX_SHADER_LANGUAGE_METAL
vec2 layerMap(vec2 uv,float slice,vec2 dx,vec2 dy){return s_layerMaps.m_texture.SampleGrad(s_layerMaps.m_sampler,vec3(uv,slice),dx,dy).xy;}
#else
vec2 layerMap(vec2 uv,float slice,vec2 dx,vec2 dy){return textureGrad(s_layerMaps,vec3(uv,slice),dx,dy).xy;}
#endif
#elif !defined(WATER) // It has its rings there.
SAMPLER2D(s_normal,2);
#endif
SAMPLER2D(s_surface,3);
SAMPLER2D(s_occlusion,4);
#ifdef GROUND
SAMPLER2D(s_lampList,5); // The ground needs all 16 places. With many lamps its picture that glows gives way.
#define s_emission s_lampList
#else
SAMPLER2D(s_emission,5);
SAMPLER2D(s_lampList,12);
#endif
#include "lamps.sh"
SAMPLER2D(s_ao,6); // Screen-space AO, and in a the short shadows of the sun. White when off.
SAMPLER2D(s_env,7); // Prefiltered equirectangular radiance. Mip k is roughness k/5.
uniform vec4 u_sh[9]; // Irradiance spherical harmonics (see Environment in studio.hpp).
uniform vec4 u_env;   // x ambient scale, y how wet the rain made what lies open, z the snow that lies there, w far bumps turn into roughness
uniform vec4 u_tintMetal;
uniform vec4 u_eyeRough;
uniform vec4 u_sunPower; // xyz toward the sun, w how uneven the material is
uniform vec4 u_sunColor; // rgb times intensity, w how much water the material takes up
SAMPLER2D(s_lamps,13);    // 4 x 4 shadow maps of the lights below.
uniform mat4 u_lampVP[16];
uniform vec4 u_shadowInfo;   // x: y sign, y: homogeneous depth, w: 1 / cascade resolution
uniform vec4 u_cascade;      // xyz: far depth of each cascade, w: shadows on
uniform vec4 u_camForward;
uniform mat4 u_cascadeVP[3];
uniform vec4 u_emissive; // w how much light goes through the material, below 0: it is a thin leaf
uniform vec4 u_maps; // w: full texture radius in meters, zero uses automatic mip selection
// Levels of GraphicsSettings, 0 to 3. [0]: noise, normal maps, roughness maps, shadows. [1]: scattering, reflections, caustics, rim light.
uniform vec4 u_graphics[2];
// Of the material, see materialValues in studio.hpp. [0]: specular, coat, sheen, grain. [1]: film, depth, detail, sides. [2]: capture, moss, roots, shades.
uniform vec4 u_more[3];
// The water that throws caustics. [0]: x its height, y seconds, z how clear, w is there one. [1]: its two sides over their length squared. [2]: xy its middle.
uniform vec4 u_sea[3];
#include "clouds.sh"
#ifdef FUR
#include "fur.sh"
#endif
#if !defined(OVER)&&!defined(GROUND)&&!defined(AIR)
#include "leaf.sh"
#endif
#include "fade.sh"
#if defined(CUT)||(defined(FADE)&&!defined(IMPOSTOR))
#include "cut.sh"
#endif
#ifndef WETGROUND
SAMPLER2D(s_tracks,14); // Marks in snow and mud, see Tracks in studio.hpp. x depth, y height.
#endif
uniform vec4 u_tracks;  // xy the middle of the map, z on, w glass colors the light: 1 of the sun, 2 also of lamps
#ifdef WETGROUND // It mirrors what is around it. For that it has no marks in the snow and no colors of glass: all 16 places are in use.
#elif defined(GROUND)
SAMPLER2D(s_panes,0); // All 16 are in use, and the ground has no s_base.
#else
SAMPLER2D(s_panes,10); // As s_depth: the color of the glass that the sun shines through, and w its depth.
#endif
SAMPLER3D(s_rooms,15);     // The light in rooms, see bounce.hpp and Lighting::Data::rooms.
uniform vec4 u_rooms;      // x rooms, y slices of the texture
uniform vec4 u_roomLow[5]; // xyz the lowest corner, w the first slice
uniform vec4 u_roomHigh[5]; // xyz the highest corner, w 1: reflections, 2: outdoors, 3: the one of the level
uniform vec4 u_roomGrid[5]; // xyz points
float trackAt(vec2 p,float height){
#ifdef WETGROUND
    return 0.0;
#else
    vec2 t=texture2DLod(s_tracks,p/64.0,0.0).xy;
    float away=abs(fract((height+16.0)/32.0)-(t.y*255.0+0.5)/256.0);
    return t.x*(1.0-smoothstep(0.3,0.5,min(away,1.0-away)*32.0)); // Not on a table over the marks.
#endif
}
#ifdef IMPOSTOR
#include "impostor_sample.sh"
#ifdef AFTER_DEPTH
SAMPLER2D(s_visible,8); // The depth that the prepass wrote.
#endif
#endif
#ifdef WATER
#define OVER 1
#include "water.sh"
uniform vec4 u_spectrum;
#endif
#ifdef DECAL
#define OVER 1
uniform mat4 u_normalMtx; // From the world to the decal.
uniform vec4 u_decalWay;  // Flat projection direction or edge tangent, w selects edge mode.
uniform vec4 u_receiver;
uniform vec4 u_relief;
uniform vec4 u_edgeStrip; // feather, breakup, repeat length, pattern seed
uniform vec4 u_decal;     // xy its size in meters, z the size of a pixel one meter away, w how much covers
#endif
#ifdef MIST
#define OVER 1
uniform mat4 u_normalMtx; // From the world to its box.
#endif
#ifdef GLASS
#define OVER 1
SAMPLER2D(s_last,9);  // The scene behind it.
uniform vec4 u_glass; // x how clear, y how much it bends the light, in meters
#endif
#if !defined(OVER)&&(!defined(GROUND)||defined(WETGROUND))&&!defined(IMPOSTOR)
#define MIRROR 1 // Smooth things show what else is in the picture.
#ifdef WETGROUND
SAMPLER2D(s_last,0);
#else
SAMPLER2D(s_last,9);      // The picture before.
#endif
uniform mat4 u_before;    // From the world to it.
uniform vec4 u_mirror;    // x how much
#endif
#ifdef WATER
SAMPLER2D(s_last,9);      // The scene as the water mirrors it, see Lighting::mirrorWater.
uniform mat4 u_before;    // From the world to it.
#endif
#if defined(OVER)||defined(MIRROR) // OVER: drawn after the scene. For water, s_base is the scene.
#ifdef WETGROUND
SAMPLER2D(s_visible,14);
#else
SAMPLER2D(s_visible,8);   // The depth of the scene.
#endif
uniform vec4 u_depthProj; // z P22, w P32
float ahead(float d){return u_depthProj.w/((u_shadowInfo.y>0.5?d*2.0-1.0:d)-u_depthProj.z);}
#endif
float spot(vec2 p){return noise(p);}
#ifdef FUR
// How far out the hair at this place goes, 0 to 1, and a shade of its own. p is the place on the model in meters, so the hairs move with it.
vec2 hairAt(vec3 p){
    vec3 px=dFdx(p),py=dFdy(p),side=abs(cross(px,py));
    vec2 q=side.y>=side.x&&side.y>=side.z?p.xz:side.x>=side.z?p.zy:p.xy;
    q+=(vec2(spot(q*9.0),spot(q*9.0+37.0))-0.5)*u_fur.x*u_fur.x*u_fur.y; // Tufts lean together.
    // Far away hairs get wider, so that one is never smaller than a pixel.
    float wide=u_fur.z*exp2(max(ceil(log2(max(min(length(px),length(py))*1.2/u_fur.z,1e-6))),0.0));
    vec2 cell=floor(q/wide),at=q/wide-cell-0.5;
    float a=hash(cell),b=hash(cell+71.3);
    at+=(vec2(a,b)-0.5)*0.5;
    return vec2((0.45+0.55*hash(cell+13.7))*(1.0-dot(at,at)*2.6),b);
}
#endif
// Uneven brightness, 0 to 1 with the mean 0.5. Low has only large spots, and High also grains.
float uneven(vec2 m,float level){
    if(level<0.5) return 0.5;
    if(level<1.5) return spot(m*0.11)*0.6+0.2;
    float sum=0.45*spot(m*0.11)+0.3*spot(m*0.83)+0.25*spot(m*4.7);
    return level<2.5?sum:sum+0.16*(spot(m*17.0)-0.5);
}
#ifdef SURFACE // Of a surface that somebody made, see shading.cpp.
#define OWN_LIT 1
#include "own.sh"
#include "own_code.sh"
#endif
#ifdef GROUND // Terrain: four layers mixed by a weight texture over the whole field.
SAMPLER2D(s_weights,8);
SAMPLER2D(s_layer0,9);
SAMPLER2D(s_layer1,10);
SAMPLER2D(s_layer2,11);
SAMPLER2D(s_layer3,12);
uniform vec4 u_ground;   // x cells, y meters, z how much the layers meet by height
uniform vec4 u_layer[6]; // rgb color, w copies of the texture over the field. [4]: which layers hide their repeats. [5]: which keep tracks
// How high a point of a layer is, 0 to 1: the alpha of its picture, or without alpha its brightness beside the mean of the picture.
float rise(vec4 c,vec4 mean){
    vec3 gray=vec3(0.299,0.587,0.114);
    return mean.a<0.99?c.a:saturate(0.5*dot(c.rgb,gray)/max(dot(mean.rgb,gray),0.02));
}
// Patches of the texture, each moved by another amount, hide that it repeats. After the idea in "Texture repetition" by
// Inigo Quilez, without its preference for the brighter patch: that made the ground lighter.
vec4 layer(sampler2D s,vec2 uv,vec2 dx,vec2 dy,float hide){
    if(hide<=0.0) return texture2DGrad(s,uv,dx,dy);
    float place=spot(uv*0.35)*8.0,at=floor(place);
    vec4 a=texture2DGrad(s,uv+sin(vec2(3.0,7.0)*at),dx,dy),b=texture2DGrad(s,uv+sin(vec2(3.0,7.0)*(at+1.0)),dx,dy);
    return mix(a,b,smoothstep(0.3,0.7,place-at));
}
#ifdef LAYERED
// Adds what one layer has: its bumps to n, and its shade and roughness to orm. The places are those of layer().
void layerMore(float k,vec2 uv,vec2 dx,vec2 dy,float hide,float part,inout vec3 n,inout vec2 orm){
    if(part<0.004) return;
    vec2 bump,rest;
    if(hide<=0.0) bump=layerMap(uv,k,dx,dy),rest=layerMap(uv,k+4.0,dx,dy);
    else{
        float place=spot(uv*0.35)*8.0,at=floor(place),t=smoothstep(0.3,0.7,place-at);
        vec2 a=uv+sin(vec2(3.0,7.0)*at),b=uv+sin(vec2(3.0,7.0)*(at+1.0));
        bump=mix(layerMap(a,k,dx,dy),layerMap(b,k,dx,dy),t),rest=mix(layerMap(a,k+4.0,dx,dy),layerMap(b,k+4.0,dx,dy),t);
    }
    bump=(bump*255.0-128.0)/127.0;
    n+=part*vec3(bump,sqrt(max(1.0-dot(bump,bump),0.0)));
    orm+=part*rest.yx;
}
vec3 ground(vec2 uv, vec2 dx, vec2 dy, out float soft, out float high, out vec3 bumps, out vec2 orm){
#else
vec3 ground(vec2 uv, vec2 dx, vec2 dy, out float soft, out float high){
#endif
    vec4 w=texture2D(s_weights,(uv*u_ground.x+0.5)/(u_ground.x+1.0));
    float shade=w.w; // Under plants with dark roots.
    w.w=saturate(1.0-w.x-w.y-w.z);
    w/=max(dot(w,vec4_splat(1.0)),0.001);
    vec4 c0=layer(s_layer0,uv*u_layer[0].w,dx*u_layer[0].w,dy*u_layer[0].w,u_layer[4].x*w.x);
    vec4 c1=layer(s_layer1,uv*u_layer[1].w,dx*u_layer[1].w,dy*u_layer[1].w,u_layer[4].y*w.y);
    vec4 c2=layer(s_layer2,uv*u_layer[2].w,dx*u_layer[2].w,dy*u_layer[2].w,u_layer[4].z*w.z);
    vec4 c3=layer(s_layer3,uv*u_layer[3].w,dx*u_layer[3].w,dy*u_layer[3].w,u_layer[4].w*w.w);
    if(u_ground.z>0.0){ // What stands high in its picture covers the others. Far away the pictures are even, and the layers fade as without this.
        w*=exp2(12.0*u_ground.z*vec4(rise(c0,texture2DLod(s_layer0,uv,12.0)),rise(c1,texture2DLod(s_layer1,uv,12.0)),rise(c2,texture2DLod(s_layer2,uv,12.0)),rise(c3,texture2DLod(s_layer3,uv,12.0))));
        w/=max(dot(w,vec4_splat(1.0)),0.001);
    }
    soft=dot(w,u_layer[5]);
    high=1.0;
    if(u_sunColor.w>0.0&&u_env.y>0.0) // Only then the shader asks for it.
        high=dot(w,vec4(rise(c0,texture2DLod(s_layer0,uv,12.0)),rise(c1,texture2DLod(s_layer1,uv,12.0)),rise(c2,texture2DLod(s_layer2,uv,12.0)),rise(c3,texture2DLod(s_layer3,uv,12.0))));
#ifdef LAYERED
    bumps=vec3_splat(0.0),orm=vec2_splat(0.0);
    layerMore(0.0,uv*u_layer[0].w,dx*u_layer[0].w,dy*u_layer[0].w,u_layer[4].x,w.x,bumps,orm);
    layerMore(1.0,uv*u_layer[1].w,dx*u_layer[1].w,dy*u_layer[1].w,u_layer[4].y,w.y,bumps,orm);
    layerMore(2.0,uv*u_layer[2].w,dx*u_layer[2].w,dy*u_layer[2].w,u_layer[4].z,w.z,bumps,orm);
    layerMore(3.0,uv*u_layer[3].w,dx*u_layer[3].w,dy*u_layer[3].w,u_layer[4].w,w.w,bumps,orm);
#endif
    vec3 c=pow(c0.rgb,vec3_splat(2.2))*u_layer[0].rgb*w.x+pow(c1.rgb,vec3_splat(2.2))*u_layer[1].rgb*w.y
          +pow(c2.rgb,vec3_splat(2.2))*u_layer[2].rgb*w.z+pow(c3.rgb,vec3_splat(2.2))*u_layer[3].rgb*w.w;
    // Uneven brightness at three sizes hides the repeats and gives plain colors some texture.
    vec2 m=uv*u_ground.y;
    return c*(0.7+0.6*uneven(m,u_graphics[0].x))*(1.0-0.6*shade);
}
#endif

#ifdef WATER
#ifdef RIVER
// Two pictures that the water takes along, each for two seconds. One shows most while the other begins again.
float ripple(vec2 p,vec2 flow){
    float a=fract(u_waterMore.x*0.5),b=fract(u_waterMore.x*0.5+0.5);
    vec2 one=p-flow*a*2.0,two=p-flow*b*2.0+17.0;
    return mix(noise(one)+noise(one*1.7),noise(two)+noise(two*1.7),abs(1.0-2.0*a));
}
#else
SAMPLER2D(s_flow,11); // Where the water goes, see flowAxes in surface.hpp.
uniform vec4 u_flow;  // Meters per second in the world, xz: for red in xy, and for green in zw.
float calm(vec2 p){return noise(p+vec2(u_waterMore.x*0.9,0.0))+noise(p*1.7-vec2(0.0,u_waterMore.x*1.1));}
float ripple(vec2 p,vec2 flow){
    if(dot(u_flow,u_flow)<=0.0) return calm(p);
    float a=fract(u_waterMore.x*0.5),b=fract(u_waterMore.x*0.5+0.5);
    return mix(calm(p-flow*a*2.0),calm(p-flow*b*2.0),abs(1.0-2.0*a));
}
// Lines of foam along the current, 0 to 1: noise that is smeared in its direction, and that it takes along.
float streaks(vec2 p,vec2 flow){
    float speed=length(flow),a=fract(u_waterMore.x*0.5),b=fract(u_waterMore.x*0.5+0.5),one=0.0,two=0.0;
    if(speed<0.01) return 0.0;
    vec2 along=flow/speed*0.3;
    for(int i=-4;i<5;i++){
        vec2 q=p+along*float(i);
        one+=noise((q-flow*a*2.0)*3.1),two+=noise((q-flow*b*2.0+17.0)*3.1);
    }
    return smoothstep(0.56,0.72,mix(one,two,abs(1.0-2.0*a))/9.0);
}
#endif
vec3 waterNormal(vec2 p,float far,vec2 flow){
    vec4 slope=waveHeight()*cos(wavePhase(p))*6.283185/waveLength()*saturate(waveLength()*40.0/max(far,0.1));
    vec2 s=vec2(dot(slope,vec4(0.9553,0.6216,0.3624,-0.4161)),dot(slope,vec4(0.2955,-0.7833,0.9320,0.9093)));
    float crest=dot(waveHeight(),sin(wavePhase(p)));
    s*=1.0+0.64*u_rings.w*saturate(u_water.x*2.0)*crest/max(u_water.x,0.001);
    s+=ringSlope(p);
    vec2 q=p*2.3;
    float r=ripple(q,flow);
    s+=vec2(ripple(q+vec2(0.1,0.0),flow)-r,ripple(q+vec2(0.0,0.1),flow)-r)*mix(0.35+saturate(u_water.x*4.0)*0.65,0.42*saturate(u_water.x*6.0+length(flow)),u_rings.w)*(1.0-smoothstep(20.0,90.0,far));
    return normalize(vec3(-s.x,1.0,-s.y));
}
#endif
#if defined(WATER)||defined(MIRROR)
// What is in this direction in the picture: its place there (xy), and 0 where nothing is known (z). t: meters to begin at, and then to it.
vec3 mirrored(vec3 from,vec3 way,inout float t){
    for(int i=0;i<40;i++){
        vec4 c=mul(u_viewProj,vec4(from+way*t,1.0));
        if(c.w<=0.0) break;
        vec2 uv=vec2(c.x,c.y*u_shadowInfo.x)/c.w*0.5+0.5;
        vec2 edge=min(uv,1.0-uv);
        if(min(edge.x,edge.y)<=0.0) break;
        float past=c.w-ahead(texture2DLod(s_visible,uv,0.0).r);
        if(past>0.0&&past<max(0.5,t*0.4)){
            float near=t/1.2,far=t;
            for(int k=0;k<5;k++){
                t=(near+far)*0.5;
                c=mul(u_viewProj,vec4(from+way*t,1.0));
                uv=vec2(c.x,c.y*u_shadowInfo.x)/c.w*0.5+0.5;
                if(c.w>ahead(texture2DLod(s_visible,uv,0.0).r)) far=t; else near=t;
            }
            return vec3(uv,smoothstep(0.0,0.08,min(edge.x,edge.y)));
        }
        t*=1.2;
    }
    return vec3_splat(0.0);
}
#endif
vec3 brdf(vec3 n,vec3 v,vec3 l,vec3 albedo,float metal,float rough){
    vec3 h=normalize(v+l);
    float nv=max(dot(n,v),0.001);
    float nl=max(dot(n,l),0.0);
    float nh=max(dot(n,h),0.0);
    float r=max(rough,0.08);
    float a2=r*r*r*r;
    float d=nh*nh*(a2-1.0)+1.0;
    float D=a2/(3.141593*d*d);
    float k=(r+1.0)*(r+1.0)*0.125;
    float G=nv/(nv*(1.0-k)+k)*nl/(nl*(1.0-k)+k);
    vec3 f0=mix(vec3_splat(0.04),albedo,metal);
    vec3 F=f0+(1.0-f0)*pow(1.0-saturate(dot(v,h)),5.0);
    return nl*((1.0-F)*(1.0-metal)*albedo/3.141593 + F*(D*G/max(4.0*nv*nl,0.0001)));
}
// What a surface reflects at a flat angle. A thing without shine does not shine there either.
float edgeShine(float metal){return mix(min(u_more[0].x,1.0),1.0,metal);}
// The same with a lacquer, velvet, brushed lines and any reflection f0. t: along the lines.
vec3 brdfMore(vec3 n,vec3 v,vec3 l,vec3 albedo,float metal,float rough,vec3 f0,vec3 t){
    vec3 h=normalize(v+l);
    float nv=max(dot(n,v),0.001),nl=max(dot(n,l),0.0),nh=max(dot(n,h),0.0),r=max(rough,0.08),low=pow(1.0-saturate(dot(v,h)),5.0);
    float along=max(r*r*(1.0+u_more[0].w),0.005),over=max(r*r*(1.0-u_more[0].w),0.005); // Kulla and Conty, 2017.
    vec3 part=vec3(dot(t,h)/along,dot(cross(n,t),h)/over,nh);
    float d=dot(part,part),D=1.0/(3.141593*along*over*d*d);
    float k=(r+1.0)*(r+1.0)*0.125,G=1.0/((nv*(1.0-k)+k)*(nl*(1.0-k)+k)*4.0);
    vec3 F=f0+(edgeShine(metal)-f0)*low;
    vec3 c=(1.0-F)*(1.0-metal)*albedo/3.141593+F*D*G;
    if(u_more[0].z>0.0){ // Estevez and Kulla, "Production Friendly Microfacet Sheen BRDF", 2017, with the denominator of Neubelt and Pettineo.
        float soft=max(1.0-nh*nh,0.0001)*0.63662;
        c=c*(1.0-0.3*u_more[0].z)+u_more[0].z*mix(vec3_splat(1.0),albedo,0.5)*soft/(4.0*max(nl+nv-nl*nv,0.05));
    }
    if(u_more[0].y>0.0){ // A smooth layer that reflects 4 %.
        float e=nh*nh*(0.0001-1.0)+1.0,Fc=(0.04+0.96*low)*u_more[0].y;
        c=c*(1.0-Fc)+vec3_splat(Fc*min(0.0001/(3.141593*e*e),400.0)*0.25);
    }
    return nl*c;
}
// The light of a rectangle that shines to one side: a and b are half of its sides, D its way. For a white light of 1.
// What it gives to a dull surface is exact (Lambert's sum over the edges, with a fit for what is below the horizon). What a smooth one
// mirrors comes from the place in the rectangle that is nearest to the mirrored way (Karis, "Real Shading in Unreal Engine 4", 2013).
vec3 areaLight(vec3 world,vec3 n,vec3 v,vec3 albedo,float metal,float rough,vec3 P,vec3 D,vec3 a,vec3 b){
    vec3 to=P-world;
    if(dot(to,D)>=0.0) return vec3_splat(0.0);
    float la=max(length(a),0.001),lb=max(length(b),0.001),size=4.0*la*lb;
    vec3 c0=normalize(to-a-b),c1=normalize(to+a-b),c2=normalize(to+a+b),c3=normalize(to-a+b);
    vec4 k=clamp(vec4(dot(c0,c1),dot(c1,c2),dot(c2,c3),dot(c3,c0)),-0.9999,0.9999),e=acos(k)*inversesqrt(1.0-k*k);
    vec3 f=(cross(c0,c1)*e.x+cross(c1,c2)*e.y+cross(c2,c3)*e.z+cross(c3,c0)*e.w)*0.1591549;
    if(dot(f,to)<0.0) f=-f;
    float len=length(f),up=dot(n,f)/max(len,0.00001),form=max((len*len+up)/(len+1.0),0.0)*len;
    vec3 f0=mix(vec3_splat(0.04),albedo,metal);
    vec3 r=reflect(-v,n);
    float down=dot(r,D);
    vec3 hit=r*(down<-0.01?dot(to,D)/down:length(to))-to;
    vec3 near_=to+a/la*clamp(dot(hit,a)/la,-la,la)+b/lb*clamp(dot(hit,b)/lb,-lb,lb);
    float d2=max(dot(near_,near_),0.0001);
    vec3 l=near_*inversesqrt(d2),h=normalize(v+l);
    float nl=max(dot(n,l),0.0),nv=max(dot(n,v),0.001),nh=max(dot(n,h),0.0),r1=max(rough,0.08),al=r1*r1;
    float wide=saturate(al+sqrt(la*lb)*0.5*inversesqrt(d2)),d=nh*nh*(al*al-1.0)+1.0,kk=(r1+1.0)*(r1+1.0)*0.125;
    float shine=al*al/(3.141593*d*d)*(al/wide)*(al/wide)*nl/((nv*(1.0-kk)+kk)*(nl*(1.0-kk)+kk)*4.0);
    vec3 F=f0+(1.0-f0)*pow(1.0-saturate(dot(v,h)),5.0);
    return (1.0-F)*(1.0-metal)*albedo*form/size+F*min(shine*saturate(-dot(l,D))/d2,1.0/size);
}
vec2 equirect(vec3 d){return vec2(atan2(d.z,d.x)*0.1591549+0.5,acos(clamp(d.y,-1.0,1.0))*0.3183099);}
#include "fog.sh"
vec3 irradiance(vec3 n){
    return u_sh[0].rgb+u_sh[1].rgb*n.y+u_sh[2].rgb*n.z+u_sh[3].rgb*n.x+u_sh[4].rgb*(n.x*n.y)+u_sh[5].rgb*(n.y*n.z)
          +u_sh[6].rgb*(3.0*n.z*n.z-1.0)+u_sh[7].rgb*(n.x*n.z)+u_sh[8].rgb*(n.x*n.x-n.y*n.y);
}
// Negative page offsets select packed UV charts. Positive offsets keep legacy projections.
vec3 lightmapAt(vec3 world,vec3 n,vec3 fallback){
    for(int i=0;i<5;i++){
        if(float(i)>=u_rooms.x) break;
        float start=u_roomGrid[i].w;
        if(abs(start)<0.5) continue;
        vec3 span=u_roomHigh[i].xyz-u_roomLow[i].xyz;
        vec3 p=(world-u_roomLow[i].xyz)/span;
        if(any(lessThan(p,vec3_splat(0.0)))||any(greaterThan(p,vec3_splat(1.0)))) continue;
        vec3 a=abs(n);
        int axis=a.x>a.y&&a.x>a.z?0:a.y>a.z?1:2;
        if(start<0.0){
            int base=int(-start);
            ivec3 cell=ivec3(clamp(floor(p*vec3(16,8,16)),vec3_splat(0.0),vec3(15,7,15)));
            int offset=axis*2048+cell.z*128+cell.y*16+cell.x;
            vec4 ids=texelFetch(s_rooms,ivec3(offset%128,offset/128,base),0);
            vec3 rel=world-(u_roomLow[i].xyz+u_roomHigh[i].xyz)*0.5;
            vec2 uv=axis==0?rel.yz:axis==1?rel.zx:rel.xy;
            float best=0.12;
            int chart=0;
            vec2 coord=vec2_splat(0.0);
            for(int j=0;j<4;j++){
                int id=int(ids[j]);
                if(id<=0||id>512) break;
                int rec=6144+4*(id-1);
                ivec3 addr=ivec3(rec%128,rec/128,base);
                vec4 plane=texelFetch(s_rooms,addr,0);
                float dist=abs(dot(plane.xyz,rel)-plane.w);
                if(dist>=best||dot(plane.xyz,n)<0.55) continue;
                vec4 bounds=texelFetch(s_rooms,addr+ivec3(1,0,0),0);
                vec2 localUV=(uv-bounds.xy)/max(bounds.zw,vec2_splat(0.001));
                if(any(lessThan(localUV,vec2_splat(0.0)))||any(greaterThan(localUV,vec2_splat(1.0)))) continue;
                vec4 rect=texelFetch(s_rooms,addr+ivec3(2,0,0),0);
                coord=rect.xy+localUV*rect.zw-0.5;
                best=dist;
                chart=id;
            }
            if(chart==0) continue;
            vec2 origin=floor(coord);
            vec3 sum=vec3_splat(0.0);
            float total=0.0;
            for(int j=0;j<4;j++){
                vec2 k=vec2(float(j%2),float(j/2));
                ivec2 xy=ivec2(clamp(origin+k,vec2_splat(0.0),vec2_splat(255.0)));
                int idx=xy.y*256+xy.x;
                vec4 tap=texelFetch(s_rooms,ivec3(idx%128,(idx/128)%64,base+1+idx/8192),0);
                vec2 w=mix(1.0-(coord-origin),coord-origin,k);
                float wt=tap.w==float(chart)?w.x*w.y:0.0;
                sum+=tap.rgb*wt;
                total+=wt;
            }
            if(total>0.01) return mix(fallback,sum/total,0.78*smoothstep(0.0,0.8,total));
            continue;
        }
        int face=axis*2+(n[axis]>0.0?1:0);
        vec2 st=(axis==0?p.yz:axis==1?p.zx:p.xy)*128.0-0.5;
        vec2 lo=floor(st),f=st-lo;
        vec3 rgb=vec3_splat(0.0);
        float weight=0.0;
        for(int j=0;j<4;j++){
            vec2 k=vec2(float(j%2),float(j/2));
            ivec2 pos=ivec2(clamp(lo+k,vec2_splat(0.0),vec2_splat(127.0)));
            vec4 value=texelFetch(s_rooms,ivec3(pos.x,pos.y%64,int(start)+face*2+pos.y/64),0);
            float delta=abs(value.w-p[axis])*span[axis];
            vec2 w=mix(1.0-f,f,k);
            float valid=step(0.0,value.w)*(1.0-smoothstep(0.08,0.42,delta));
            rgb+=value.rgb*(w.x*w.y*valid);
            weight+=w.x*w.y*valid;
        }
        // Keep local probe lighting on disocclusions and at thin edges.
        if(weight>0.01) return mix(fallback,rgb/weight,0.78*smoothstep(0.0,0.8,weight));
    }
    return fallback;
}
// Changes the light from around to that of the room, and gives how much it is in one.
float inRoom(vec3 world,vec3 n,vec3 back,float rough,inout vec3 light,inout vec3 mirror){
    vec3 p=world+n*0.1;
    for(int i=0;i<5;i++){
        if(float(i)>=u_rooms.x) break;
        vec3 low=u_roomLow[i].xyz,high=u_roomHigh[i].xyz,grid=u_roomGrid[i].xyz,off=max(low-p,p-high);
        bool open_=u_roomHigh[i].w>1.5; // Outdoors it ends softly, and smooth things show the sky.
        if(u_roomHigh[i].w>2.5) p+=vec3(n.x,max(n.y,0.0),n.z)*0.4*(high.x-low.x)/grid.x,off=max(low-p,p-high); // Its points lie far apart: look well before a wall, not at those behind it.
        vec3 border=(high-low)*0.12;
        float part=1.0-smoothstep(0.0,0.3,max(off.x,max(off.y,off.z)));
        if(open_) off=1.0+off/border,part=1.0-saturate(max(off.x,max(off.y,off.z)));
        if(part<=0.0) continue;
        vec3 g=clamp((p-low)/(high-low)*grid,vec3_splat(0.5),grid-0.5);
        // Where a wall is between two points, only the one on this side of it counts.
        vec3 close=floor(g),d=g-close-0.5,far=abs(d);
        ivec3 of=ivec3(int(close.x+grid.x*3.0),int(close.y),int(u_roomLow[i].w+close.z));
        vec3 stop=mix(texelFetch(s_rooms,of,0).xyz,texelFetch(s_rooms,of+ivec3(int(grid.x),0,0),0).xyz,step(vec3_splat(0.0),d));
        g=close+0.5+sign(d)*mix(far,step(stop,far),step(stop,vec3_splat(0.999)));
        if(u_roomHigh[i].w>2.5&&texelFetch(s_rooms,of,0).w>0.5){ // Walls near. In a corner the nearest point can be past both walls, and see none.
            vec3 first=min(close,close+sign(d)),in_=close+0.5+d-first-0.5;
            float most=0.0;
            for(int c=0;c<8;c++){ // The point with the most walls that has this place on its side of all of them.
                vec3 k=vec3(mod(float(c),2.0),mod(floor(float(c)*0.5),2.0),floor(float(c)*0.25)),to=abs(in_-k),at_=clamp(first+k,vec3_splat(0.0),grid-1.0);
                ivec3 o=ivec3(int(at_.x+grid.x*3.0),int(at_.y),int(u_roomLow[i].w+at_.z));
                vec3 wall=mix(texelFetch(s_rooms,o+ivec3(int(grid.x),0,0),0).xyz,texelFetch(s_rooms,o,0).xyz,k),is=step(wall,vec3_splat(0.999));
                float walls=dot(is,vec3_splat(1.0));
                if(walls>most&&dot(is,step(wall,to))<0.5) most=walls,g=first+0.5+mix(in_,k,is);
            }
        }
        vec3 size=vec3(128.0,64.0,u_rooms.y),at=vec3(g.xy,u_roomLow[i].w+g.z)/size;
        vec4 way=vec4(1.0,n);
        vec3 own=max(vec3(dot(texture3DLod(s_rooms,at,0.0),way),
                          dot(texture3DLod(s_rooms,at+vec3(grid.x/size.x,0.0,0.0),0.0),way),
                          dot(texture3DLod(s_rooms,at+vec3(2.0*grid.x/size.x,0.0,0.0),0.0),way)),vec3_splat(0.0));
        if(open_){ // Rough things show as much less of the sky as reaches this place. Smooth ones show what is there, or the sky.
            if(u_roomHigh[i].w>2.5) mirror*=mix(1.0,min(dot(own,vec3_splat(1.0))/max(dot(light,vec3_splat(1.0)),0.0001),1.0),part*smoothstep(0.15,0.6,rough));
            light=mix(light,own,part);
            return part;
        }
        light=mix(light,own,part);
        if(u_roomHigh[i].w>0.5){
            // Where the ray leaves the box, seen from the middle.
            vec3 b=back+vec3_splat(0.00001),wall=max((low-p)/b,(high-p)/b);
            vec2 uv=equirect(normalize(p+b*max(min(wall.x,min(wall.y,wall.z)),0.0)-(low+high)*0.5));
            vec3 q=vec3(uv.x*126.0+1.0,clamp(uv.y*64.0,0.5,63.5),u_roomLow[i].w+grid.z+0.5+min(rough*5.0,5.0));
            float sees=texture3DLod(s_rooms,at+vec3(3.0*grid.x/size.x,0.0,0.0),0.0).w; // The middle, or there is a wall between.
            mirror=mix(mirror,mix(own/3.141593,texture3DLod(s_rooms,q/size,0.0).rgb,sees),part);
        }else mirror=mix(mirror,own/3.141593,part);
        return part;
    }
    return 0.0;
}
// Environment BRDF fit for the split-sum approximation (Karis, "Physically Based Shading on Mobile", 2014).
vec2 envBrdf(float rough,float nv){
    vec4 r=rough*vec4(-1.0,-0.0275,-0.572,0.022)+vec4(1.0,0.0425,1.04,-0.04);
    float a=min(r.x*r.x,exp2(-9.28*nv))*r.x+r.y;
    return vec2(-1.04,1.04)*a+r.zw;
}
vec2 disc(int i,float count,float turn){float a=float(i)*2.39996+turn;return vec2(cos(a),sin(a))*sqrt((float(i)+0.5)/count);} // Places of a disc, evenly.
// Where a place is in the shadow maps of a lamp: xy in all of them, z meters that a pixel is wide there, w meters away, or 0.
vec4 lampPlace(vec3 world,vec3 n,vec4 P,vec4 D,vec4 K){
    vec3 away=world-P.xyz;
    vec3 a=abs(away);
    float map=K.z-1.0, wide=1.0, dist=max(a.x,max(a.y,a.z));
    if(P.w<1.5) map+=a.x>=a.y&&a.x>=a.z?(away.x>0.0?0.0:1.0):(a.y>=a.z?(away.y>0.0?2.0:3.0):(away.z>0.0?4.0:5.0));
    else{
        dist=max(dot(away,D.xyz),0.0);
        wide=sqrt(max(1.0-K.y*K.y,0.0001))/max(K.y,0.01);
    }
    float texel=2.0*wide*dist/u_lightCount.z; // Meters.
    vec4 q=mul(u_lampVP[int(map+0.5)],vec4(world+n*texel*1.5,1.0));
    if(q.w<=0.1) return vec4_splat(0.0);
    vec2 uv=clamp(vec2(q.x,q.y*u_shadowInfo.x)/q.w*0.5+0.5,0.003,0.997);
    float row=floor(map/4.0+0.01);
    return vec4((uv+vec2(map-4.0*row,u_shadowInfo.x>0.0?3.0-row:row))*0.25,texel,q.w);
}
// The part of the light that arrives, 0 to 1. P and D: the light's position and direction, K: its cone.
float lampShadow(vec3 world,vec3 n,vec4 P,vec4 D,vec4 K){
    vec4 q=lampPlace(world,n,P,D,K);
    if(q.w<=0.1) return 1.0;
    vec2 uv=q.xy;
    float vis=1.0,soft=u_graphics[0].w,texel=q.z;
    if(soft<0.5) return 1.0-step(0.1*K.w/(K.w-texture2DLod(s_lamps,uv,0.0).r*(K.w-0.1))+0.01+texel,q.w);
    float wider=(soft<1.5?1.0:soft<2.5?1.6:2.2)*(P.w>2.5?2.0:1.0); // Between the nine places.
    for(int i=-1;i<=1;i++)for(int j=-1;j<=1;j++){
        float z=texture2DLod(s_lamps,uv+vec2(float(i),float(j))*wider/(4.0*u_lightCount.z),0.0).r;
        float nearest=0.1*K.w/(K.w-z*(K.w-0.1)); // Back to meters.
        vis-=step(nearest+0.01+texel*wider,q.w)/9.0;
    }
    return vis;
}
// The part of the sun's light that arrives in one cascade, 0 to 1. turn: another angle for each pixel, for the soft ones.
float sunShadow(vec3 world,vec3 n,vec3 l,int c,float turn){
    vec4 p=mul(u_cascadeVP[c],vec4(world,1.0));
    vec3 q=p.xyz/p.w;
    vec2 uv=vec2(q.x,q.y*u_shadowInfo.x)*0.5+0.5;
    float z=mix(q.z,0.5*q.z+0.5,u_shadowInfo.y),vis=1.0;
    if(max(abs(q.x),abs(q.y))<0.98 && z>0.0 && z<1.0){
        uv.x=(uv.x+float(c))/3.0;
        float slope=max(dot(n,l),0.02);
        float bias=(0.0006+0.002*(1.0-saturate(slope)))*(1.0+float(c))*max(1.0,0.25*sqrt(1.0-slope*slope)/slope); // More for a low sun.
        // In meters it stays the same when the map reaches farther up, for a tall thing.
        vec3 side_=normalize(cross(l,vec3(0.31,0.17,0.93)));
        float deep=1.0/(abs(mul(u_cascadeVP[c],vec4(l,0.0)).z)*mix(1.0,0.5,u_shadowInfo.y));
        bias*=min((2.0/length(mul(u_cascadeVP[c],vec4(side_,0.0)).xy)+60.0)/deep,1.0);
        float soft=u_graphics[0].w;
        if(soft<0.5) return 1.0-step(texture2DLod(s_depth,uv,0.0).r+bias,z);
        if(soft<1.5){ // A square of 3 x 3 texels that moves smoothly over the 4 x 4 below it: each texel counts by how much of it is inside. Else the edge has steps.
            vec2 one_=vec2(u_shadowInfo.w/3.0,u_shadowInfo.w),at_=uv/one_-0.5,low=floor(at_),part=at_-low;
            for(int i=-1;i<=2;i++)for(int j=-1;j<=2;j++){
                float w=(i<0?1.0-part.x:i>1?part.x:1.0)*(j<0?1.0-part.y:j>1?part.y:1.0);
                vis-=w*step(texture2DLod(s_depth,(low+vec2(float(i),float(j))+0.5)*one_,0.0).r+bias,z)/9.0;
            }
            return vis;
        }
        // In texels. High: as wide as the sun's disc makes it (Fernando, "Percentage-Closer Soft Shadows", 2005).
        float wide=2.5;
        vec2 one=vec2(u_shadowInfo.w/3.0,u_shadowInfo.w);
        if(soft>2.5){
            float sum=0.0,found=0.0;
            for(int i=0;i<12;i++){
                float there=texture2DLod(s_depth,uv+disc(i,12.0,turn)*8.0*one,0.0).r;
                if(there+bias*4.0<z){sum+=there;found+=1.0;}
            }
            if(found<0.5) return 1.0;
            vec3 across=normalize(cross(l,vec3(0.31,0.17,0.93)));
            float meters=(z-sum/found)/max(abs(mul(u_cascadeVP[c],vec4(l,0.0)).z)*mix(1.0,0.5,u_shadowInfo.y),0.000001);
            wide=clamp(meters*0.035*length(mul(u_cascadeVP[c],vec4(across,0.0)).xy)*0.5/u_shadowInfo.w,0.7,8.0);
        }
        bias*=1.0+0.5*wide;
        for(int i=0;i<16;i++) vis-=step(texture2DLod(s_depth,uv+disc(i,16.0,turn)*wide*one,0.0).r+bias,z)/16.0;
    }
    return vis;
}
#ifdef WETGROUND
vec3 paneLight(vec3 world,int c){return vec3_splat(1.0);}
vec3 lampPane(vec3 world,vec3 n,vec4 P,vec4 D,vec4 K){return vec3_splat(1.0);}
#else
// What glass between the sun and here leaves of its light.
vec3 paneLight(vec3 world,int c){
    vec4 p=mul(u_cascadeVP[c],vec4(world,1.0));
    vec3 q=p.xyz/p.w,sum=vec3_splat(0.0);
    vec2 uv=vec2(q.x,q.y*u_shadowInfo.x)*0.5+0.5;
    float z=mix(q.z,0.5*q.z+0.5,u_shadowInfo.y);
    if(max(abs(q.x),abs(q.y))>=0.98) return vec3_splat(1.0);
    uv=vec2((uv.x+float(c))/3.0,uv.y*0.5+(u_shadowInfo.x>0.0?0.5:0.0)); // The lamps have the other half.
    for(int i=-1;i<=1;i++)for(int j=-1;j<=1;j++){
        vec4 pane=texture2DLod(s_panes,uv+vec2(float(i)/3.0,float(j)*0.5)*u_shadowInfo.w,0.0);
        sum+=mix(vec3_splat(1.0),pane.rgb,step(pane.a+0.0015*(1.0+float(c)),z));
    }
    return sum/9.0;
}
// The same for a lamp with shadows.
vec3 lampPane(vec3 world,vec3 n,vec4 P,vec4 D,vec4 K){
    vec4 q=lampPlace(world,n,P,D,K);
    if(q.w<=0.1) return vec3_splat(1.0);
    vec3 sum=vec3_splat(0.0);
    for(int i=0;i<2;i++)for(int j=0;j<2;j++){
        vec2 uv=q.xy+(vec2(float(i),float(j))-0.5)*u_shadowInfo.w;
        vec4 pane=texture2DLod(s_panes,vec2(uv.x/3.0,uv.y*0.5+(u_shadowInfo.x>0.0?0.0:0.5)),0.0);
        float there=0.1*K.w/(K.w-pane.a*(K.w-0.1));
        sum+=mix(vec3_splat(1.0),pane.rgb,step(there*1.004+0.02,q.w));
    }
    return sum*0.25;
}
#endif
#ifndef MIST
// How many meters the sun's light goes through a thing before it comes out here.
float thickness(vec3 world,vec3 l,int c){
    vec4 p=mul(u_cascadeVP[c],vec4(world,1.0));
    vec2 uv=vec2(p.x,p.y*u_shadowInfo.x)*0.5+0.5;
    float z=mix(p.z,0.5*p.z+0.5,u_shadowInfo.y);
    return max(z-texture2DLod(s_depth,vec2((uv.x+float(c))/3.0,uv.y),0.0).r,0.0)/max(abs(mul(u_cascadeVP[c],vec4(l,0.0)).z)*mix(1.0,0.5,u_shadowInfo.y),0.000001);
}
// What light in the material adds: it goes around the edge of the shade, and takes that light from the bright side.
float around_(vec3 n,vec3 l){float nl=dot(n,l);return max((nl+0.5)/2.25,0.0)-max(nl,0.0);}
// The pictures of a material: at uv, or from three sides of the world when share.x is not below 0. p in pictures, px and py its change to the next pixels.
vec4 mapped(sampler2D map,vec2 uv,vec2 dx,vec2 dy,vec3 share,vec3 p,vec3 px,vec3 py){
    if(share.x<0.0) return texture2DGrad(map,uv,dx,dy);
    vec4 c=vec4_splat(0.0);
    if(share.x>0.01) c+=share.x*texture2DGrad(map,vec2(p.z,-p.y),vec2(px.z,-px.y),vec2(py.z,-py.y));
    if(share.y>0.01) c+=share.y*texture2DGrad(map,vec2(p.x,-p.z),vec2(px.x,-px.z),vec2(py.x,-py.z));
    if(share.z>0.01) c+=share.z*texture2DGrad(map,vec2(p.x,-p.y),vec2(px.x,-px.y),vec2(py.x,-py.y));
    return c;
}
// The mean of bumps that differ is short. What the smaller sizes of the map lost makes the surface rougher (Toksvig, "Mipmapping Normal
// Maps", 2005). A hundredth is what eight bits and blocks are off.
float lostBumps(float long_){return u_env.w>0.0?2.0*max(0.99-long_,0.0)/max(long_,0.2)*u_maps.x*u_maps.x:0.0;}
// Bright lines, where two pictures of noise that move are the same.
float web(vec2 p){
    float t=u_sea[0].y;
    float a=noise(p+vec2(t*0.31,t*0.17)),b=noise(p*1.27+vec2(5.3-t*0.23,t*0.29));
    return pow(1.0-abs(a-b),9.0);
}
float caustic(vec2 p){
    float c=web(p*0.9);
    if(u_graphics[1].z>1.5) c=0.6*c+0.8*web(p*1.9+11.0)*(0.4+c);
    return 0.45+2.0*c;
}
// The sun's light in or over water.
vec3 underSea(vec3 world,vec3 n,vec3 l,float away){
    vec2 from=world.xz-u_sea[2].xy;
    float deep=u_sea[0].x-world.y,level=u_graphics[1].z;
    if(max(abs(dot(from,u_sea[1].xy)),abs(dot(from,u_sea[1].zw)))>0.5) return vec3_splat(1.0);
    float far=1.0-smoothstep(90.0,200.0,away);
    if(deep>0.0){
        vec2 p=world.xz+l.xz/max(l.y,0.2)*deep; // Where the light came in.
        vec3 light=vec3_splat(caustic(p));
        if(level>2.5) light=vec3(light.r,caustic(p+0.05),caustic(p+0.1));
        return mix(vec3_splat(1.0),light,far*smoothstep(0.0,0.5,deep)*exp(-deep/max(u_sea[0].z*3.0,0.1)));
    }
    return vec3_splat(1.0);
}
#ifdef DECAL
// Signed cross-edge coordinates join both faces. Coarse fractures define
// the footprint, finer bands expose aggregate and small pores inside it.
vec3 stoneField(vec2 p,float damage,float breakup,float aa){
    float wide=noise(p*vec2(1.63,1.34));
    float shard=abs(noise(p*3.1+11.7)-0.5)*2.0;
    float grit=noise(p*10.7+shard*0.68);
    float rock=abs(noise(p*24.0+grit*1.1)-0.46)*1.85;
    float pores=mix(noise(p*73.0),0.5,smoothstep(0.006,0.027,aa));
    float cracks=1.0-smoothstep(0.01,0.16,rock);
    float reach=damage*1.22-0.27+breakup*((wide-0.5)*1.33+(shard-0.5)*0.46+
        (grit-0.5)*0.35+(rock-0.5)*0.13+(pores-0.5)*0.12);
    float rubble=0.068*shard+0.048*grit+0.016*rock+0.026*pores;
    return vec3(reach,rubble,cracks*0.53+0.47*pores);
}
float stonePit(vec3 field,float d,float aa){
    float inside=smoothstep(-aa,0.095+aa,field.x-d);
    return inside*(0.175-field.y+0.045*field.z+0.092*saturate(field.x-d));
}
#endif
void main(){
    float cover=1.0;
#ifdef OVER
    vec2 here=gl_FragCoord.xy*u_viewTexel.xy;
    float seen=texture2DLod(s_visible,here,0.0).r;
#endif
#ifdef DECAL
    vec4 place=mul(u_invViewProj,vec4(here.x*2.0-1.0,(here.y*2.0-1.0)*u_shadowInfo.x,u_shadowInfo.y>0.5?seen*2.0-1.0:seen,1.0));
    vec3 world=place.xyz/place.w;
    vec3 n=normalize(cross(dFdx(world),dFdy(world))+vec3(0.0,1e-9,0.0));
    if(dot(n,u_eyeRough.xyz-world)<0.0) n=-n;
#ifdef EDGE_BATCH
    vec3 offset=world-v_world;
    vec3 local=vec3(dot(v_col0.xyz,offset),dot(v_col1.xyz,offset),dot(v_col2.xyz,offset));
    vec4 projector=vec4(v_col0.w,v_col1.w,u_decal.z,v_col2.w);
    vec4 axis=v_tangent;
    vec4 strip=v_light;
#else
    vec4 projector=u_decal;
    vec4 axis=u_decalWay;
    vec4 strip=u_edgeStrip;
    vec3 local=mul(u_normalMtx,vec4(world,1.0)).xyz;
#endif
    if(seen>=1.0||max(abs(local.x),max(abs(local.y),abs(local.z)))>0.5) discard;
    vec2 foot=projector.z*length(world-u_eyeRough.xyz)/projector.xy;
    vec2 uv=vec2(local.x+0.5,0.5-local.y);
    float roundedCover=0.0;
    float cleanWeight=0.0;
    float stoneShade=1.0;
    float mask=smoothstep(0.15,0.45,-dot(n,axis.xyz));
    if(axis.w>0.5){
        // Unfold both faces around the red axis. Distance in world space keeps
        // the strip equally wide on either side under nonuniform parent scales.
        vec3 delta=world-v_world;
        float along=dot(delta,axis.xyz);
        vec3 radial=delta-axis.xyz*along;
#ifdef EDGE_BATCH
        float radius=0.5/max(length(v_col1.xyz),length(v_col2.xyz));
#else
        float radius=0.5/max(length(mul(vec4(0.0,1.0,0.0,0.0),u_normalMtx).xyz),
                             length(mul(vec4(0.0,0.0,1.0,0.0),u_normalMtx).xyz));
#endif
        float pixel=max(0.00001,projector.z*length(world-u_eyeRough.xyz));
        float d=length(radial)/max(radius,0.00001);
        float aa=min(1.0,pixel/max(radius,0.00001));
        float x=along+0.5*projector.x;
        float size=strip.z>0.0?strip.z:projector.x;
        uv=vec2(x/size,0.5-0.5*d*sign(local.y));
        foot=vec2(pixel/size,0.5*aa);
        // Reject end caps and nearby parallel faces whose plane misses the seam.
        float miss=abs(dot(n,radial))/max(radius,pixel);
        mask=(1.0-smoothstep(0.2,0.55,abs(dot(n,axis.xyz))))*(1.0-smoothstep(0.08,0.28,miss));
#ifdef EDGE_BATCH
        vec3 controls=v_grid.yzw;
#else
        vec3 controls=u_relief.yzw;
#endif
        float damage=controls.x;
        float bevelWidth=controls.y;
        float relief=controls.z;
        float ends=smoothstep(0.0,max(pixel,radius*0.22),min(x,projector.x-x));
        vec2 seedOffset=strip.w*vec2(0.37,0.71);
        vec2 q=vec2(x/max(radius,0.001),uv.y*2.0)+seedOffset;
        if(strip.y<0.0){
            bool chipped=strip.y < -2.5;
            float breakup=-strip.y-(chipped?3.0:1.0);
            if(chipped){
                // Displaced facets can face away from the original seam and
                // sit behind both original planes. Keep the end cap rejection.
                mask=(1.0-smoothstep(0.75,0.98,abs(dot(n,axis.xyz))))*
                     (1.0-smoothstep(0.61,0.96,miss));
            }
            float sideSign=local.y<0.0?-1.0:1.0;
            vec3 inward=radial-n*dot(n,radial);
            inward/=max(length(inward),0.000001);
            vec3 eye=normalize(u_eyeRough.xyz-world);
            float fade=1.0-smoothstep(0.065,0.32,aa);
            vec2 p=vec2(q.x,(chipped?local.y*2.0:d*sideSign)+seedOffset.y);
            if(chipped) p+=vec2(dot(radial,n),length(radial))*0.16/max(radius,0.001);
            float pit=stonePit(stoneField(p,damage,breakup,aa),d,aa);
            vec2 shift=vec2(dot(eye,axis.xyz),dot(eye,inward))*
                (relief*fade*pit/max(0.42,dot(n,eye)));
            float dist=max(0.0,d-shift.y);
            p+=vec2(-shift.x,(dist-d)*sideSign);
            uv+=vec2(-shift.x*radius/size,0.5*(d-dist)*sideSign);
            vec3 field=stoneField(p,damage,breakup,aa);
            float cell=max(0.004,aa);
            float depth=stonePit(field,dist,aa);
            float dx=stonePit(stoneField(p+vec2(cell,0.0),damage,breakup,aa),dist,aa)-depth;
            float dy=stonePit(stoneField(p+vec2(0.0,cell*sideSign),damage,breakup,aa),dist+cell,aa)-depth;
            float lip=field.x-dist;
            float edgeAA=max(0.012,aa);
            float footprint=smoothstep(-edgeAA,edgeAA,lip)*(1.0-smoothstep(0.84,1.0,d));
            if(chipped) footprint=max(footprint,smoothstep(0.04,0.22,miss)*(1.0-smoothstep(0.55,0.94,d)));
            float bevel=bevelWidth*saturate(1.0-dist/max(0.001,bevelWidth));
            vec3 slope=clamp(vec3(dx,dy,0.0)/cell,vec3_splat(-2.2),vec3_splat(2.2));
            n=normalize(n+fade*(0.64*slope.x*axis.xyz+(0.64*slope.y-bevel)*inward));
            float rim=1.0-smoothstep(0.0,0.065+aa,abs(lip));
            stoneShade=clamp(0.47+field.y*6.8-field.z*0.65-depth*2.15+0.42*rim,0.09,1.35);
            mask*=smoothstep(0.0,pixel,min(x,projector.x-x))*footprint*smoothstep(0.0,0.12,damage);
        }else{
            if(bevelWidth>0.0 || relief>0.0){
                // Project the direction from the seam onto the receiving face.
                vec3 inward=radial-n*dot(n,radial);
                inward/=max(length(inward),0.000001);
                float fade=1.0-smoothstep(0.12,0.55,aa);
                float r=max(bevelWidth,0.0001);
                float slope=saturate(1.0-d/r);
                float offset=r*(1.0-sqrt(max(0.0,1.0-0.5*slope*slope)));
                vec3 eye=normalize(u_eyeRough.xyz-world);
                // One bounded height-field parallax step in the unfolded strip.
                float pit=smoothstep(0.25,0.8,noise(q*5.0))*damage*0.12;
                vec2 shift=vec2(dot(eye,axis.xyz),dot(eye,inward))*
                    (relief*fade*(offset+pit)/max(0.35,dot(n,eye)));
                float displaced=max(0.0,d-shift.y);
                uv+=vec2(-shift.x*radius/size,0.5*(d-displaced)*sign(local.y));
                q=vec2(q.x-shift.x,uv.y*2.0+seedOffset.y);
                if(bevelWidth>0.0){
                    float bend=0.707107*saturate(1.0-displaced/r);
                    vec3 curved=n*sqrt(max(0.0,1.0-bend*bend))-inward*bend;
                    roundedCover=mask*ends*fade*(1.0-smoothstep(0.65*r,r+aa,d));
                    n=normalize(mix(n,curved,fade));
                }
                d=displaced;
            }
            float wear=mix(noise(q*vec2(0.7,2.1)),noise(q*5.0),0.38*(1.0-smoothstep(0.08,0.4,aa)));
            float grain=noise(q*vec2(13.0,17.0));
            wear+=(grain-0.5)*0.46*(1.0-smoothstep(0.035,0.12,aa));
            float boundary=1.0-strip.y*(1.0-saturate(wear))*1.48;
            // Preserve the original pattern at 50%. Move the chip boundary,
            // rather than fading the same pixels as an opacity control would.
            boundary=min(1.0,boundary+2.0*damage-1.0);
            mask*=smoothstep(0.0,0.04,damage)*(1.0-smoothstep(boundary-max(strip.x,aa),boundary,d));
            mask*=ends;
        }
    }
    vec4 picture=texture2DGrad(s_base,uv,vec2(foot.x,0.0),vec2(0.0,foot.y));
    cover=picture.a*projector.w*mask;
    vec3 base=pow(picture.rgb,vec3_splat(2.2))*v_tint.rgb*stoneShade;
    vec3 orm=vec3_splat(1.0);
    float rough=v_tint.w;
    float combined=cover+(1.0-cover)*roundedCover;
    cleanWeight=(combined-cover)/max(combined,0.00001);
    base=mix(base,u_receiver.rgb,cleanWeight);
    rough=mix(rough,u_receiver.w,cleanWeight);
    cover=combined;
    vec3 glow=picture.rgb;
#elif defined(WATER)
    vec3 world=v_world;
    float away=length(u_eyeRough.xyz-world);
#ifdef RIVER
    vec2 flow=v_tangent.xy*(1.0-0.6*v_tangent.w*v_tangent.w)*2.3;
    vec3 up=normalize(v_norm),n=normalize(up+waterNormal(world.xz,away,flow)*vec3(1.0,0.0,1.0));
    bool under=dot(up,u_eyeRough.xyz-world)<0.0;
#else
    vec2 way=max((texture2D(s_flow,v_uv).xy*255.0-128.0)/127.0,-vec2_splat(1.0)),flow=(way.x*u_flow.xy+way.y*u_flow.zw)*2.3;
    vec3 n=waterNormal(world.xz,away,flow);
    float surf=surfWeight(world.xz);
    vec4 tide=vec4_splat(0.0);
    if(surf>0.0){
        vec2 uv=beachUV(world.xz);
        tide=texture2DLod(s_surface,uv,0.0);
        vec2 dx=vec2(1.0/192.0,0.0),dz=vec2(0.0,1.0/256.0);
        float sx=texture2DLod(s_surface,uv-dx,0.0).r-texture2DLod(s_surface,uv+dx,0.0).r;
        float sz=texture2DLod(s_surface,uv-dz,0.0).r-texture2DLod(s_surface,uv+dz,0.0).r;
        vec2 slope=vec2(sx,sz)*2.0-ringSlope(world.xz)+n.xz*0.32;
        n=normalize(mix(n,normalize(vec3(slope.x,1.0,slope.y)),surf));
    }
    float cap=0.0;
    if(u_spectrum.x>0.0){
        vec4 spectrum=texture2DLod(s_occlusion,world.xz/48.0+0.0078125,0.0);
        float amplitude=u_spectrum.x*(1.0-0.72*surf)*(1.0-smoothstep(85.0,260.0,away));
        n=normalize(n-vec3(spectrum.g,0.0,spectrum.b)*amplitude);
        cap=smoothstep(0.28,0.64,spectrum.a*amplitude);
    }
    bool under=u_eyeRough.y<world.y;
#endif
    float mine=ahead(gl_FragCoord.z),deep=ahead(seen)-mine;
    vec2 bent=here+n.xz*0.12*saturate(deep*0.5)/(1.0+mine*0.15);
    vec2 margin=min(bent,1.0-bent);
    bent=mix(here,bent,smoothstep(0.0,0.035,min(margin.x,margin.y)));
    float other=ahead(texture2DLod(s_visible,bent,0.0).r)-mine;
    if(other<0.0) bent=here; // That is in front of the water.
    else deep=other;
    deep*=away/max(mine,0.001);
    vec3 through=texture2DLod(s_base,bent,0.0).rgb;
    vec3 body=v_tint.rgb/max(max(v_tint.r,max(v_tint.g,v_tint.b)),0.001);
    vec3 clear=exp(-max(deep,0.0)/u_water.w*(1.8-1.3*body)); // Its own color goes the farthest.
    float foam=u_water.z*(1.0-smoothstep(0.0,0.7,deep*max(dot(n,normalize(u_eyeRough.xyz-world)),0.1)))*smoothstep(0.35,0.75,0.5*ripple(world.xz*2.1,flow)+0.15);
#ifndef RIVER
    if(dot(u_flow,u_flow)>0.0) foam=max(foam,0.7*u_water.z*saturate(length(way))*(1.0-smoothstep(30.0,90.0,away))*streaks(world.xz,flow/2.3));
#else
    foam=max(foam,u_water.z*v_tangent.z*smoothstep(0.3,0.7,0.5*ripple(world.xz*2.9,flow*1.26)+0.1)); // Rapids.
#endif
    foam=saturate(foam+u_water.z*smoothstep(0.35,0.9,length(ringSlope(world.xz))));
    float detail=u_rings.w;
    if(detail>0.0){
        // Keep vertical contact separate from the distance seen through the medium.
        float depth=max(0.0,deep)*max(0.03,abs(normalize(u_eyeRough.xyz-world).y));
        vec3 extinction=vec3(3.2,1.5,1.35)-body*0.76;
        clear=mix(clear,exp(-max(deep,0.0)*extinction/u_water.w),detail);
        float bubbles=ripple(world.xz*6.9,flow*3.0)*0.35+noise(world.xz*24.0)*0.3;
        float contact=(1.0-smoothstep(0.0,0.32,depth))*smoothstep(0.34,0.72,bubbles);
#ifdef RIVER
        float seams=ripple(world.xz*1.15,flow*0.5);
        float white=smoothstep(1.23,1.72,seams)*smoothstep(0.39,0.68,bubbles)*saturate(length(flow)*0.2+v_tangent.z);
#else
        float ridge=dot(waveHeight(),sin(wavePhase(world.xz)))/max(0.001,u_water.x);
        float white=smoothstep(0.38,0.78,ridge+0.34*(bubbles-0.5))*smoothstep(0.16,0.9,u_water.x);
        white=max(white,cap*bubbles);
        contact*=saturate(u_water.x*2.0+length(flow));
        if(surf>0.0){
            // Stretch the foam down the moving front and leave small holes as it drains.
            vec2 drift=world.xz-vec2(u_waterMore.x*1.5,0.0);
            float froth=noise(drift*vec2(2.4,1.1))*0.56+noise(drift*8.0)*0.44;
            float lace=smoothstep(0.52,0.99,tide.g*0.67+bubbles*0.48+froth*0.32);
            lace*=0.46+0.54*smoothstep(0.23,0.72,froth);
            white=mix(white,max(lace,tide.a*(0.34+0.52*bubbles)),surf);
            contact*=1.0-0.65*surf;
        }
#endif
        foam=mix(foam,saturate(u_water.z*(white+contact+smoothstep(0.25,0.8,length(ringSlope(world.xz))))),detail);
    }
    if(under){n=-n;clear=vec3_splat(1.0);foam=0.0;} // From below: the air is behind it.
    clear*=1.0-foam;
    vec3 base=mix(v_tint.rgb*mix(1.0,0.34,detail),vec3_splat(0.84),foam)*(1.0-clear);
    vec3 orm=vec3(1.0,1.0,0.0);
    float rough=mix(v_tint.w+detail*0.11*smoothstep(12.0,100.0,away),0.9,foam);
    vec3 glow=vec3_splat(0.0);
#elif defined(IMPOSTOR)
    bool gone=false;
#ifdef AFTER_DEPTH
    // What the prepass found here must be in the ball of this object. If not, something hides it or the picture is empty here.
    vec3 eye=v_world-v_norm;
    vec4 from=farClip(eye,v_col0,v_col1,v_col2),to=farClip(v_world,v_col0,v_col1,v_col2);
    float seen=texture2DLod(s_visible,gl_FragCoord.xy*u_viewTexel.xy,0.0).r;
    float seenZ=mix(seen,seen*2.0-1.0,u_shadowInfo.y);
    float part=(from.z-seenZ*from.w)/((from.z-to.z)-seenZ*(from.w-to.w)),more_=seenZ-0.0000003;
    vec3 there=eye+v_norm*part;
    // Far away, a few steps of the depth are more than a whole bush. Without this room for them, a bush there is a hole with the sky in it.
    float room=1.01+length(v_norm)*abs((from.z-more_*from.w)/((from.z-to.z)-more_*(from.w-to.w))-part);
#if BGFX_SHADER_LANGUAGE_HLSL
    if(dot(there,there)>room*room) discard; // Already here: a forest from above takes 0.7 ms less than with the other way.
#else
    gone=dot(there,there)>room*room;
#endif
#endif
    Far far=impostor(v_grid,v_world,v_norm,gone);
    if(fadedOut(v_fade,gl_FragCoord.xy)) discard;
    vec3 world=farWorld(far,v_col0,v_col1,v_col2);
    // Ten steps of a float closer than the prepass wrote, because two shaders can round differently.
    float near=farDepth(world)-0.0000006;
#ifdef AFTER_DEPTH
    // Not written to the depth buffer: then the GPU rejects a quad behind other things before it runs this shader.
    if(near>seen) discard;
#else
    gl_FragDepth=near;
#endif
    vec3 base=pow(far.base.rgb,vec3_splat(2.2))*v_tint.rgb;
    vec3 orm=far.surface.rgb;
    float rough=v_tint.w*orm.g;
    vec3 glow=far.emission.rgb;
    vec3 k=far.normal.rgb*2.0-1.0;
    vec3 n=cross(v_col1.xyz,v_col2.xyz)*k.x+cross(v_col2.xyz,v_col0.xyz)*k.y+cross(v_col0.xyz,v_col1.xyz)*k.z;
    n=normalize(n*(dot(v_col0.xyz,cross(v_col1.xyz,v_col2.xyz))<0.0?-1.0:1.0)+vec3(0.0,1e-9,0.0));
#else
    vec3 world=v_world;
    // A zero footprint selects mip 0. Restore the normal screen footprint gradually
    // over the next 25% of the radius, keeping anisotropic filtering on the terrain.
    float radius=u_maps.w;
    float footprint=radius>0.0?smoothstep(radius,radius+max(1.0,0.25*radius),length(u_eyeRough.xyz-world)):1.0;
    footprint*=u_lightCount.w; // A smaller picture that is made large again needs the detail of the large one.
    vec2 dx=dFdx(v_uv)*footprint, dy=dFdy(v_uv)*footprint;
#ifdef FADE
    if(holed(v_fade,v_world,gl_FragCoord.xy)) discard;
#endif
#ifdef FUR
    vec2 hair_=hairAt(v_light.xyz);
    if(hair_.x<u_fur.x) discard;
#endif
    vec2 uv=v_uv;
    vec3 n=normalize(v_norm),share=vec3_splat(-1.0),p=world,px=vec3_splat(0.0),py=vec3_splat(0.0);
#if defined(CUT)||defined(FADE)
    if(cutOut(v_uv,v_tangent.w)) discard;
#ifdef SURFACE
    if(ownHole(world,n,v_uv)) discard;
    if(dot(n,u_eyeRough.xyz-world)<0.0) n=-n;
#endif
    if(u_cut.x>0.0&&dot(n,u_eyeRough.xyz-world)<0.0) n=-n; // The back of a leaf.
#endif
#ifdef SIMPLE_PLANT
    // See simplePlant in lighting.cpp. The three absent maps bind white.
    // Keep the normal sample below, even the default normal has a small slope.
    vec3 base=pow(texture2DGrad(s_base,uv,dx,dy).rgb,vec3_splat(2.2))*v_tint.rgb;
    vec3 orm=vec3_splat(1.0),glow=vec3_splat(1.0);
    float rough=v_tint.w,coarse;
    vec2 sx,sy;
#else
#ifndef GROUND
    if(u_more[1].w>0.0){
        share=pow(abs(n),vec3_splat(6.0)),share/=share.x+share.y+share.z;
        share=max(share-0.012,vec3_splat(0.0)),share/=share.x+share.y+share.z;
        p=world/u_more[1].w,px=dFdx(p)*footprint,py=dFdy(p)*footprint;
    }else if(u_more[1].y>0.0&&u_graphics[0].y>0.5){ // The way of the view under the surface, until it meets the height. In meters, from how the picture lies on the surface.
        vec3 ax=dFdx(world),ay=dFdy(world),r1=cross(ay,n),r2=cross(n,ax),to=normalize(u_eyeRough.xyz-world);
        float area=dot(ax,r1),down=dot(to,n);
        vec2 ux=dFdx(v_uv),uy=dFdy(v_uv);
        if(abs(area)>1e-12&&down>0.05){
            vec3 way=-(to-n*down)/max(down,0.2)*u_more[1].y*(1.0-smoothstep(25.0,40.0,length(u_eyeRough.xyz-world)));
            vec2 step_=vec2(dot(r1*ux.x+r2*uy.x,way),dot(r1*ux.y+r2*uy.y,way))/area/24.0;
            float under=0.0,was=0.0,hole=0.0;
            for(int i=0;i<25;i++){
                hole=1.0-texture2DGrad(s_normal,uv,dx,dy).a;
                if(under>=hole) break;
                was=hole-under,uv+=step_,under+=1.0/24.0;
            }
            float past=under-hole;
            if(under>0.0) uv-=step_*saturate(past/max(past+was,0.0001));
        }
    }
#endif
#ifdef GROUND
    float soft,high;
#ifdef LAYERED
    vec3 bumps;
    vec2 layerOrm;
    vec3 base=ground(v_uv,dx,dy,soft,high,bumps,layerOrm)*v_tint.rgb;
#else
    vec3 base=ground(v_uv,dx,dy,soft,high)*v_tint.rgb;
#endif
#else
    vec3 base=pow(mapped(s_base,uv,dx,dy,share,p,px,py).rgb,vec3_splat(2.2))*v_tint.rgb;
    float fine=u_more[1].z>0.0?1.0-smoothstep(6.0,25.0,length(u_eyeRough.xyz-world)):0.0,times=u_more[1].z;
    if(fine>0.0) base*=mix(vec3_splat(1.0),clamp(mapped(s_base,uv*times,dx*times,dy*times,share,p*times,px*times,py*times).rgb/max(texture2DLod(s_base,uv,12.0).rgb,vec3_splat(0.02)),0.5,1.6),0.5*fine);
#endif
    float coarse=u_graphics[0].z<0.5?1024.0:u_graphics[0].z<1.5?4.0:1.0; // Of the roughness map.
    vec2 sx=coarse>1.0?dFdx(v_uv)*coarse:dx,sy=coarse>1.0?dFdy(v_uv)*coarse:dy;
#ifdef MESH_MAPS
    // u_shadowInfo.z identifies the white fallback pair. Triplanar
    // projections can drop small weights, so retain their original sum.
    vec3 orm=vec3_splat(1.0);
    BRANCH if(u_shadowInfo.z<0.5 || share.x>=0.0)
        orm=vec3(mapped(s_occlusion,uv,dx,dy,share,p,px,py).r,mapped(s_surface,uv,sx,sy,share,p,px*coarse,py*coarse).gb);
#else
    vec3 orm=vec3(mapped(s_occlusion,uv,dx,dy,share,p,px,py).r,mapped(s_surface,uv,sx,sy,share,p,px*coarse,py*coarse).gb);
#endif
#ifdef LAYERED
    orm.rg*=layerOrm;
#endif
    float rough=v_tint.w*orm.g;
    vec3 glow=vec3_splat(1.0);
#ifdef MESH_MAPS
    BRANCH if(any(notEqual(u_emissive.rgb,vec3_splat(0.0))))
#endif
        glow=mapped(s_emission,uv,dx,dy,share,p,px,py).rgb;
#ifdef GROUND
    if(u_blocks[3].w>0.5) glow=vec3_splat(1.0);
#endif
#endif
#ifdef LAYERED
    vec4 along_=vec4(mul(u_normalMtx,vec4(1.0,0.0,0.0,0.0)).xyz,0.0);
    along_.w=dot(cross(n,along_.xyz),mul(u_normalMtx,vec4(0.0,0.0,1.0,0.0)).xyz)<0.0?1.0:-1.0; // Green points up in the picture, which is against v.
#else
    vec4 along_=vec4(v_tangent.xyz,sign(v_tangent.w)); // See paint.sh.
#endif
    vec3 t=along_.xyz-n*dot(n,along_.xyz);
#if !defined(GROUND)&&!defined(SIMPLE_PLANT)
    if(share.x>=0.0&&u_graphics[0].y>0.5){ // Each side adds its slope to the two axes that it shows.
        vec3 tx=texture2DGrad(s_normal,vec2(p.z,-p.y),vec2(px.z,-px.y),vec2(py.z,-py.y)).xyz*2.0-1.0;
        vec3 ty=texture2DGrad(s_normal,vec2(p.x,-p.z),vec2(px.x,-px.z),vec2(py.x,-py.z)).xyz*2.0-1.0;
        vec3 tz=texture2DGrad(s_normal,vec2(p.x,-p.y),vec2(px.x,-px.y),vec2(py.x,-py.y)).xyz*2.0-1.0;
        n=normalize(n+u_maps.x*(share.x*vec3(0.0,tx.y,tx.x)+share.y*vec3(ty.x,0.0,ty.y)+share.z*vec3(tz.x,tz.y,0.0)));
        rough=sqrt(sqrt(saturate(rough*rough*rough*rough+lostBumps(share.x*length(tx)+share.y*length(ty)+share.z*length(tz)))));
    }else
#endif
    if(dot(t,t)>1e-8&&u_graphics[0].y>0.5){
        t=normalize(t);
        vec3 b=cross(n,t)*along_.w;
#ifdef LAYERED
        vec3 tn=bumps;
#else
        coarse=u_graphics[0].y<1.5?4.0:u_graphics[0].y<2.5?1.0:0.5;
        sx=coarse>1.0?dFdx(v_uv)*coarse:dx*coarse,sy=coarse>1.0?dFdy(v_uv)*coarse:dy*coarse;
        vec3 tn=texture2DGrad(s_normal,uv,sx,sy).xyz*2.0-1.0;
        float lost=lostBumps(length(tn));
#endif
#if !defined(GROUND)&&!defined(SIMPLE_PLANT)
        if(fine>0.0) tn.xy+=(texture2DGrad(s_normal,uv*times,sx*times,sy*times).xy*2.0-1.0)*0.6*fine;
#endif
        tn.xy*=u_maps.x;
        n=normalize(t*tn.x+b*tn.y+n*tn.z);
        if(u_graphics[0].z>2.5){ // Bumps smaller than a pixel make it rougher (Tokuyoshi and Kaplanyan, "Improved Geometric Specular Antialiasing", 2019).
            vec3 nx=dFdx(n),ny=dFdy(n);
            float turns=min(0.5*(dot(nx,nx)+dot(ny,ny)),0.18);
#ifdef LAYERED
            turns=0.0; // The roughness of the layers has it.
#else
            turns=max(turns,lost); // Both are from the same bumps.
#endif
            rough=sqrt(sqrt(saturate(rough*rough*rough*rough+turns)));
        }
#ifndef LAYERED
        else if(lost>0.0) rough=sqrt(sqrt(saturate(rough*rough*rough*rough+lost)));
#endif
    }
#ifndef GROUND
    if(u_sunPower.w>0.0&&u_graphics[0].x>0.5){
        vec3 g=abs(v_norm);
        bool flat_=g.y>=max(g.x,g.z),side=g.x>g.z;
        vec2 m=flat_?world.xz:side?world.zy:world.xy;
        float u=uneven(m,u_graphics[0].x)-0.5;
        base*=1.0+1.1*u*u_sunPower.w;
        if(u_graphics[0].x>1.5) rough=clamp(rough*(1.0+0.7*u*u_sunPower.w),0.04,1.0);
        float close_=1.0-smoothstep(12.0,45.0,length(u_eyeRough.xyz-world));
        if(u_graphics[0].x>2.5&&close_>0.0){
            float mid=spot(m*9.0);
            vec2 slope=(vec2(spot(m*9.0+vec2(0.15,0.0)),spot(m*9.0+vec2(0.0,0.15)))-mid)*u_sunPower.w*close_;
            n=normalize(n-(flat_?vec3(slope.x,0.0,slope.y):side?vec3(0.0,slope.y,slope.x):vec3(slope,0.0)));
        }
    }
#endif
#endif
#ifdef FUR
    base*=mix(0.25,1.0,u_fur.x)*mix(0.7,1.15,hair_.y); // Less light comes to the feet of the hairs.
#endif
    float metal=u_tintMetal.w*orm.b;
#ifdef DECAL
    metal=mix(metal,u_relief.x,cleanWeight);
#endif
    float ao=mix(1.0,orm.r,u_maps.y);
    float view=u_lightCount.y;
#ifdef SURFACE
    vec3 shine=vec3_splat(0.0);
    ownSurface(world,uv,n,base,metal,rough,shine);
#endif
    if(view>5.5&&view<6.5){base=vec3_splat(0.5);rough=0.8;metal=0.0;} // Clay
#if !defined(OVER)&&!defined(GROUND)
    if(u_more[2].y>0.0){ // Moss grows on what faces up and in corners. It stays in the world, also on steep sides.
        vec2 q=world.xz+world.y*vec2(0.73,0.41);
        float patches=0.55*spot(q*0.9)+0.3*spot(q*3.7)+0.15*spot(q*14.0);
        float grow=smoothstep(0.0,0.2,1.5*u_more[2].y-patches-0.75*(1.0-smoothstep(-0.3,0.8,n.y))+0.3*(1.0-ao));
        vec3 green=mix(vec3(0.028,0.05,0.009),vec3(0.13,0.17,0.032),0.5*spot(q*0.7+31.0)+0.5*spot(q*23.0));
        base=mix(base,green,grow);
        rough=mix(rough,0.95,grow);
        metal*=1.0-grow;
    }
#endif
#ifndef WATER
#ifndef GROUND
    float soft=0.0;
#endif
#if !defined(WETGROUND) && !defined(OVER) && !defined(IMPOSTOR)
    // Recently covered sand stays darker as the water draws back.
    #ifdef GROUND
    if(abs(u_coast.w)>0.0 && (u_sunColor.w>0.0 || u_coast.w<0.0)){
#else
    if(abs(u_coast.w)>0.0 && u_sunColor.w>0.0){
#endif
        vec2 uvBeach=beachUV(world.xz);
        float bed=(world.x-u_coast.x)*0.125+u_sea[0].x;
        float band=u_coast.w<0.0 ? 1.0-smoothstep(1.2,1.6,abs(world.y-u_sea[0].x)) : 1.0-smoothstep(0.08,0.3,abs(world.y-bed));
        float wetSand=texture2DLod(s_tracks,uvBeach,0.0).b*surfWeight(world.xz)*band;
        wetSand*=smoothstep(-0.15,0.1,world.y-u_sea[0].x)*(1.0-smoothstep(0.91,1.0,uvBeach.x));
        base*=1.0-0.58*wetSand;
        rough=mix(rough,0.19,wetSand*wetSand);
    }
#endif
    float track=0.0,apart=max(abs(world.x-u_tracks.x),abs(world.z-u_tracks.y));
    vec2 slope_=vec2(0.0,0.0);
    if(u_tracks.z>0.0&&u_env.z+soft>0.0&&apart<30.0){
        float keep=1.0-smoothstep(26.0,30.0,apart);
        track=trackAt(world.xz,world.y)*keep;
        slope_=vec2(trackAt(world.xz+vec2(0.0625,0.0),world.y),trackAt(world.xz+vec2(0.0,0.0625),world.y))*keep-track;
    }
#ifdef GROUND
    // Feet press the water out of mud: a mark is darker and smoother than what is around it, and has steep sides.
    float mud=track*soft;
    n=normalize(n+vec3(slope_.x,0.0,slope_.y)*1.2*soft);
    base*=1.0-0.45*mud;
    rough=mix(rough,min(rough,0.45),mud);
#endif
    if(u_env.y+u_env.z>0.0){
        // The first lamp map looks down from above. A point a little outside the surface, so that a wall is open too.
        vec4 q=mul(u_lampVP[0],vec4(world+n*0.25+vec3(0.0,0.1,0.0),1.0));
        vec2 uv=clamp(vec2(q.x,q.y*u_shadowInfo.x)*0.5+0.5,0.003,0.997);
        uv=(uv+vec2(0.0,u_shadowInfo.x>0.0?3.0:0.0))*0.25;
        float z=mix(q.z,0.5*q.z+0.5,u_shadowInfo.y),open=0.0;
        for(int i=0;i<4;i++) open+=step(z,texture2DLod(s_lamps,uv+(vec2(i==1||i==3?1.0:0.0,i>1?1.0:0.0)-0.5)*0.00075,0.0).r)*0.25;
        open=mix(open,1.0,smoothstep(0.85,0.95,max(abs(q.x),abs(q.y)))); // Outside the map nothing is known.
        float wet=u_env.y*open*smoothstep(-0.3,0.6,n.y);
        float pool=0.0;
#if !defined(OVER)&&!defined(IMPOSTOR)
        if(u_sunColor.w>0.0){
            // What takes up water gets dark first and stays so while it dries. A film that shines comes only when it is full.
            float soak=u_sunColor.w,face=normalize(v_norm).y,in_=saturate(wet*1.6),film=smoothstep(0.65*soak,0.4+0.6*soak,wet);
#ifndef GROUND
#ifdef SIMPLE_PLANT
            float high=1.0;
#else
            float high=texture2DLod(s_normal,uv,12.0).a<0.99?mapped(s_normal,uv,dx,dy,share,p,px,py).a:1.0;
#endif
#endif
            base*=1.0-(0.2+0.45*soak)*in_*(1.0-metal);
            rough=mix(rough,min(rough,0.22+0.3*soak),film*(1.0-0.4*soak));
            // Water stands in low places: first between the stones, and in the middle of a hollow also over them.
            float low=0.7*spot(world.xz*0.45)+0.3*spot(world.xz*1.9),level=1.2*smoothstep(0.42,0.74,low)*saturate(u_env.y*2.0-1.0)*(1.0-0.6*soak);
            // Whole, so that no bump is left in it: a trace of them tears the mirror image of a sign.
            pool=open*smoothstep(0.93,0.99,face)*smoothstep(-0.04,0.12,level-high*0.9);
        }else
#endif
        {
        // Water darkens rough things that take it up, and makes them smoother (Lagarde, "Water drop 3a", 2013).
        base*=1.0-0.45*wet*(1.0-metal)*saturate((rough-0.2)/0.5);
        rough=mix(rough,min(rough,0.25),wet*0.85);
        pool=wet*smoothstep(0.93,0.99,n.y)*smoothstep(0.54,0.68,0.7*spot(world.xz*0.45)+0.3*spot(world.xz*1.9))*saturate(u_env.y*2.0-1.0);
        }
#ifdef GROUND
        pool=max(pool,wet*smoothstep(0.6,0.95,mud)*saturate(u_env.y*2.0-1.0)); // Water stands in the marks.
#endif
#ifndef GROUND
        if(u_emissive.w<0.0) pool=0.0,rough=max(rough,0.6); // Drops lie on a leaf, and no water stands there: it glints, but mirrors no cloud.
#endif
        n=normalize(mix(n,vec3(0.0,1.0,0.0),pool));
        rough=mix(rough,0.04,pool);
        base*=1.0-0.35*pool*(1.0-metal);
        // Snow lies on what faces up. It begins in patches and closes to a whole cover.
        float patches=0.6*spot(world.xz*0.8)+0.25*spot(world.zx*2.7)+0.15*spot(world.xz*9.0);
        float snow=smoothstep(0.0,0.3,u_env.z*open*(1.3-0.6*track)-patches)*smoothstep(0.35,0.7,n.y);
        n=normalize(n+vec3(slope_.x,0.0,slope_.y)*1.2*snow*(1.0-soft)); // A mark is about 8 cm deep.
        base=mix(base,0.92*mix(vec3_splat(1.0),vec3(0.72,0.77,0.84),track),snow);
        rough=mix(rough,0.9,snow);
        metal*=1.0-snow;
        glow*=1.0-snow;
    }
#endif
    vec3 v=normalize(u_eyeRough.xyz-world);
#ifdef GLASS
    if(dot(n,v)<0.0) n=-n; // Its far side.
#endif
    vec3 l=normalize(u_sunPower.xyz);
#if !defined(OVER)&&!defined(GROUND)
#define THIN 1
    float thin=u_graphics[1].x>0.5?saturate(-u_emissive.w):0.0;
#ifndef IMPOSTOR // Its pictures have the sides that they show.
    if(thin>0.0) n=facing(n,normalize(v_norm),world,v);
#endif
    vec3 lit_=thin>0.0&&dot(n,l)<0.0?-n:n; // The side that the sun meets, so that a leaf does not shade itself.
#else
#define lit_ n
#endif
    float vis=1.0;
    vec3 sunLight=u_sunColor.rgb;
#ifdef IMPOSTOR
    // A mixed normal is shorter the more the leaves in it differ. They get less sun than one smooth surface. Written here and not
    // with the brdf: there the drivers of Nvidia for Direct3D 11 made this shader 7 % slower.
    sunLight*=0.25+0.75*min(length(far.normal.rgb*2.0-1.0),1.0);
#endif
    float depth=dot(world-u_eyeRough.xyz,u_camForward.xyz);
    float inside=u_graphics[1].x>0.5?max(u_emissive.w,0.0):0.0,through_=u_graphics[1].x>1.5?0.35:0.0;
    if(u_cascade.w>0.0 && depth<u_cascade.z){
        int c=depth<u_cascade.x?0:(depth<u_cascade.y?1:2);
        if(inside>0.0&&u_graphics[1].x>2.5) through_=exp(-thickness(world-n*0.02,l,c)*5.0);
        float turn=fract(52.9829189*fract(dot(gl_FragCoord.xy,vec2(0.06711056,0.00583715))))*6.283185;
        vis=sunShadow(world,lit_,l,c,turn);
        if(u_tracks.w>0.5) sunLight*=paneLight(world,c);
        // The last tenth of a cascade goes over into the next one, and the last one into light. See cascades() in lighting.cpp.
        float over=smoothstep(0.9,1.0,depth/(c==0?u_cascade.x:(c==1?u_cascade.y:u_cascade.z)));
        if(over>0.0) vis=mix(vis,c<2?sunShadow(world,lit_,l,c+1,turn):1.0,over);
    }
    vis*=texture2D(s_ao,gl_FragCoord.xy*u_viewTexel.xy).a;
    if(u_clouds.x>0.0) vis*=cloudLight(l,world);
#if !defined(WATER)&&!defined(GLASS)
    if(u_graphics[1].z>0.5&&u_sea[0].w>0.5) sunLight*=underSea(world,n,l,length(world-u_eyeRough.xyz));
#endif
    vec3 f0=mix(vec3_splat(0.04),base,metal),smooth_=n;
#if !defined(OVER)&&!defined(GROUND)&&!defined(SIMPLE_PLANT)
#define MORE 1
    vec3 lines=vec3_splat(0.0);
#ifndef IMPOSTOR
    lines=v_tangent.xyz-n*dot(n,v_tangent.xyz);
#endif
    if(dot(lines,lines)<1e-6) lines=cross(n,abs(n.y)<0.9?vec3(0.0,1.0,0.0):vec3(1.0,0.0,0.0));
    lines=normalize(lines);
    bool more=abs(u_more[0].x-1.0)+u_more[0].y+u_more[0].z+abs(u_more[0].w)+u_more[1].x>0.0;
    if(more){
        f0=mix(vec3_splat(0.04*u_more[0].x),base,metal);
        if(u_more[1].x>0.0){ // Light from both sides of a layer of 480 nm that bends light as water does. Its colors are where the two meet in step.
            float seen_=saturate(dot(n,v)),way=sqrt(1.0-(1.0-seen_*seen_)/1.77);
            vec3 wave=0.5-0.5*cos(12.56637*1.33*480.0*way/vec3(650.0,532.0,450.0));
            f0=mix(f0,wave*mix(0.4,1.0,metal),u_more[1].x);
        }
        if(abs(u_more[0].w)>0.0){ // McAuley, "Rendering the World of Far Cry 4", 2015.
            vec3 across=u_more[0].w>0.0?cross(n,lines):lines;
            smooth_=normalize(mix(n,cross(cross(across,v),across),abs(u_more[0].w)*0.5*saturate(5.0*rough)));
        }
    }
#endif
    vec2 ab=envBrdf(rough,max(dot(n,v),0.001));
#ifdef MORE
    if(more) ab.y*=edgeShine(metal);
#endif
    vec3 back=reflect(-v,smooth_);
#ifdef WATER
    back.y=under?back.y:abs(back.y);
#endif
    vec3 mirror=texture2DLod(s_env,equirect(back),rough*5.0).rgb*u_env.x,around=max(irradiance(n),vec3_splat(0.0))*u_env.x;
    float strength=mix(u_env.x,1.0,inRoom(world,n,back,rough,around,mirror));
    mirror/=max(strength,0.0001);
#ifdef WATER
    if(u_waterMore.w>0.5&&!under){ // The place on still water, moved by the waves. The picture has an eighth of the light.
        vec4 to=mul(u_before,vec4(world.x+n.x*min(away*0.12,6.0),u_sea[0].x,world.z+n.z*min(away*0.12,6.0),1.0));
        vec2 uv=clamp(vec2(to.x,-to.y)/max(to.w,0.001)*0.5+0.5,0.002,0.998);
        mirror=mix(mirror,pow(texture2DLod(s_last,uv,0.0).rgb,vec3_splat(2.2))*8.0/max(strength,0.0001),1.0-foam);
    }else if(u_graphics[1].y>0.5){
        float reach=0.25;
        vec3 scene=mirrored(world,back,reach);
        mirror=mix(mirror,texture2DLod(s_base,scene.xy,0.0).rgb,scene.z*(1.0-foam));
    }
    ab=vec2(0.0,0.02+0.98*pow(1.0-saturate(dot(n,v)),5.0))*(1.0-0.9*foam);
#endif
#ifdef MIRROR
    if(u_mirror.x>0.0&&rough<0.45){
        float reach=0.05;
        vec3 hit=mirrored(world+n*0.02,back,reach);
        vec4 was=mul(u_before,vec4(world+n*0.02+back*reach,1.0));
        if(hit.z>0.0&&was.w>0.0){
            vec2 uv=vec2(was.x,was.y*u_shadowInfo.x)/was.w*0.5+0.5,wide=vec2(u_viewTexel.x/u_viewTexel.y,1.0)*rough*rough*0.12;
            vec3 there=(texture2DLod(s_last,uv+wide*vec2(0.3,1.0),0.0).rgb+texture2DLod(s_last,uv+wide*vec2(-1.0,0.3),0.0).rgb
                       +texture2DLod(s_last,uv-wide*vec2(0.3,1.0),0.0).rgb+texture2DLod(s_last,uv-wide*vec2(-1.0,0.3),0.0).rgb)*0.25;
            mirror=mix(mirror,max(there,vec3_splat(0.0))/max(strength,0.0001),hit.z*u_mirror.x*(1.0-smoothstep(0.2,0.45,rough)));
        }
    }
#endif
    vec3 specular=mirror*(f0*ab.x+ab.y);
#if !defined(WATER) && !defined(GLASS) && !defined(IMPOSTOR) && !defined(FUR)
    BRANCH if(u_rooms.z>0.5) around=lightmapAt(world,n,around);
#endif
    vec3 diffuse=around*base*(1.0-metal)/3.141593;
    vec3 ambient=(diffuse+specular*strength)*ao*texture2D(s_ao,gl_FragCoord.xy*u_viewTexel.xy).r;
#ifdef MORE
    if(more){
        float still=ao*texture2D(s_ao,gl_FragCoord.xy*u_viewTexel.xy).r;
        ambient+=around*still*u_more[0].z*mix(vec3_splat(1.0),base,0.5)*pow(1.0-saturate(dot(n,v)),3.0)*0.25;
        if(u_more[0].y>0.0){
            vec3 top=reflect(-v,n),unused=vec3_splat(0.0);
            vec3 sky=texture2DLod(s_env,equirect(top),0.5).rgb*u_env.x;
            inRoom(world,n,top,0.1,unused,sky);
            float layer=(0.04+0.96*pow(1.0-saturate(dot(n,v)),5.0))*u_more[0].y;
            ambient=ambient*(1.0-layer)+sky*layer*still;
        }
    }
    vec3 rgb=ambient+(more?brdfMore(n,v,l,base,metal,rough,f0,lines):brdf(n,v,l,base,metal,rough))*sunLight*vis;
#else
    vec3 rgb=ambient+brdf(n,v,l,base,metal,rough)*sunLight*vis;
#endif
#if !defined(WATER)&&!defined(GLASS)&&!defined(DECAL)
#ifdef THIN
    if(thin>0.0){ // Less goes back than on a wall, and the rest comes out on the other side, yellower. Together never more than what came.
        vec3 inner=pow(max(base,vec3_splat(0.0)),vec3(0.8,0.75,1.1));
        rgb-=0.3*thin*base*(1.0-metal)*max(dot(n,l),0.0)*sunLight*vis/3.141593;
        float against=saturate(dot(v,-l)); // Seen against the sun, some of the leaves in a pixel are lit from behind, whatever the mean normal says.
        rgb+=thin*inner*max(max(-dot(n,l),0.0)*(0.5+0.5*against),0.55*against*against)*sunLight*vis/3.141593;
        rgb+=0.35*thin*(max(irradiance(-n),vec3_splat(0.0))*u_env.x*inner-diffuse)*ao*texture2D(s_ao,gl_FragCoord.xy*u_viewTexel.xy).r;
    }
#endif
    if(inside>0.0){ // After Barre-Brisebois and Bouchard, "Approximating Translucency", 2011.
        float back_=0.25+pow(saturate(dot(v,-normalize(l+n*0.4))),4.0);
        rgb+=inside*sunLight*(base*around_(n,l)*(dot(n,l)>0.0?vis:max(vis,through_))+sqrt(base)*back_*through_*saturate(0.6-dot(n,l)))/3.141593;
    }
    if(u_graphics[1].w>0.5){
        float turned=pow(1.0-saturate(dot(n,v)),u_graphics[1].w<1.5?5.0:3.5)*(1.0-0.9*saturate(n.y))*ao;
        rgb+=around*turned*(u_graphics[1].w<1.5?0.15:0.3);
        if(u_graphics[1].w>2.5) rgb+=sunLight*vis*turned*pow(saturate(dot(l,-v)*0.5+0.5),2.0)*0.12;
    }
    float over_=world.y-u_sea[0].x;
    if(u_graphics[1].z>2.5&&u_sea[0].w>0.5&&over_>0.0&&over_<9.0){ // shortcut: also where the water below is in the shade. Use the shadow of that place when it shows.
        vec2 off=world.xz-u_sea[2].xy;
        if(max(abs(dot(off,u_sea[1].xy)),abs(dot(off,u_sea[1].zw)))<0.5)
            rgb+=base*(1.0-metal)*sunLight*l.y*(caustic(world.xz+n.xz*over_)-0.45)*saturate(0.5-n.y)*0.16*(1.0-over_/9.0);
    }
#endif
    vec2 list=lampsAt(world);
    LOOP for(int i=0;i<80;i++){
        if(float(i)>=list.y) break;
        Lamp lamp=lampOf(i,list);
        vec4 P=lamp.pos;
        vec4 D=lamp.dir;
        vec3 L=-normalize(D.xyz),light=lamp.color.rgb;
        float att=1.0;
        if(P.w>0.5){
            vec3 delta=P.xyz-world;
            float d2=max(dot(delta,delta),1e-8);
            L=delta*inversesqrt(d2);
            att=1.0/max(d2,0.25);
            if(D.w>0.0){
                float f=saturate(1.0-pow(sqrt(d2)/D.w,4.0));
                att*=f*f;
            }
            vec4 K=lamp.cone;
            if(P.w>2.5){
                float seen_=saturate((dot(-L,normalize(D.xyz))-K.y)*8.0); // Its maps end at 70 degrees.
                att*=max(d2,0.25); // The range alone.
                if(K.z>0.5&&seen_>0.0){
                    att*=mix(1.0,lampShadow(world,n,P,D,K),seen_);
                    if(u_tracks.w>1.5) light*=mix(vec3_splat(1.0),lampPane(world,n,P,D,K),seen_);
                }
                vec3 wide=sideOf(lamp,i,0).xyz,high=sideOf(lamp,i,1).xyz;
                rgb+=areaLight(world,n,v,base,metal,rough,P.xyz,normalize(D.xyz),wide,high)*light*att;
                continue;
            }
            if(P.w>1.5){
                att*=saturate((dot(-L,normalize(D.xyz))-K.y)/max(K.x-K.y,0.0001));
            }
            att*=beamOf(lamp,i,-L);
            if(K.z>0.5&&att>0.0) att*=lampShadow(world,n,P,D,K);
            if(K.z>0.5&&att>0.0&&u_tracks.w>1.5) light*=lampPane(world,n,P,D,K);
        }
#ifdef MORE
        if(more){
            if(att>0.0) rgb+=(brdfMore(n,v,L,base,metal,rough,f0,lines)+inside*base*around_(n,L)/3.141593)*light*att;
        }else
#endif
        rgb+=(brdf(n,v,L,base,metal,rough)+inside*base*around_(n,L)/3.141593)*light*att;
    }
#ifdef WATER
    if(under && detail>0.0 && dot(n,v)<0.6614)
        rgb=mix(rgb,mirror*strength,detail);
    else
        rgb+=through*clear*(1.0-ab.y);
#endif
#ifdef GLASS
    // The way of the light in the glass, and where that is in the picture. Rough glass takes more places around it.
    vec4 to=mul(u_viewProj,vec4(world+refract(-v,n,0.67)*u_glass.y,1.0));
    vec2 seenAt=vec2(to.x,to.y*u_shadowInfo.x)/max(to.w,0.001)*0.5+0.5;
    if(to.w<=0.0||texture2DLod(s_visible,seenAt,0.0).r<gl_FragCoord.z) seenAt=here; // That is in front of it.
    vec2 frost=vec2(u_viewTexel.x/u_viewTexel.y,1.0)*rough*rough*0.09;
    vec3 through=texture2DLod(s_last,seenAt,0.0).rgb;
    if(rough>0.12){
        float turn=fract(52.9829189*fract(dot(gl_FragCoord.xy,vec2(0.06711056,0.00583715))))*6.283;
        through=vec3_splat(0.0);
        for(int k=0;k<12;k++){
            float a=float(k)*2.39996+turn;
            through+=min(texture2DLod(s_last,clamp(seenAt+vec2(cos(a),sin(a))*frost*sqrt((float(k)+0.5)/12.0),0.001,0.999),0.0).rgb,vec3_splat(32.0))/12.0;
        }
    }
    vec3 shine=ambient-diffuse*ao; // What mirrors stays, and its own color goes as it gets clearer.
    vec3 bright=max(rgb-ambient,vec3_splat(0.0));
    // From Mitsuba 3, ThinDielectric::sample, BSD-3-Clause, Copyright (c) 2017 Wenzel Jakob. See Docs/Borrowed-code.md.
    // Account for internal reflections: r' = r + trt + tr^3t + ..
    float r=saturate(ab.x*0.04+ab.y),both=2.0/(1.0+r);
    rgb=mix(rgb,max(shine,vec3_splat(0.0))*both+bright*0.35+through*base*(1.0-r*both),u_glass.x);
#endif
#if defined(MORE)&&!defined(IMPOSTOR)
    if(u_more[2].x>0.0){
        vec3 side_=normalize(cross(vec3(0.0,1.0,0.0001),v)); // As seen by the eye: to the right and up.
        rgb=mix(rgb,pow(texture2DLod(s_base,vec2(0.5-0.49*dot(n,side_),0.5-0.49*dot(n,cross(v,side_))),0.0).rgb,vec3_splat(2.2))*v_tint.rgb,u_more[2].x);
    }
#endif
    rgb+=pow(glow,vec3_splat(2.2))*u_emissive.rgb;
#ifdef SURFACE
    rgb+=shine;
#endif
    rgb=max(rgb,vec3_splat(0.0));
    if(u_fog.x>0.0){
        rgb=atmosphericPerspective(rgb,world,u_eyeRough.xyz,l,false);
    }
    if(view>0.5&&(view<5.5||view>6.5)){
        // One input of the lighting, written as it should appear on screen.
        float screenAo=texture2D(s_ao,gl_FragCoord.xy*u_viewTexel.xy).r;
        if(view<1.5) rgb=pow(base,vec3_splat(1.0/2.2));
        else if(view<2.5) rgb=n*0.5+0.5;
        else if(view<3.5) rgb=vec3_splat(rough);
        else if(view<4.5) rgb=vec3_splat(metal);
        else if(view<5.5) rgb=vec3_splat(ao*screenAo);
        else if(view<7.5){
            vec3 band=u_cascade.w<0.5||depth>=u_cascade.z?vec3_splat(0.45):depth<u_cascade.x?vec3(0.9,0.35,0.3):depth<u_cascade.y?vec3(0.35,0.8,0.4):vec3(0.35,0.5,0.95);
            rgb=band*(0.35+0.65*vis*max(dot(n,l),0.0));
        }
        else if(view<8.5) rgb=vec3_splat(exp(-depth*0.04));
        else rgb=mix(vec3(0.45,0.9,0.85),pow(base,vec3_splat(1.0/2.2)),0.35);
    }
    if(u_maps.z>0.0)
#ifdef IMPOSTOR
        gl_FragColor=vec4(rgb,cover*0.5); // Its pixels are smooth already, so fs_fxaa does half as much.
#else
        gl_FragColor=vec4(rgb,cover); // Linear HDR for the post-processing chain.
#endif
    else
        gl_FragColor=vec4(pow(rgb/(rgb+1.0),vec3_splat(1.0/2.2)),1.0);
}
#endif
