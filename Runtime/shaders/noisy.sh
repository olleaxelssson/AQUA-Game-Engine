uniform vec4 u_post; // w: the tone mapping
uniform vec4 u_film; // x grain, y how far the colors part at the edges, z light in the lens, w another number for each picture
vec3 noisy(vec3 c,vec2 place){
    if(u_post.w<0.5||u_post.w>2.5) c=saturate(c+(fract(52.9829189*fract(dot(place,vec2(0.06711056,0.00583715))))-0.5)/255.0); // So that a sky has no steps.
    if(u_film.x>0.0) c=saturate(c+(fract(sin(dot(place+u_film.w,vec2(12.9898,78.233)))*43758.5453)-0.5)*u_film.x*0.25);
    return c;
}
