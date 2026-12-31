$input a_position
$output v_world, v_uv, v_tint
#include <bgfx_shader.sh>
#include "water.sh"
#include "coast.sh"
SAMPLER2D(s_surface,3);
SAMPLER2D(s_occlusion,4);
uniform vec4 u_spectrum;
uniform mat4 u_normalMtx; // From the world to the water.
uniform vec4 u_tintMetal;
uniform vec4 u_eyeRough;
void main(){
    // One mesh for a pond and for a sea: its points are close together where the camera is.
    vec2 g=a_position.xy;
    vec2 eye=clamp(mul(u_normalMtx,vec4(u_eyeRough.xyz,1.0)).xz,-0.5,0.5);
    vec2 p=clamp(eye+g*g*g,-0.5,0.5);
    v_uv=vec2(p.x+0.5,0.5-p.y);
    v_world=mul(u_model[0],vec4(p.x,0.0,p.y,1.0)).xyz;
    float cell=max(abs(g.x),abs(g.y))*max(abs(g.x),abs(g.y))*u_waterMore.y*3.0/64.0;
    float y=waterHeight(v_world.xz,cell);
    if(u_coast.z>0.0)
        y=mix(y,texture2DLod(s_surface,beachUV(v_world.xz),0.0).r,surfWeight(v_world.xz));
    if(u_spectrum.x>0.0)
        y+=texture2DLod(s_occlusion,v_world.xz/48.0+0.0078125,0.0).r*u_spectrum.x*(1.0-0.72*surfWeight(v_world.xz))*(1.0-smoothstep(2.0,12.0,cell));
    v_world.y+=y+rings(v_world.xz)*saturate(2.0-cell*2.0);
    v_tint=vec4(u_tintMetal.rgb,u_eyeRough.w);
    gl_Position=mul(u_viewProj,vec4(v_world,1.0));
}
