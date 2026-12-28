// While an object changes, it is drawn in its old form and in its new one, and each gets a part of the pixels. For the old form,
// fade is minus its part. For the new one it is the part of the other, so 0 is all pixels. Both use the same pattern, so together
// they leave no holes (interleaved gradient noise: Jimenez, "Next Generation Post Processing", 2014).
uniform vec4 u_open;    // The feet of the player, and the radius of the hole around the body.
uniform vec4 u_openWay; // To the camera.
bool fadedOut(float fade,vec2 pixel){
    float t=fract(52.9829189*fract(dot(floor(pixel),vec2(0.06711056,0.00583715))));
    return fade<0.0?t>=-fade:t<fade;
}
// fade 2: a hole in what is between the camera and the player, and higher than the feet. Its edge has the same pattern.
bool holed(float fade,vec3 at,vec2 pixel){
    if(fade<1.5) return fadedOut(fade,pixel);
    vec3 low=at-u_open.xyz-vec3(0.0,0.6,0.0),back=u_openWay.xyz;
    if(dot(low-vec3(0.0,0.4,0.0),back)<0.35||at.y<u_open.y+0.3) return false;
    vec3 to=low-back*dot(low,back),up=(vec3(0.0,1.0,0.0)-back*back.y)*0.9;
    float far=length(to-up*clamp(dot(to,up)/max(dot(up,up),0.0001),0.0,1.0));
    return fract(52.9829189*fract(dot(floor(pixel),vec2(0.06711056,0.00583715))))<(u_open.w-far)/0.3;
}
