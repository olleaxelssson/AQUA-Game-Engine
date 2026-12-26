// Whether the sun reaches a place in the air, for mist and particles.
float sunReaches(vec3 p){
    float depth=dot(p-u_eyeRough.xyz,u_camForward.xyz);
    if(u_cascade.w<0.5||depth>=u_cascade.z) return 1.0;
    int c=depth<u_cascade.x?0:(depth<u_cascade.y?1:2);
    vec4 q=mul(u_cascadeVP[c],vec4(p,1.0));
    vec2 uv=vec2(q.x,q.y*u_shadowInfo.x)*0.5+0.5;
    return step(mix(q.z,0.5*q.z+0.5,u_shadowInfo.y),texture2DLod(s_depth,vec2((uv.x+float(c))/3.0,uv.y),0.0).r+0.001);
}
