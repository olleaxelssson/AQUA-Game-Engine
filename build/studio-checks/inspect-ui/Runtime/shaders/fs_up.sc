$input v_uv
#include <bgfx_shader.sh>
// Tent upsample of the smaller level (s_tex0) added to the same-size downsample level (s_tex1).
SAMPLER2D(s_tex0,0);
SAMPLER2D(s_tex1,1);
uniform vec4 u_texel;
void main(){
    vec2 t=u_texel.xy;
    vec3 c=texture2D(s_tex0,v_uv).rgb*4.0;
    c+=(texture2D(s_tex0,v_uv+vec2(t.x,0.0)).rgb+texture2D(s_tex0,v_uv-vec2(t.x,0.0)).rgb
       +texture2D(s_tex0,v_uv+vec2(0.0,t.y)).rgb+texture2D(s_tex0,v_uv-vec2(0.0,t.y)).rgb)*2.0;
    c+=texture2D(s_tex0,v_uv+t).rgb+texture2D(s_tex0,v_uv-t).rgb
      +texture2D(s_tex0,v_uv+vec2(t.x,-t.y)).rgb+texture2D(s_tex0,v_uv+vec2(-t.x,t.y)).rgb;
    gl_FragColor=vec4(c/16.0+texture2D(s_tex1,v_uv).rgb,1.0);
}
