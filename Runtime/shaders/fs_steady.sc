$input v_uv
#include <bgfx_shader.sh>
// Antialiasing over several pictures, after "High Quality Temporal Supersampling" (Karis, 2014). Each picture is moved by a part of a pixel.
SAMPLER2D(s_tex0,0);
SAMPLER2D(s_tex1,1);    // The depth of the scene.
SAMPLER2D(s_visible,2); // The result of the picture before.
uniform mat4 u_before,u_now; // From the world to the picture, without the move.
uniform vec4 u_texel,u_shadowInfo,u_steady; // u_steady x: the part of the new picture
#include "motion.sh"
vec3 even(vec3 c){return c/(1.0+max(c.r,max(c.g,c.b)));} // A bright pixel does not win over the others.
vec3 back(vec3 c){return c/max(1.0-max(c.r,max(c.g,c.b)),0.0001);}
void main(){
    vec3 mine=even(max(texture2DLod(s_tex0,v_uv,0.0).rgb,vec3_splat(0.0))),low=mine,high=mine;
    vec2 near=v_uv;
    float front=texture2DLod(s_tex1,v_uv,0.0).r;
    for(int y=-1;y<=1;y++)for(int x=-1;x<=1;x++){
        vec2 uv=v_uv+vec2(float(x),float(y))*u_texel.xy;
        vec3 c=even(max(texture2DLod(s_tex0,uv,0.0).rgb,vec3_splat(0.0)));
        low=min(low,c);high=max(high,c);
        float d=texture2DLod(s_tex1,uv,0.0).r;
        if(d<front){front=d;near=uv;} // The edge of a thing moves with the thing.
    }
    vec2 from=v_uv-moved(near,front);
    vec3 old=clamp(even(max(texture2DLod(s_visible,from,0.0).rgb,vec3_splat(0.0))),low,high);
    float part=min(from.x,min(from.y,min(1.0-from.x,1.0-from.y)))<0.0?1.0:u_steady.x;
    gl_FragColor=vec4(back(mix(old,mine,part)),1.0);
}
