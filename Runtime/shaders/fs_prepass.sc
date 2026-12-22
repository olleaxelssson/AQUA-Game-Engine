$input v_world, v_norm, v_uv, v_tangent, v_tint
#include <bgfx_shader.sh>
// Depth prepass. It shares vs_lit so the scene pass produces identical depth.
void main(){gl_FragColor=vec4_splat(0.0);}
