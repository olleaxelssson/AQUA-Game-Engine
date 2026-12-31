// XY shoreline reference. Z wave blend. W wet sand when the track slot is free.
uniform vec4 u_coast;
vec2 beachUV(vec2 p){return (p-u_coast.xy+vec2(40.0,32.0))/vec2(48.0,64.0);}
float surfWeight(vec2 p){
    vec2 d=u_coast.xy-p;
    return u_coast.z*(1.0-smoothstep(28.0,40.0,d.x))*(1.0-smoothstep(25.0,32.0,abs(d.y)));
}
