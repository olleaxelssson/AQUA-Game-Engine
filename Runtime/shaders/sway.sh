// Plants bend in the wind. The place in the world gives the phase, so parts that touch stay together.
// strength: 0 for what stands still, else the part of its height that the top moves, for each meter of height. root: its foot.
#include "push.sh"
uniform vec4 u_sway; // x: seconds, y: times as far, z: how much the wind bends them to one side, w: above 0 for lively plants: 1 and the meters that the wind has gone
#include "wind.sh"
vec3 sway(vec3 world,vec3 foot,float strength,float root,out vec3 lean){
    lean=vec3(0.0,1.0,0.0);
    if(u_sway.w>0.0) return strength>0.0?lively(world,foot,strength,root,lean):world;
    float h=max(world.y-root,0.0),phase=dot(world.xz,vec2(0.21,0.11))-u_sway.x*1.3;
    world.xz+=strength*h*h*u_sway.y*vec2(0.75*sin(phase)+0.25*sin(phase*2.7),0.35*sin(phase*0.8+1.1));
    world.x-=strength*h*h*u_sway.z*(1.0+0.4*sin(dot(world.xz,vec2(0.045,0.03))+u_sway.x*0.6)); // Gusts go over the land. As windWay.
    return pushed(world,min(strength*h*h*8.0,h*0.7));
}
