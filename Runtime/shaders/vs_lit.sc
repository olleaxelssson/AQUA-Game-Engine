$input a_position, a_normal, a_texcoord0, a_tangent, a_color0
$output v_world, v_norm, v_uv, v_tangent, v_tint
#include <bgfx_shader.sh>
#include "paint.sh"
uniform mat4 u_normalMtx;
uniform vec4 u_tintMetal;
uniform vec4 u_eyeRough;
#ifdef SURFACE
#define OWN_CORNERS 1
#include "own.sh"
#include "own_code.sh"
#endif
void main(){
    vec4 world=mul(u_model[0],vec4(a_position,1.0));
    v_world=world.xyz;
    v_norm=mul(u_normalMtx,vec4(a_normal,0.0)).xyz;
    v_tangent=vec4(mul(u_model[0],vec4(a_tangent.xyz,0.0)).xyz,signed_(a_tangent.w,a_color0));
    v_uv=a_texcoord0;
    v_tint=vec4(painted(u_tintMetal.rgb,a_color0),u_eyeRough.w);
#ifdef SURFACE
    v_norm=normalize(v_norm);
    ownCorner(v_world,v_norm,v_uv);
    world.xyz=v_world;
#endif
    gl_Position=mul(u_viewProj,world);
}
