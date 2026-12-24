// Plants bend in the wind. The place in the world gives the phase, so parts that touch stay together.
// strength: 0 for what stands still, else the part of its height that the top moves, for each meter of height. root: its foot.
uniform vec4 u_sway; // x: seconds
vec3 sway(vec3 world,float strength,float root){
    float h=max(world.y-root,0.0),phase=dot(world.xz,vec2(0.21,0.11))-u_sway.x*1.3;
    world.xz+=strength*h*h*vec2(0.75*sin(phase)+0.25*sin(phase*2.7),0.35*sin(phase*0.8+1.1));
    return world;
}
