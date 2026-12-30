// vs_skin and vs_skinfur.
#include "skin.sh"
#include "paint.sh"
#ifdef FUR
#include "fur.sh"
#endif
uniform mat4 u_normalMtx;
uniform vec4 u_tintMetal;
uniform vec4 u_eyeRough;
#ifdef SURFACE
#define OWN_CORNERS 1
#include "own.sh"
#include "own_code.sh"
#endif
// vs_lit for a mesh that follows bones. The same as deform for a RigSkin.
void main(){
    vec4 x=boneRow(a_indices,a_weight,0),y=boneRow(a_indices,a_weight,1),z=boneRow(a_indices,a_weight,2);
    vec3 corner=a_position,normal=a_normal;
    shapeCorner(a_texcoord1,corner,normal);
    vec4 at=vec4(corner,1.0);
    vec4 world=mul(u_model[0],vec4(dot(x,at),dot(y,at),dot(z,at),1.0));
    vec3 a=cross(y.xyz,z.xyz);
    vec3 n=normalize(vec3(dot(a,normal),dot(cross(z.xyz,x.xyz),normal),dot(cross(x.xyz,y.xyz),normal))*(dot(x.xyz,a)<0.0?-1.0:1.0));
    vec3 t=normalize(vec3(dot(x.xyz,a_tangent.xyz),dot(y.xyz,a_tangent.xyz),dot(z.xyz,a_tangent.xyz)));
    v_world=world.xyz;
#ifdef FUR
    vec3 lengths=vec3(length(mul(u_model[0],vec4(1.0,0.0,0.0,0.0)).xyz),length(mul(u_model[0],vec4(0.0,1.0,0.0,0.0)).xyz),length(mul(u_model[0],vec4(0.0,0.0,1.0,0.0)).xyz));
#endif
    v_norm=mul(u_normalMtx,vec4(n,0.0)).xyz;
    v_tangent=vec4(mul(u_model[0],vec4(t,0.0)).xyz,signed_(a_tangent.w,a_color0));
    v_uv=a_texcoord0;
    v_tint=vec4(painted(u_tintMetal.rgb,a_color0),u_eyeRough.w);
#ifdef SURFACE
    v_norm=normalize(v_norm);
    ownCorner(v_world,v_norm,v_uv);
    world.xyz=v_world;
#endif
#ifdef FUR
    v_norm=normalize(v_norm);
    v_light=vec4(corner*lengths,0.0);
    v_world=world.xyz=furCorner(world.xyz,v_norm);
#endif
    gl_Position=mul(u_viewProj,world);
}
