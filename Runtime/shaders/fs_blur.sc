$input v_uv
#include <bgfx_shader.sh>
// 4x4 box blur for the half-resolution AO. Bilinear taps at texel corners average 16 texels in 4 samples. r is the AO and g the
// distance: taps on something nearer or farther away do not count, so that the dark does not run over an edge.
SAMPLER2D(s_tex0,0);
uniform vec4 u_texel;
void main(){
    vec2 t=u_texel.xy;
    vec2 middle=texture2D(s_tex0,v_uv).rg;
    vec2 sum=vec2(middle.r,1.0)*0.001;
    for(int i=0;i<4;i++){
        vec2 tap=texture2D(s_tex0,v_uv+t*vec2(i==1||i==3?1.0:-1.0,i>1?1.0:-1.0)).rg;
        sum+=vec2(tap.r,1.0)*saturate(1.0-abs(tap.g-middle.g)/(0.1+0.05*middle.g));
    }
    gl_FragColor=vec4_splat(sum.x/sum.y);
}
