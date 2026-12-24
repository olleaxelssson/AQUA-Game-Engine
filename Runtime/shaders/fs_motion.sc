$input v_uv
#include <bgfx_shader.sh>
// The picture blurs along the way that it moved.
SAMPLER2D(s_tex0,0);
SAMPLER2D(s_tex1,1); // The depth of the scene.
uniform mat4 u_before,u_now;
uniform vec4 u_shadowInfo,u_steady; // u_steady x: the part of the way
#include "motion.sh"
void main(){
    vec2 way=moved(v_uv,texture2DLod(s_tex1,v_uv,0.0).r)*u_steady.x;
    way*=min(1.0,0.06/max(length(way),0.00001));
    vec3 sum=vec3_splat(0.0);
    for(int i=0;i<12;i++) sum+=texture2DLod(s_tex0,clamp(v_uv+way*((float(i)+0.5)/12.0-0.5),0.001,0.999),0.0).rgb;
    gl_FragColor=vec4(sum/12.0,1.0);
}
