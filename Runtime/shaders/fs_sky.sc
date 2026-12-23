$input v_world
#include <bgfx_shader.sh>
SAMPLER2D(s_env,0);
uniform vec4 u_sunPower; // xyz toward the sun or the moon, w its brightness in the sky (0: not shown)
uniform vec4 u_sunColor; // w stars
uniform vec4 u_clouds;   // x the part of the sky, y the wind, z sunlight
float hash(vec2 p){ // "Hash without Sine" by Dave Hoskins, MIT License, https://www.shadertoy.com/view/4djSRW
    vec3 q=fract(p.xyx*0.1031);
    q+=dot(q,q.yzx+33.33);
    return fract((q.x+q.y)*q.z);
}
float noise(vec2 p){
    vec2 i=floor(p),f=fract(p);
    f=f*f*(3.0-2.0*f);
    return mix(mix(hash(i),hash(i+vec2(1.0,0.0)),f.x),mix(hash(i+vec2(0.0,1.0)),hash(i+vec2(1.0,1.0)),f.x),f.y);
}
float cloud(vec2 p){ // Small parts move faster, so the shapes change.
    float wind=u_clouds.y;
    float n=0.5*noise(p+vec2(wind,0.0))+0.25*noise(p*2.03+vec2(wind*2.4,7.3))+0.125*noise(p*4.1+vec2(wind*5.5,1.7))+0.0625*noise(p*8.3+vec2(wind*12.0,9.1))+0.0312*noise(p*16.7+vec2(wind*26.0,3.9));
    float edge=mix(0.72,-0.05,u_clouds.x);
    return smoothstep(edge,edge+0.24,n/0.9687);
}
vec2 equirect(vec3 d){return vec2(atan2(d.z,d.x)*0.1591549+0.5,acos(clamp(d.y,-1.0,1.0))*0.3183099);}
void main(){
    vec3 d=normalize(v_world);
    vec3 c=texture2DLod(s_env,equirect(d),0.0).rgb;
    float above=smoothstep(0.0,0.06,d.y),cover=0.0,shade=0.0;
    if(u_clouds.x>0.0&&d.y>0.0){
        vec2 p=d.xz/(d.y+0.12)*1.6;
        cover=cloud(p)*smoothstep(0.02,0.22,d.y)*min(1.0,u_clouds.x*8.0);
        shade=cloud(p+normalize(u_sunPower.xyz+vec3(0.001,0.0,0.0)).xz*0.22); // What is between this part and the sun.
    }
    if(u_sunPower.w>0.0){
        float s=dot(d,normalize(u_sunPower.xyz));
        c+=u_sunColor.rgb*u_sunPower.w*(smoothstep(0.99975,0.99985,s)+0.004*pow(max(s,0.0),400.0))*smoothstep(-0.01,0.01,d.y)*(1.0-cover);
    }
    if(u_sunColor.w>0.0){
        vec3 q=d*170.0;
        vec3 cell=floor(q);
        float h=fract(sin(dot(cell,vec3(127.1,311.7,74.7)))*43758.5453);
        float size=length(q-cell-0.5);
        c+=vec3(0.8,0.88,1.0)*step(0.996,h)*smoothstep(0.35,0.05,size)*(h-0.995)*140.0*u_sunColor.w*above*(1.0-cover);
    }
    if(cover>0.0){
        vec3 around=texture2DLod(s_env,equirect(normalize(vec3(d.x,0.35,d.z))),4.0).rgb;
        vec3 grey=vec3_splat(dot(around,vec3(0.3333,0.3333,0.3333)));
        vec3 light=mix(grey,around,0.35)*(1.05-0.35*shade)+u_sunColor.rgb*u_clouds.z*0.2*(1.0-0.65*shade);
        c=mix(c,light,cover*0.95);
    }
    gl_FragColor=vec4(c,1.0);
}
