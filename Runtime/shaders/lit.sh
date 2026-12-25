#include <bgfx_shader.sh>
SAMPLER2D(s_base,0);
SAMPLER2D(s_depth,1);
SAMPLER2D(s_normal,2);
SAMPLER2D(s_surface,3);
SAMPLER2D(s_occlusion,4);
SAMPLER2D(s_emission,5);
SAMPLER2D(s_ao,6); // Screen-space AO, white when off.
SAMPLER2D(s_env,7); // Prefiltered equirectangular radiance. Mip k is roughness k/5.
uniform vec4 u_sh[9]; // Irradiance spherical harmonics (see Environment in studio.hpp).
uniform vec4 u_env;   // x ambient scale, y how wet the rain made what lies open, z the snow that lies there
uniform vec4 u_tintMetal;
uniform vec4 u_eyeRough;
uniform vec4 u_sunPower; // xyz toward the sun
uniform vec4 u_sunColor; // rgb times intensity
SAMPLER2D(s_lamps,13);    // 4 x 4 shadow maps of the lights below.
uniform mat4 u_lampVP[16];
uniform vec4 u_shadowInfo;   // x: y sign, y: homogeneous depth, w: 1 / cascade resolution
uniform vec4 u_cascade;      // xyz: far depth of each cascade, w: shadows on
uniform vec4 u_camForward;
uniform mat4 u_cascadeVP[3];
uniform vec4 u_lightCount;     // x lights, y Lighting::View
uniform vec4 u_lightPos[16];   // xyz position, w type (0 directional, 1 point, 2 spot)
uniform vec4 u_lightDir[16];   // xyz direction of travel, w range (0: unlimited)
uniform vec4 u_lightColor[16]; // rgb color times intensity
uniform vec4 u_lightCone[16];  // x cos inner, y cos outer, z first shadow map + 1 (0: none), w reach of the shadows
uniform vec4 u_emissive;
uniform vec4 u_maps; // w: full texture radius in meters, zero uses automatic mip selection
#include "clouds.sh"
#include "fade.sh"
SAMPLER2D(s_tracks,14); // Marks in the snow, see Tracks in studio.hpp. x depth, y height.
uniform vec4 u_tracks;  // xy the middle of the map, z on, w glass colors the sun's light
#ifdef GROUND
SAMPLER2D(s_panes,0); // All 16 are in use, and the ground has no s_base.
#else
SAMPLER2D(s_panes,10); // As s_depth: the color of the glass that the sun shines through, and w its depth.
#endif
SAMPLER3D(s_rooms,15);     // The light in rooms, see bounce.hpp and Lighting::Data::rooms.
uniform vec4 u_rooms;      // x rooms, y slices of the texture
uniform vec4 u_roomLow[4]; // xyz the lowest corner, w the first slice
uniform vec4 u_roomHigh[4]; // xyz the highest corner, w reflections
uniform vec4 u_roomGrid[4]; // xyz points
float trackAt(vec2 p,float height){
    vec2 t=texture2DLod(s_tracks,p/64.0,0.0).xy;
    float away=abs(fract((height+16.0)/32.0)-(t.y*255.0+0.5)/256.0);
    return t.x*(1.0-smoothstep(0.3,0.5,min(away,1.0-away)*32.0)); // Not on a table over the marks.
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
#endif
#ifdef DECAL
#define OVER 1
uniform mat4 u_normalMtx; // From the world to the decal.
uniform vec4 u_decalWay;  // The way that it is thrown.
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
#if !defined(OVER)&&!defined(GROUND)&&!defined(IMPOSTOR)
#define MIRROR 1 // Smooth things show what else is in the picture.
SAMPLER2D(s_last,9);      // The picture before.
uniform mat4 u_before;    // From the world to it.
uniform vec4 u_mirror;    // x how much
#endif
#if defined(OVER)||defined(MIRROR) // OVER: drawn after the scene. For water, s_base is the scene.
SAMPLER2D(s_visible,8);   // The depth of the scene.
uniform vec4 u_depthProj; // z P22, w P32
float ahead(float d){return u_depthProj.w/((u_shadowInfo.y>0.5?d*2.0-1.0:d)-u_depthProj.z);}
#endif
float spot(vec2 p){
    vec2 i=floor(p),f=fract(p);
    f=f*f*(3.0-2.0*f);
    vec4 h=fract(sin(vec4(dot(i,vec2(127.1,311.7)),dot(i+vec2(1.0,0.0),vec2(127.1,311.7)),dot(i+vec2(0.0,1.0),vec2(127.1,311.7)),dot(i+vec2(1.0,1.0),vec2(127.1,311.7))))*43758.55);
    return mix(mix(h.x,h.y,f.x),mix(h.z,h.w,f.x),f.y);
}
#ifdef GROUND // Terrain: four layers mixed by a weight texture over the whole field.
SAMPLER2D(s_weights,8);
SAMPLER2D(s_layer0,9);
SAMPLER2D(s_layer1,10);
SAMPLER2D(s_layer2,11);
SAMPLER2D(s_layer3,12);
uniform vec4 u_ground;   // x cells, y meters
uniform vec4 u_layer[4]; // rgb color, w copies of the texture over the field
vec3 ground(vec2 uv, vec2 dx, vec2 dy){
    vec4 w=texture2D(s_weights,(uv*u_ground.x+0.5)/(u_ground.x+1.0));
    w/=max(dot(w,vec4_splat(1.0)),0.001);
    vec3 c=pow(texture2DGrad(s_layer0,uv*u_layer[0].w,dx*u_layer[0].w,dy*u_layer[0].w).rgb,vec3_splat(2.2))*u_layer[0].rgb*w.x
          +pow(texture2DGrad(s_layer1,uv*u_layer[1].w,dx*u_layer[1].w,dy*u_layer[1].w).rgb,vec3_splat(2.2))*u_layer[1].rgb*w.y
          +pow(texture2DGrad(s_layer2,uv*u_layer[2].w,dx*u_layer[2].w,dy*u_layer[2].w).rgb,vec3_splat(2.2))*u_layer[2].rgb*w.z
          +pow(texture2DGrad(s_layer3,uv*u_layer[3].w,dx*u_layer[3].w,dy*u_layer[3].w).rgb,vec3_splat(2.2))*u_layer[3].rgb*w.w;
    // Uneven brightness at three sizes hides the repeats and gives plain colors some texture.
    vec2 m=uv*u_ground.y;
    return c*(0.7+0.6*(0.45*spot(m*0.11)+0.3*spot(m*0.83)+0.25*spot(m*4.7)));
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
float ripple(vec2 p,vec2 flow){return noise(p+vec2(u_waterMore.x*0.9,0.0))+noise(p*1.7-vec2(0.0,u_waterMore.x*1.1));}
#endif
vec3 waterNormal(vec2 p,float far,vec2 flow){
    vec4 slope=waveHeight()*cos(wavePhase(p))*6.283185/waveLength()*saturate(waveLength()*40.0/max(far,0.1));
    vec2 s=vec2(dot(slope,vec4(0.9553,0.6216,0.3624,-0.4161)),dot(slope,vec4(0.2955,-0.7833,0.9320,0.9093)));
    vec2 q=p*2.3;
    float r=ripple(q,flow);
    s+=vec2(ripple(q+vec2(0.1,0.0),flow)-r,ripple(q+vec2(0.0,0.1),flow)-r)*(0.35+saturate(u_water.x*4.0)*0.65)*(1.0-smoothstep(20.0,90.0,far));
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
vec2 equirect(vec3 d){return vec2(atan2(d.z,d.x)*0.1591549+0.5,acos(clamp(d.y,-1.0,1.0))*0.3183099);}
#include "fog.sh"
vec3 irradiance(vec3 n){
    return u_sh[0].rgb+u_sh[1].rgb*n.y+u_sh[2].rgb*n.z+u_sh[3].rgb*n.x+u_sh[4].rgb*(n.x*n.y)+u_sh[5].rgb*(n.y*n.z)
          +u_sh[6].rgb*(3.0*n.z*n.z-1.0)+u_sh[7].rgb*(n.x*n.z)+u_sh[8].rgb*(n.x*n.x-n.y*n.y);
}
// Changes the light from around to that of the room, and gives how much it is in one.
float inRoom(vec3 world,vec3 n,vec3 back,float rough,inout vec3 light,inout vec3 mirror){
    vec3 p=world+n*0.1;
    for(int i=0;i<4;i++){
        if(float(i)>=u_rooms.x) break;
        vec3 low=u_roomLow[i].xyz,high=u_roomHigh[i].xyz,grid=u_roomGrid[i].xyz,off=max(low-p,p-high);
        float part=1.0-smoothstep(0.0,0.3,max(off.x,max(off.y,off.z)));
        if(part<=0.0) continue;
        vec3 g=clamp((p-low)/(high-low)*grid,vec3_splat(0.5),grid-0.5);
        vec3 size=vec3(128.0,64.0,u_rooms.y),at=vec3(g.xy,u_roomLow[i].w+g.z)/size;
        vec4 way=vec4(1.0,n);
        vec3 own=max(vec3(dot(texture3DLod(s_rooms,at,0.0),way),
                          dot(texture3DLod(s_rooms,at+vec3(grid.x/size.x,0.0,0.0),0.0),way),
                          dot(texture3DLod(s_rooms,at+vec3(2.0*grid.x/size.x,0.0,0.0),0.0),way)),vec3_splat(0.0));
        light=mix(light,own,part);
        if(u_roomHigh[i].w>0.5){
            // Where the ray leaves the box, seen from the middle.
            vec3 b=back+vec3_splat(0.00001),wall=max((low-p)/b,(high-p)/b);
            vec2 uv=equirect(normalize(p+b*max(min(wall.x,min(wall.y,wall.z)),0.0)-(low+high)*0.5));
            vec3 q=vec3(uv.x*126.0+1.0,clamp(uv.y*64.0,0.5,63.5),u_roomLow[i].w+grid.z+0.5+min(rough*5.0,5.0));
            mirror=mix(mirror,texture3DLod(s_rooms,q/size,0.0).rgb,part);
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
// The part of the light that arrives, 0 to 1. P and D: the light's position and direction, K: its cone.
float lampShadow(vec3 world,vec3 n,vec4 P,vec4 D,vec4 K){
    vec3 away=world-P.xyz;
    vec3 a=abs(away);
    float map=K.z-1.0, wide=1.0, dist=max(a.x,max(a.y,a.z));
    if(P.w<1.5) map+=a.x>=a.y&&a.x>=a.z?(away.x>0.0?0.0:1.0):(a.y>=a.z?(away.y>0.0?2.0:3.0):(away.z>0.0?4.0:5.0));
    else{
        dist=max(dot(away,D.xyz),0.0);
        wide=sqrt(max(1.0-K.y*K.y,0.0001))/max(K.y,0.01);
    }
    float texel=2.0*wide*dist/512.0; // Meters.
    vec4 q=mul(u_lampVP[int(map+0.5)],vec4(world+n*texel*1.5,1.0));
    if(q.w<=0.1) return 1.0;
    vec2 uv=clamp(vec2(q.x,q.y*u_shadowInfo.x)/q.w*0.5+0.5,0.003,0.997);
    float row=floor(map/4.0+0.01);
    uv=(uv+vec2(map-4.0*row,u_shadowInfo.x>0.0?3.0-row:row))*0.25;
    float vis=1.0;
    for(int i=-1;i<=1;i++)for(int j=-1;j<=1;j++){
        float z=texture2DLod(s_lamps,uv+vec2(float(i),float(j))/2048.0,0.0).r;
        float nearest=0.1*K.w/(K.w-z*(K.w-0.1)); // Back to meters.
        vis-=step(nearest+0.01+texel,q.w)/9.0;
    }
    return vis;
}
// The part of the sun's light that arrives in one cascade, 0 to 1.
float sunShadow(vec3 world,vec3 n,vec3 l,int c){
    vec4 p=mul(u_cascadeVP[c],vec4(world,1.0));
    vec3 q=p.xyz/p.w;
    vec2 uv=vec2(q.x,q.y*u_shadowInfo.x)*0.5+0.5;
    float z=mix(q.z,0.5*q.z+0.5,u_shadowInfo.y),vis=1.0;
    if(max(abs(q.x),abs(q.y))<0.98 && z>0.0 && z<1.0){
        uv.x=(uv.x+float(c))/3.0;
        float slope=max(dot(n,l),0.02);
        float bias=(0.0006+0.002*(1.0-saturate(slope)))*(1.0+float(c))*max(1.0,0.25*sqrt(1.0-slope*slope)/slope); // More for a low sun.
        for(int i=-1;i<=1;i++)for(int j=-1;j<=1;j++){
            vec2 o=vec2(float(i)*u_shadowInfo.w/3.0,float(j)*u_shadowInfo.w);
            vis-=step(texture2DLod(s_depth,uv+o,0.0).r+bias,z)/9.0;
        }
    }
    return vis;
}
// What glass between the sun and here leaves of its light.
vec3 paneLight(vec3 world,int c){
    vec4 p=mul(u_cascadeVP[c],vec4(world,1.0));
    vec3 q=p.xyz/p.w,sum=vec3_splat(0.0);
    vec2 uv=vec2(q.x,q.y*u_shadowInfo.x)*0.5+0.5;
    float z=mix(q.z,0.5*q.z+0.5,u_shadowInfo.y);
    if(max(abs(q.x),abs(q.y))>=0.98) return vec3_splat(1.0);
    uv.x=(uv.x+float(c))/3.0;
    for(int i=-1;i<=1;i++)for(int j=-1;j<=1;j++){
        vec4 pane=texture2DLod(s_panes,uv+vec2(float(i)/3.0,float(j))*u_shadowInfo.w,0.0);
        sum+=mix(vec3_splat(1.0),pane.rgb,step(pane.a+0.0015*(1.0+float(c)),z));
    }
    return sum/9.0;
}
#ifndef MIST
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
    vec3 local=mul(u_normalMtx,vec4(world,1.0)).xyz;
    if(seen>=1.0||max(abs(local.x),max(abs(local.y),abs(local.z)))>0.5) discard;
    vec2 foot=u_decal.z*length(world-u_eyeRough.xyz)/u_decal.xy;
    vec4 picture=texture2DGrad(s_base,vec2(local.x+0.5,0.5-local.y),vec2(foot.x,0.0),vec2(0.0,foot.y));
    cover=picture.a*u_decal.w*smoothstep(0.15,0.45,-dot(n,u_decalWay.xyz)); // Not on the sides of things, and not on their backs.
    vec3 base=pow(picture.rgb,vec3_splat(2.2))*v_tint.rgb;
    vec3 orm=vec3_splat(1.0);
    float rough=v_tint.w;
    vec3 glow=picture.rgb;
#elif defined(WATER)
    vec3 world=v_world;
    float away=length(u_eyeRough.xyz-world);
#ifdef RIVER
    vec2 flow=v_tangent.xy*2.3;
    vec3 up=normalize(v_norm),n=normalize(up+waterNormal(world.xz,away,flow)*vec3(1.0,0.0,1.0));
    bool under=dot(up,u_eyeRough.xyz-world)<0.0;
#else
    vec2 flow=vec2_splat(0.0);
    vec3 n=waterNormal(world.xz,away,flow);
    bool under=u_eyeRough.y<world.y;
#endif
    float mine=ahead(gl_FragCoord.z),deep=ahead(seen)-mine;
    vec2 bent=here+n.xz*0.12*saturate(deep*0.5)/(1.0+mine*0.15);
    float other=ahead(texture2DLod(s_visible,bent,0.0).r)-mine;
    if(other<0.0) bent=here; // That is in front of the water.
    else deep=other;
    deep*=away/max(mine,0.001);
    vec3 through=texture2DLod(s_base,bent,0.0).rgb;
    vec3 body=v_tint.rgb/max(max(v_tint.r,max(v_tint.g,v_tint.b)),0.001);
    vec3 clear=exp(-max(deep,0.0)/u_water.w*(1.8-1.3*body)); // Its own color goes the farthest.
    float foam=u_water.z*(1.0-smoothstep(0.0,0.7,deep*max(dot(n,normalize(u_eyeRough.xyz-world)),0.1)))*smoothstep(0.35,0.75,0.5*ripple(world.xz*2.1,flow)+0.15);
#ifdef RIVER
    foam=max(foam,u_water.z*v_tangent.z*smoothstep(0.3,0.7,0.5*ripple(world.xz*2.9,flow*1.26)+0.1)); // Rapids.
#endif
    foam=saturate(foam);
    if(under){n=-n;clear=vec3_splat(1.0);foam=0.0;} // From below: the air is behind it.
    clear*=1.0-foam;
    vec3 base=mix(v_tint.rgb,vec3_splat(0.9),foam)*(1.0-clear);
    vec3 orm=vec3(1.0,1.0,0.0);
    float rough=mix(v_tint.w,0.9,foam);
    vec3 glow=vec3_splat(0.0);
#elif defined(IMPOSTOR)
    Far far=impostor(v_grid,v_world,v_norm);
    if(fadedOut(v_fade,gl_FragCoord.xy)) discard;
    vec3 world=farWorld(far,v_col0,v_col1,v_col2);
    // Ten steps of a float closer than the prepass wrote, because two shaders can round differently.
    float near=farDepth(world)-0.0000006;
#ifdef AFTER_DEPTH
    // Not written to the depth buffer: then the GPU rejects a quad behind other things before it runs this shader.
    if(near>texture2DLod(s_visible,gl_FragCoord.xy*u_viewTexel.xy,0.0).r) discard;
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
    vec2 dx=dFdx(v_uv)*footprint, dy=dFdy(v_uv)*footprint;
#ifdef FADE
    if(fadedOut(v_fade,gl_FragCoord.xy)) discard;
#endif
#ifdef GROUND
    vec3 base=ground(v_uv,dx,dy)*v_tint.rgb;
#else
    vec3 base=pow(texture2DGrad(s_base,v_uv,dx,dy).rgb,vec3_splat(2.2))*v_tint.rgb;
#endif
    vec3 orm=vec3(texture2DGrad(s_occlusion,v_uv,dx,dy).r,texture2DGrad(s_surface,v_uv,dx,dy).gb);
    float rough=v_tint.w*orm.g;
    vec3 glow=texture2DGrad(s_emission,v_uv,dx,dy).rgb;
    vec3 n=normalize(v_norm);
    vec3 t=v_tangent.xyz-n*dot(n,v_tangent.xyz);
    if(dot(t,t)>1e-8){
        t=normalize(t);
        vec3 b=cross(n,t)*v_tangent.w;
        vec3 tn=texture2DGrad(s_normal,v_uv,dx,dy).xyz*2.0-1.0;
        tn.xy*=u_maps.x;
        n=normalize(t*tn.x+b*tn.y+n*tn.z);
    }
#endif
    float metal=u_tintMetal.w*orm.b;
    float ao=mix(1.0,orm.r,u_maps.y);
    float view=u_lightCount.y;
    if(view>5.5&&view<6.5){base=vec3_splat(0.5);rough=0.8;metal=0.0;} // Clay
#ifndef WATER
    if(u_env.y+u_env.z>0.0){
        // The first lamp map looks down from above. A point a little outside the surface, so that a wall is open too.
        vec4 q=mul(u_lampVP[0],vec4(world+n*0.25+vec3(0.0,0.1,0.0),1.0));
        vec2 uv=clamp(vec2(q.x,q.y*u_shadowInfo.x)*0.5+0.5,0.003,0.997);
        uv=(uv+vec2(0.0,u_shadowInfo.x>0.0?3.0:0.0))*0.25;
        float z=mix(q.z,0.5*q.z+0.5,u_shadowInfo.y),open=0.0;
        for(int i=0;i<4;i++) open+=step(z,texture2DLod(s_lamps,uv+(vec2(i==1||i==3?1.0:0.0,i>1?1.0:0.0)-0.5)*0.00075,0.0).r)*0.25;
        open=mix(open,1.0,smoothstep(0.85,0.95,max(abs(q.x),abs(q.y)))); // Outside the map nothing is known.
        float wet=u_env.y*open*smoothstep(-0.3,0.6,n.y);
        // Water darkens rough things that take it up, and makes them smoother (Lagarde, "Water drop 3a", 2013).
        base*=1.0-0.45*wet*(1.0-metal)*saturate((rough-0.2)/0.5);
        rough=mix(rough,min(rough,0.3),wet*0.75);
        float pool=wet*smoothstep(0.93,0.99,n.y)*smoothstep(0.54,0.68,0.7*spot(world.xz*0.45)+0.3*spot(world.xz*1.9))*saturate(u_env.y*2.0-1.0);
        n=normalize(mix(n,vec3(0.0,1.0,0.0),pool));
        rough=mix(rough,0.04,pool);
        base*=1.0-0.35*pool*(1.0-metal);
        // Snow lies on what faces up. It begins in patches and closes to a whole cover.
        float patches=0.6*spot(world.xz*0.8)+0.25*spot(world.zx*2.7)+0.15*spot(world.xz*9.0);
        float track=0.0;
        vec2 slope=vec2(0.0,0.0);
        float apart=max(abs(world.x-u_tracks.x),abs(world.z-u_tracks.y));
        if(u_tracks.z>0.0&&u_env.z>0.0&&apart<30.0){
            float keep=1.0-smoothstep(26.0,30.0,apart);
            track=trackAt(world.xz,world.y)*keep;
            slope=vec2(trackAt(world.xz+vec2(0.0625,0.0),world.y),trackAt(world.xz+vec2(0.0,0.0625),world.y))*keep-track;
        }
        float snow=smoothstep(0.0,0.3,u_env.z*open*(1.3-0.6*track)-patches)*smoothstep(0.35,0.7,n.y);
        n=normalize(n+vec3(slope.x,0.0,slope.y)*1.2*snow); // A mark is about 8 cm deep.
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
    float vis=1.0;
    vec3 sunLight=u_sunColor.rgb;
    float depth=dot(world-u_eyeRough.xyz,u_camForward.xyz);
    if(u_cascade.w>0.0 && depth<u_cascade.z){
        int c=depth<u_cascade.x?0:(depth<u_cascade.y?1:2);
        vis=sunShadow(world,n,l,c);
        if(u_tracks.w>0.5) sunLight*=paneLight(world,c);
        // The last tenth of a cascade goes over into the next one, and the last one into light. See cascades() in lighting.cpp.
        float over=smoothstep(0.9,1.0,depth/(c==0?u_cascade.x:(c==1?u_cascade.y:u_cascade.z)));
        if(over>0.0) vis=mix(vis,c<2?sunShadow(world,n,l,c+1):1.0,over);
    }
    if(u_clouds.x>0.0) vis*=1.0-0.65*cloudCover(l,cloudPlace(l,world),false); // The same place that hides the sun in the sky.
    vec3 f0=mix(vec3_splat(0.04),base,metal);
    vec2 ab=envBrdf(rough,max(dot(n,v),0.001));
    vec3 back=reflect(-v,n);
#ifdef WATER
    back.y=under?back.y:abs(back.y);
#endif
    vec3 mirror=texture2DLod(s_env,equirect(back),rough*5.0).rgb*u_env.x,around=max(irradiance(n),vec3_splat(0.0))*u_env.x;
    float strength=mix(u_env.x,1.0,inRoom(world,n,back,rough,around,mirror));
    mirror/=max(strength,0.0001);
#ifdef WATER
    float reach=0.25;
    vec3 scene=mirrored(world,back,reach);
    mirror=mix(mirror,texture2DLod(s_base,scene.xy,0.0).rgb,scene.z*(1.0-foam));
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
    vec3 diffuse=around*base*(1.0-metal)/3.141593;
    vec3 ambient=(diffuse+specular*strength)*ao*texture2D(s_ao,gl_FragCoord.xy*u_viewTexel.xy).r;
    vec3 rgb=ambient+brdf(n,v,l,base,metal,rough)*sunLight*vis;
    for(int i=0;i<16;i++){
        if(float(i)>=u_lightCount.x) break;
        vec4 P=u_lightPos[i];
        vec4 D=u_lightDir[i];
        vec3 L=-normalize(D.xyz);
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
            vec4 K=u_lightCone[i];
            if(P.w>1.5){
                att*=saturate((dot(-L,normalize(D.xyz))-K.y)/max(K.x-K.y,0.0001));
            }
            if(K.z>0.5&&att>0.0) att*=lampShadow(world,n,P,D,K);
        }
        rgb+=brdf(n,v,L,base,metal,rough)*u_lightColor[i].rgb*att;
    }
#ifdef WATER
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
    rgb=mix(rgb,max(shine,vec3_splat(0.0))+bright*0.35+through*base*(1.0-saturate(ab.x*0.04+ab.y)),u_glass.x);
#endif
    rgb+=pow(glow,vec3_splat(2.2))*u_emissive.rgb;
    rgb=max(rgb,vec3_splat(0.0));
    if(u_fog.x>0.0){
        vec4 fog=fogAt(world,u_eyeRough.xyz,l);
        rgb=mix(rgb,fog.rgb,fog.a);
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
        gl_FragColor=vec4(rgb,cover); // Linear HDR for the post-processing chain.
    else
        gl_FragColor=vec4(pow(rgb/(rgb+1.0),vec3_splat(1.0/2.2)),1.0);
}
#endif
