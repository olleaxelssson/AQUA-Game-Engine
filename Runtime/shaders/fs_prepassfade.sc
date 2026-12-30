$input v_world, v_norm, v_uv, v_tangent, v_tint, v_fade
#include <bgfx_shader.sh>
#include "fade.sh"
SAMPLER2D(s_base,0);
#include "cut.sh"
// Depth prepass of a mesh that comes or goes. It leaves out the same pixels as fs_litfade.
void main(){
    if(cutOut(v_uv,v_tangent.w)) discard;
    if(holed(v_fade,v_world,gl_FragCoord.xy)) discard;
    gl_FragColor=vec4_splat(0.0);
}
