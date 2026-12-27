$input v_world, v_norm, v_uv, v_tangent, v_tint
#include <bgfx_shader.sh>
// The color that light has behind glass, with the picture on the glass, and how far the glass is from the light.
SAMPLER2D(s_base,0);
void main(){gl_FragColor=vec4(pow(texture2D(s_base,v_uv).rgb,vec3_splat(2.2))*v_tint.rgb,gl_FragCoord.z);}
