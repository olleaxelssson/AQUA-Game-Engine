$input a_position, a_texcoord0, a_indices, a_weight
$output v_col0, v_col1, v_uv
#include <bgfx_shader.sh>
#include "skin.sh"
#include "moving.sh"
uniform vec4 u_bonesWas[384];
vec4 rowWas(vec4 joints,vec4 weights,int row){
    return u_bonesWas[int(joints.x)*3+row]*weights.x+u_bonesWas[int(joints.y)*3+row]*weights.y
          +u_bonesWas[int(joints.z)*3+row]*weights.z+u_bonesWas[int(joints.w)*3+row]*weights.w;
}
void main(){
    vec4 at=vec4(a_position,1.0);
    v_col0=mul(u_model[0],vec4(dot(boneRow(a_indices,a_weight,0),at),dot(boneRow(a_indices,a_weight,1),at),dot(boneRow(a_indices,a_weight,2),at),1.0));
    v_col1=mul(u_before,mul(u_was,vec4(dot(rowWas(a_indices,a_weight,0),at),dot(rowWas(a_indices,a_weight,1),at),dot(rowWas(a_indices,a_weight,2),at),1.0)));
    gl_Position=nearer(v_col0);
    v_uv=a_texcoord0;
    v_col0=mul(u_now,v_col0);
}
