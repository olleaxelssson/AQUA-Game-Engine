$input v_uv
#include <bgfx_shader.sh>
// A picture as it is, times a color.
SAMPLER2D(s_tex0,0);
uniform vec4 u_tintMetal;
void main(){gl_FragColor=vec4(texture2DLod(s_tex0,v_uv,0.0).rgb*u_tintMetal.rgb,1.0);}
