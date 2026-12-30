// Light that the air sends to the eye. Needs lit.sh with MIST.
float henyey(float turn,float g){return (1.0-g*g)/pow(1.0+g*g-2.0*g*turn,1.5);} // 1 is the same to all sides.
// What the lamps bring to a place in the air. ray: from the eye to it, g: how much of the light goes on ahead.
vec3 lampsInAir(vec3 p,vec3 ray,float g){
    vec3 sum=vec3_splat(0.0);
    vec2 list=lampsAt(p);
    LOOP for(int k=0;k<80;k++){
        if(float(k)>=list.y) break;
        Lamp lamp=lampOf(k,list);
        vec4 P=lamp.pos,D=lamp.dir,K=lamp.cone;
        float att=1.0;
        vec3 to=-D.xyz;
        if(P.w>0.5){
            vec3 way=P.xyz-p;
            float d2=max(dot(way,way),0.0001);
            to=way*inversesqrt(d2);
            att=1.0/max(d2,0.25);
            if(D.w>0.0){float f=saturate(1.0-pow(sqrt(d2)/D.w,4.0));att*=f*f;}
            if(P.w>1.5) att*=saturate((dot(-to,normalize(D.xyz))-K.y)/max(K.x-K.y,0.0001));
            att*=beamOf(lamp,k,-to);
            if(K.z>0.5&&att>0.0001) att*=lampShadow(p,vec3_splat(0.0),P,D,K);
        }
        sum+=lamp.color.rgb*att*(g>0.0?henyey(dot(ray,normalize(to)),g):1.0);
    }
    return sum;
}
