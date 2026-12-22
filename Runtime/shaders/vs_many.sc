$input a_position, a_normal, a_texcoord0, a_tangent, i_data0, i_data1, i_data2, i_data3, i_data4
$output v_world, v_norm, v_uv, v_tangent, v_tint
#include <bgfx_shader.sh>
// vs_lit for many copies in one draw. i_data0 to 3 are the matrix, i_data4 the tint and roughness.
void main(){
    vec3 a=i_data0.xyz,b=i_data1.xyz,c=i_data2.xyz;
    vec3 ka=cross(b,c);
    float side=dot(a,ka)<0.0?-1.0:1.0;
    v_world=a*a_position.x+b*a_position.y+c*a_position.z+i_data3.xyz;
    v_norm=(ka*a_normal.x+cross(c,a)*a_normal.y+cross(a,b)*a_normal.z)*side;
    v_norm=normalize(v_norm);
    v_tangent=vec4(a*a_tangent.x+b*a_tangent.y+c*a_tangent.z,a_tangent.w);
    v_uv=a_texcoord0;
    v_tint=i_data4;
    gl_Position=mul(u_viewProj,vec4(v_world,1.0));
}
