$input v_world, v_norm, v_uv, v_tangent, v_tint, v_fade
#include <bgfx_shader.sh>
#include "fade.sh"
// Depth prepass of a mesh that comes or goes. It leaves out the same pixels as fs_litfade.
void main(){
    if(fadedOut(v_fade,gl_FragCoord.xy)) discard;
    gl_FragColor=vec4_splat(0.0);
}
