$input v_col0, v_col1, v_uv
#include <bgfx_shader.sh>
// The shape of a selected object, for fs_outline.
SAMPLER2D(s_base,0);
#include "cut.sh"
void main(){
    if(cutOut(v_uv,1.0)) discard;
    gl_FragColor=vec4_splat(1.0);
}
