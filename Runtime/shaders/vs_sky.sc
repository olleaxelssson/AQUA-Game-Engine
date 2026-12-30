$input a_position, a_texcoord0
$output v_world
#include <bgfx_shader.sh>
// Background on the far plane. v_world carries the view ray direction.
void main(){
    gl_Position=vec4(a_position.xy,1.0,1.0);
    // Not from u_invViewProj: far from the middle of the level it has too few digits, and the clouds jump with each small move of "Steady edges".
    v_world=mul(u_invView,vec4(mul(u_invProj,vec4(a_position.xy,1.0,1.0)).xyz,0.0)).xyz;
}
