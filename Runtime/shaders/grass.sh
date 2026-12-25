 // Tangent.xy holds the signed distance from the blade centre line in local XZ.
#include "push.sh"
uniform vec4 u_grass; // height, width, simulation seconds, wind strength
vec3 grassPosition(vec3 p, vec3 a, vec3 b, vec3 c, vec3 origin, vec2 edge, float v){
    p.xz += edge * (u_grass.y - 1.0);
    p.y *= u_grass.x;
    vec3 world = a*p.x + b*p.y + c*p.z + origin;
    float t = u_grass.z;
    float phase = dot(world.xz, vec2(0.82,0.42)) - t*1.65;
    float gust = sin(phase) + 0.34*sin(phase*2.7 + world.z*1.9 - t);
    float bend = max(p.y,0.0) * clamp(1.0-v,0.0,1.0) * u_grass.w;
    world.xz += bend * vec2(0.37*gust,0.13*sin(phase+1.1));
    return pushed(world,max(p.y,0.0)*length(b)*0.8);
}
