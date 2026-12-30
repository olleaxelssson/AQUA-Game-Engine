// A thin leaf has a front on both sides: seen from behind, its normal is mirrored at the leaf. So one that points out of the crown still does.
vec3 facing(vec3 n,vec3 corner,vec3 at,vec3 toEye){
    vec3 side=cross(dFdx(at),dFdy(at));
    float long_=dot(side,side);
    if(long_<1e-20) return n;
    side*=inversesqrt(long_);
    if(dot(side,toEye)<0.0) side=-side;
    return dot(corner,side)<0.0?n-2.0*dot(n,side)*side:n;
}
