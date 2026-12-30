// One wind for all plants. Gusts of some 14 m and eddies of 3.5 m go over the land with it, so one can be followed from the grass into the trees.
// A plant bends as a rod: its foot stays, and it keeps its length. lean: where its own up points now.
uniform vec4 u_cut; // As in cut.sh.
float gustCell(vec2 c){return fract(sin(dot(mod(c,256.0),vec2(127.1,311.7)))*43758.5453);}
float gustAt(vec2 p){
    vec2 c=floor(p),f=fract(p);
    f=f*f*(3.0-2.0*f);
    return mix(mix(gustCell(c),gustCell(c+vec2(1.0,0.0)),f.x),mix(gustCell(c+vec2(0.0,1.0)),gustCell(c+vec2(1.0,1.0)),f.x),f.y);
}
vec3 lively(vec3 world,vec3 foot,float strength,float root,out vec3 lean){ // foot: one place for all corners of a plant, else feet tear it.
    float h=max(world.y-root,0.0),t=u_sway.x;
    vec2 p=world.xz+vec2(u_sway.w-1.0,0.0); // The wind goes to -X, see windWay.
    float gust=gustAt(p/14.0),eddy=gustAt(p.yx/3.5+17.0);
    gust=smoothstep(0.25,0.8,gust)*0.75+0.25*eddy;
    vec2 way=normalize(vec2(-1.0,1.3*(eddy-0.5)));
    float own=sin(t*2.1+dot(world.xz,vec2(0.9,1.3)))*(0.35+0.65*gust);
    // The turn for each meter: the top of a plant with a small bend goes as far as strength * h * h.
    vec2 turn=2.0*strength*way*min(u_sway.z*(0.45+1.3*gust)+u_sway.y*(0.85*gust+0.3*own),1.8);
    vec2 down=trodden(foot);
    down*=saturate(strength*8.0-0.1);
    turn+=down*2.6;
    float low=min(length(down)*1.25,1.2); // Trodden plants turn at the foot also: one that only bends stays two thirds as high.
    float bend=length(turn);
    lean=vec3(0.0,1.0,0.0);
    if(bend<1e-5) return world;
    vec2 to=turn/bend;
    float angle=min(low+bend*h,1.45);
    bend=(angle-low)/max(h,1e-4);
    float c=cos(angle),s=sin(angle);
    lean=vec3(to.x*s,c,to.y*s);
    world.xz+=to*(bend>1e-4?(cos(low)-c)/bend:h*sin(low));
    world.y+=(bend>1e-4?(s-sin(low))/bend:h*cos(low))-h;
    if(u_cut.x>0.0){ // Twigs go up and down and leaves flutter, in their own time. Only what has holes: a trunk does not.
    float quick=dot(world,vec3(3.1,2.3,2.7));
    world+=min(strength*h,0.05)*(0.35+gust)*min(u_sway.y,1.6)*vec3(0.25*sin(t*6.3+quick),0.55*sin(t*3.7+0.3*quick),0.25*sin(t*7.1+1.7*quick));
    }
    return pushed(world,min(strength*h*h*2.0,h*0.25));
}
vec3 leaned(vec3 n,vec3 lean){ // Turns up to lean the short way.
    if(lean.y>0.9999) return n;
    vec3 k=vec3(lean.z,0.0,-lean.x);
    return n*lean.y+cross(k,n)+k*dot(k,n)/(1.0+lean.y);
}
