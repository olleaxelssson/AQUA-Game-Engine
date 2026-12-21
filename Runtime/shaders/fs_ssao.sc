$input v_uv
#include <bgfx_shader.sh>
// Screen-space ambient occlusion from the depth buffer (normal-oriented hemisphere, after Crytek and
// McGuire's alchemy AO). View-space positions are rebuilt from depth; normals from position derivatives.
SAMPLER2D(s_tex0,0);
uniform vec4 u_depthProj; // x 1/P00, y 1/P11, z P22, w P32 (view z = w / (ndc z - z))
uniform vec4 u_ssao; // x radius in meters, y strength, z homogeneous depth, w y sign of uv to ndc
vec3 viewPos(vec2 uv){
    float d=texture2D(s_tex0,uv).r;
    float ndc=u_ssao.z>0.0?d*2.0-1.0:d;
    float z=u_depthProj.w/(ndc-u_depthProj.z);
    vec2 xy=vec2(uv.x*2.0-1.0,(uv.y*2.0-1.0)*u_ssao.w);
    return vec3(xy*u_depthProj.xy*z,z);
}
void main(){
    if(texture2D(s_tex0,v_uv).r>=1.0){gl_FragColor=vec4_splat(1.0);return;}
    vec3 p=viewPos(v_uv);
    vec3 n=normalize(cross(dFdx(p),dFdy(p)));
    if(dot(n,p)>0.0) n=-n;
    vec3 t=normalize(abs(n.y)<0.99?cross(n,vec3(0.0,1.0,0.0)):cross(n,vec3(1.0,0.0,0.0)));
    vec3 b=cross(n,t);
    float noise=fract(52.9829189*fract(dot(gl_FragCoord.xy,vec2(0.06711056,0.00583715))));
    float occlusion=0.0;
    for(int i=0;i<12;i++){
        float f=(float(i)+0.5)/12.0;
        float phi=float(i)*2.39996+noise*6.283185;
        float cosTheta=1.0-f*0.9;
        float sinTheta=sqrt(1.0-cosTheta*cosTheta);
        float scale=mix(0.15,1.0,f*f)*u_ssao.x;
        vec3 s=p+(t*(cos(phi)*sinTheta)+b*(sin(phi)*sinTheta)+n*cosTheta)*scale;
        vec2 ndc=s.xy/(s.z*u_depthProj.xy);
        vec2 uv=vec2(ndc.x*0.5+0.5,ndc.y*u_ssao.w*0.5+0.5);
        float scene=viewPos(uv).z;
        float range=smoothstep(0.0,1.0,u_ssao.x/max(abs(p.z-scene),0.0001));
        occlusion+=(scene<s.z-0.02*u_ssao.x?1.0:0.0)*range;
    }
    // Far away the half-size depth is too coarse for the radius and shows stripes, so the effect ends there.
    float near=1.0-smoothstep(25.0,60.0,p.z);
    gl_FragColor=vec4_splat(saturate(1.0-occlusion/12.0*u_ssao.y*near));
}
