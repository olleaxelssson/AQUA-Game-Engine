$input v_uv
#include <bgfx_shader.sh>
// Sunlight in the air: how much of the way from the eye to a surface the sun reaches. r is the light and g the distance, for the blur.
SAMPLER2D(s_tex0,0); // The depth of the scene.
SAMPLER2D(s_tex1,1); // The sun's shadow maps.
uniform mat4 u_cascadeVP[3];
uniform vec4 u_cascade;    // xyz: far depth of each cascade, w: shadows on
uniform vec4 u_shadowInfo; // x: y sign, y: homogeneous depth
uniform vec4 u_camForward;
uniform vec4 u_eyeRough;
uniform vec4 u_sunPower;
uniform vec4 u_shafts;     // x light for each meter, y the farthest, z steps
float reaches(vec3 p){
    float depth=dot(p-u_eyeRough.xyz,u_camForward.xyz);
    if(u_cascade.w<0.5||depth>=u_cascade.z) return 1.0;
    int c=depth<u_cascade.x?0:(depth<u_cascade.y?1:2);
    vec4 q=mul(u_cascadeVP[c],vec4(p,1.0));
    vec2 uv=vec2(q.x,q.y*u_shadowInfo.x)*0.5+0.5;
    return step(mix(q.z,0.5*q.z+0.5,u_shadowInfo.y),texture2DLod(s_tex1,vec2((uv.x+float(c))/3.0,uv.y),0.0).r+0.001);
}
void main(){
    float seen=texture2DLod(s_tex0,v_uv,0.0).r;
    vec2 at=vec2(v_uv.x*2.0-1.0,(v_uv.y*2.0-1.0)*u_shadowInfo.x);
    vec4 far=mul(u_invViewProj,vec4(at,u_shadowInfo.y>0.5?seen*2.0-1.0:seen,1.0));
    vec3 ray=far.xyz/far.w-u_eyeRough.xyz;
    float all=length(ray),way=min(all,u_shafts.y);
    ray/=max(all,0.0001);
    float noise=fract(52.9829189*fract(dot(gl_FragCoord.xy,vec2(0.06711056,0.00583715)))),sum=0.0;
    for(int i=0;i<64;i++){
        if(float(i)>=u_shafts.z) break;
        sum+=reaches(u_eyeRough.xyz+ray*way*(float(i)+noise)/u_shafts.z);
    }
    float toSun=dot(ray,normalize(u_sunPower.xyz)); // Henyey-Greenstein, g 0.6: most of it goes on ahead.
    float phase=0.0796*0.64/pow(max(1.36-1.2*toSun,0.01),1.5);
    gl_FragColor=vec4(sum/u_shafts.z*way*u_shafts.x*phase,min(all,60000.0),0.0,0.0);
}
