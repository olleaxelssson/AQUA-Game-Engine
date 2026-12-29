$input a_position, i_data0, i_data1, i_data2, i_data3, i_data4
$output v_world, v_norm, v_grid, v_tint, v_col0, v_col1, v_col2, v_fade
#include <bgfx_shader.sh>
#include "impostor.sh"
#include "plants.sh"
uniform vec4 u_eyeRough;
// i_data0 to 3 are the object's matrix. The quad is built in the object's own space, so any scale works.
void main(){
    vec3 a=i_data0.xyz,b=i_data1.xyz,c=i_data2.xyz;
    vec3 ka=cross(b,c),kb=cross(c,a),kc=cross(a,b);
    vec3 d=u_eyeRough.xyz-i_data3.xyz;
    vec3 eye=(vec3(dot(ka,d),dot(kb,d),dot(kc,d))/dot(a,ka)-u_impostor.xyz)/u_impostor.w;
    float dist=max(length(eye),1.5);
    vec3 f=normalize(eye);
    vec3 r=rightOf(f);
    vec3 up=cross(f,r);
    float away=length(eye),full=dist/sqrt(dist*dist-1.0);
    // Only as large as the box of the object looks from here, with a border for the filter. All of the ball when a corner is too close.
    vec2 low=vec2_splat(full),high=vec2_splat(-full);
    for(int i=0;i<8;i++){
        vec3 q=u_upper.yzw*vec3(mod(float(i),2.0)*2.0-1.0,mod(floor(float(i)*0.5),2.0)*2.0-1.0,i<4?-1.0:1.0);
        float left=away-dot(q,f);
        vec2 at=vec2(dot(q,r),dot(q,up))*away/max(left,0.05);
        low=left>0.05?min(low,at-0.04):vec2_splat(-full);
        high=left>0.05?max(high,at+0.04):vec2_splat(full);
    }
    vec2 corner=mix(max(low,vec2_splat(-full)),min(high,vec2_splat(full)),a_position.xy*0.5+0.5);
    vec3 p=r*corner.x+up*corner.y;
    // The quad stands before the whole object, on the same view rays, so its own depth can hide it but never too early.
    vec3 o=u_impostor.xyz+(eye+(p-eye)*max(1.0-1.1/away,0.1))*u_impostor.w;
    vec2 g=octGrid(f)*(u_atlas.x-1.0);
    vec2 cell=min(floor(g),vec2_splat(u_atlas.x-2.0));
    v_grid=vec4(cell,g-cell);
    v_world=p;
    v_norm=p-eye;
    v_tint=vec4(shaded(i_data4.rgb,i_data3.xz,sin(i_data3.x*127.1+i_data3.z*311.7)),i_data4.w); // As in many.sh.
    v_fade=i_data0.w;
    v_col0=vec4(a,i_data3.x);
    v_col1=vec4(b,i_data3.y);
    v_col2=vec4(c,i_data3.z);
    gl_Position=mul(u_viewProj,vec4(a*o.x+b*o.y+c*o.z+i_data3.xyz,1.0));
}
