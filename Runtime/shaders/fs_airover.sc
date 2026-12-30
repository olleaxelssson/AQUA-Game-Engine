$input v_uv
#include <bgfx_shader.sh>
#include "airgrid.sh"
// Adds the light in the fog to the picture. The fog itself is there already, see fog.sh.
SAMPLER2D(s_tex0,0); // The depth of the scene.
SAMPLER3D(s_air,1);
uniform vec4 u_depthProj;  // x homogeneous depth, z P22, w P32
uniform vec4 u_shadowInfo; // x: y sign
void main(){
    float d=texture2DLod(s_tex0,v_uv,0.0).r;
    vec2 uv=vec2(v_uv.x,u_shadowInfo.x>0.0?v_uv.y:1.0-v_uv.y);
    float ahead_=u_depthProj.w/((u_depthProj.x>0.5?d*2.0-1.0:d)-u_depthProj.z-dot(uv*2.0-1.0,vec2(u_air[4].w,u_air[5].w)));
    float t=(d<1.0&&ahead_>0.0?min(airPlace(ahead_),1.0):1.0)*u_air[3].z;
    gl_FragColor=vec4(texture3DLod(s_air,vec3(uv,(t-0.5)/u_air[3].z),0.0).rgb*min(t,1.0),0.0); // A block has the sum up to its end.
}
