$input a_position, i_data0, i_data1, i_data2, i_data3, i_data4
$output v_uv, v_light, v_world, v_fade
#include <bgfx_shader.sh>
// A square that faces the camera. i_data0: place and size. i_data1: color and opacity. i_data2: velocity times stretch, angle.
// i_data3.xyz: which picture, and how many beside and below each other. i_data4.w: glow. With a width in i_data3.w it is a piece of a trail. i_data0: its start and the width there. i_data1: color and opacity there.
// i_data2: the way there, and the opacity at the end. i_data3: the end and the width there. i_data4: the way there.
#include "dots.sh"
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
    vec3 light=dotLight(world,v_world);
    v_fade=at.w*(i_data4.w>0.0?-0.35:0.35); // Meters in front of a surface where it shows in full. Below 0: it glows.
    v_uv=vec2(a_position.x*0.5+0.5,trail?0.5:a_position.y*0.5+0.5);
    if(!trail&&i_data3.y*i_data3.z>1.0) // Its picture in the texture, from the top left. fs_particles turns y around.
        v_uv=vec2((mod(i_data3.x,i_data3.y)+v_uv.x)/i_data3.y,1.0-(floor(i_data3.x/i_data3.y)+1.0-v_uv.y)/i_data3.z);
    v_light=vec4(i_data1.rgb*(i_data4.w>0.0?vec3_splat(i_data4.w):light),end?i_data2.w:i_data1.a);
    gl_Position=mul(u_viewProj,vec4(v_world,1.0));
}
