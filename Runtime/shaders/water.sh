// The waves of a Water component. Waves in surface.hpp has the same sum for things that float.
uniform vec4 u_water;     // x height of the waves, y length of the longest, z how much foam, w meters that the eye sees into it
uniform vec4 u_waterMore; // x seconds, y the size in meters, z the speed of a river, w: there is a picture of what it mirrors
uniform vec4 u_waves;     // The phase of each wave.
vec4 waveLength(){return u_water.y*vec4(1.0,0.62,0.41,0.27);}
vec4 waveHeight(){return u_water.x*vec4(0.5,0.26,0.15,0.09);}
vec4 wavePhase(vec2 p){
    vec4 along=vec4(dot(p,vec2(0.9553,0.2955)),dot(p,vec2(0.6216,-0.7833)),dot(p,vec2(0.3624,0.9320)),dot(p,vec2(-0.4161,0.9093)));
    return along*6.283185/waveLength()-u_waves;
}
float waterHeight(vec2 p,float cell){ // cell: meters between the points of the mesh. Shorter waves only show in the normal.
    return dot(waveHeight()*saturate((waveLength()/max(cell,0.001)-2.0)*0.5),sin(wavePhase(p)));
}
