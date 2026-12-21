$input a_position, a_normal, a_texcoord0, a_tangent
$output v_world, v_norm, v_uv, v_tangent
#include <bgfx_shader.sh>
void main(){
    v_world=a_position;
    v_norm=a_normal;
    v_tangent=a_tangent;
    v_uv=a_texcoord0;
    gl_Position=mul(u_model[0],vec4(a_position,1.0)); // The matrix leads straight to the picture's place.
}
