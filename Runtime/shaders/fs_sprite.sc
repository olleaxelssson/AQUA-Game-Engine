$input v_uv, v_light, v_tint, v_world
#include <bgfx_shader.sh>
SAMPLER2D(s_base,0);
SAMPLER2D(s_lamps,13); // Of each lamp a row: how far it shines in 256 directions, from -x and turning left.
uniform vec4 u_flat; // x: the light everywhere. 1: no lamps, each picture has its own colors.
uniform vec4 u_lightCount;
uniform vec4 u_lightPos[16]; // As in lit.sh.
uniform vec4 u_lightDir[16];
uniform vec4 u_lightColor[16];
uniform vec4 u_lightCone[16];
float open(float row,float column,float far){ // The light goes a little into what stops it, so that walls show.
    float stop=texture2DLod(s_lamps,vec2((column+0.5)/256.0,(row+0.5)/16.0),0.0).x;
    return 1.0-smoothstep(stop+0.05,stop+0.6,far);
}
vec3 lamps(vec2 at){ // Each lamp hangs 1 m in front of the pictures, whatever their layer.
    vec3 sum=vec3_splat(u_flat.x);
    for(int i=0;i<16;i++){
        if(float(i)>=u_lightCount.x) break;
        vec4 P=u_lightPos[i], D=u_lightDir[i], K=u_lightCone[i];
        float k=1.0;
        if(P.w>0.5){
            vec3 away=vec3(at-P.xy,1.0);
            float far=length(away);
            k=1.0/(far*far);
            if(D.w>0.0){float w=saturate(1.0-pow(length(away.xy)/D.w,4.0));k*=w*w;}
            float column=(atan2(away.y,away.x)/6.2831853+0.5)*256.0-0.5;
            k*=mix(open(float(i),floor(column),length(away.xy)),open(float(i),floor(column)+1.0,length(away.xy)),fract(column));
            if(P.w>1.5) k*=smoothstep(K.y,max(K.x,K.y+0.0001),dot(away/far,D.xyz));
        }
        sum+=u_lightColor[i].rgb*k/3.141593;
    }
    return sum/max(1.0,max(sum.r,max(sum.g,sum.b))); // Never brighter than by day, and a strong lamp keeps its color.
}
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
    vec3 lit=u_flat.x<1.0?lamps(v_world.xy):vec3_splat(1.0);
    gl_FragColor=vec4(pow(c.rgb,vec3_splat(2.2))*pow(v_light.rgb,vec3_splat(2.2))*lit,c.a);
}
