$input v_world, v_norm, v_uv, v_tangent
#include <bgfx_shader.sh>
uniform vec4 u_spectrum;
uniform vec4 u_eyeRough;
float hash3(vec3 p){
    p=fract(p*vec3(0.1099,0.1131,0.1013));
    p+=dot(p,p.yzx+31.7);
    return fract((p.x+p.z)*p.y);
}
float turbulence(vec3 p){
    vec3 a=floor(p),f=fract(p);
    f=f*f*(3.0-2.0*f);
    vec3 i=vec3(1.0,0.0,0.0),j=i.yxz,k=i.zyx;
    return mix(mix(mix(hash3(a),hash3(a+i),f.x),mix(hash3(a+j),hash3(a+i+j),f.x),f.y),
        mix(mix(hash3(a+k),hash3(a+i+k),f.x),mix(hash3(a+j+k),hash3(a+i+j+k),f.x),f.y),f.z);
}
void main(){
    vec3 ray=normalize(v_world-u_eyeRough.xyz);
    float time=u_spectrum.y;
    float light=saturate(u_spectrum.z*0.16+u_spectrum.w*0.27);
    vec3 white=vec3(0.93,1.01,1.09)*light;
    if(u_spectrum.x>0.5){
        // Integrate an ellipsoid of moving droplets along the camera ray.
        vec3 scale=vec3(1.05,1.6,2.4);
        vec3 o=(v_world-v_tangent.xyz)*scale,r=ray*scale;
        float mid=-dot(o,r)/dot(r,r);
        vec3 closest=o+mid*r;
        float chord=1.0-dot(closest,closest);
        if(chord<=0.0) discard;
        float halfLen=sqrt(chord/dot(r,r)),sum=0.0;
        for(int i=0;i<8;i++){
            float s=mid+halfLen*((float(i)+0.5)*0.25-1.0);
            vec3 q=o+s*r;
            float density=turbulence((v_world+s*ray-vec3(time*1.7,time*0.85,0.0))*5.0);
            sum+=max(0.0,1.0-dot(q,q))*smoothstep(0.27,0.8,density);
        }
        gl_FragColor=vec4(white,1.0-exp(-sum*halfLen*0.37*v_tangent.w));
    }else{
        float t=v_uv.x;
        vec3 n=normalize(v_norm);
        float lace=turbulence((v_world-vec3(time*2.0,0.0,0.0))*6.0);
        float detail=turbulence(v_world*18.0-vec3(time*3.0,0.0,0.0));
        float flecks=0.65*lace+0.35*detail;
        float edge=smoothstep(0.57,0.95,t+0.65*(flecks-0.42));
        float shine=pow(1.0-abs(dot(n,ray)),4.0);
        vec3 color=mix(vec3(0.018,0.18,0.24),vec3(0.09,0.49,0.58),saturate(n.y+0.35))*light;
        color=mix(color,white,saturate(edge*(0.36+0.6*flecks)+shine*0.23));
        gl_FragColor=vec4(color,smoothstep(0.0,0.63,v_uv.y)*smoothstep(0.09,0.55,t)*(1.0-smoothstep(0.86,1.08,t+0.23*(0.5-flecks)))*0.92);
    }
}
