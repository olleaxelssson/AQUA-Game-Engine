$input v_world, v_norm, v_uv, v_tangent, v_tint
#include <bgfx_shader.sh>
SAMPLER2D(s_base,0);
#include "cut.sh"
#ifdef SURFACE
#include "own.sh"
#include "own_code.sh"
#endif
// Depth prepass and shadow of a material with holes.
void main(){
    if(cutOut(v_uv,v_tangent.w)) discard;
#ifdef SURFACE
    if(ownHole(v_world,normalize(v_norm),v_uv)) discard;
#endif
    gl_FragColor=vec4_splat(0.0);
}
