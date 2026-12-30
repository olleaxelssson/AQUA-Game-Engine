// Leaves out what the color picture shows less than the value Cut out of the material. Each pass must leave out the same pixels.
uniform vec4 u_cut; // x: that value, 0: everything stays. y 1: the smaller sizes of the picture cover as much as the large one
bool cutOut(vec2 uv,float solid){ // solid: v_tangent.w, see paint.sh.
    if(u_cut.x<=0.0) return false;
    vec2 size=vec2(textureSize(s_base,0)),dx=dFdx(uv)*size,dy=dFdy(uv)*size;
    // Smaller mipmaps mix leaves with the gaps between them, so thin things would go away in the distance (Golus, "Anti-aliased Alpha Test", 2017).
    float mip=0.5*log2(max(max(dot(dx,dx),dot(dy,dy)),1.0));
    return texture2D(s_base,uv).a*(1.0+0.25*mip*(1.0-u_cut.y))*(solid==0.0?1.0:abs(solid))<u_cut.x;
}
