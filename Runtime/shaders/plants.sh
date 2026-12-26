uniform vec4 u_more[3]; // As in lit.sh.
// The value Many shades: from blue to yellow, half for each plant and half for patches of some 40 m. own: -1 to 1, of this plant.
vec3 shaded(vec3 color,vec2 at,float own){
    float lean=u_more[2].w*0.5*(own+0.5*(sin(at.x*0.13+2.0*sin(at.y*0.07))+sin(at.y*0.17-at.x*0.05)));
    return color*(1.0+lean*vec3(0.5,0.1,-0.45));
}
// Less light reaches the foot of a plant. The value Dark roots of a material says how many meters up from there are darker.
// shortcut: between the corners of a mesh this is a straight line, so a long trunk without corners is darker for its whole length.
vec3 rooted(vec3 color,float y,float root){return u_more[2].z>0.0?color*mix(0.3,1.0,smoothstep(0.0,1.0,(y-root)/u_more[2].z)):color;}
