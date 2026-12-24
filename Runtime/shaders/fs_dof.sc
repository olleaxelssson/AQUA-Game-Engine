$input v_uv
#include <bgfx_shader.sh>
// Depth of field, after the method of Dennis Gustafsson, "Bokeh depth of field in a single pass" (2018). The code is our own.
SAMPLER2D(s_tex0,0);
SAMPLER2D(s_tex1,1); // The depth of the scene.
uniform vec4 u_texel;
uniform vec4 u_depthProj; // x homogeneous depth, z P22, w P32
uniform vec4 u_dof;       // x meters to what is sharp, y how fast it gets blurred in pixels, z the most
float ahead(vec2 uv){
    float d=texture2DLod(s_tex1,uv,0.0).r;
    return u_depthProj.w/((u_depthProj.x>0.5?d*2.0-1.0:d)-u_depthProj.z);
}
float blurAt(float z){return min(u_dof.y*abs(z-u_dof.x)/max(z,0.01),u_dof.z);}
void main(){
    float z=ahead(v_uv),mine=blurAt(z),n=1.0;
    vec3 sum=texture2DLod(s_tex0,v_uv,0.0).rgb;
    for(int i=0;i<48;i++){
        float r=sqrt((float(i)+0.5)/48.0)*u_dof.z,turn=float(i)*2.39996;
        vec2 uv=v_uv+vec2(cos(turn),sin(turn))*r*u_texel.xy;
        float there=ahead(uv),size=blurAt(there);
        if(there>z) size=min(size,mine*2.0); // What is behind does not run over a sharp edge.
        sum+=mix(sum/n,min(texture2DLod(s_tex0,uv,0.0).rgb,vec3_splat(64.0)),smoothstep(r-1.5,r+1.5,size));
        n+=1.0;
    }
    gl_FragColor=vec4(sum/n,1.0);
}
