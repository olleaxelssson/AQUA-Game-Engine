// While an object changes, it is drawn in its old form and in its new one, and each gets a part of the pixels. For the old form,
// fade is minus its part. For the new one it is the part of the other, so 0 is all pixels. Both use the same pattern, so together
// they leave no holes (interleaved gradient noise: Jimenez, "Next Generation Post Processing", 2014).
bool fadedOut(float fade,vec2 pixel){
    float t=fract(52.9829189*fract(dot(floor(pixel),vec2(0.06711056,0.00583715))));
    return fade<0.0?t>=-fade:t<fade;
}
