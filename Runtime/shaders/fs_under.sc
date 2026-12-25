$input v_uv
#include <bgfx_shader.sh>
// The eye is in water: it takes away the light over the way, its own color the least, and the picture waves a little.
SAMPLER2D(s_tex0,0);
SAMPLER2D(s_tex1,1); // The depth of the scene.
uniform vec4 u_depthProj; // x homogeneous depth, z P22, w P32
uniform vec4 u_water;     // rgb its color, w meters that one sees in it
uniform vec4 u_waterMore; // x seconds, y the light in it
void main(){
    vec2 edge=min(v_uv,1.0-v_uv);
    vec2 uv=v_uv+vec2(sin(v_uv.y*21.0+u_waterMore.x*1.7),cos(v_uv.x*17.0+u_waterMore.x*1.3))*0.0035*saturate(min(edge.x,edge.y)*20.0);
    float d=texture2DLod(s_tex1,uv,0.0).r;
    float away=u_depthProj.w/((u_depthProj.x>0.5?d*2.0-1.0:d)-u_depthProj.z);
    vec3 body=u_water.rgb/max(max(u_water.r,max(u_water.g,u_water.b)),0.001);
    vec3 clear=exp(-max(away,0.0)/u_water.w*(1.8-1.3*body));
    gl_FragColor=vec4(texture2DLod(s_tex0,uv,0.0).rgb*clear+u_water.rgb*u_waterMore.y*(1.0-clear),1.0);
}
