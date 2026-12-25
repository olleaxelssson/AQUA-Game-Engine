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
