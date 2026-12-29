$input v_world
#include <bgfx_shader.sh>
// Clouds with a bottom, a top and sides: a walk through the layer of clouds.sh, with a short walk to the sun from each place in one.
// After "The Real-time Volumetric Cloudscapes of Horizon Zero Dawn" (Schneider, 2015). Gives their light, and in a what goes through.
SAMPLER2D(s_env,0);
SAMPLER3D(s_puffs,2);
uniform vec4 u_sunPower,u_sunColor,u_eyeRough;
uniform vec4 u_steps; // x steps through the layer, y how dark the day is: then the light comes from all clouds, also from below
#define CLOUD_NOISE 1
#include "clouds.sh"
vec2 equirect(vec3 d){return vec2(atan2(d.z,d.x)*0.1591549+0.5,acos(clamp(d.y,-1.0,1.0))*0.3183099);}
float order(vec2 a){return fract(a.x*0.5+a.y*a.y*0.75)+0.125;} // Four different numbers in 2 x 2 pixels.
float henyey(float turn,float g){return (1.0-g*g)/pow(1.0+g*g-2.0*g*turn,1.5);} // 1 is the same to all sides.
float filled(vec2 p,float t){ // The body, with small puffs cut out of its edges.
    float body=cloudBody(p,t);
    if(body<=0.0) return 0.0;
    vec3 at=vec3(p.x+u_clouds.y*1.3,t*0.9,p.y);
    float puffs=0.5*texture3DLod(s_puffs,at*0.9,0.0).r+0.3*texture3DLod(s_puffs,at*2.3+0.3,0.0).r+0.2*texture3DLod(s_puffs,at*5.9+0.7,0.0).r;
    return cloudCut(body,puffs);
}
void main(){
    vec3 d=normalize(v_world);
    float fade=d.y>0.0?cloudFade(d):0.0;
    gl_FragColor=vec4(0.0,0.0,0.0,1.0);
    if(fade>0.0){
        vec3 l=normalize(u_sunPower.xyz+vec3(0.0,0.0001,0.0));
        float up=max(l.y,0.15),turn=dot(d,l),length_=0.9/(u_steps.x*(d.y+0.12));
        // Most light goes on ahead: the edges before the sun shine. A part comes back.
        float ahead=0.35+0.35*henyey(turn,0.75)+0.3*henyey(turn,-0.2);
        vec3 around=texture2DLod(s_env,equirect(normalize(vec3(d.x,0.35,d.z))),4.0).rgb;
        around=mix(vec3_splat(dot(around,vec3_splat(0.3333))),around,0.35);
        vec3 sun=u_sunColor.rgb*u_clouds.z*0.3,light=vec3_splat(0.0);
        float through_=1.0,begin=order(floor(mod(gl_FragCoord.xy,vec2_splat(2.0))));
        for(float i=0.0;i<u_steps.x&&through_>0.02;i+=1.0){
            float t=(i+begin)/u_steps.x;
            vec2 p=cloudPlaceAt(d,u_eyeRough.xyz,t);
            float full=filled(p,t);
            if(full<=0.0) continue;
            float before=0.0,at=0.0;
            for(int k=0;k<3;k++){ // Each step to the sun is twice as long.
                float wide=0.06*exp2(float(k));
                float mid=at+wide*0.5,high=t+mid*up/0.9;
                if(high<1.0) before+=cloudCut(cloudBody(p+l.xz*mid,high),0.55)*wide;
                at+=wide;
            }
            // Light that is thrown on many times goes deeper, and to all sides.
            float lit=0.7*exp(-before*9.0)*min(ahead,6.0)+0.22*exp(-before*2.0),keeps=exp(-full*length_*9.0);
            light+=through_*(1.0-keeps)*(sun*lit+around*mix(mix(0.42,0.85,u_steps.y),1.1,t));
            through_*=keeps;
        }
        gl_FragColor=vec4(light*fade,mix(1.0,through_,fade));
    }
}
