$input a_position, i_data0, i_data1, i_data2, i_data3, i_data4
$output v_world, v_tint, v_col0, v_col1, v_col2, v_light, v_tangent, v_grid
#include <bgfx_shader.sh>
uniform vec4 u_tintMetal;
uniform vec4 u_eyeRough;
void main(){
    vec3 x=i_data0.xyz, y=i_data1.xyz, z=i_data2.xyz;
    v_world=vec3(i_data0.w,i_data1.w,i_data2.w);
    mat4 model=mtxFromCols(vec4(x,0.0),vec4(y,0.0),vec4(z,0.0),vec4(v_world,1.0));
    gl_Position=mul(u_viewProj,mul(model,vec4(a_position,1.0)));
    // Reciprocal basis also handles shear from scaled parents.
    float det=dot(x,cross(y,z));
    float inv=det==0.0?0.0:1.0/det;
    v_col0=vec4(cross(y,z)*inv,max(length(x),0.001));
    v_col1=vec4(cross(z,x)*inv,max(length(y),0.001));
    v_col2=vec4(cross(x,y)*inv,i_data4.x);
    v_light=i_data3;
    v_grid=i_data4;
    v_tangent=vec4(normalize(x),1.0);
    v_tint=vec4(u_tintMetal.rgb,u_eyeRough.w);
}
