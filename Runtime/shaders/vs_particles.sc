$input a_position, i_data0, i_data1, i_data2
$output v_uv, v_light, v_world, v_fade
#include <bgfx_shader.sh>
// A square that faces the camera. i_data0: place and size. i_data1: color and opacity. i_data2: velocity times stretch, angle.
uniform vec4 u_eyeRough;   // xyz eye
uniform vec4 u_tintMetal;  // rgb light of the sky and the sun
uniform vec4 u_drop;       // x glow, y has a texture
uniform vec4 u_lightCount; // The lights as in lit.sh. They have no shadows here.
uniform vec4 u_lightPos[16];
uniform vec4 u_lightDir[16];
uniform vec4 u_lightColor[16];
uniform vec4 u_lightCone[16];
void main(){
    vec3 world=i_data0.xyz;
    vec3 look=normalize(world-u_eyeRough.xyz+vec3(0.0,0.0,0.00001));
    vec2 corner=a_position.xy*i_data0.w*0.5;
    float pull=length(i_data2.xyz);
    vec3 up=pull>0.0001?i_data2.xyz/pull:vec3(0.0,1.0,0.0);
    vec3 side=normalize(cross(up,look)+vec3(0.00001,0.0,0.0));
    if(pull>0.0001) corner.y+=a_position.y*0.5*pull; // A streak along its way.
    else{
        up=cross(look,side);
        float s=sin(i_data2.w),c=cos(i_data2.w);
        corner=vec2(corner.x*c-corner.y*s,corner.x*s+corner.y*c);
    }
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
    v_fade=i_data0.w*0.35; // Meters in front of a surface where it shows in full.
    v_uv=a_position.xy*0.5+0.5;
    v_light=vec4(i_data1.rgb*(u_drop.x>0.0?vec3_splat(u_drop.x):light),i_data1.a);
    v_world=world+side*corner.x+up*corner.y;
    gl_Position=mul(u_viewProj,vec4(v_world,1.0));
}
