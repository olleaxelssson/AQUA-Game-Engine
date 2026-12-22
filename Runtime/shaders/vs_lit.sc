$input a_position, a_normal, a_texcoord0, a_tangent
$output v_world, v_norm, v_uv, v_tangent, v_tint
#include <bgfx_shader.sh>
uniform mat4 u_normalMtx;
uniform vec4 u_tintMetal;
uniform vec4 u_eyeRough;
void main(){
    vec4 world=mul(u_model[0],vec4(a_position,1.0));
    v_world=world.xyz;
    v_norm=mul(u_normalMtx,vec4(a_normal,0.0)).xyz;
    v_tangent=vec4(mul(u_model[0],vec4(a_tangent.xyz,0.0)).xyz,a_tangent.w);
    v_uv=a_texcoord0;
    v_tint=vec4(u_tintMetal.rgb,u_eyeRough.w);
    gl_Position=mul(u_viewProj,world);
}
