#include "atmosphere.sh"
// Analytic optical depth for an exponential height field. Evaluate from the
// lower end of the segment to avoid overflow on long downward rays.
uniform vec4 u_fog; // density, base height, inverse scale height, sun glow
uniform vec4 u_fogStart; // clear distance, cloud gloom
vec3 atmosphericPerspective(vec3 rgb,vec3 world,vec3 eye,vec3 sun,bool additive){
    vec3 ray=world-eye;
    float dist=length(ray);
    if(dist<0.0001) return rgb;
    vec3 direction=ray/dist;
    float rise=abs(ray.y)*u_fog.z;
    float mean=rise>0.001?(1.0-exp(-rise))/rise:1.0-0.5*rise;
    float low=exp(clamp((u_fog.y-min(eye.y,world.y))*u_fog.z,-60.0,10.0));
    // Distance ramp after Wicked Engine GetFogAmount, MIT, Turanszki Janos 2019.
    float ramp=u_fogStart.x>0.0?saturate((dist-u_fogStart.x)/u_fogStart.x):1.0;
    float tau=u_fog.x*low*mean*dist*ramp;
    // Aerosol extinction is nearly neutral. A thinner molecular component
    // scatters more short wavelengths, especially over long clear sightlines.
    vec3 transmission=exp(-airExtinction()*tau);
    if(additive) return rgb*transmission;
    vec3 skyDir=vec3(direction.x,mix(max(direction.y,0.02),0.02,u_fogStart.y),direction.z);
    vec3 air=texture2DLod(s_env,equirect(normalize(skyDir)),2.0).rgb;
    float mu=clamp(dot(direction,sun),-1.0,1.0);
    air*=airTint(mu,sun.y,u_fogStart.y);
    air+=vec3(1.0,0.72,0.45)*u_fog.w*pow(max(mu,0.0),6.0);
    return mix(air,rgb,transmission);
}
