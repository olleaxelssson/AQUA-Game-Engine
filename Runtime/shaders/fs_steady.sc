$input v_uv
#include <bgfx_shader.sh>
// Antialiasing over several pictures, after "High Quality Temporal Supersampling" (Karis, 2014). Each picture is moved by a part of a pixel.
SAMPLER2D(s_tex0,0);
SAMPLER2D(s_tex1,1);    // The depth of the scene.
SAMPLER2D(s_visible,2); // The result of the picture before.
uniform mat4 u_before,u_now; // From the world to the picture, without the move.
uniform vec4 u_texel,u_shadowInfo,u_steady; // u_steady x: the part of the new picture, y its size beside the result, zw how far it is moved
#include "motion.sh"
vec3 even(vec3 c){return c/(1.0+max(c.r,max(c.g,c.b)));} // A bright pixel does not win over the others.
vec3 back(vec3 c){return c/max(1.0-max(c.r,max(c.g,c.b)),0.0001);}
// The picture before between its pixels, sharp: Catmull-Rom with nine looks, after Matt Pettineo, 2016, MIT License, see ThirdParty/ShaderParts/LICENSE.
vec3 kept(vec2 uv){
    vec2 size=vec2(textureSize(s_visible,0)),at=uv*size,mid=floor(at-0.5)+0.5,f=at-mid;
    vec2 w0=f*(-0.5+f*(1.0-0.5*f)),w1=1.0+f*f*(-2.5+1.5*f),w2=f*(0.5+f*(2.0-1.5*f)),w3=f*f*(-0.5+0.5*f),w=w1+w2;
    vec2 a=(mid-1.0)/size,b=(mid+w2/w)/size,c=(mid+2.0)/size;
    vec3 sum=texture2DLod(s_visible,vec2(a.x,a.y),0.0).rgb*w0.x*w0.y+texture2DLod(s_visible,vec2(b.x,a.y),0.0).rgb*w.x*w0.y+texture2DLod(s_visible,vec2(c.x,a.y),0.0).rgb*w3.x*w0.y
            +texture2DLod(s_visible,vec2(a.x,b.y),0.0).rgb*w0.x*w.y+texture2DLod(s_visible,b,0.0).rgb*w.x*w.y+texture2DLod(s_visible,vec2(c.x,b.y),0.0).rgb*w3.x*w.y
            +texture2DLod(s_visible,vec2(a.x,c.y),0.0).rgb*w0.x*w3.y+texture2DLod(s_visible,vec2(b.x,c.y),0.0).rgb*w.x*w3.y+texture2DLod(s_visible,c,0.0).rgb*w3.x*w3.y;
    return max(sum,vec3_splat(0.0));
}
// A smaller picture: its pixels near this one count by how near they are. What the pictures before found stays while it fits.
// After "High Quality Temporal Supersampling" too, and Yang, Liu and Salvi, "A Survey of Temporal Antialiasing Techniques", 2020.
vec3 larger(vec2 uv0){
    vec2 at=(uv0+u_steady.zw)/u_texel.xy,mid=floor(at)+0.5,near=uv0;
    vec3 sum=vec3_splat(0.0),low=vec3_splat(1.0),high=low*0.0;
    float all=0.0,best=0.0,front=2.0;
    for(int y=-1;y<=1;y++)for(int x=-1;x<=1;x++){
        vec2 place=mid+vec2(float(x),float(y)),uv=place*u_texel.xy,away=(place-at)/u_steady.y;
        vec3 c=even(max(texture2DLod(s_tex0,uv,0.0).rgb,vec3_splat(0.0)));
        // Keep a nonzero reconstruction footprint even at one-third resolution.
        float k=exp(-4.0*dot(away,away)*min(1.0,4.0*u_steady.y*u_steady.y)),d=texture2DLod(s_tex1,uv,0.0).r;
        sum+=c*k;all+=k;best=max(best,k);
        low=min(low,c);high=max(high,c);
        if(d<front){front=d;near=uv;}
    }
    vec3 mine=sum/max(all,0.00001);
    vec2 way=moved(near,front),from=uv0-way;
    // While nothing moves, what one picture misses can still be there: a thin line, a grain.
    vec3 room=(high-low)*0.5*saturate(1.0-4.0*length(way*vec2(textureSize(s_visible,0))));
    vec3 old=clamp(even(kept(from)),low-room,high+room);
    float part=min(from.x,min(from.y,min(1.0-from.x,1.0-from.y)))<0.0?1.0:u_steady.x>0.99?1.0:u_steady.x*max(best*1.2,0.05);
    return back(mix(old,mine,part));
}
void main(){
    if(u_steady.y<0.999){gl_FragColor=vec4(larger(v_uv),1.0);return;}
    vec3 mine=even(max(texture2DLod(s_tex0,v_uv,0.0).rgb,vec3_splat(0.0))),low=mine,high=mine;
    // Opposite pairs approximate the edge tangent without extra texture fetches.
    vec3 horizontal=vec3_splat(0.0),vertical=horizontal;
    vec2 near=v_uv;
    float front=texture2DLod(s_tex1,v_uv,0.0).r;
    for(int y=-1;y<=1;y++)for(int x=-1;x<=1;x++){
        vec2 uv=v_uv+vec2(float(x),float(y))*u_texel.xy;
        vec3 c=even(max(texture2DLod(s_tex0,uv,0.0).rgb,vec3_splat(0.0)));
        if(y==0 && x!=0) horizontal+=0.5*c;
        if(x==0 && y!=0) vertical+=0.5*c;
        low=min(low,c);high=max(high,c);
        float d=texture2DLod(s_tex1,uv,0.0).r;
        if(d<front){front=d;near=uv;} // The edge of a thing moves with the thing.
    }
    vec2 from=v_uv-moved(near,front);
    vec3 history=even(kept(from));
    vec3 old=clamp(history,low,high);
    float part=min(from.x,min(from.y,min(1.0-from.x,1.0-from.y)))<0.0?1.0:u_steady.x;
    // Favor the direction with less curvature on high-contrast edges.
    // On cuts and disocclusions there is little trustworthy history.
    vec3 luma=vec3(0.2126,0.7152,0.0722);
    float h=abs(dot(horizontal-mine,luma)),v=abs(dot(vertical-mine,luma));
    vec3 spatial=mix(horizontal,vertical,h/(h+v+0.0001));
    float edge=smoothstep(0.035,0.18,dot(high-low,luma));
    float reject=smoothstep(0.01,0.12,length(history-old));
    if(u_steady.x>0.99) {reject=1.0;old=mine;}
    part=mix(part,1.0,reject);
    mine=mix(mine,spatial,0.32*edge*part);
    gl_FragColor=vec4(back(mix(old,mine,part)),1.0);
}
