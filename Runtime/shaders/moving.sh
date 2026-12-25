// Where a thing that moves is in this picture and was in the one before.
uniform mat4 u_was,u_before,u_now; // u_was: its place in the picture before. The others are of the camera, see motion.sh.
vec4 nearer(vec4 world){ // A little, as the scene can have it with fewer triangles.
    vec4 at=mul(u_viewProj,world);
    at.z-=0.0004*at.w;
    return at;
}
