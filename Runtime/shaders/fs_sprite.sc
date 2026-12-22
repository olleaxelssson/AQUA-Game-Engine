$input v_uv, v_light, v_tint
#include <bgfx_shader.sh>
SAMPLER2D(s_base,0);
void main(){
    vec2 size=abs(v_tint.zw);
    vec4 c;
    if(max(size.x,size.y)>1.0001) c=texture2D(s_base,v_uv); // Repeated.
    else{ // Stay half a pixel inside, so that the neighbors on a sheet do not shine through.
        vec2 low=min(v_tint.xy,v_tint.xy+v_tint.zw),half_=0.5/vec2(textureSize(s_base,0));
        vec2 uv=clamp(v_uv,low+half_,low+size-half_);
        if(min(size.x,size.y)<0.9999) c=texture2DLod(s_base,uv,0.0);
        else c=texture2D(s_base,uv);
    }
    c.a*=v_light.a;
    if(c.a<0.004) discard;
    gl_FragColor=vec4(pow(c.rgb,vec3_splat(2.2))*pow(v_light.rgb,vec3_splat(2.2)),c.a);
}
