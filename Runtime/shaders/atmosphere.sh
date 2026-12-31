// Relative extinction in linear RGB. Shared by surface fog and the volume
// integral so subtracting occluded skylight cannot leave blue fog in shadow.
vec3 airExtinction(){return vec3(1.0,1.035,1.12);}
vec3 airTint(float mu,float elevation,float gloom){
    float phase=0.75*(1.0+mu*mu);
    float daylight=smoothstep(0.0,0.45,elevation);
    return mix(vec3_splat(1.0),vec3(0.58,0.84,1.24)*phase,0.30*(1.0-gloom)*daylight);
}
