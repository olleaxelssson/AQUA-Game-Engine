// How far this place of the scene went in the picture since the one before, from the move of the camera alone.
vec2 inPicture(vec4 c){return vec2(c.x,c.y*u_shadowInfo.x)/max(c.w,0.0001)*0.5+0.5;}
vec2 moved(vec2 uv,float depth){
    vec4 p=mul(u_invViewProj,vec4(uv.x*2.0-1.0,(uv.y*2.0-1.0)*u_shadowInfo.x,u_shadowInfo.y>0.5?depth*2.0-1.0:depth,1.0));
    vec4 world=vec4(p.xyz/p.w,1.0),was=mul(u_before,world);
    return was.w<=0.0?vec2_splat(0.0):inPicture(mul(u_now,world))-inPicture(was);
}
