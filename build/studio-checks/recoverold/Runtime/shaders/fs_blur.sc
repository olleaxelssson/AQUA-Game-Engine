$input v_uv
#include <bgfx_shader.sh>
// 4x4 box blur for the half-resolution AO. Bilinear taps at texel corners average 16 texels in 4 samples.
SAMPLER2D(s_tex0,0);
uniform vec4 u_texel;
void main(){
    vec2 t=u_texel.xy;
    float ao=texture2D(s_tex0,v_uv+vec2(-t.x,-t.y)).r+texture2D(s_tex0,v_uv+vec2(t.x,-t.y)).r
            +texture2D(s_tex0,v_uv+vec2(-t.x,t.y)).r+texture2D(s_tex0,v_uv+vec2(t.x,t.y)).r;
    gl_FragColor=vec4_splat(ao*0.25);
}
