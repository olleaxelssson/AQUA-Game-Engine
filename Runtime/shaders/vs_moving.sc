$input a_position, a_texcoord0
$output v_col0, v_col1, v_uv
#include <bgfx_shader.sh>
#include "moving.sh"
void main(){
    vec4 at=vec4(a_position,1.0);
    v_col0=mul(u_model[0],at);
    v_col1=mul(u_before,mul(u_was,at));
    gl_Position=nearer(v_col0);
    v_uv=a_texcoord0;
    v_col0=mul(u_now,v_col0);
}
