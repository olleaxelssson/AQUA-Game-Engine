// The clouds of the sky, and the shadows that they throw.
uniform vec4 u_clouds;   // x the part of the sky, y the wind, z sunlight, w 1: with depth
float hash(vec2 p){ // "Hash without Sine" by Dave Hoskins, MIT License, https://www.shadertoy.com/view/4djSRW, see ThirdParty/ShaderParts/LICENSE
    vec3 q=fract(p.xyx*0.1031);
    q+=dot(q,q.yzx+33.33);
    return fract((q.x+q.y)*q.z);
}
float noise(vec2 p){
    vec2 i=floor(p),f=fract(p);
    f=f*f*(3.0-2.0*f);
    return mix(mix(hash(i),hash(i+vec2(1.0,0.0)),f.x),mix(hash(i+vec2(0.0,1.0)),hash(i+vec2(1.0,1.0)),f.x),f.y);
}
// The same, from the picture of its numbers where there is one. It repeats after 256, as that picture does.
#ifdef CLOUD_NOISE
SAMPLER2D(s_tex1,1); // See Lighting::Data::fillClouds.
float cloudNoise(vec2 p){
    vec2 i=floor(p),f=fract(p);
    return texture2DLod(s_tex1,(i+f*f*(3.0-2.0*f)+0.5)/256.0,0.0).r;
}
#else
float cloudCorner(vec2 i){return hash(mod(i,vec2_splat(256.0)));}
float cloudNoise(vec2 p){
    vec2 i=floor(p),f=fract(p);
    f=f*f*(3.0-2.0*f);
    return mix(mix(cloudCorner(i),cloudCorner(i+vec2(1.0,0.0)),f.x),mix(cloudCorner(i+vec2(0.0,1.0)),cloudCorner(i+vec2(1.0,1.0)),f.x),f.y);
}
#endif
vec2 turned(vec2 p){return vec2(0.8*p.x-0.6*p.y,0.6*p.x+0.8*p.y);} // So that the sizes of noise do not lie along the same lines.
float cloud(vec2 p,bool fine){ // Small parts move faster, so the shapes change. Without the fine parts, their mean.
    float wind=u_clouds.y;
    float n=0.5*cloudNoise(p+vec2(wind,0.0))+0.25*cloudNoise(turned(p+vec2(wind*1.18,0.0))*2.03+vec2(0.0,7.3))+0.125*cloudNoise(turned(turned(p+vec2(wind*1.34,0.0)))*4.1+vec2(0.0,1.7));
    if(fine) n+=0.0625*cloudNoise(p*8.3+vec2(wind*12.0,9.1))+0.0312*cloudNoise(p*16.7+vec2(wind*26.0,3.9));
    else n+=0.0469;
    float edge=mix(0.72,-0.05,u_clouds.x);
    return smoothstep(edge,edge+0.24,n/0.9687);
}
// Where the ray from a point in direction d meets the clouds. One unit is 100 m, so a cloud moves over when the player walks.
vec2 cloudPlace(vec3 d,vec3 from){return d.xz/(d.y+0.12)*1.6+from.xz*0.01;}
float cloudFade(vec3 d){return smoothstep(0.02,0.22,d.y)*min(1.0,u_clouds.x*8.0);}
float cloudCover(vec3 d,vec2 place,bool fine){return cloud(place,fine)*cloudFade(d);}
// Clouds with depth fill a layer from 160 to 250 m. t: the part of its height. Where they cover more, they are higher.
vec2 cloudPlaceAt(vec3 d,vec3 from,float t){return d.xz/(d.y+0.12)*(1.6+0.9*t)+from.xz*0.01;}
float cloudBody(vec2 p,float t){return saturate(cloud(p,false)*1.4-t*sqrt(t)-0.45)*smoothstep(0.0,0.1,t);}
float cloudCut(float body,float puffs){return saturate((body-(1.0-puffs)*0.75*(1.0-body*0.8))*3.0);} // Small puffs, 0 to 1, stay at its edges.
// The part of the sunlight that a point on the ground gets.
float cloudLight(vec3 l,vec3 world){
    if(u_clouds.w<0.5) return 1.0-0.65*cloudCover(l,cloudPlace(l,world),false); // The same place that hides the sun in the sky.
    float body=0.0;
    for(int i=0;i<4;i++){float t=0.1+0.22*float(i);body+=cloudCut(cloudBody(cloudPlaceAt(l,world,t),t),0.6);}
    return 1.0-0.65*(1.0-exp(-body*1.78/(l.y+0.12)))*cloudFade(l); // As fs_deepclouds.sc, with steps of 0.22
}
