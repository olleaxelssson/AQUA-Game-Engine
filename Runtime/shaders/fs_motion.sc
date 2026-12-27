$input v_uv
#include <bgfx_shader.sh>
// The picture blurs along the way that it moved.
SAMPLER2D(s_tex0,0);
SAMPLER2D(s_tex1,1); // The depth of the scene.
uniform mat4 u_before,u_now;
uniform vec4 u_shadowInfo,u_steady; // u_steady x: the part of the way
#include "motion.sh"
void main(){
    vec2 way=moved(v_uv,texture2DLod(s_tex1,v_uv,0.0).r)*u_steady.x;
    way*=min(1.0,0.06/max(length(way),0.00001));
    // What stands still does not smear over what moves behind it: each place counts by its own speed, from 4 pixels on in full.
    // From MiniEngine, CameraMotionBlurPrePassCS (GetSampleData) and MotionBlurFinalPassPS, MIT, Copyright (c) Microsoft. See Docs/Borrowed-code.md.
    vec2 size=vec2(textureSize(s_tex0,0));
    vec4 sum=vec4(texture2DLod(s_tex0,v_uv,0.0).rgb,1.0);
    if(length(way*size)>0.5) for(int i=0;i<12;i++){
        vec2 uv=clamp(v_uv+way*((float(i)+0.5)/12.0-0.5),0.001,0.999);
        float speed=length(moved(uv,texture2DLod(s_tex1,uv,0.0).r)*u_steady.x*size);
        sum+=vec4(texture2DLod(s_tex0,uv,0.0).rgb,1.0)*saturate(speed/4.0);
    }
    gl_FragColor=vec4(sum.rgb/sum.a,1.0);
}
