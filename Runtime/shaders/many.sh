// vs_lit for many copies in one draw. i_data0 to 3 are the matrix, i_data4 the tint and roughness. i_data1.w and 2.w: see sway.sh.
#include "sway.sh"
void main(){
    vec3 a=i_data0.xyz,b=i_data1.xyz,c=i_data2.xyz;
    vec3 ka=cross(b,c);
    float side=dot(a,ka)<0.0?-1.0:1.0;
    v_world=sway(a*a_position.x+b*a_position.y+c*a_position.z+i_data3.xyz,i_data1.w,i_data2.w);
    v_norm=(ka*a_normal.x+cross(c,a)*a_normal.y+cross(a,b)*a_normal.z)*side;
    v_norm=normalize(v_norm);
    v_tangent=vec4(a*a_tangent.x+b*a_tangent.y+c*a_tangent.z,a_tangent.w);
    v_uv=a_texcoord0;
    v_tint=i_data4;
#ifdef FADE
    v_fade=i_data0.w;
#endif
    gl_Position=mul(u_viewProj,vec4(v_world,1.0));
}
