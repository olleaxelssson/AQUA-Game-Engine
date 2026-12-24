$input v_uv
#include <bgfx_shader.sh>
// One pixel: the brightness that the eye is used to. It follows the mean of the picture.
SAMPLER2D(s_tex0,0);
SAMPLER2D(s_tex1,1); // The same pixel of the frame before.
uniform vec4 u_adapt; // x the part of the way in this frame
void main(){
    float sum=0.0;
    for(int y=0;y<16;y++)for(int x=0;x<16;x++){
        vec3 c=texture2DLod(s_tex0,(vec2(float(x),float(y))+0.5)/16.0,0.0).rgb;
        sum+=log(clamp(dot(c,vec3(0.2126,0.7152,0.0722)),0.0005,1000.0));
    }
    gl_FragColor=vec4_splat(mix(texture2DLod(s_tex1,vec2(0.5,0.5),0.0).r,exp(sum/256.0),u_adapt.x));
}
