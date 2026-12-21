$input v_world, v_norm, v_uv, v_light, v_tangent
#include <bgfx_shader.sh>
SAMPLER2D(s_base,0);
SAMPLER2D(s_depth,1);
SAMPLER2D(s_normal,2);
SAMPLER2D(s_surface,3);
SAMPLER2D(s_occlusion,4);
SAMPLER2D(s_emission,5);
uniform vec4 u_tintMetal;
uniform vec4 u_eyeRough;
uniform vec4 u_sunPower;
uniform vec4 u_bulbPower;
uniform vec4 u_bulbColor;
uniform vec4 u_shadowInfo;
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
    vec3 q=v_light.xyz/v_light.w;
    vec2 uv=vec2(q.x,q.y*u_shadowInfo.x)*0.5+0.5;
    float z=mix(q.z,0.5*q.z+0.5,u_shadowInfo.y);
    float vis=1.0;
    if(u_shadowInfo.z>0.0 && max(abs(q.x),abs(q.y))<1.0 && z>0.0 && z<1.0){
        float bias=0.0006+0.002*(1.0-saturate(dot(n,l)));
        for(int i=-1;i<=1;i++)for(int j=-1;j<=1;j++){
            float depth=texture2D(s_depth,uv+vec2(float(i),float(j))*u_shadowInfo.w).r;
            vis-=step(depth+bias,z)/9.0;
        }
    }
    vec3 delta=u_bulbPower.xyz-v_world;
    vec3 rgb=base*0.095*ao+brdf(n,v,l,base,metal,rough)*u_sunPower.w*vis;
    rgb+=brdf(n,v,normalize(delta),base,metal,rough)*u_bulbColor.rgb*u_bulbPower.w/max(dot(delta,delta),0.25);
    rgb+=pow(texture2D(s_emission,v_uv).rgb,vec3_splat(2.2))*u_emissive.rgb;
    rgb=max(rgb,vec3_splat(0.0));
    if(u_maps.z>0.0)
        gl_FragColor=vec4(rgb,1.0); // Linear HDR for the post-processing chain.
    else
        gl_FragColor=vec4(pow(rgb/(rgb+1.0),vec3_splat(1.0/2.2)),1.0);
}
