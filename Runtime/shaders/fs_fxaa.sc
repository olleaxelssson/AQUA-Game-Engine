$input v_uv
#include <bgfx_shader.sh>
// Reduced FXAA after Timothy Lottes' FXAA 3.11 algorithm: blend along the local edge direction.
SAMPLER2D(s_tex0,0);
SAMPLER2D(s_tex1,1); // The scene. Its alpha says how much of this a pixel gets, see lit.sh.
uniform vec4 u_texel;
void main(){
    vec2 t=u_texel.xy;
    float nw=texture2D(s_tex0,v_uv+vec2(-t.x,-t.y)).a;
    float ne=texture2D(s_tex0,v_uv+vec2(t.x,-t.y)).a;
    float sw=texture2D(s_tex0,v_uv+vec2(-t.x,t.y)).a;
    float se=texture2D(s_tex0,v_uv+vec2(t.x,t.y)).a;
    vec4 m=texture2D(s_tex0,v_uv);
    float lo=min(m.a,min(min(nw,ne),min(sw,se)));
    float hi=max(m.a,max(max(nw,ne),max(sw,se)));
    vec2 dir=vec2(-((nw+ne)-(sw+se)),(nw+sw)-(ne+se));
    float reduce=max((nw+ne+sw+se)*(0.25/8.0),1.0/128.0);
    dir=clamp(dir/(min(abs(dir.x),abs(dir.y))+reduce),vec2_splat(-8.0),vec2_splat(8.0))*t;
    vec3 a=0.5*(texture2D(s_tex0,v_uv+dir*(1.0/3.0-0.5)).rgb+texture2D(s_tex0,v_uv+dir*(2.0/3.0-0.5)).rgb);
    vec3 b=a*0.5+0.25*(texture2D(s_tex0,v_uv-dir*0.5).rgb+texture2D(s_tex0,v_uv+dir*0.5).rgb);
    float lb=dot(b,vec3(0.299,0.587,0.114));
    // The most of the pixels around it, so that the outline of an impostor before other things gets all of it.
    float much=max(texture2D(s_tex1,v_uv).a,max(max(texture2D(s_tex1,v_uv+vec2(-t.x,-t.y)).a,texture2D(s_tex1,v_uv+vec2(t.x,-t.y)).a),
                                                max(texture2D(s_tex1,v_uv+vec2(-t.x,t.y)).a,texture2D(s_tex1,v_uv+vec2(t.x,t.y)).a)));
    gl_FragColor=vec4(mix(m.rgb,(lb<lo||lb>hi)?a:b,saturate(much)),1.0);
}
