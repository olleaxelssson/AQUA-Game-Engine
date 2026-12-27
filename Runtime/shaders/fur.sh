// Fur is the surface drawn many times, each time a little farther out, with holes around the hairs.
// From EveryRay, FurShell.hlsl, MIT, (c) 2017-2023 Gen Afanasev. See Docs/Borrowed-code.md.
uniform vec4 u_fur; // x: how far out, 0 to 1. y: length of the hairs in meters. z: width of one at its foot
vec3 furCorner(vec3 p,vec3 n){
    vec3 way=mix(n,vec3(0.0,-1.0,0.0)*0.25+n*0.75,u_fur.x);
    return p+way*u_fur.y*u_fur.x;
}
