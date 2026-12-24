$input v_uv, v_light, v_world, v_fade
#include <bgfx_shader.sh>
SAMPLER2D(s_base,0);
SAMPLER2D(s_env,7);
SAMPLER2D(s_visible,8); // The depth of the scene.
uniform vec4 u_drop; // x glow, y 1: has a texture, 2: a piece of a cord, z 1: soft at surfaces, w homogeneous depth
uniform vec4 u_depthProj; // z P22, w P32
float ahead(float d){
    float ndc=u_drop.w>0.0?d*2.0-1.0:d;
    return u_depthProj.w/(ndc-u_depthProj.z);
}
uniform vec4 u_eyeRough;  // xyz eye
uniform vec4 u_sunPower;  // xyz to the sun
vec2 equirect(vec3 d){return vec2(atan2(d.z,d.x)*0.1591549+0.5,acos(clamp(d.y,-1.0,1.0))*0.3183099);}
#include "fog.sh"
void main(){
    vec4 c=texture2D(s_base,vec2(v_uv.x,1.0-v_uv.y));
    if(u_drop.y<0.5){vec2 p=v_uv*2.0-1.0; float a=saturate(1.0-dot(p,p)); c=vec4(1.0,1.0,1.0,a*a);}
    if(u_drop.y>1.5){float side=v_uv.x*2.0-1.0; c=vec4(vec3_splat(0.45+0.55*sqrt(1.0-side*side)),1.0);} // Round.
    float a=c.a*v_light.a;
    if(u_drop.z>0.5) a*=saturate((ahead(texture2DLod(s_visible,gl_FragCoord.xy*u_viewTexel.xy,0.0).r)-ahead(gl_FragCoord.z))/max(v_fade,0.001));
    vec3 rgb=pow(c.rgb,vec3_splat(2.2))*v_light.rgb;
    if(u_fog.x>0.0){
        vec4 fog=fogAt(v_world,u_eyeRough.xyz,normalize(u_sunPower.xyz));
        rgb=mix(rgb,u_drop.x>0.0?vec3_splat(0.0):fog.rgb,fog.a); // The fog in front of a light is there already.
    }
    gl_FragColor=vec4(rgb*a,u_drop.x>0.0?0.0:a); // What glows adds its light and covers nothing.
}
