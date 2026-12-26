$input a_position
$output v_uv, v_light, v_world, v_fade
#include <bgfx_shader.sh>
// As vs_particles, for the particles of fs_cloud. a_position: the corner, and the number of the particle.
SAMPLER2D(s_tex0,2);
SAMPLER2D(s_tex1,3);
uniform vec4 u_cloudLook[4]; // rgb and opacity at the start and at the end. Size, growth, how much they vary, life. Stretch, turn, glow.
#include "dots.sh"
#include "chance.sh"
void main(){
    int i=int(a_position.z+0.5);
    ivec2 texel=ivec2(i%512,i/512);
    vec4 P=texelFetch(s_tex0,texel,0),V=texelFetch(s_tex1,texel,0),shape=u_cloudLook[2];
    v_world=P.xyz;v_uv=vec2_splat(0.0);v_light=vec4_splat(0.0);v_fade=0.0;
    gl_Position=vec4(2.0,2.0,2.0,1.0);
    if(P.w<1e8){
    float t=saturate(P.w/max(0.01,shape.w*some(V.w,2.0,shape.z))),size=shape.x*some(V.w,3.0,shape.z)*mix(1.0,shape.y,t);
    vec4 color=mix(u_cloudLook[0],u_cloudLook[1],t);
    vec3 look=normalize(P.xyz-u_eyeRough.xyz+vec3(0.0,0.0,0.00001)),way=V.xyz*u_cloudLook[3].x;
    vec2 corner=a_position.xy*size*0.5;
    float pull=length(way);
    vec3 up=pull>0.0001?way/pull:vec3(0.0,1.0,0.0),side=normalize(cross(up,look)+vec3(0.00001,0.0,0.0));
    if(pull>0.0001) corner.y+=a_position.y*0.5*pull;
    else{
        up=cross(look,side);
        float a=chance(V.w*977.0,4.0)*6.2831853+u_cloudLook[3].y*some(V.w,5.0,shape.z)*P.w,s=sin(a),c=cos(a);
        corner=vec2(corner.x*c-corner.y*s,corner.x*s+corner.y*c);
    }
    v_world=P.xyz+side*corner.x+up*corner.y;
    float glow=u_cloudLook[3].z;
    v_fade=size*(glow>0.0?-0.35:0.35);
    v_uv=a_position.xy*0.5+0.5;
    vec3 light=vec3_splat(glow);
    if(glow<=0.0) light=dotLight(P.xyz,v_world);
    v_light=vec4(color.rgb*light,color.a*min(1.0,P.w*20.0));
    gl_Position=mul(u_viewProj,vec4(v_world,1.0));
    }
}
