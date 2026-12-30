$input a_position, a_normal, a_texcoord0, a_tangent, a_color0, i_data0, i_data1, i_data2, i_data3, i_data4
$output v_world, v_norm, v_uv, v_tangent, v_tint
#include <bgfx_shader.sh>
#include "grass.sh"
#include "plants.sh"
#include "paint.sh"
void main(){
    vec3 a=i_data0.xyz,b=i_data1.xyz,c=i_data2.xyz;
    vec3 lean;
    v_world=grassPosition(a_position,a,b,c,i_data3.xyz,a_tangent.xy,a_texcoord0.y,lean);
    v_norm=leaned(normalize(a*a_normal.x+b*a_normal.y+c*a_normal.z),lean);
    v_tangent=vec4(normalize(a),1.0);
    v_uv=a_texcoord0;
    // Of the middle of the blade. One object is many blades, so its own place would show as squares.
    vec2 p=a_position.xz-a_tangent.xy,at=a.xz*p.x+c.xz*p.y+i_data3.xz;
    v_tint=vec4(rooted(shaded(painted(i_data4.rgb,a_color0),at,sin(at.x*9.1+2.0*sin(at.y*7.7))),v_world.y,i_data2.w),i_data4.w);
    gl_Position=mul(u_viewProj,vec4(v_world,1.0));
}
