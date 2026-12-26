$input v_uv
#include <bgfx_shader.sh>
// 4x4 box blur for the half-resolution AO. Bilinear taps at texel corners average 16 texels in 4 samples. r is the AO and g the
// distance, and b the short shadows of the sun, which go out in a as light: taps on something nearer or farther away do not count, so that the dark does not run over an edge.
SAMPLER2D(s_tex0,0);
uniform vec4 u_texel;
void main(){
    vec2 t=u_texel.xy;
    vec3 middle=texture2D(s_tex0,v_uv).rgb;
    vec3 sum=vec3(middle.r,1.0,middle.b)*0.001;
    for(int i=0;i<4;i++){
        vec3 tap=texture2D(s_tex0,v_uv+t*vec2(i==1||i==3?1.0:-1.0,i>1?1.0:-1.0)).rgb;
        sum+=vec3(tap.r,1.0,tap.b)*saturate(1.0-abs(tap.g-middle.g)/(0.1+0.05*middle.g));
    }
    gl_FragColor=vec4(vec3_splat(sum.x/sum.y),1.0-sum.z/sum.y);
}
