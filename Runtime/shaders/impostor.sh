// A picture of an object from many directions, drawn on a quad. The directions are the points of a square grid
// folded over a sphere (an octahedral map). The three pictures nearest to the view direction are mixed, each one
// shifted by its stored depth. Lighting::Data::bake writes the pictures with the same octDir and basis.
uniform vec4 u_impostor; // xyz center, w radius, in the object's own space
uniform vec4 u_atlas;    // x pictures along a side, y used part of a picture, z y sign, w pixels of a radius
vec2 signs(vec2 v){return vec2(v.x>=0.0?1.0:-1.0,v.y>=0.0?1.0:-1.0);}
vec3 octDir(vec2 g){
    vec2 p=g*2.0-1.0;
    vec3 d=vec3(p.x,1.0-abs(p.x)-abs(p.y),p.y);
    if(d.y<0.0) d.xz=(1.0-abs(p.yx))*signs(p);
    return normalize(d);
}
vec2 octGrid(vec3 d){
    vec2 p=d.xz/(abs(d.x)+abs(d.y)+abs(d.z));
    if(d.y<0.0) p=(1.0-abs(p.yx))*signs(p);
    return p*0.5+0.5;
}
vec3 rightOf(vec3 f){return normalize(cross(abs(f.y)>0.999?vec3(1.0,0.0,0.0):vec3(0.0,1.0,0.0),f));}
