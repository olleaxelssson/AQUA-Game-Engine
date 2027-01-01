$input a_position
#include <bgfx_shader.sh>
// Keep the two transforms in vs_lit order for identical depth.
void main(){
    vec4 world=mul(u_model[0],vec4(a_position,1.0));
    gl_Position=mul(u_viewProj,world);
}
