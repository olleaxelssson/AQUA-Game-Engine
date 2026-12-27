$input a_position, a_indices, a_weight, a_texcoord1
#include <bgfx_shader.sh>
#include "skin.sh"
void main(){
    vec3 corner=a_position,normal=vec3_splat(0.0);
    shapeCorner(a_texcoord1,corner,normal);
    vec4 at=vec4(corner,1.0);
    gl_Position=mul(u_modelViewProj,vec4(dot(boneRow(a_indices,a_weight,0),at),dot(boneRow(a_indices,a_weight,1),at),dot(boneRow(a_indices,a_weight,2),at),1.0));
}
