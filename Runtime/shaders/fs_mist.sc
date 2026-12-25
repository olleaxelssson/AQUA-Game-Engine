$input v_uv
#define MIST 1
#include "lit.sh"
// The component Mist: the light that a box of mist throws to the eye (rgb), and how much of what is behind it shows (a).
uniform vec4 u_mist; // x how thick per meter, y how uneven, z how far it went, w steps
float dust(vec3 p){return 0.5*(spot(p.xz*0.45+vec2(u_mist.z,p.y*0.3))+spot(p.zy*0.6-vec2(u_mist.z*0.7,p.x*0.3)));}
float sunReaches(vec3 p){ // One look at the map: the steps make it soft.
    float depth=dot(p-u_eyeRough.xyz,u_camForward.xyz);
    if(u_cascade.w<0.5||depth>=u_cascade.z) return 1.0;
    int c=depth<u_cascade.x?0:(depth<u_cascade.y?1:2);
    vec4 q=mul(u_cascadeVP[c],vec4(p,1.0));
    vec2 uv=vec2(q.x,q.y*u_shadowInfo.x)*0.5+0.5;
    return step(mix(q.z,0.5*q.z+0.5,u_shadowInfo.y),texture2DLod(s_depth,vec2((uv.x+float(c))/3.0,uv.y),0.0).r+0.001);
}
void main(){
    float seen=texture2DLod(s_visible,v_uv,0.0).r;
    vec4 far=mul(u_invViewProj,vec4(v_uv.x*2.0-1.0,(v_uv.y*2.0-1.0)*u_shadowInfo.x,u_shadowInfo.y>0.5?seen*2.0-1.0:seen,1.0));
    vec3 eye=u_eyeRough.xyz,ray=far.xyz/far.w-eye;
    float all=length(ray);
    ray/=max(all,0.0001);
    vec3 a=mul(u_normalMtx,vec4(eye,1.0)).xyz,b=mul(u_normalMtx,vec4(ray,0.0)).xyz;
    b+=vec3_splat(0.0000001);
    vec3 one=(-0.5-a)/b,two=(0.5-a)/b,low=min(one,two),high=max(one,two);
    float from=max(max(low.x,max(low.y,low.z)),0.0),to=min(min(high.x,min(high.y,high.z)),all);
    if(to<=from) discard;
    float size=(to-from)/u_mist.w,noise=fract(52.9829189*fract(dot(gl_FragCoord.xy,vec2(0.06711056,0.00583715))));
    vec3 l=normalize(u_sunPower.xyz),sky=max(irradiance(vec3(0.0,1.0,0.0)),vec3_splat(0.0))*u_env.x,unused=vec3_splat(0.0);
    inRoom(eye+ray*(from+to)*0.5,vec3(0.0,1.0,0.0),vec3(0.0,1.0,0.0),1.0,sky,unused);
    float toSun=0.5+0.5*dot(ray,l);
    vec3 sun=u_sunColor.rgb*(0.08+0.24*toSun*toSun*toSun*toSun),sum=vec3_splat(0.0);
    float left=1.0;
    for(int i=0;i<48;i++){
        if(float(i)>=u_mist.w) break;
        vec3 p=eye+ray*(from+size*(float(i)+noise));
        vec3 q=0.5-abs(mul(u_normalMtx,vec4(p,1.0)).xyz);
        float thick=u_mist.x*smoothstep(0.0,0.12,min(q.x,min(q.y,q.z)));
        thick*=mix(1.0,smoothstep(0.3,0.7,dust(p))*2.0,u_mist.y);
        vec3 light=sky*0.3183099+sun*sunReaches(p);
        for(int k=0;k<16;k++){
            if(float(k)>=u_lightCount.x) break;
            vec4 P=u_lightPos[k],D=u_lightDir[k],K=u_lightCone[k];
            float att=1.0;
            if(P.w>0.5){
                vec3 way=P.xyz-p;
                float d2=max(dot(way,way),0.0001);
                att=1.0/max(d2,0.25);
                if(D.w>0.0){float f=saturate(1.0-pow(sqrt(d2)/D.w,4.0));att*=f*f;}
                if(P.w>1.5) att*=saturate((dot(-way*inversesqrt(d2),normalize(D.xyz))-K.y)/max(K.x-K.y,0.0001));
                if(K.z>0.5&&att>0.0001) att*=lampShadow(p,vec3_splat(0.0),P,D,K);
            }
            light+=u_lightColor[k].rgb*att*0.16;
        }
        float now=exp(-thick*size);
        sum+=left*(1.0-now)*light;
        left*=now;
    }
    gl_FragColor=vec4(sum*u_tintMetal.rgb,left);
}
