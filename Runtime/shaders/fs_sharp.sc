$input v_uv
#include <bgfx_shader.sh>
// Contrast adaptive sharpening: more where the neighbours are alike, less at edges that are sharp already.
// Adapted from AMD FidelityFX CAS 1.20190610 (ffx_cas.h, CasFilter without scaling), MIT License, Copyright (c) 2017-2019 Advanced
// Micro Devices, Inc., see ThirdParty/FidelityFX-CAS/LICENSE. Changed: rewritten for shaderc, with the exact division and root.
SAMPLER2D(s_tex0,0);
uniform vec4 u_texel;
uniform vec4 u_steps; // x: 0 to 1, how sharp
#include "noisy.sh"
vec3 at(vec2 uv,float x,float y){vec3 c=texture2DLod(s_tex0,uv+vec2(x,y)*u_texel.xy,0.0).rgb;return c*c;} // The filter is for light that adds up.
void main(){
    // a b c
    // d e f
    // g h i
    vec3 a=at(v_uv,-1.0,-1.0),b=at(v_uv,0.0,-1.0),c=at(v_uv,1.0,-1.0),d=at(v_uv,-1.0,0.0),e=at(v_uv,0.0,0.0),f=at(v_uv,1.0,0.0),g=at(v_uv,-1.0,1.0),h=at(v_uv,0.0,1.0),i=at(v_uv,1.0,1.0);
    vec3 least=min(min(min(d,e),min(f,b)),h),most=max(max(max(d,e),max(f,b)),h);
    least+=min(min(min(least,a),min(c,g)),i),most+=max(max(max(most,a),max(c,g)),i); // The cross counts twice.
    vec3 amount=sqrt(saturate(min(least,2.0-most)/max(most,vec3_splat(0.00001))));
    float w=-amount.g/mix(8.0,5.0,u_steps.x);
    gl_FragColor=vec4(noisy(sqrt(saturate((b*w+d*w+f*w+h*w+e)/(1.0+4.0*w))),gl_FragCoord.xy),1.0);
}
