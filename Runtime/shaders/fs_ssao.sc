$input v_uv
#include <bgfx_shader.sh>
// Screen-space ambient occlusion from the depth buffer (normal-oriented hemisphere, after Crytek and
// McGuire's alchemy AO). View-space positions are rebuilt from depth, and normals from their neighbours.
SAMPLER2D(s_tex0,0);
uniform vec4 u_depthProj; // x 1/P00, y 1/P11, z P22, w P32 (view z = w / (ndc z - z))
uniform vec4 u_steps; // x looks around, yz meters where the effect ends
uniform vec4 u_ssao; // x radius in meters, y strength, z homogeneous depth, w y sign of uv to ndc
uniform vec4 u_contact; // xyz to the sun, w strength
vec3 viewPos(vec2 uv){
    float d=texture2D(s_tex0,uv).r;
    float ndc=u_ssao.z>0.0?d*2.0-1.0:d;
    float z=u_depthProj.w/(ndc-u_depthProj.z);
    vec2 xy=vec2(uv.x*2.0-1.0,(uv.y*2.0-1.0)*u_ssao.w);
    return vec3(xy*u_depthProj.xy*z,z);
}
vec2 screenPos(vec3 at){
    vec2 ndc=at.xy/(at.z*u_depthProj.xy);
    return vec2(ndc.x*0.5+0.5,ndc.y*u_ssao.w*0.5+0.5);
}
// A short way to the sun: is something in it? The shadow maps have no room for a thing this small. Where the depth is over 25 cm in
// front of the way, light can pass behind the thing, and one as thick as that is in the shadow maps.
float contact(vec3 p,vec3 n,float noise){
    if(u_contact.w<=0.0||dot(n,u_contact.xyz)<=0.0) return 0.0;
    float reach=clamp(p.z*0.1,0.2,0.8),dark=0.0;
    vec3 from=p+n*(0.002+p.z*0.002);
    for(int i=0;i<16;i++){
        float f=(float(i)+noise)/16.0;
        vec3 s=from+u_contact.xyz*(f*reach);
        vec2 uv=screenPos(s);
        if(s.z<=0.0||uv.x<0.0||uv.x>1.0||uv.y<0.0||uv.y>1.0) break;
        float before=s.z-viewPos(uv).z;
        if(before>0.001+s.z*0.001&&before<0.25) dark=max(dark,1.0-f*f*f*f);
    }
    return dark*u_contact.w;
}
void main(){
    if(texture2D(s_tex0,v_uv).r>=1.0){gl_FragColor=vec4(1.0,60000.0,0.0,0.0);return;}
    vec3 p=viewPos(v_uv);
    // The nearer neighbour on each axis: at an edge the other one is on something else, and the normal would be wrong.
    vec2 pixel=vec2(abs(dFdx(v_uv.x)),abs(dFdy(v_uv.y)));
    vec3 right=viewPos(v_uv+vec2(pixel.x,0.0))-p, left=p-viewPos(v_uv-vec2(pixel.x,0.0));
    vec3 up=viewPos(v_uv+vec2(0.0,pixel.y))-p, down=p-viewPos(v_uv-vec2(0.0,pixel.y));
    vec3 n=normalize(cross(abs(right.z)<abs(left.z)?right:left,abs(up.z)<abs(down.z)?up:down));
    if(dot(n,p)>0.0) n=-n;
    vec3 t=normalize(abs(n.y)<0.99?cross(n,vec3(0.0,1.0,0.0)):cross(n,vec3(1.0,0.0,0.0)));
    vec3 b=cross(n,t);
    float noise=fract(52.9829189*fract(dot(gl_FragCoord.xy,vec2(0.06711056,0.00583715))));
    float occlusion=0.0;
    for(int i=0;i<20;i++){
        if(float(i)>=u_steps.x) break;
        float f=(float(i)+0.5)/u_steps.x;
        float phi=float(i)*2.39996+noise*6.283185;
        float cosTheta=1.0-f*0.9;
        float sinTheta=sqrt(1.0-cosTheta*cosTheta);
        float scale=mix(0.15,1.0,f*f)*u_ssao.x;
        vec3 s=p+(t*(cos(phi)*sinTheta)+b*(sin(phi)*sinTheta)+n*cosTheta)*scale;
        float scene=viewPos(screenPos(s)).z;
        float range=smoothstep(0.0,1.0,u_ssao.x/max(abs(p.z-scene),0.0001));
        occlusion+=(scene<s.z-0.02*u_ssao.x?1.0:0.0)*range;
    }
    // Far away the half-size depth is too coarse for the radius and shows stripes, so the effect ends there.
    float near=1.0-smoothstep(u_steps.y,u_steps.z,p.z);
    gl_FragColor=vec4(saturate(1.0-occlusion/u_steps.x*u_ssao.y*near),min(p.z,60000.0),contact(p,n,noise)*near,0.0); // The blur uses the distance.
}
