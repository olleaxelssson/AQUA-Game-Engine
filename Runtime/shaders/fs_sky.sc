$input v_world
#include <bgfx_shader.sh>
SAMPLER2D(s_env,0);
SAMPLER2D(s_tex0,1);     // The clouds with depth, of fs_deepclouds, when u_sky.z is not 0
uniform vec4 u_sunPower; // xyz toward the sun or the moon, w its brightness in the sky (0: not shown)
uniform vec4 u_sunColor; // w stars
uniform vec4 u_eyeRough; // xyz the camera
uniform vec4 u_sky;      // x how much the air scatters the sun, y 1: also with the length of the way through the air, zw half of a pixel of s_tex0
uniform vec4 u_skyColors[3]; // The zenith, the horizon and the ground of the level. x.w 1: the sky comes from these, as in environment.cpp
#include "clouds.sh"
vec2 equirect(vec3 d){return vec2(atan2(d.z,d.x)*0.1591549+0.5,acos(clamp(d.y,-1.0,1.0))*0.3183099);}
// Light that the air sends on from the sun. turn: the cosine of the angle to the sun. Rayleigh by gas (blue goes to all sides) and
// Henyey-Greenstein by haze (g 0.76, most of it goes on ahead).
vec3 scattered(float turn,float haze){return vec3(0.046,0.108,0.265)*0.75*(1.0+turn*turn)+vec3_splat(haze*0.4224/pow(1.5776-1.52*turn,1.5));}
vec3 skyRow(float row){ // As sky() in environment.cpp.
    float y=cos((clamp(row,0.0,127.0)+0.5)/128.0*3.141593);
    return pow(clamp(mix(u_skyColors[1].rgb,y>=0.0?u_skyColors[0].rgb:u_skyColors[2].rgb,pow(abs(y),y>=0.0?0.6:0.3)),0.0,1.0),vec3_splat(2.2));
}
void main(){
    vec3 d=normalize(v_world);
    vec3 c=texture2DLod(s_env,equirect(d),0.0).rgb;
    if(u_skyColors[0].w>0.5){
        float row=acos(clamp(d.y,-1.0,1.0))*0.3183099*128.0-0.5;
        c=mix(skyRow(floor(row)),skyRow(floor(row)+1.0),fract(row)); // As between two rows of s_env, so that the horizon has no hard edge.
    }
    if(u_sky.x>0.0){ // The colors of the level are those at a right angle to the sun. The air makes them brighter or darker from there.
        vec3 l=normalize(u_sunPower.xyz);
        float turn=dot(d,l),high=max(d.y,0.0),haze=0.006;
        vec3 tint=vec3_splat(1.0);
        if(u_sky.y>0.5){
            haze*=0.6+0.25/(high+0.1);
            tint=exp(-vec3(0.046,0.108,0.265)*max(1.0/(max(l.y,0.0)+0.12)-1.0,0.0)*(0.5+0.5*turn)*0.35/(high+0.35));
        }
        c*=mix(vec3_splat(1.0),scattered(turn,haze)/scattered(high*l.y,haze)*tint,u_sky.x*smoothstep(-0.1,0.02,d.y));
    }
    float above=smoothstep(0.0,0.06,d.y),cover=0.0,shade=0.0;
    vec4 deep=vec4(0.0,0.0,0.0,1.0);
    if(u_sky.z>0.0){ // Four looks, one pixel apart: the pattern of 2 x 2 steps is gone.
        vec2 uv=gl_FragCoord.xy*u_viewTexel.xy;
        deep=0.25*(texture2DLod(s_tex0,uv+u_sky.zw,0.0)+texture2DLod(s_tex0,uv-u_sky.zw,0.0)+texture2DLod(s_tex0,uv+vec2(u_sky.z,-u_sky.w),0.0)+texture2DLod(s_tex0,uv+vec2(-u_sky.z,u_sky.w),0.0));
        cover=1.0-deep.a;
    }else if(u_clouds.x>0.0&&d.y>0.0){
        vec2 p=cloudPlace(d,u_eyeRough.xyz);
        cover=cloudCover(d,p,true);
        shade=cloud(p+normalize(u_sunPower.xyz+vec3(0.001,0.0,0.0)).xz*0.22,true); // What is between this part and the sun.
        if(u_sky.y>0.5) for(int i=1;i<4;i++) shade=max(shade,cloud(p+normalize(u_sunPower.xyz+vec3(0.001,0.0,0.0)).xz*(0.22+0.2*float(i)),false)*(1.0-0.2*float(i)));
    }
    if(u_sunPower.w>0.0){
        float s=dot(d,normalize(u_sunPower.xyz));
        c+=u_sunColor.rgb*u_sunPower.w*(smoothstep(0.99975,0.99985,s)+0.004*pow(max(s,0.0),400.0))*smoothstep(-0.01,0.01,d.y)*(1.0-cover);
    }
    if(u_sunColor.w>0.0){
        vec3 q=d*170.0;
        vec3 cell=floor(q);
        float h=fract(sin(dot(cell,vec3(127.1,311.7,74.7)))*43758.5453);
        float size=length(q-cell-0.5);
        c+=vec3(0.8,0.88,1.0)*step(0.996,h)*smoothstep(0.35,0.05,size)*(h-0.995)*140.0*u_sunColor.w*above*(1.0-cover);
    }
    if(u_sky.z>0.0) c=c*deep.a+deep.rgb;
    else if(cover>0.0){
        vec3 around=texture2DLod(s_env,equirect(normalize(vec3(d.x,0.35,d.z))),4.0).rgb;
        vec3 grey=vec3_splat(dot(around,vec3(0.3333,0.3333,0.3333)));
        vec3 light=mix(grey,around,0.35)*(1.05-0.35*shade)+u_sunColor.rgb*u_clouds.z*0.2*(1.0-0.65*shade);
        if(u_sky.y>0.5) light+=u_sunColor.rgb*u_clouds.z*0.5*pow(max(dot(d,normalize(u_sunPower.xyz)),0.0),12.0)*(1.0-cover)*u_sky.x; // Thin edges before the sun shine.
        c=mix(c,light,cover*0.95);
    }
    gl_FragColor=vec4(c,1.0);
}
