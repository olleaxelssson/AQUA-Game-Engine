$input a_position, a_normal, a_texcoord0, a_tangent, i_data0, i_data1, i_data2, i_data3, i_data4
$output v_world, v_norm, v_uv, v_tangent, v_tint
#include <bgfx_shader.sh>
#include "grass.sh"
void main(){
    vec3 a=i_data0.xyz,b=i_data1.xyz,c=i_data2.xyz;
    v_world=grassPosition(a_position,a,b,c,i_data3.xyz,a_tangent.xy,a_texcoord0.y);
    v_norm=normalize(a*a_normal.x+b*a_normal.y+c*a_normal.z);
    v_tangent=vec4(normalize(a),1.0);
    v_uv=a_texcoord0;
    v_tint=i_data4;
    gl_Position=mul(u_viewProj,vec4(v_world,1.0));
}
