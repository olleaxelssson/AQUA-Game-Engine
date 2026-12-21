$input v_world, v_norm, v_uv, v_tangent
#include <bgfx_shader.sh>
SAMPLER2D(s_base,0);
SAMPLER2D(s_depth,1);
SAMPLER2D(s_normal,2);
SAMPLER2D(s_surface,3);
SAMPLER2D(s_occlusion,4);
SAMPLER2D(s_emission,5);
SAMPLER2D(s_ao,6); // Screen-space AO, white when off.
uniform vec4 u_tintMetal;
uniform vec4 u_eyeRough;
uniform vec4 u_sunPower;
uniform vec4 u_shadowInfo;   // x: y sign, y: homogeneous depth, w: 1 / cascade resolution
uniform vec4 u_cascade;      // xyz: far depth of each cascade, w: shadows on
uniform vec4 u_camForward;
uniform mat4 u_cascadeVP[3];
uniform vec4 u_lightCount;
uniform vec4 u_lightPos[16];   // xyz position, w type (0 directional, 1 point, 2 spot)
uniform vec4 u_lightDir[16];   // xyz direction of travel, w range (0: unlimited)
uniform vec4 u_lightColor[16]; // rgb color times intensity
uniform vec4 u_lightCone[16];  // x cos inner, y cos outer
uniform vec4 u_emissive;
uniform vec4 u_maps;

vec3 brdf(vec3 n,vec3 v,vec3 l,vec3 albedo,float metal,float rough){
    vec3 h=normalize(v+l);
    float nv=max(dot(n,v),0.001);
    float nl=max(dot(n,l),0.0);
    float nh=max(dot(n,h),0.0);
    float r=max(rough,0.08);
    float a2=r*r*r*r;
    float d=nh*nh*(a2-1.0)+1.0;
    float D=a2/(3.141593*d*d);
    float k=(r+1.0)*(r+1.0)*0.125;
    float G=nv/(nv*(1.0-k)+k)*nl/(nl*(1.0-k)+k);
    vec3 f0=mix(vec3_splat(0.04),albedo,metal);
    vec3 F=f0+(1.0-f0)*pow(1.0-saturate(dot(v,h)),5.0);
    return nl*((1.0-F)*(1.0-metal)*albedo/3.141593 + F*(D*G/max(4.0*nv*nl,0.0001)));
}
void main(){
    vec3 base=pow(texture2D(s_base,v_uv).rgb,vec3_splat(2.2))*u_tintMetal.rgb;
    vec3 orm=texture2D(s_surface,v_uv).rgb;
    float rough=u_eyeRough.w*orm.g;
    float metal=u_tintMetal.w*orm.b;
    float ao=mix(1.0,texture2D(s_occlusion,v_uv).r,u_maps.y);
    vec3 n=normalize(v_norm);
    vec3 t=v_tangent.xyz-n*dot(n,v_tangent.xyz);
    if(dot(t,t)>1e-8){
        t=normalize(t);
        vec3 b=cross(n,t)*v_tangent.w;
        vec3 tn=texture2D(s_normal,v_uv).xyz*2.0-1.0;
        tn.xy*=u_maps.x;
        n=normalize(t*tn.x+b*tn.y+n*tn.z);
    }
    vec3 v=normalize(u_eyeRough.xyz-v_world);
    vec3 l=normalize(u_sunPower.xyz);
    float vis=1.0;
    float depth=dot(v_world-u_eyeRough.xyz,u_camForward.xyz);
    if(u_cascade.w>0.0 && depth<u_cascade.z){
        int c=depth<u_cascade.x?0:(depth<u_cascade.y?1:2);
        vec4 p=mul(u_cascadeVP[c],vec4(v_world,1.0));
        vec3 q=p.xyz/p.w;
        vec2 uv=vec2(q.x,q.y*u_shadowInfo.x)*0.5+0.5;
        float z=mix(q.z,0.5*q.z+0.5,u_shadowInfo.y);
        if(max(abs(q.x),abs(q.y))<0.98 && z>0.0 && z<1.0){
            uv.x=(uv.x+float(c))/3.0;
            float bias=(0.0006+0.002*(1.0-saturate(dot(n,l))))*(1.0+float(c));
            for(int i=-1;i<=1;i++)for(int j=-1;j<=1;j++){
                vec2 o=vec2(float(i)*u_shadowInfo.w/3.0,float(j)*u_shadowInfo.w);
                vis-=step(texture2D(s_depth,uv+o).r+bias,z)/9.0;
            }
        }
    }
    vec3 rgb=base*0.095*ao*texture2D(s_ao,gl_FragCoord.xy*u_viewTexel.xy).r+brdf(n,v,l,base,metal,rough)*u_sunPower.w*vis;
    for(int i=0;i<16;i++){
        if(float(i)>=u_lightCount.x) break;
        vec4 P=u_lightPos[i];
        vec4 D=u_lightDir[i];
        vec3 L=-normalize(D.xyz);
        float att=1.0;
        if(P.w>0.5){
            vec3 delta=P.xyz-v_world;
            float d2=max(dot(delta,delta),1e-8);
            L=delta*inversesqrt(d2);
            att=1.0/max(d2,0.25);
            if(D.w>0.0){
                float f=saturate(1.0-pow(sqrt(d2)/D.w,4.0));
                att*=f*f;
            }
            if(P.w>1.5){
                vec4 K=u_lightCone[i];
                att*=saturate((dot(-L,normalize(D.xyz))-K.y)/max(K.x-K.y,0.0001));
            }
        }
        rgb+=brdf(n,v,L,base,metal,rough)*u_lightColor[i].rgb*att;
    }
    rgb+=pow(texture2D(s_emission,v_uv).rgb,vec3_splat(2.2))*u_emissive.rgb;
    rgb=max(rgb,vec3_splat(0.0));
    if(u_maps.z>0.0)
        gl_FragColor=vec4(rgb,1.0); // Linear HDR for the post-processing chain.
    else
        gl_FragColor=vec4(pow(rgb/(rgb+1.0),vec3_splat(1.0/2.2)),1.0);
}
