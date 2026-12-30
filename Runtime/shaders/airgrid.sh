// The view cut into blocks of air, near ones thinner than far ones. See Lighting::Data::fillAir.
uniform vec4 u_air[9]; // To the right, up and ahead of the eye at 1 m, w: meters of the first scale, how far, light. Blocks, w the part of the new picture. The same ways of the picture before and its eye. How far the places move in their blocks, w: how much of the shade of natural light the fog has. [4] and [5] w: how the lens leans, [6] w: no air below this height.
float airDepth(float t){return u_air[0].w*(exp(t*log(1.0+u_air[1].w/u_air[0].w))-1.0);} // t: 0 to 1.
float airPlace(float depth){return log(1.0+max(depth,0.0)/u_air[0].w)/log(1.0+u_air[1].w/u_air[0].w);}
vec3 airWay(vec2 uv){return u_air[2].xyz+u_air[0].xyz*(uv.x*2.0-1.0)+u_air[1].xyz*(uv.y*2.0-1.0);}
