$input v_world
#include <bgfx_shader.sh>
SAMPLER2D(s_env,0);
uniform vec4 u_sunPower; // xyz toward the sun or the moon, w its brightness in the sky (0: not shown)
uniform vec4 u_sunColor; // w stars
uniform vec4 u_eyeRough; // xyz the camera
#include "clouds.sh"
vec2 equirect(vec3 d){return vec2(atan2(d.z,d.x)*0.1591549+0.5,acos(clamp(d.y,-1.0,1.0))*0.3183099);}
void main(){
    vec3 d=normalize(v_world);
    vec3 c=texture2DLod(s_env,equirect(d),0.0).rgb;
    float above=smoothstep(0.0,0.06,d.y),cover=0.0,shade=0.0;
    if(u_clouds.x>0.0&&d.y>0.0){
        vec2 p=cloudPlace(d,u_eyeRough.xyz);
        cover=cloudCover(d,p,true);
        shade=cloud(p+normalize(u_sunPower.xyz+vec3(0.001,0.0,0.0)).xz*0.22,true); // What is between this part and the sun.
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
    if(cover>0.0){
        vec3 around=texture2DLod(s_env,equirect(normalize(vec3(d.x,0.35,d.z))),4.0).rgb;
        vec3 grey=vec3_splat(dot(around,vec3(0.3333,0.3333,0.3333)));
        vec3 light=mix(grey,around,0.35)*(1.05-0.35*shade)+u_sunColor.rgb*u_clouds.z*0.2*(1.0-0.65*shade);
        c=mix(c,light,cover*0.95);
    }
    gl_FragColor=vec4(c,1.0);
}
