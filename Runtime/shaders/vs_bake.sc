$input a_position, a_normal, a_texcoord0, a_tangent, a_color0
$output v_world, v_norm, v_uv, v_tangent, v_tint
#include <bgfx_shader.sh>
#include "paint.sh"
void main(){
    v_world=a_position;
    v_norm=a_normal;
    v_tangent=vec4(a_tangent.xyz,signed_(a_tangent.w,a_color0));
    v_tint=vec4(painted(vec3_splat(1.0),a_color0),1.0);
    v_uv=a_texcoord0;
    gl_Position=mul(u_model[0],vec4(a_position,1.0)); // The matrix leads straight to the picture's place.
}
