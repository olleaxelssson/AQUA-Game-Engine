// The color of a corner, see LitVertex. Its bytes are those of a color picture. The part that is there goes with the sign of the tangent.
vec3 painted(vec3 color,vec4 paint){return color*pow(paint.rgb,vec3_splat(2.2));}
float signed_(float side,vec4 paint){return side*max(paint.a,0.004);}
