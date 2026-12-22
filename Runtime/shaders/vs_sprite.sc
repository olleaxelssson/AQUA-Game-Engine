$input a_position, i_data0, i_data1, i_data2, i_data3, i_data4
$output v_uv, v_light, v_tint
#include <bgfx_shader.sh>
// A flat picture. i_data0: middle. i_data1 and 2: edge to edge. i_data3: left, top, width and height in the texture. i_data4: color.
void main(){
    vec2 p=a_position.xy*0.5;
    v_uv=i_data3.xy+vec2(p.x+0.5,0.5-p.y)*i_data3.zw;
    v_tint=i_data3;
    v_light=i_data4;
    gl_Position=mul(u_viewProj,vec4(i_data0.xyz+i_data1.xyz*p.x+i_data2.xyz*p.y,1.0));
}
