$input v_world, v_norm, v_uv, v_tangent, v_tint
#include <bgfx_shader.sh>
SAMPLER2D(s_base,0);
#include "cut.sh"
// Depth prepass and shadow of a material with holes.
void main(){
    if(cutOut(v_uv)) discard;
    gl_FragColor=vec4_splat(0.0);
}
