$input v_uv, v_light
#include <bgfx_shader.sh>
SAMPLER2D(s_base,0);
uniform vec4 u_drop; // x glow, y has a texture
void main(){
    vec4 c=texture2D(s_base,vec2(v_uv.x,1.0-v_uv.y));
    if(u_drop.y<0.5){vec2 p=v_uv*2.0-1.0; float a=saturate(1.0-dot(p,p)); c=vec4(1.0,1.0,1.0,a*a);}
    float a=c.a*v_light.a;
    gl_FragColor=vec4(pow(c.rgb,vec3_splat(2.2))*v_light.rgb*a,u_drop.x>0.0?0.0:a); // What glows adds its light and covers nothing.
}
