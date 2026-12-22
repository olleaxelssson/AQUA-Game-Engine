$input v_uv, v_light
#include <bgfx_shader.sh>
uniform vec4 u_drop; // w snow
void main(){
    vec2 p=v_uv*2.0-1.0;
    float a=u_drop.w>0.5?1.0-smoothstep(0.5,1.0,length(p)):(1.0-abs(p.x)*0.5)*(1.0-abs(p.y));
    gl_FragColor=vec4(v_light.rgb,v_light.a*a);
}
