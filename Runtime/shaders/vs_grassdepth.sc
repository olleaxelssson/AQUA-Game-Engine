$input a_position, a_texcoord0, a_tangent, i_data0, i_data1, i_data2, i_data3
#include <bgfx_shader.sh>
#include "grass.sh"
void main(){
    vec3 lean;
    vec3 world=grassPosition(a_position,i_data0.xyz,i_data1.xyz,i_data2.xyz,i_data3.xyz,a_tangent.xy,a_texcoord0.y,lean);
    gl_Position=mul(u_viewProj,vec4(world,1.0));
}
