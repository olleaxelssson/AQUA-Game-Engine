// The parts that the code of a surface graph uses, see shading.cpp. That code comes after this.
uniform vec4 u_own[2]; // [0]: its numbers, [1]: x seconds, yzw the eye
float ownHash(vec3 p){
    p=fract(p*0.1031);
    p+=dot(p,p.zyx+31.32);
    return fract((p.x+p.y)*p.z);
}
float ownSoft(vec3 p){
    vec3 i=floor(p),f=p-i;
    f=f*f*(3.0-2.0*f);
    return mix(mix(mix(ownHash(i),ownHash(i+vec3(1.0,0.0,0.0)),f.x),mix(ownHash(i+vec3(0.0,1.0,0.0)),ownHash(i+vec3(1.0,1.0,0.0)),f.x),f.y),
               mix(mix(ownHash(i+vec3(0.0,0.0,1.0)),ownHash(i+vec3(1.0,0.0,1.0)),f.x),mix(ownHash(i+vec3(0.0,1.0,1.0)),ownHash(i+vec3(1.0,1.0,1.0)),f.x),f.y),f.z);
}
float ownRich(vec3 p){return 0.55*ownSoft(p)+0.27*ownSoft(p*2.03+7.1)+0.18*ownSoft(p*4.1+3.7);}
float ownCells(vec3 p){ // How far the nearest of the points is that lie one in each cell.
    vec3 i=floor(p),f=p-i;
    float best=8.0;
    for(int x=-1;x<=1;x++) for(int y=-1;y<=1;y++) for(int z=-1;z<=1;z++){
        vec3 c=vec3(float(x),float(y),float(z)),to=c+vec3(ownHash(i+c),ownHash(i+c+19.7),ownHash(i+c+43.1))-f;
        best=min(best,dot(to,to));
    }
    return saturate(sqrt(best));
}
