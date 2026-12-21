$input v_uv
#include <bgfx_shader.sh>
SAMPLER2D(s_tex0,0);
uniform vec4 u_texel;
void main(){
    vec2 t=u_texel.xy;
    gl_FragColor=vec4((texture2D(s_tex0,v_uv+vec2(-t.x,-t.y)).rgb+texture2D(s_tex0,v_uv+vec2(t.x,-t.y)).rgb
                      +texture2D(s_tex0,v_uv+vec2(-t.x,t.y)).rgb+texture2D(s_tex0,v_uv+vec2(t.x,t.y)).rgb)*0.25,1.0);
}
