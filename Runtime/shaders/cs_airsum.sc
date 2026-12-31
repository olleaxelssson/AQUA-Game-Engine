#include "bgfx_compute.sh"
#include "airgrid.sh"
#include "atmosphere.sh"
// From the eye outwards: the light of all blocks up to the end of this one, less what the fog between them and the eye takes away.
SAMPLER3D(s_air,1);
IMAGE3D_WO(i_air,rgba16f,0);
NUM_THREADS(8,8,1)
void main(){
    ivec3 size=ivec3(u_air[3].xyz);
    ivec2 at=ivec2(gl_GlobalInvocationID.xy);
    if(at.x>=size.x||at.y>=size.y) return;
    float long_=length(airWay((vec2(at)+0.5)/u_air[3].xy)),before=0.0;
    vec3 sum=vec3_splat(0.0),left=vec3_splat(1.0);
    for(int z=0;z<size.z;z++){
        vec4 here=texelFetch(s_air,ivec3(at,z),0);
        float to=airDepth(float(z+1)/u_air[3].z);
        vec3 keeps=exp(-airExtinction()*here.a*(to-before)*long_);
        // Avoid cancellation of 1-exp(-tau) in the nearest, thinnest slices.
        float ds=(to-before)*long_,tau=here.a*ds;
        vec3 integral=tau<0.002?airExtinction()*ds*(1.0-0.5*airExtinction()*tau):(1.0-keeps)/max(here.a,0.0000001);
        sum+=left*here.rgb*integral;
        left*=keeps,before=to;
        imageStore(i_air,ivec3(at,z),vec4(sum,left.g));
    }
}
