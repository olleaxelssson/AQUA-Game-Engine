$input v_uv
#include <bgfx_shader.sh>
// Threshold in linear HDR before downsampling so subpixel highlights survive.
SAMPLER2D(s_tex0,0);
uniform vec4 u_post;
uniform vec4 u_texel;
vec3 bright(vec2 uv){
    vec3 c=max(texture2D(s_tex0,uv).rgb,vec3_splat(0.0));
    float peak=max(c.r,max(c.g,c.b));
    // Preserve hue when limiting exceptionally hot highlights.
    c*=min(1.0,64.0/max(peak,0.0001));
    float b=dot(c,vec3(0.2126,0.7152,0.0722));
    float knee=max(u_post.x*0.5,0.0001);
    float soft=clamp(b-u_post.x+knee,0.0,2.0*knee);
    float energy=max(b-u_post.x,soft*soft/(4.0*knee));
    return c*saturate(energy/max(b,0.0001));
}
void main(){
    vec2 t=u_texel.xy*0.5;
    vec3 c=bright(v_uv-t)+bright(v_uv+t)+bright(v_uv+vec2(t.x,-t.y))+bright(v_uv+vec2(-t.x,t.y));
    gl_FragColor=vec4(c*0.25,1.0);
}
