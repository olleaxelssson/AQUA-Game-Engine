// The light on a particle, and the corners of its square. For vs_particles and vs_cloud.
uniform vec4 u_eyeRough;   // xyz eye
uniform vec4 u_tintMetal;  // rgb light of the sky
uniform vec4 u_sunColor;   // rgb light of the sun
SAMPLER2D(s_depth,1);
uniform vec4 u_shadowInfo; // These as in lit.sh.
uniform vec4 u_cascade;
uniform vec4 u_camForward;
uniform mat4 u_cascadeVP[3];
#include "reaches.sh"
SAMPLER2D(s_lampList,12);
#include "lamps.sh" // They have no shadows here.
vec3 dotLight(vec3 world,vec3 corner){
    float reaches=0.0; // Of the sun, at four places in this quarter: large smoke gets soft shadows.
    for(int k=0;k<4;k++) reaches+=0.25*sunReaches(mix(world,corner,0.15+0.22*float(k)));
    vec3 light=u_tintMetal.rgb+u_sunColor.rgb*reaches;
    vec2 list=lampsAt(world);
    LOOP for(int i=0;i<80;i++){
        if(float(i)>=list.y) break;
        Lamp lamp=lampOf(i,list);
        vec4 P=lamp.pos;
        vec4 D=lamp.dir;
        if(P.w<0.5) continue;
        vec3 delta=P.xyz-world;
        float far=length(delta);
        float att=0.25/max(far*far,0.25);
        if(D.w>0.0){float f=saturate(1.0-pow(far/D.w,4.0)); att*=f*f;}
        if(P.w>1.5) att*=saturate((dot(-delta/max(far,0.001),D.xyz)-lamp.cone.y)/max(lamp.cone.x-lamp.cone.y,0.0001));
        att*=beamOf(lamp,i,-delta/max(far,0.001));
        light+=lamp.color.rgb*att;
    }
    return light;
}
