$input a_position, a_texcoord0
$output v_world
#include <bgfx_shader.sh>
// Background on the far plane. v_world carries the view ray direction.
void main(){
    gl_Position=vec4(a_position.xy,1.0,1.0);
    vec4 far=mul(u_invViewProj,vec4(a_position.xy,1.0,1.0));
    vec4 mid=mul(u_invViewProj,vec4(a_position.xy,0.5,1.0));
    v_world=far.xyz/far.w-mid.xyz/mid.w;
}
