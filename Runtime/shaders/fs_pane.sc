#include <bgfx_shader.sh>
// The color that the sun's light has behind glass, and how far the glass is from the sun.
uniform vec4 u_tintMetal;
void main(){gl_FragColor=vec4(u_tintMetal.rgb,gl_FragCoord.z);}
