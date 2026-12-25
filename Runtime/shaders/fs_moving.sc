$input v_col0, v_col1
#include <bgfx_shader.sh>
uniform vec4 u_shadowInfo;
vec2 inPicture(vec4 c){return vec2(c.x,c.y*u_shadowInfo.x)/max(c.w,0.0001)*0.5+0.5;}
void main(){gl_FragColor=vec4(inPicture(v_col0)-inPicture(v_col1),0.0,0.0);}
