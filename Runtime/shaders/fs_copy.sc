$input v_uv
#include <bgfx_shader.sh>
// The finished depth in a texture that can be read while the depth buffer itself is in use.
SAMPLER2D(s_tex0,0);
void main(){gl_FragColor=vec4_splat(texture2DLod(s_tex0,v_uv,0.0).r);}
