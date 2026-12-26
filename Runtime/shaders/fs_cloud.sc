$input v_uv
#include <bgfx_shader.sh>
// One step of the particles that the graphics card moves: a pixel for each, 512 in a row. The same rules as Emitter::step.
SAMPLER2D(s_tex0,0);    // xyz place, w age
SAMPLER2D(s_tex1,1);    // xyz meters per second, w its own number from 0 to 1
SAMPLER2D(s_visible,2); // The depth of the scene.
uniform vec4 u_cloud[8]; // See Lighting::Data::moveClouds.
uniform vec4 u_shadowInfo,u_eyeRough;
#include "chance.sh"
vec3 seenAt(vec2 uv){
    float d=texture2DLod(s_visible,uv,0.0).r;
    vec4 p=mul(u_invViewProj,vec4(uv.x*2.0-1.0,(uv.y*2.0-1.0)*u_shadowInfo.x,u_shadowInfo.y>0.5?d*2.0-1.0:d,1.0));
    return p.xyz/p.w;
}
vec3 turned(vec3 v,vec3 axis,float angle){
    float c=cos(angle),s=sin(angle);
    return v*c+cross(axis,v)*s+axis*dot(axis,v)*(1.0-c);
}
void main(){
    ivec2 at=ivec2(gl_FragCoord.xy);
    float i=float(at.y)*512.0+float(at.x),dt=u_cloud[0].x,most=u_cloud[0].w,k=i-u_cloud[0].y;
    vec4 P=texelFetch(s_tex0,at,0),V=texelFetch(s_tex1,at,0);
    if(u_cloud[7].w>0.5) P=vec4(0.0,0.0,0.0,1e9),V=vec4_splat(0.0);
    if(k<-0.5) k+=most;
    vec3 middle=u_cloud[7].xyz,up=u_cloud[5].xyz;
    if(i<most-0.5&&k<u_cloud[0].z-0.5){ // A new one. Of many in one step, the first ones are older.
        float seed=u_cloud[2].w;
        float rise=1.0-chance(i,seed)*(1.0-u_cloud[3].w),side=sqrt(max(0.0,1.0-rise*rise)),a=chance(i,seed+1.0)*6.2831853,b=chance(i,seed+2.0)*6.2831853,r=u_cloud[4].w*sqrt(chance(i,seed+3.0));
        V.w=chance(i,seed+4.0);
        V.xyz=(u_cloud[4].xyz*side*cos(a)+up*rise+u_cloud[6].xyz*side*sin(a))*u_cloud[3].z*some(V.w,1.0,u_cloud[3].y);
        P.w=u_cloud[1].x*(1.0-(k+1.0)/u_cloud[0].z);
        P.xyz=middle+u_cloud[4].xyz*r*cos(b)+u_cloud[6].xyz*r*sin(b)+V.xyz*P.w;
    }else if(P.w<1e8){
        P.w+=dt;
        V.xyz=(V.xyz-vec3(0.0,u_cloud[1].y*dt,0.0)-u_cloud[2].xyz)*exp(-u_cloud[1].z*dt)+u_cloud[2].xyz;
        if(abs(u_cloud[1].w)>0.0) V.xyz=turned(V.xyz,up,u_cloud[1].w*dt),P.xyz=middle+turned(P.xyz-middle,up,u_cloud[1].w*dt);
        P.xyz+=V.xyz*dt;
        if(u_cloud[6].w>0.5){ // Only what the picture shows can stop it.
            vec4 q=mul(u_viewProj,vec4(P.xyz,1.0));
            vec2 uv=vec2(q.x,q.y*u_shadowInfo.x)/max(q.w,0.0001)*0.5+0.5;
            if(q.w>0.0&&min(uv.x,uv.y)>0.0&&max(uv.x,uv.y)<1.0&&texture2DLod(s_visible,uv,0.0).r<0.99999){
                vec3 S=seenAt(uv);
                float behind=q.w-mul(u_viewProj,vec4(S,1.0)).w;
                if(behind>0.0&&behind<0.5+length(V.xyz)*dt*2.0){
                    vec3 n=normalize(cross(seenAt(uv+vec2(u_shadowInfo.z,0.0))-S,seenAt(uv+vec2(0.0,u_shadowInfo.w))-S));
                    if(dot(n,S-u_eyeRough.xyz)>0.0) n=-n;
                    float into=dot(V.xyz,n);
                    P.xyz-=n*(min(dot(P.xyz-S,n),0.0)-0.01);
                    if(into<0.0) V.xyz=(V.xyz-n*into)*(into<-0.5?0.8:exp(-6.0*dt))-n*(into<-0.5?into*u_cloud[5].w:0.0);
                }
            }
        }
        if(P.w>=max(0.01,u_cloud[3].x*some(V.w,2.0,u_cloud[3].y))) P.w=1e9;
    }
    gl_FragData[0]=P;
    gl_FragData[1]=V;
}
