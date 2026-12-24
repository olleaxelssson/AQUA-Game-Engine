$input v_uv, v_light, v_world
#include <bgfx_shader.sh>
SAMPLER2D(s_base,0);
SAMPLER2D(s_env,7);
uniform vec4 u_drop; // x glow, y has a texture
uniform vec4 u_eyeRough;  // xyz eye
uniform vec4 u_sunPower;  // xyz to the sun
vec2 equirect(vec3 d){return vec2(atan2(d.z,d.x)*0.1591549+0.5,acos(clamp(d.y,-1.0,1.0))*0.3183099);}
#include "fog.sh"
void main(){
    vec4 c=texture2D(s_base,vec2(v_uv.x,1.0-v_uv.y));
    if(u_drop.y<0.5){vec2 p=v_uv*2.0-1.0; float a=saturate(1.0-dot(p,p)); c=vec4(1.0,1.0,1.0,a*a);}
    float a=c.a*v_light.a;
    vec3 rgb=pow(c.rgb,vec3_splat(2.2))*v_light.rgb;
    if(u_fog.x>0.0){
        vec4 fog=fogAt(v_world,u_eyeRough.xyz,normalize(u_sunPower.xyz));
        rgb=mix(rgb,u_drop.x>0.0?vec3_splat(0.0):fog.rgb,fog.a); // The fog in front of a light is there already.
    }
    gl_FragColor=vec4(rgb*a,u_drop.x>0.0?0.0:a); // What glows adds its light and covers nothing.
}
