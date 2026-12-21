$input v_world
#include <bgfx_shader.sh>
SAMPLER2D(s_env,0);
vec2 equirect(vec3 d){return vec2(atan2(d.z,d.x)*0.1591549+0.5,acos(clamp(d.y,-1.0,1.0))*0.3183099);}
void main(){gl_FragColor=vec4(texture2DLod(s_env,equirect(normalize(v_world)),0.0).rgb,1.0);}
