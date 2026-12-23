$input a_position, a_indices, a_weight
#include <bgfx_shader.sh>
#include "skin.sh"
void main(){
    vec4 at=vec4(a_position,1.0);
    gl_Position=mul(u_modelViewProj,vec4(dot(boneRow(a_indices,a_weight,0),at),dot(boneRow(a_indices,a_weight,1),at),dot(boneRow(a_indices,a_weight,2),at),1.0));
}
