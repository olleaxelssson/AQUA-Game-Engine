#include "impostor.sh"
struct Far { vec4 base; vec4 normal; vec4 surface; vec4 emission; vec3 at; };
vec2 frameUv(vec2 cell,vec2 q){return (cell+0.5+clamp(q,-1.0,1.0)*vec2(1.0,u_atlas.z)*0.5*u_atlas.y)/u_atlas.x;}
void addFrame(inout Far s,vec2 cell,float weight,vec3 p,vec3 ray,float lod,bool singleFrame){
    vec3 f=octDir(cell/(u_atlas.x-1.0));
    vec3 r=rightOf(f);
    vec3 u=cross(f,r);
    float along=min(dot(ray,f),-0.2);
    vec3 q=p-ray*(dot(p,f)/along);
    vec2 uv=frameUv(cell,vec2(dot(q,r),dot(q,u)));
    float cover=texture2DLod(s_base,uv,lod).a;
    // Below the depth-correction threshold q stays fixed, so the
    // second lookup has the same alpha. No other frame can fill the gap.
    if(singleFrame && cover<=0.02) discard;
#ifdef COVER_ONLY
    // Zero coverage leaves q unchanged. The second sample would contribute
    // zero to both accumulated coverage and position in the depth pass.
    if(cover==0.0) return;
#endif
    if(cover>0.02) q+=ray*((texture2DLod(s_normal,uv,lod).a/cover*2.0-1.0)/along);
    vec2 xy=vec2(dot(q,r),dot(q,u));
    if(max(abs(xy.x),abs(xy.y))>1.0) return;
    uv=frameUv(cell,xy);
    vec4 base=texture2DLod(s_base,uv,lod);
    s.base+=base*weight;
    s.at+=q*base.a*weight;
#ifndef COVER_ONLY
    s.normal+=texture2DLod(s_normal,uv,lod)*weight;
    // The alpha of a stored map is the coverage. One white pixel stands in for a map of an object without such a texture.
    vec4 surface=texture2DLod(s_surface,uv,lod),emission=texture2DLod(s_emission,uv,lod);
    s.surface+=surface*(base.a/max(surface.a,0.001))*weight;
    s.emission+=emission*(base.a/max(emission.a,0.001))*weight;
#endif
}
// Values are stored times their coverage, so empty pixels do not darken the edges.
// gone: leave this pixel out. After the derivatives, as only Direct3D has them after a discard.
Far impostor(vec4 grid,vec3 p,vec3 toward,bool gone){
    Far s;
    s.base=s.normal=s.surface=s.emission=vec4_splat(0.0);
    s.at=vec3_splat(0.0);
    vec3 dx=dFdx(p),dy=dFdy(p);
    // The empty border of a picture is wide enough for two mipmap steps.
    float lod=clamp(0.5*log2(max(max(dot(dx,dx),dot(dy,dy))*u_atlas.w*u_atlas.w,0.0001)),0.0,2.0);
    if(gone) discard;
    vec3 ray=normalize(toward);
    vec2 cell=floor(grid.xy+0.5);
    vec2 k=grid.zw;
    vec3 share=vec3(min(1.0-k.x,1.0-k.y),abs(k.x-k.y),min(k.x,k.y));
    vec2 side=k.x>k.y?vec2(1.0,0.0):vec2(0.0,1.0);
    if(lod>0.7) // Under about 45 pixels wide, the nearest picture alone looks the same and costs a third.
        addFrame(s,cell+(share.x>=max(share.y,share.z)?vec2_splat(0.0):share.y>=share.z?side:vec2_splat(1.0)),1.0,p,ray,lod,true);
    else {
        addFrame(s,cell,share.x,p,ray,lod,false);
#ifdef COVER_ONLY
        // Remaining samples are at most opaque. Leave room for rounding.
        if(s.base.a+share.y+share.z<0.499) discard;
#endif
        addFrame(s,cell+side,share.y,p,ray,lod,false);
#ifdef COVER_ONLY
        if(s.base.a+share.z<0.499) discard;
#endif
        addFrame(s,cell+vec2(1.0,1.0),share.z,p,ray,lod,false);
    }
    if(s.base.a<0.5) discard;
    float scale=1.0/s.base.a;
    s.base*=scale;
    s.normal*=scale;
    s.surface*=scale;
    s.emission*=scale;
    s.at*=scale;
    return s;
}
vec3 inWorld(vec3 p,vec4 a,vec4 b,vec4 c){
    vec3 o=u_impostor.xyz+p*u_impostor.w;
    return a.xyz*o.x+b.xyz*o.y+c.xyz*o.z+vec3(a.w,b.w,c.w);
}
vec3 farWorld(Far s,vec4 a,vec4 b,vec4 c){return inWorld(s.at,a,b,c);}
vec4 farClip(vec3 p,vec4 a,vec4 b,vec4 c){return mul(u_viewProj,vec4(inWorld(p,a,b,c),1.0));}
// The real depth, so the ground cuts a half buried rock where it cuts the mesh.
float farDepth(vec3 world){
    vec4 q=mul(u_viewProj,vec4(world,1.0));
    float z=q.z/q.w;
    return mix(z,z*0.5+0.5,u_shadowInfo.y);
}
