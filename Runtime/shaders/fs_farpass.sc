$input v_world, v_norm, v_grid, v_tint, v_col0, v_col1, v_col2, v_fade
#include <bgfx_shader.sh>
#define COVER_ONLY 1
SAMPLER2D(s_base,0);
SAMPLER2D(s_normal,2);
uniform vec4 u_shadowInfo;
#include "impostor_sample.sh"
#include "fade.sh"
// Depth prepass of an impostor. It leaves out the same pixels as fs_impostor.
void main(){
    Far far=impostor(v_grid,v_world,v_norm,false);
    if(fadedOut(v_fade,gl_FragCoord.xy)) discard;
    gl_FragDepth=farDepth(farWorld(far,v_col0,v_col1,v_col2));
    gl_FragColor=vec4_splat(0.0);
}
