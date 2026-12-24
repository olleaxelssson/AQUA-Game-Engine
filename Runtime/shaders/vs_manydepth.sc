$input a_position, i_data0, i_data1, i_data2, i_data3
#include <bgfx_shader.sh>
#include "sway.sh"
void main(){
    gl_Position=mul(u_viewProj,vec4(sway(i_data0.xyz*a_position.x+i_data1.xyz*a_position.y+i_data2.xyz*a_position.z+i_data3.xyz,i_data1.w,i_data2.w),1.0));
}
