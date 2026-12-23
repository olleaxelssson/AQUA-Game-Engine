$input v_world, v_norm, v_uv, v_tangent, v_tint, v_fade
#include <bgfx_shader.sh>
#include "fade.sh"
// Depth prepass of a mesh that changes to its impostor. It leaves out the same pixels as fs_litfade.
void main(){
    if(fadePattern(gl_FragCoord.xy)>=v_fade) discard;
    gl_FragColor=vec4_splat(0.0);
}
