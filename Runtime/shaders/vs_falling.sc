$input a_position, a_texcoord0
$output v_uv, v_light
#include <bgfx_shader.sh>
// A drop of rain or a flake of snow. a_position is its place in a box that repeats around the camera.
SAMPLER2D(s_lamps,13);
uniform mat4 u_lampVP[16]; // The first looks down from above, for roofs.
uniform vec4 u_drop;       // xyz movement of the box in box widths, w snow
uniform vec4 u_fall;       // xyz meters per second, w seconds
uniform vec4 u_eyeRough;   // xyz eye, w box width
uniform vec4 u_tintMetal;  // rgb color, w opacity
uniform vec4 u_lightCount;     // The lights as in lit.sh. They have no shadows here.
uniform vec4 u_lightPos[16];
uniform vec4 u_lightDir[16];
uniform vec4 u_lightColor[16];
uniform vec4 u_lightCone[16];
uniform vec4 u_shadowInfo; // x y sign, y homogeneous depth, w maps in a row
void main(){
    vec3 away=(fract(a_position+u_drop.xyz)-0.5)*u_eyeRough.w;
    if(u_drop.w>0.5) away.xz+=0.25*sin(u_fall.w*vec2(1.3,1.7)+a_position.xy*40.0);
    vec3 world=u_eyeRough.xyz+away;
    float dist=length(away);
    vec3 look=away/max(dist,0.001);
    vec3 along=normalize(u_fall.xyz);
    vec3 side=normalize(cross(along,look)+vec3(0.0001,0.0,0.0));
    float wide=max(u_drop.w>0.5?0.012:0.004,dist*0.0011); // At least about a pixel.
    if(u_drop.w>0.5) along=cross(side,look)*wide*2.0;
    else along*=0.45;
    vec3 at=world+side*wide*(a_texcoord0.x*2.0-1.0)+along*(a_texcoord0.y-0.5);
    vec4 q=mul(u_lampVP[0],vec4(world,1.0));
    vec2 uv=vec2(q.x,q.y*u_shadowInfo.x)*0.5+0.5;
    uv=(uv+vec2(0.0,u_shadowInfo.x>0.0?u_shadowInfo.w-1.0:0.0))/u_shadowInfo.w;
    float z=mix(q.z,0.5*q.z+0.5,u_shadowInfo.y);
    bool covered=texture2DLod(s_lamps,uv,0.0).r<z;
    v_uv=a_texcoord0;
    vec3 light=u_tintMetal.rgb;
    for(int i=0;i<16;i++){
        if(float(i)>=u_lightCount.x) break;
        vec4 P=u_lightPos[i];
        vec4 D=u_lightDir[i];
        if(P.w<0.5) continue;
        vec3 delta=P.xyz-world;
        float far=length(delta);
        float att=0.25/max(far*far,0.25);
        if(D.w>0.0){float f=saturate(1.0-pow(far/D.w,4.0)); att*=f*f;}
        if(P.w>1.5) att*=saturate((dot(-delta/max(far,0.001),D.xyz)-u_lightCone[i].y)/max(u_lightCone[i].x-u_lightCone[i].y,0.0001));
        light+=u_lightColor[i].rgb*att;
    }
    v_light=vec4(light,u_tintMetal.w*smoothstep(0.4,1.5,dist)*(1.0-smoothstep(0.35,0.5,dist/u_eyeRough.w)));
    gl_Position=covered?vec4(2.0,2.0,2.0,1.0):mul(u_viewProj,vec4(at,1.0));
}
