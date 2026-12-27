$input v_uv
#include <bgfx_shader.sh>
// One pixel: the brightness that the eye is used to. It follows the mean of the picture.
SAMPLER2D(s_tex0,0);
SAMPLER2D(s_tex1,1); // The same pixel of the frame before.
uniform vec4 u_adapt; // x the part of the way in this frame
void main(){
    // The mean of the middle: the darkest tenth and the brightest twentieth, such as a lamp or the sun, do not count.
    // From Lumos, LuminanceAverage.comp, MIT, Copyright (c) 2017 Joseph Morton. See Docs/Borrowed-code.md.
    // Changed: 256 looks and 64 steps in one pixel, not a compute shader. Black counts.
    float bins[64];
    for(int b=0;b<64;b++) bins[b]=0.0;
    for(int y=0;y<16;y++)for(int x=0;x<16;x++){
        vec3 c=texture2DLod(s_tex0,(vec2(float(x),float(y))+0.5)/16.0,0.0).rgb;
        float at=(log(clamp(dot(c,vec3(0.2126,0.7152,0.0722)),0.0005,1000.0))+7.6009)/14.5087*63.0,low=min(floor(at),62.0); // From log(0.0005) to log(1000).
        bins[int(low)]+=1.0-at+low;
        bins[int(low)+1]+=at-low;
    }
    float lo=256.0*0.10,hi=256.0*0.95,been=0.0,sum=0.0,weight=0.0;
    for(int b=0;b<64;b++){
        float c=bins[b],take=clamp(min(been+c,hi)-max(been,lo),0.0,c);
        sum+=take*float(b);
        weight+=take;
        been+=c;
    }
    gl_FragColor=vec4_splat(mix(texture2DLod(s_tex1,vec2(0.5,0.5),0.0).r,exp(sum/weight/63.0*14.5087-7.6009),u_adapt.x));
}
