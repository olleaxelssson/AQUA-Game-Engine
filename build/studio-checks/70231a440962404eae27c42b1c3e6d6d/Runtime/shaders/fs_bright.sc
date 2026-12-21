$input v_uv
#include <bgfx_shader.sh>
// Bloom prefilter: 4-tap downsample, then keep only energy above the threshold (u_post.x).
SAMPLER2D(s_tex0,0);
uniform vec4 u_post;
uniform vec4 u_texel;
void main(){
    vec2 t=u_texel.xy;
    vec3 c=(texture2D(s_tex0,v_uv+vec2(-t.x,-t.y)).rgb+texture2D(s_tex0,v_uv+vec2(t.x,-t.y)).rgb
           +texture2D(s_tex0,v_uv+vec2(-t.x,t.y)).rgb+texture2D(s_tex0,v_uv+vec2(t.x,t.y)).rgb)*0.25;
    c=min(c,vec3_splat(64.0)); // Clamp fireflies from tiny specular highlights.
    float b=max(c.r,max(c.g,c.b));
    gl_FragColor=vec4(c*max(b-u_post.x,0.0)/max(b,0.0001),1.0);
}
