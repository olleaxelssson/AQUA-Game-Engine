// Numbers from 0 to 1 that look like chance, after "Hash without Sine" (Dave Hoskins, 2014, MIT).
float chance(float a,float b){
    vec3 p=fract(vec3(a,b,a)*0.1031);
    p+=dot(p,p.yzx+33.33);
    return fract((p.x+p.y)*p.z);
}
float some(float own,float which,float vary){return 1.0+vary*(chance(own*977.0,which*31.7)*2.0-1.0);} // Around 1, for one value of one particle.
