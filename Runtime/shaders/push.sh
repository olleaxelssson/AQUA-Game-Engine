// Plants give way to who walks through them. See Lighting::push.
uniform vec4 u_push[8]; // xyz the feet, w how far around. 0: no more of them.
vec3 pushed(vec3 world,float most){ // most: meters that this point can go.
    if(most<=0.0) return world;
    for(int i=0;i<8;i++){
        vec4 p=u_push[i];
        if(p.w<=0.0) break;
        vec2 way=world.xz-p.xz;
        float away=length(way),part=saturate(1.0-away/p.w)*(1.0-smoothstep(1.0,2.0,abs(world.y-p.y)));
        world.xz+=way/max(away,0.01)*part*most;
        world.y-=part*part*most*0.7;
    }
    return world;
}
// Where somebody walked, plants stay down and get up slowly: the way that they lie, and how much. See BendField in bend.hpp.
SAMPLER2D(s_bend,11);
uniform vec4 u_bend; // xy the middle of the picture, z on
vec2 trodden(vec3 world){
    vec2 away=abs(world.xz-u_bend.xy);
    if(u_bend.z<0.5||max(away.x,away.y)>7.5) return vec2_splat(0.0);
    vec4 t=texture2DLod(s_bend,world.xz/16.0,0.0);
    float high=abs(fract(world.y/32.0)-t.w);
    return (t.xy*2.0-1.0)*t.z*(1.0-smoothstep(1.5,2.5,min(high,1.0-high)*32.0));
}
