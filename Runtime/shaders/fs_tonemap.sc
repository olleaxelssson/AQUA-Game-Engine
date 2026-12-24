$input v_uv
#include <bgfx_shader.sh>
// HDR scene (s_tex0) plus bloom (s_tex1 scaled by u_post.y), exposure u_post.z, ACES fit, sRGB gamma.
// Alpha carries luma for FXAA.
SAMPLER2D(s_tex0,0);
SAMPLER2D(s_tex1,1);
uniform vec4 u_post;
uniform vec4 u_grade; // contrast, saturation, vignette
uniform vec4 u_gradeTint;
void main(){
    if(u_post.w>0.5&&u_post.w<1.5){ // Debug view: already display values.
        vec3 plain=saturate(texture2D(s_tex0,v_uv).rgb);
        gl_FragColor=vec4(plain,dot(plain,vec3(0.299,0.587,0.114)));
        return;
    }
    vec3 x=(texture2D(s_tex0,v_uv).rgb+texture2D(s_tex1,v_uv).rgb*u_post.y)*u_post.z;
    if(u_post.w<0.5) x=saturate((x*(2.51*x+0.03))/(x*(2.43*x+0.59)+0.14)); // Narkowicz ACES approximation. A 2D level keeps its colors.
    x=saturate(x);
    vec3 c=pow(x,vec3_splat(1.0/2.2));
    c=mix(vec3_splat(dot(c,vec3(0.299,0.587,0.114))),c,u_grade.y)*u_gradeTint.rgb;
    c=(c-0.5)*u_grade.x+0.5;
    c=saturate(c*(1.0-u_grade.z*smoothstep(0.25,0.75,length(v_uv-0.5))));
    gl_FragColor=vec4(c,dot(c,vec3(0.299,0.587,0.114)));
}
