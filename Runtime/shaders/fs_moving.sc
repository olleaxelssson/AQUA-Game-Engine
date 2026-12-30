$input v_col0, v_col1, v_uv
#include <bgfx_shader.sh>
SAMPLER2D(s_base,0);
#include "cut.sh"
uniform vec4 u_shadowInfo;
vec2 inPicture(vec4 c){return vec2(c.x,c.y*u_shadowInfo.x)/max(c.w,0.0001)*0.5+0.5;}
void main(){
    if(cutOut(v_uv,1.0)) discard;
    gl_FragColor=vec4(inPicture(v_col0)-inPicture(v_col1),0.0,0.0);
}
