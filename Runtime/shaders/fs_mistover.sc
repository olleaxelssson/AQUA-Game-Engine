$input v_uv
#include <bgfx_shader.sh>
// Brings the mist, which has half the size, to the picture. Only from places as far away, so that edges stay sharp.
SAMPLER2D(s_tex0,0);
SAMPLER2D(s_tex1,1); // The depth of the scene.
uniform vec4 u_texel;     // Of the mist.
uniform vec4 u_depthProj; // x homogeneous depth, z P22, w P32
float ahead(vec2 uv){
    float d=texture2DLod(s_tex1,uv,0.0).r;
    return u_depthProj.w/((u_depthProj.x>0.5?d*2.0-1.0:d)-u_depthProj.z);
}
void main(){
    vec2 p=v_uv/u_texel.xy-0.5,f=fract(p),i=floor(p);
    float mine=ahead(v_uv),all=0.0;
    vec4 sum=vec4_splat(0.0);
    for(int y=0;y<2;y++)for(int x=0;x<2;x++){
        vec2 k=vec2(float(x),float(y)),uv=(i+k+0.5)*u_texel.xy;
        vec2 w=mix(1.0-f,f,k);
        float part=(w.x*w.y+0.001)/(0.02+abs(ahead(uv)-mine)/mine);
        sum+=texture2DLod(s_tex0,uv,0.0)*part;
        all+=part;
    }
    gl_FragColor=sum/all;
}
