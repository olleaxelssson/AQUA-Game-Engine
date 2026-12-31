#include "bgfx_compute.sh"
#define MIST 1
#define AIR 1
#include "lit.sh"
#include "air.sh"
#include "airgrid.sh"
// The light that each block of the fog sends to the eye for a meter (rgb), and how thick it is (a). After "Volumetric Fog" (Wronski, 2014)
// and "Creating the Atmospheric World of Red Dead Redemption 2" (Bauer, 2019).
SAMPLER3D(s_airPast,9);
IMAGE3D_WO(i_air,rgba16f,0);
uniform vec4 u_airChanged[16]; // See airChanges in lighting.cpp.
// Two stratified depths per froxel. Clamp each atlas footprint to its own
// cascade, then fade to the next split over its last tenth.
float airVisibility(vec3 p,int c,vec2 delta){
    vec4 q=mul(u_cascadeVP[c],vec4(p,1.0));
    vec2 uv=vec2(q.x,q.y*u_shadowInfo.x)*0.5+0.5;
    float z=mix(q.z,0.5*q.z+0.5,u_shadowInfo.y);
    float edge=u_shadowInfo.w*0.5;
    if(min(uv.x,uv.y)<0.0||max(uv.x,uv.y)>1.0||z<0.0||z>1.0) return 1.0;
    vec2 a=clamp(uv+delta,vec2_splat(edge),vec2_splat(1.0-edge));
    float z0=texture2DLod(s_depth,vec2((a.x+float(c))/3.0,a.y),0.0).r;
    return step(z,z0+0.00045);
}
float beamSun(vec3 p,float depth,vec2 jitter){
    if(u_cascade.w<0.5||depth>=u_cascade.z) return 1.0;
    int c=depth<u_cascade.x?0:(depth<u_cascade.y?1:2);
    float split=c==0?u_cascade.x:(c==1?u_cascade.y:u_cascade.z);
    vec2 delta=jitter*u_shadowInfo.w*1.6;
    float visibility=airVisibility(p,c,delta);
    if(depth>split*0.9){
        float next=1.0;
        if(c<2) next=airVisibility(p,c+1,delta);
        visibility=mix(visibility,next,smoothstep(split*0.9,split,depth));
    }
    return visibility;
}
NUM_THREADS(4,4,4)
void main(){
    ivec3 at=ivec3(gl_GlobalInvocationID.xyz),size=ivec3(u_air[3].xyz);
    if(at.x>=size.x||at.y>=size.y||at.z>=size.z) return;
    // Rotate the Halton sequence by column and slice. Adjacent columns no
    // longer step across an entire tree shadow together.
    float noise=fract(52.9829189*fract(dot(vec3(at),vec3(0.06711056,0.00583715,0.75487766))));
    vec3 jitter=fract(u_air[8].xyz+vec3(noise,noise*7.0,noise*13.0))-0.5;
    // Keep the low-discrepancy sequence coherent across nearby local lamps.
    vec3 t=(vec3(at)+0.5+u_air[8].xyz)/u_air[3].xyz;
    vec3 way=airWay(t.xy),p=u_eyeRough.xyz+way*airDepth(t.z),ray=normalize(way),l=normalize(u_sunPower.xyz);
    float away=length(p-u_eyeRough.xyz);
    float thick=u_fog.x*exp(clamp(-(p.y-u_fog.y)*u_fog.z,-60.0,10.0))*(u_fogStart.x>0.0?saturate((away-u_fogStart.x)/u_fogStart.x):1.0);
    if(p.y<u_air[6].w) thick=0.0; // Below the water that shows this picture.
    vec3 light=vec3_splat(0.0);
    if(thick>0.0000001){
        float slice=(float(at.z)+0.25+0.5*jitter.z)/u_air[3].z;
        float nearZ=airDepth(slice),farZ=airDepth(slice+0.5/u_air[3].z);
        float sun=0.5*(beamSun(u_eyeRough.xyz+way*nearZ,nearZ,jitter.xy)
                     + beamSun(u_eyeRough.xyz+way*farZ,farZ,-jitter.xy));
        if(sun>0.0&&u_clouds.x>0.0) sun*=cloudLight(l,p);
        // Forward aerosol core plus a broader lobe for shafts seen from the side.
        float mu=clamp(dot(ray,l),-1.0,1.0);
        float phase=mix(henyey(mu,0.49),henyey(mu,0.81),0.42);
        vec3 direct=u_sunColor.rgb*sun*phase;
        light=(direct+lampsInAir(p,ray,0.6))*0.0795775*thick*u_air[2].w;
    }
    // fog.sh gives all fog the light of the open sky. Under trees and roofs less of it arrives: this takes back what is too much.
    if(thick>0.0000001&&u_air[8].w>0.0&&u_rooms.x>0.0){
        int i=int(u_rooms.x)-1; // The one of the level is the last one.
        if(u_roomHigh[i].w>2.5){
            float cell=(u_roomHigh[i].x-u_roomLow[i].x)/u_roomGrid[i].x;
            vec3 open_=max(u_sh[0].rgb,vec3_splat(0.0001))*u_env.x,here=open_,unused=vec3_splat(0.0);
            inRoom(p+vec3(0.0,0.4*cell,0.0),vec3_splat(0.0),ray,1.0,here,unused);
            vec3 sky=texture2DLod(s_env,equirect(normalize(vec3(ray.x,mix(max(ray.y,0.02),0.02,u_fogStart.y),ray.z))),2.0).rgb;
            light-=sky*airTint(dot(ray,l),l.y,u_fogStart.y)*(1.0-min(here/open_,vec3_splat(1.0)))*u_air[8].w*thick;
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
            vec4 old=texture3DLod(s_airPast,was,0.0);
            // Reject stale density at the water plane and in changing weather.
            float discontinuity=abs(old.a-mine.a)/max(max(old.a,mine.a),0.00001);
            fresh=max(fresh,smoothstep(0.16,0.65,discontinuity));
            // Limit trails from moving occluders without treating every jittered
            // binary shadow test as a disocclusion.
            vec3 change=abs(old.rgb-mine.rgb);
            float motion=length((was.xy-mid.xy)*u_air[3].xy);
            float contrast=max(change.x,max(change.y,change.z))/max(thick,0.0001);
            fresh=max(fresh,0.48*smoothstep(0.6,3.0,motion)*smoothstep(0.25,1.5,contrast));
            if(thick<0.0000001) fresh=1.0;
            mine=mix(old,mine,fresh);
        }
    }
    imageStore(i_air,at,min(mine,vec4_splat(60000.0)));
}
