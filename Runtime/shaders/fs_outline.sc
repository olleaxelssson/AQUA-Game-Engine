$input v_uv
#include <bgfx_shader.sh>
// The line around what is selected: a pixel beside the shape that has some of it up to two pixels away.
// Adapted from selection_outline.hlsl of the Lumix Engine, MIT License, Copyright (c) 2013-9001 Mikulas Florek, see ThirdParty/Lumix/LICENSE.
SAMPLER2D(s_tex0,0);
uniform vec4 u_texel;
float has(vec2 uv,float x,float y){return step(0.5,texture2DLod(s_tex0,uv+vec2(x,y)*u_texel.xy,0.0).r);}
void main(){
    if(has(v_uv,0.0,0.0)>0.0) discard;
    float near=0.0;
    for(int i=1;i<3;i++){
        float r=float(i);
        near+=has(v_uv,r,0.0)+has(v_uv,-r,0.0)+has(v_uv,0.0,r)+has(v_uv,0.0,-r);
    }
    near+=has(v_uv,1.0,1.0)+has(v_uv,-1.0,1.0)+has(v_uv,1.0,-1.0)+has(v_uv,-1.0,-1.0); // So that a slope has no gaps.
    if(near<0.5) discard;
    gl_FragColor=vec4(1.0,0.5,0.0,1.0);
}
