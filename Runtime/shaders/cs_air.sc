#include "bgfx_compute.sh"
#define MIST 1
#define AIR 1
#include "lit.sh"
#include "reaches.sh"
#include "air.sh"
#include "airgrid.sh"
// The light that each block of the fog sends to the eye for a meter (rgb), and how thick it is (a). After "Volumetric Fog" (Wronski, 2014)
// and "Creating the Atmospheric World of Red Dead Redemption 2" (Bauer, 2019).
SAMPLER3D(s_airPast,9);
IMAGE3D_WO(i_air,rgba16f,0);
uniform vec4 u_airChanged[16]; // See airChanges in lighting.cpp.
NUM_THREADS(4,4,4)
void main(){
    ivec3 at=ivec3(gl_GlobalInvocationID.xyz),size=ivec3(u_air[3].xyz);
    if(at.x>=size.x||at.y>=size.y||at.z>=size.z) return;
    vec3 t=(vec3(at)+0.5+u_air[8].xyz)/u_air[3].xyz;
    vec3 way=airWay(t.xy),p=u_eyeRough.xyz+way*airDepth(t.z),ray=normalize(way),l=normalize(u_sunPower.xyz);
    float away=length(p-u_eyeRough.xyz);
    float thick=u_fog.x*exp(clamp(-(p.y-u_fog.y)*u_fog.z,-60.0,10.0))*(u_fogStart.x>0.0?saturate((away-u_fogStart.x)/u_fogStart.x):1.0);
    if(p.y<u_air[6].w) thick=0.0; // Below the water that shows this picture.
    vec3 light=vec3_splat(0.0);
    if(thick>0.0000001){
        float sun=sunReaches(p);
        if(sun>0.0&&u_clouds.x>0.0) sun*=cloudLight(l,p);
        light=(u_sunColor.rgb*sun*henyey(dot(ray,l),0.6)+lampsInAir(p,ray,0.6))*0.0795775*thick*u_air[2].w;
    }
    // fog.sh gives all fog the light of the open sky. Under trees and roofs less of it arrives: this takes back what is too much.
    if(thick>0.0000001&&u_air[8].w>0.0&&u_rooms.x>0.0){
        int i=int(u_rooms.x)-1; // The one of the level is the last one.
        if(u_roomHigh[i].w>2.5){
            float cell=(u_roomHigh[i].x-u_roomLow[i].x)/u_roomGrid[i].x;
            vec3 open_=max(u_sh[0].rgb,vec3_splat(0.0001))*u_env.x,here=open_,unused=vec3_splat(0.0);
            inRoom(p+vec3(0.0,0.4*cell,0.0),vec3_splat(0.0),ray,1.0,here,unused);
            vec3 sky=texture2DLod(s_env,equirect(normalize(vec3(ray.x,mix(max(ray.y,0.02),0.02,u_fogStart.y),ray.z))),2.0).rgb;
            light-=sky*(1.0-min(here/open_,vec3_splat(1.0)))*u_air[8].w*thick;
        }
    }
    vec4 mine=vec4(light,thick);
    if(u_air[3].w<0.99){ // The middle of the block in the picture before.
        vec3 mid=(vec3(at)+0.5)/u_air[3].xyz,from=u_eyeRough.xyz+airWay(mid.xy)*airDepth(mid.z)-u_air[7].xyz;
        float ahead_=dot(from,u_air[6].xyz);
        vec3 was=vec3(vec2(dot(from,u_air[4].xyz),dot(from,u_air[5].xyz))/max(ahead_,0.0001)*0.5+0.5,airPlace(ahead_));
        if(ahead_>0.0&&min(was.x,min(was.y,1.0-max(was.x,max(was.y,was.z))))>=0.0){
            float fresh=u_air[3].w;
            for(int i=0;i<8;i++){
                vec4 lamp=u_airChanged[i];
                if(lamp.w>0.0&&length(p-lamp.xyz)<lamp.w) fresh=max(fresh,u_airChanged[i+8].x);
            }
            mine=mix(texture3DLod(s_airPast,was,0.0),mine,fresh);
        }
    }
    imageStore(i_air,at,min(mine,vec4_splat(60000.0)));
}
