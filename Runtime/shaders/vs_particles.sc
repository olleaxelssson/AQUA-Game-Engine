$input a_position, i_data0, i_data1, i_data2, i_data3, i_data4
$output v_uv, v_light, v_world, v_fade
#include <bgfx_shader.sh>
// A square that faces the camera. i_data0: place and size. i_data1: color and opacity. i_data2: velocity times stretch, angle.
// i_data4.w: glow. With a width in i_data3.w it is a piece of a trail. i_data0: its start and the width there. i_data1: color and opacity there.
// i_data2: the way there, and the opacity at the end. i_data3: the end and the width there. i_data4: the way there.
uniform vec4 u_eyeRough;   // xyz eye
uniform vec4 u_tintMetal;  // rgb light of the sky
uniform vec4 u_sunColor;   // rgb light of the sun
SAMPLER2D(s_depth,1);
uniform vec4 u_shadowInfo; // These as in lit.sh.
uniform vec4 u_cascade;
uniform vec4 u_camForward;
uniform mat4 u_cascadeVP[3];
#include "reaches.sh"
uniform vec4 u_lightCount; // The lights as in lit.sh. They have no shadows here.
uniform vec4 u_lightPos[16];
uniform vec4 u_lightDir[16];
uniform vec4 u_lightColor[16];
uniform vec4 u_lightCone[16];
void main(){
    bool trail=i_data3.w>0.0,end=trail&&a_position.y>0.0;
    vec4 at=end?i_data3:i_data0;
    vec3 world=at.xyz;
    vec3 look=normalize(world-u_eyeRough.xyz+vec3(0.0,0.0,0.00001));
    vec2 corner=a_position.xy*at.w*0.5;
    vec3 way=end?i_data4.xyz:i_data2.xyz;
    float pull=length(way);
    vec3 up=pull>0.0001?way/pull:vec3(0.0,1.0,0.0);
    vec3 side=normalize(cross(up,look)+vec3(0.00001,0.0,0.0));
    if(trail) corner.y=0.0; // Two pieces share the corners where they meet.
    else if(pull>0.0001) corner.y+=a_position.y*0.5*pull; // A streak along its way.
    else{
        up=cross(look,side);
        float s=sin(i_data2.w),c=cos(i_data2.w);
        corner=vec2(corner.x*c-corner.y*s,corner.x*s+corner.y*c);
    }
    v_world=world+side*corner.x+up*corner.y;
    float reaches=0.0; // Of the sun, at four places in this quarter: large smoke gets soft shadows.
    for(int k=0;k<4;k++) reaches+=0.25*sunReaches(mix(world,v_world,0.15+0.22*float(k)));
    vec3 light=u_tintMetal.rgb+u_sunColor.rgb*reaches;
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
    v_fade=at.w*(i_data4.w>0.0?-0.35:0.35); // Meters in front of a surface where it shows in full. Below 0: it glows.
    v_uv=vec2(a_position.x*0.5+0.5,trail?0.5:a_position.y*0.5+0.5);
    v_light=vec4(i_data1.rgb*(i_data4.w>0.0?vec3_splat(i_data4.w):light),end?i_data2.w:i_data1.a);
    gl_Position=mul(u_viewProj,vec4(v_world,1.0));
}
