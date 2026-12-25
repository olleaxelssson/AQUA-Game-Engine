$input a_position, a_normal, a_texcoord0, a_tangent
$output v_world, v_norm, v_tangent, v_tint
#include <bgfx_shader.sh>
#include "water.sh"
uniform vec4 u_tintMetal;
uniform vec4 u_eyeRough;
// The ribbon of a River. The water goes along it: faster in the middle, and where it is steep.
void main(){
    v_world=a_position;
    v_norm=a_normal;
    float side=a_texcoord0.x*2.0-1.0,steep=saturate((1.0-a_normal.y)*6.0);
    v_tangent=vec4(vec2(-a_tangent.z,a_tangent.x)*u_waterMore.z*(1.0-0.6*side*side)*(1.0+steep),steep,0.0);
    v_tint=vec4(u_tintMetal.rgb,u_eyeRough.w);
    gl_Position=mul(u_viewProj,vec4(v_world,1.0));
}
