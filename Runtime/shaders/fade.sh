// Near the switch, an object is drawn as mesh and as impostor. v_fade is the part of the pixels that the mesh gets. Both
// use this pattern, so together they leave no holes (interleaved gradient noise: Jimenez, "Next Generation Post Processing", 2014).
float fadePattern(vec2 pixel){return fract(52.9829189*fract(dot(floor(pixel),vec2(0.06711056,0.00583715))));}
