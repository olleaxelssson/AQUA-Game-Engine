$input v_world, v_norm, v_uv, v_tangent
#include <bgfx_shader.sh>
SAMPLER2D(s_base,0);
SAMPLER2D(s_normal,2);
SAMPLER2D(s_surface,3);
SAMPLER2D(s_occlusion,4);
SAMPLER2D(s_emission,5);
#include "cut.sh"
uniform vec4 u_maps;
uniform vec4 u_frame; // xyz direction of the picture, w minus the center's place along it, both over the radius
void main(){
    if(cutOut(v_uv)) discard;
    vec3 n=normalize(v_norm);
    vec3 t=v_tangent.xyz-n*dot(n,v_tangent.xyz);
    if(dot(t,t)>1e-8){
        t=normalize(t);
        vec3 tn=texture2D(s_normal,v_uv).xyz*2.0-1.0;
        tn.xy*=u_maps.x;
        n=normalize(t*tn.x+cross(n,t)*v_tangent.w*tn.y+n*tn.z);
    }
    gl_FragData[0]=vec4(texture2D(s_base,v_uv).rgb,1.0);
    gl_FragData[1]=vec4(n*0.5+0.5,(dot(v_world,u_frame.xyz)+u_frame.w)*0.5+0.5);
    gl_FragData[2]=vec4(texture2D(s_occlusion,v_uv).r,texture2D(s_surface,v_uv).gb,1.0);
    gl_FragData[3]=vec4(texture2D(s_emission,v_uv).rgb,1.0);
}
