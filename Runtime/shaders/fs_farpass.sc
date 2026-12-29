$input v_world, v_norm, v_grid, v_tint, v_col0, v_col1, v_col2, v_fade
#include <bgfx_shader.sh>
#define COVER_ONLY 1
SAMPLER2D(s_base,0);
SAMPLER2D(s_normal,2);
uniform vec4 u_shadowInfo;
#include "impostor_sample.sh"
#include "fade.sh"
// The quad stands before the object, so the depth is never nearer than that of the quad. When the graphics card knows
// this, it can skip hidden pixels. shaderc has no word for it: these lines are for the HLSL compiler that runs after it.
// That compiler also asks for a centroid position. OpenGL ignores it, and gets the right picture without the gain.
#define HASH #
HASH define SV_DEPTH SV_DepthGreaterEqual
HASH define float4 linear centroid float4
// Depth prepass of an impostor. It leaves out the same pixels as fs_impostor.
void main(){
HASH undef float4
    Far far=impostor(v_grid,v_world,v_norm,false);
    if(fadedOut(v_fade,gl_FragCoord.xy)) discard;
    gl_FragDepth=farDepth(farWorld(far,v_col0,v_col1,v_col2));
    gl_FragColor=vec4_splat(0.0);
}
