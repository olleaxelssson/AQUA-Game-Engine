$input v_uv
#include <bgfx_shader.sh>
// Dark lines where one thing ends, and along the edges of a thing, as in a drawing. A depth buffer is a straight ramp over
// everything flat, so a bend in it is an edge.
SAMPLER2D(s_tex0,0);
SAMPLER2D(s_tex1,1); // The depth of the scene.
uniform vec4 u_texel;
uniform vec4 u_ink; // x how dark, y how wide in pixels, z the size of a pixel one meter away, w 1 / the near plane
float depthAt(vec2 uv,vec2 o){return texture2DLod(s_tex1,uv+o*u_texel.xy*u_ink.y,0.0).r;}
void main(){
    float mine=depthAt(v_uv,vec2_splat(0.0)),l=depthAt(v_uv,vec2(-1.0,0.0)),r=depthAt(v_uv,vec2(1.0,0.0)),t=depthAt(v_uv,vec2(0.0,-1.0)),b=depthAt(v_uv,vec2(0.0,1.0));
    // The nearest of the five: so the sky beside a thing is in the line too.
    float close=max(1.0-min(mine,min(min(l,r),min(t,b))),0.0000001);
    float bend=(abs(l+r-2.0*mine)+abs(t+b-2.0*mine))/(close*u_ink.z*u_ink.y);
    float line_=smoothstep(0.7,1.4,bend)*saturate(close*u_ink.w*400.0); // Far away there is no room for lines.
    gl_FragColor=vec4(texture2DLod(s_tex0,v_uv,0.0).rgb*(1.0-u_ink.x*line_),1.0);
}
