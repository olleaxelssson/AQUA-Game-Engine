#include <bgfx_shader.sh>
SAMPLER2D(s_base,0);
SAMPLER2D(s_depth,1);
SAMPLER2D(s_normal,2);
SAMPLER2D(s_surface,3);
SAMPLER2D(s_occlusion,4);
SAMPLER2D(s_emission,5);
SAMPLER2D(s_ao,6); // Screen-space AO, white when off.
SAMPLER2D(s_env,7); // Prefiltered equirectangular radiance. Mip k is roughness k/5.
uniform vec4 u_sh[9]; // Irradiance spherical harmonics (see Environment in studio.hpp).
uniform vec4 u_env;   // x ambient scale, y how wet the rain made what lies open, z the snow that lies there
uniform vec4 u_tintMetal;
uniform vec4 u_eyeRough;
uniform vec4 u_sunPower; // xyz toward the sun
uniform vec4 u_sunColor; // rgb times intensity
SAMPLER2D(s_lamps,13);    // 4 x 4 shadow maps of the lights below.
uniform mat4 u_lampVP[16];
uniform vec4 u_shadowInfo;   // x: y sign, y: homogeneous depth, w: 1 / cascade resolution
uniform vec4 u_cascade;      // xyz: far depth of each cascade, w: shadows on
uniform vec4 u_camForward;
uniform mat4 u_cascadeVP[3];
uniform vec4 u_lightCount;     // x lights, y Lighting::View
uniform vec4 u_lightPos[16];   // xyz position, w type (0 directional, 1 point, 2 spot)
uniform vec4 u_lightDir[16];   // xyz direction of travel, w range (0: unlimited)
uniform vec4 u_lightColor[16]; // rgb color times intensity
uniform vec4 u_lightCone[16];  // x cos inner, y cos outer, z first shadow map + 1 (0: none), w reach of the shadows
uniform vec4 u_emissive;
uniform vec4 u_maps; // w: full texture radius in meters, zero uses automatic mip selection
uniform vec4 u_fog;   // x density, y base height, z 1 / height falloff, w sun glow
#include "clouds.sh"
#include "fade.sh"
SAMPLER2D(s_tracks,14); // Marks in the snow, see Tracks in studio.hpp. x depth, y height.
uniform vec4 u_tracks;  // xy the middle of the map, z on
float trackAt(vec2 p,float height){
    vec2 t=texture2DLod(s_tracks,p/64.0,0.0).xy;
    float away=abs(fract((height+16.0)/32.0)-(t.y*255.0+0.5)/256.0);
    return t.x*(1.0-smoothstep(0.3,0.5,min(away,1.0-away)*32.0)); // Not on a table over the marks.
}
#ifdef IMPOSTOR
#include "impostor_sample.sh"
#ifdef AFTER_DEPTH
SAMPLER2D(s_visible,8); // The depth that the prepass wrote.
#endif
#endif
float spot(vec2 p){
    vec2 i=floor(p),f=fract(p);
    f=f*f*(3.0-2.0*f);
    vec4 h=fract(sin(vec4(dot(i,vec2(127.1,311.7)),dot(i+vec2(1.0,0.0),vec2(127.1,311.7)),dot(i+vec2(0.0,1.0),vec2(127.1,311.7)),dot(i+vec2(1.0,1.0),vec2(127.1,311.7))))*43758.55);
    return mix(mix(h.x,h.y,f.x),mix(h.z,h.w,f.x),f.y);
}
#ifdef GROUND // Terrain: four layers mixed by a weight texture over the whole field.
SAMPLER2D(s_weights,8);
SAMPLER2D(s_layer0,9);
SAMPLER2D(s_layer1,10);
SAMPLER2D(s_layer2,11);
SAMPLER2D(s_layer3,12);
uniform vec4 u_ground;   // x cells, y meters
uniform vec4 u_layer[4]; // rgb color, w copies of the texture over the field
vec3 ground(vec2 uv, vec2 dx, vec2 dy){
    vec4 w=texture2D(s_weights,(uv*u_ground.x+0.5)/(u_ground.x+1.0));
    w/=max(dot(w,vec4_splat(1.0)),0.001);
    vec3 c=pow(texture2DGrad(s_layer0,uv*u_layer[0].w,dx*u_layer[0].w,dy*u_layer[0].w).rgb,vec3_splat(2.2))*u_layer[0].rgb*w.x
          +pow(texture2DGrad(s_layer1,uv*u_layer[1].w,dx*u_layer[1].w,dy*u_layer[1].w).rgb,vec3_splat(2.2))*u_layer[1].rgb*w.y
          +pow(texture2DGrad(s_layer2,uv*u_layer[2].w,dx*u_layer[2].w,dy*u_layer[2].w).rgb,vec3_splat(2.2))*u_layer[2].rgb*w.z
          +pow(texture2DGrad(s_layer3,uv*u_layer[3].w,dx*u_layer[3].w,dy*u_layer[3].w).rgb,vec3_splat(2.2))*u_layer[3].rgb*w.w;
    // Uneven brightness at three sizes hides the repeats and gives plain colors some texture.
    vec2 m=uv*u_ground.y;
    return c*(0.7+0.6*(0.45*spot(m*0.11)+0.3*spot(m*0.83)+0.25*spot(m*4.7)));
}
#endif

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
vec2 equirect(vec3 d){return vec2(atan2(d.z,d.x)*0.1591549+0.5,acos(clamp(d.y,-1.0,1.0))*0.3183099);}
vec3 irradiance(vec3 n){
    return u_sh[0].rgb+u_sh[1].rgb*n.y+u_sh[2].rgb*n.z+u_sh[3].rgb*n.x+u_sh[4].rgb*(n.x*n.y)+u_sh[5].rgb*(n.y*n.z)
          +u_sh[6].rgb*(3.0*n.z*n.z-1.0)+u_sh[7].rgb*(n.x*n.z)+u_sh[8].rgb*(n.x*n.x-n.y*n.y);
}
// Environment BRDF fit for the split-sum approximation (Karis, "Physically Based Shading on Mobile", 2014).
vec2 envBrdf(float rough,float nv){
    vec4 r=rough*vec4(-1.0,-0.0275,-0.572,0.022)+vec4(1.0,0.0425,1.04,-0.04);
    float a=min(r.x*r.x,exp2(-9.28*nv))*r.x+r.y;
    return vec2(-1.04,1.04)*a+r.zw;
}
// The part of the light that arrives, 0 to 1. P and D: the light's position and direction, K: its cone.
float lampShadow(vec3 world,vec3 n,vec4 P,vec4 D,vec4 K){
    vec3 away=world-P.xyz;
    vec3 a=abs(away);
    float map=K.z-1.0, wide=1.0, dist=max(a.x,max(a.y,a.z));
    if(P.w<1.5) map+=a.x>=a.y&&a.x>=a.z?(away.x>0.0?0.0:1.0):(a.y>=a.z?(away.y>0.0?2.0:3.0):(away.z>0.0?4.0:5.0));
    else{
        dist=max(dot(away,D.xyz),0.0);
        wide=sqrt(max(1.0-K.y*K.y,0.0001))/max(K.y,0.01);
    }
    float texel=2.0*wide*dist/512.0; // Meters.
    vec4 q=mul(u_lampVP[int(map+0.5)],vec4(world+n*texel*1.5,1.0));
    if(q.w<=0.1) return 1.0;
    vec2 uv=clamp(vec2(q.x,q.y*u_shadowInfo.x)/q.w*0.5+0.5,0.003,0.997);
    float row=floor(map/4.0+0.01);
    uv=(uv+vec2(map-4.0*row,u_shadowInfo.x>0.0?3.0-row:row))*0.25;
    float vis=1.0;
    for(int i=-1;i<=1;i++)for(int j=-1;j<=1;j++){
        float z=texture2DLod(s_lamps,uv+vec2(float(i),float(j))/2048.0,0.0).r;
        float nearest=0.1*K.w/(K.w-z*(K.w-0.1)); // Back to meters.
        vis-=step(nearest+0.01+texel,q.w)/9.0;
    }
    return vis;
}
void main(){
#ifdef IMPOSTOR
    Far far=impostor(v_grid,v_world,v_norm);
    if(fadePattern(gl_FragCoord.xy)<v_fade) discard;
    vec3 world=farWorld(far,v_col0,v_col1,v_col2);
    // Ten steps of a float closer than the prepass wrote, because two shaders can round differently.
    float near=farDepth(world)-0.0000006;
#ifdef AFTER_DEPTH
    // Not written to the depth buffer: then the GPU rejects a quad behind other things before it runs this shader.
    if(near>texture2DLod(s_visible,gl_FragCoord.xy*u_viewTexel.xy,0.0).r) discard;
#else
    gl_FragDepth=near;
#endif
    vec3 base=pow(far.base.rgb,vec3_splat(2.2))*v_tint.rgb;
    vec3 orm=far.surface.rgb;
    float rough=v_tint.w*orm.g;
    vec3 glow=far.emission.rgb;
    vec3 k=far.normal.rgb*2.0-1.0;
    vec3 n=cross(v_col1.xyz,v_col2.xyz)*k.x+cross(v_col2.xyz,v_col0.xyz)*k.y+cross(v_col0.xyz,v_col1.xyz)*k.z;
    n=normalize(n*(dot(v_col0.xyz,cross(v_col1.xyz,v_col2.xyz))<0.0?-1.0:1.0)+vec3(0.0,1e-9,0.0));
#else
    vec3 world=v_world;
    // A zero footprint selects mip 0. Restore the normal screen footprint gradually
    // over the next 25% of the radius, keeping anisotropic filtering on the terrain.
    float radius=u_maps.w;
    float footprint=radius>0.0?smoothstep(radius,radius+max(1.0,0.25*radius),length(u_eyeRough.xyz-world)):1.0;
    vec2 dx=dFdx(v_uv)*footprint, dy=dFdy(v_uv)*footprint;
#ifdef FADE
    if(fadePattern(gl_FragCoord.xy)>=v_fade) discard;
#endif
#ifdef GROUND
    vec3 base=ground(v_uv,dx,dy)*v_tint.rgb;
#else
    vec3 base=pow(texture2DGrad(s_base,v_uv,dx,dy).rgb,vec3_splat(2.2))*v_tint.rgb;
#endif
    vec3 orm=vec3(texture2DGrad(s_occlusion,v_uv,dx,dy).r,texture2DGrad(s_surface,v_uv,dx,dy).gb);
    float rough=v_tint.w*orm.g;
    vec3 glow=texture2DGrad(s_emission,v_uv,dx,dy).rgb;
    vec3 n=normalize(v_norm);
    vec3 t=v_tangent.xyz-n*dot(n,v_tangent.xyz);
    if(dot(t,t)>1e-8){
        t=normalize(t);
        vec3 b=cross(n,t)*v_tangent.w;
        vec3 tn=texture2DGrad(s_normal,v_uv,dx,dy).xyz*2.0-1.0;
        tn.xy*=u_maps.x;
        n=normalize(t*tn.x+b*tn.y+n*tn.z);
    }
#endif
    float metal=u_tintMetal.w*orm.b;
    float ao=mix(1.0,orm.r,u_maps.y);
    float view=u_lightCount.y;
    if(view>5.5&&view<6.5){base=vec3_splat(0.5);rough=0.8;metal=0.0;} // Clay
    if(u_env.y+u_env.z>0.0){
        // The first lamp map looks down from above. A point a little outside the surface, so that a wall is open too.
        vec4 q=mul(u_lampVP[0],vec4(world+n*0.25+vec3(0.0,0.1,0.0),1.0));
        vec2 uv=clamp(vec2(q.x,q.y*u_shadowInfo.x)*0.5+0.5,0.003,0.997);
        uv=(uv+vec2(0.0,u_shadowInfo.x>0.0?3.0:0.0))*0.25;
        float z=mix(q.z,0.5*q.z+0.5,u_shadowInfo.y),open=0.0;
        for(int i=0;i<4;i++) open+=step(z,texture2DLod(s_lamps,uv+(vec2(i==1||i==3?1.0:0.0,i>1?1.0:0.0)-0.5)*0.00075,0.0).r)*0.25;
        open=mix(open,1.0,smoothstep(0.85,0.95,max(abs(q.x),abs(q.y)))); // Outside the map nothing is known.
        float wet=u_env.y*open*smoothstep(-0.3,0.6,n.y);
        // Water darkens rough things that take it up, and makes them smoother (Lagarde, "Water drop 3a", 2013).
        base*=1.0-0.45*wet*(1.0-metal)*saturate((rough-0.2)/0.5);
        rough=mix(rough,min(rough,0.3),wet*0.75);
        float pool=wet*smoothstep(0.93,0.99,n.y)*smoothstep(0.54,0.68,0.7*spot(world.xz*0.45)+0.3*spot(world.xz*1.9))*saturate(u_env.y*2.0-1.0);
        n=normalize(mix(n,vec3(0.0,1.0,0.0),pool));
        rough=mix(rough,0.04,pool);
        base*=1.0-0.35*pool*(1.0-metal);
        // Snow lies on what faces up. It begins in patches and closes to a whole cover.
        float patches=0.6*spot(world.xz*0.8)+0.25*spot(world.zx*2.7)+0.15*spot(world.xz*9.0);
        float track=0.0;
        vec2 slope=vec2(0.0,0.0);
        float apart=max(abs(world.x-u_tracks.x),abs(world.z-u_tracks.y));
        if(u_tracks.z>0.0&&u_env.z>0.0&&apart<30.0){
            float keep=1.0-smoothstep(26.0,30.0,apart);
            track=trackAt(world.xz,world.y)*keep;
            slope=vec2(trackAt(world.xz+vec2(0.0625,0.0),world.y),trackAt(world.xz+vec2(0.0,0.0625),world.y))*keep-track;
        }
        float snow=smoothstep(0.0,0.3,u_env.z*open*(1.3-0.6*track)-patches)*smoothstep(0.35,0.7,n.y);
        n=normalize(n+vec3(slope.x,0.0,slope.y)*1.2*snow); // A mark is about 8 cm deep.
        base=mix(base,0.92*mix(vec3_splat(1.0),vec3(0.72,0.77,0.84),track),snow);
        rough=mix(rough,0.9,snow);
        metal*=1.0-snow;
        glow*=1.0-snow;
    }
    vec3 v=normalize(u_eyeRough.xyz-world);
    vec3 l=normalize(u_sunPower.xyz);
    float vis=1.0;
    float depth=dot(world-u_eyeRough.xyz,u_camForward.xyz);
    if(u_cascade.w>0.0 && depth<u_cascade.z){
        int c=depth<u_cascade.x?0:(depth<u_cascade.y?1:2);
        vec4 p=mul(u_cascadeVP[c],vec4(world,1.0));
        vec3 q=p.xyz/p.w;
        vec2 uv=vec2(q.x,q.y*u_shadowInfo.x)*0.5+0.5;
        float z=mix(q.z,0.5*q.z+0.5,u_shadowInfo.y);
        if(max(abs(q.x),abs(q.y))<0.98 && z>0.0 && z<1.0){
            uv.x=(uv.x+float(c))/3.0;
            float slope=max(dot(n,l),0.02);
            float bias=(0.0006+0.002*(1.0-saturate(slope)))*(1.0+float(c))*max(1.0,0.25*sqrt(1.0-slope*slope)/slope); // More for a low sun.
            for(int i=-1;i<=1;i++)for(int j=-1;j<=1;j++){
                vec2 o=vec2(float(i)*u_shadowInfo.w/3.0,float(j)*u_shadowInfo.w);
                vis-=step(texture2D(s_depth,uv+o).r+bias,z)/9.0;
            }
        }
    }
    if(u_clouds.x>0.0) vis*=1.0-0.65*cloudCover(l,cloudPlace(l,world),false); // The same place that hides the sun in the sky.
    vec3 f0=mix(vec3_splat(0.04),base,metal);
    vec2 ab=envBrdf(rough,max(dot(n,v),0.001));
    vec3 specular=texture2DLod(s_env,equirect(reflect(-v,n)),rough*5.0).rgb*(f0*ab.x+ab.y);
    vec3 diffuse=max(irradiance(n),vec3_splat(0.0))*base*(1.0-metal)/3.141593;
    vec3 ambient=(diffuse+specular)*u_env.x*ao*texture2D(s_ao,gl_FragCoord.xy*u_viewTexel.xy).r;
    vec3 rgb=ambient+brdf(n,v,l,base,metal,rough)*u_sunColor.rgb*vis;
    for(int i=0;i<16;i++){
        if(float(i)>=u_lightCount.x) break;
        vec4 P=u_lightPos[i];
        vec4 D=u_lightDir[i];
        vec3 L=-normalize(D.xyz);
        float att=1.0;
        if(P.w>0.5){
            vec3 delta=P.xyz-world;
            float d2=max(dot(delta,delta),1e-8);
            L=delta*inversesqrt(d2);
            att=1.0/max(d2,0.25);
            if(D.w>0.0){
                float f=saturate(1.0-pow(sqrt(d2)/D.w,4.0));
                att*=f*f;
            }
            vec4 K=u_lightCone[i];
            if(P.w>1.5){
                att*=saturate((dot(-L,normalize(D.xyz))-K.y)/max(K.x-K.y,0.0001));
            }
            if(K.z>0.5&&att>0.0) att*=lampShadow(world,n,P,D,K);
        }
        rgb+=brdf(n,v,L,base,metal,rough)*u_lightColor[i].rgb*att;
    }
    rgb+=pow(glow,vec3_splat(2.2))*u_emissive.rgb;
    rgb=max(rgb,vec3_splat(0.0));
    if(u_fog.x>0.0){
        // Exponential height fog, integrated along the view ray.
        vec3 ray=world-u_eyeRough.xyz;
        float dist=length(ray);
        float rise=ray.y*u_fog.z;
        float mean=abs(rise)>0.001?(1.0-exp(-rise))/rise:1.0;
        float amount=1.0-exp(-u_fog.x*exp(-(u_eyeRough.y-u_fog.y)*u_fog.z)*mean*dist);
        vec3 air=texture2DLod(s_env,equirect(normalize(vec3(ray.x,max(ray.y,0.02*dist),ray.z))),2.0).rgb;
        air+=vec3(1.0,0.72,0.45)*u_fog.w*pow(max(dot(-v,l),0.0),6.0);
        rgb=mix(rgb,air,saturate(amount));
    }
    if(view>0.5&&(view<5.5||view>6.5)){
        // One input of the lighting, written as it should appear on screen.
        float screenAo=texture2D(s_ao,gl_FragCoord.xy*u_viewTexel.xy).r;
        if(view<1.5) rgb=pow(base,vec3_splat(1.0/2.2));
        else if(view<2.5) rgb=n*0.5+0.5;
        else if(view<3.5) rgb=vec3_splat(rough);
        else if(view<4.5) rgb=vec3_splat(metal);
        else if(view<5.5) rgb=vec3_splat(ao*screenAo);
        else if(view<7.5){
            vec3 band=u_cascade.w<0.5||depth>=u_cascade.z?vec3_splat(0.45):depth<u_cascade.x?vec3(0.9,0.35,0.3):depth<u_cascade.y?vec3(0.35,0.8,0.4):vec3(0.35,0.5,0.95);
            rgb=band*(0.35+0.65*vis*max(dot(n,l),0.0));
        }
        else if(view<8.5) rgb=vec3_splat(exp(-depth*0.04));
        else rgb=mix(vec3(0.45,0.9,0.85),pow(base,vec3_splat(1.0/2.2)),0.35);
    }
    if(u_maps.z>0.0)
        gl_FragColor=vec4(rgb,1.0); // Linear HDR for the post-processing chain.
    else
        gl_FragColor=vec4(pow(rgb/(rgb+1.0),vec3_splat(1.0/2.2)),1.0);
}
