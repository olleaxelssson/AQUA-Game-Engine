// Exponential height fog, integrated along the view ray: its color, and how much it covers. Needs s_env and equirect.
uniform vec4 u_fog; // x density, y base height, z 1 / height falloff, w sun glow
uniform vec4 u_fogStart; // x meters, y how dark the clouds are: then the fog high up has the light of the fog below
vec4 fogAt(vec3 world,vec3 eye,vec3 sun){
    vec3 ray=world-eye;
    float dist=length(ray);
    float rise=ray.y*u_fog.z;
    float mean=abs(rise)>0.001?(1.0-exp(-rise))/rise:1.0;
    float amount=1.0-exp(-u_fog.x*exp(-(eye.y-u_fog.y)*u_fog.z)*mean*dist
        // From Wicked Engine, GetFogAmount (startDistanceFalloff), MIT, Copyright (c) Turanszki Janos. See Docs/Borrowed-code.md.
        *(u_fogStart.x>0.0?saturate((dist-u_fogStart.x)/u_fogStart.x):1.0));
    vec3 air=texture2DLod(s_env,equirect(normalize(vec3(ray.x,mix(max(ray.y,0.02*dist),0.02*dist,u_fogStart.y),ray.z))),2.0).rgb;
    air+=vec3(1.0,0.72,0.45)*u_fog.w*pow(max(dot(ray/max(dist,0.0001),sun),0.0),6.0);
    return vec4(air,saturate(amount));
}
