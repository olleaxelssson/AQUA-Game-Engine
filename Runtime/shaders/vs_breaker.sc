$input a_position, a_normal, a_texcoord0, a_tangent
$output v_world, v_norm, v_uv, v_tangent
#include <bgfx_shader.sh>
uniform vec4 u_spectrum;
uniform vec4 u_eyeRough;
void main(){
    v_uv=a_texcoord0;
    v_tangent=vec4(a_position,a_tangent.x);
    v_world=a_position;
    v_norm=a_normal;
    if(u_spectrum.x>0.5){
        vec3 dir=normalize(u_eyeRough.xyz-a_position);
        vec3 right=normalize(cross(vec3(0.0,1.0,0.001),dir));
        vec3 up=cross(dir,right);
        v_world+=(right*(v_uv.x-0.5)+up*(v_uv.y-0.5))*2.8;
    }
    if(u_spectrum.x<0.5){
        float z=a_position.z,t=u_spectrum.y;
        v_world.y+=a_texcoord0.y*(0.059*sin(6.7*z+t*3.0)+0.03*sin(14.7*z-t*4.2));
    }
    gl_Position=mul(u_viewProj,vec4(v_world,1.0));
}
