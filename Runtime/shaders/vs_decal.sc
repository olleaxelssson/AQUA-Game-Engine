$input a_position
$output v_world, v_tint
#include <bgfx_shader.sh>
uniform vec4 u_tintMetal;
uniform vec4 u_eyeRough;
void main(){
    v_world=mul(u_model[0],vec4(a_position,1.0)).xyz;
    v_tint=vec4(u_tintMetal.rgb,u_eyeRough.w);
    gl_Position=mul(u_viewProj,vec4(v_world,1.0));
}
