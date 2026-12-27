// vs_lit for many copies in one draw. i_data0 to 3 are the matrix, i_data4 the tint and roughness. i_data1.w and 2.w: see sway.sh.
#include "sway.sh"
#include "plants.sh"
#ifdef FUR
#include "fur.sh"
#endif
#ifdef SURFACE
#define OWN_CORNERS 1
#include "own.sh"
#include "own_code.sh"
#endif
void main(){
    vec3 a=i_data0.xyz,b=i_data1.xyz,c=i_data2.xyz;
    vec3 ka=cross(b,c);
    float side=dot(a,ka)<0.0?-1.0:1.0;
    v_world=sway(a*a_position.x+b*a_position.y+c*a_position.z+i_data3.xyz,i_data1.w,i_data2.w);
    v_norm=(ka*a_normal.x+cross(c,a)*a_normal.y+cross(a,b)*a_normal.z)*side;
    v_norm=normalize(v_norm);
    v_tangent=vec4(a*a_tangent.x+b*a_tangent.y+c*a_tangent.z,a_tangent.w);
    v_uv=a_texcoord0;
    v_tint=vec4(rooted(shaded(i_data4.rgb,i_data3.xz,sin(i_data3.x*127.1+i_data3.z*311.7)),v_world.y,i_data2.w),i_data4.w);
#ifdef SURFACE
    ownCorner(v_world,v_norm,v_uv);
#endif
#ifdef FUR
    v_light=vec4(a_position*vec3(length(a),length(b),length(c)),0.0);
    v_world=furCorner(v_world,v_norm);
#endif
#ifdef FADE
    v_fade=i_data0.w;
#endif
    gl_Position=mul(u_viewProj,vec4(v_world,1.0));
}
