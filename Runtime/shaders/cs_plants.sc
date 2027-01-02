#include "bgfx_compute.sh"
// Picks how to draw each plant of a field, for one part of one kind: what Lighting::Data::pickOnCard has put into numbers.
// A plant goes into the lists of the view and of the shadow maps that see it. cs_orders.sc makes draws of the lists.
BUFFER_RO(b_roots, vec4, 0); // Three for each plant: place and size; cosine and sine of its turn, shade, number; kind and square.
BUFFER_RW(b_counts, uint, 1);
BUFFER_WO(b_picked, vec4, 2); // Five for each copy: i_data0 to 4 of vs_many.sc.
uniform vec4 u_plants[272];
uniform vec4 u_slots[192]; // For each list its first copy and its room. Two in one.
bool sees(int first,vec3 p,float r){
    // A positive sum of inward planes also contains the entire frustum.
    // Test the diagonal at corners without shrinking the wind-expanded sphere.
    vec3 inward=vec3_splat(0.0);
    float gap=0.0;
    for(int i=0;i<6;i++){
        vec4 plane=u_plants[first+i];
        float d=dot(plane.xyz,p)+plane.w;
        if(d < -r) return false;
        if(d<0.0){inward+=plane.xyz;gap-=d;}
    }
    return gap <= r*length(inward)+0.0001;
}
bool reaches(int c,vec3 p,float r){ // Receivers::reaches.
    float enter=0.0,leave=1e30;
    bool ok=true;
    for(int i=0;i<6;i++){
        vec4 side=u_plants[42+c*6+i];
        float gap=dot(side.xyz,p)+side.w+r+u_plants[15+c].y,slope=-dot(u_plants[14].xyz,side.xyz);
        if(slope>0.0) enter=max(enter,-gap/slope);
        else if(slope<0.0) leave=min(leave,-gap/slope);
        else if(gap<0.0) ok=false;
    }
    return ok&&enter<=leave;
}
void put(float list,vec4 a,vec4 b,vec4 c,vec4 d,vec4 e){
    int k=int(list);
    vec4 two=u_slots[k/2];
    vec2 room=k-(k/2)*2==0?two.xy:two.zw;
    uint n=0u;
    atomicFetchAndAdd(b_counts[k],1u,n);
    if(n<uint(room.y)){
        uint to=(uint(room.x)+n)*5u;
        b_picked[to]=a;
        b_picked[to+1u]=b;
        b_picked[to+2u]=c;
        b_picked[to+3u]=d;
        b_picked[to+4u]=e;
    }
}
float one(vec4 v,int i){return i==0?v.x:i==1?v.y:i==2?v.z:v.w;}
vec3 placed(vec3 v,float c,float s,float size){return vec3(v.x*c-v.z*s,v.y*size,v.z*c+v.x*s);}
NUM_THREADS(64,1,1)
void main(){
    uint me=gl_GlobalInvocationID.x;
    if(me>=uint(u_plants[0].x)) return;
    vec4 root=b_roots[me*3u],turn=b_roots[me*3u+1u],where_=b_roots[me*3u+2u];
    if(where_.x!=u_plants[0].y||turn.w>=u_plants[0].z) return;
    int square=int(where_.y);
    uint four=uint(one(u_plants[60+square/16],(square/4)-(square/16)*4));
    uint seen=(four>>uint((square-(square/4)*4)*4))&15u; // Bit 0: the view. 1 to 3: the shadow maps of the sun.
    if(seen==0u) return;
    vec3 at=u_plants[2].xyz*root.x+u_plants[3].xyz*root.y+u_plants[4].xyz*root.z+u_plants[5].xyz,eye=u_plants[1].xyz;
    float reach=u_plants[6].x*where_.z,size=root.w*min(1.0,(reach-length(at-eye))/(reach*0.15));
    if(size<=0.0) return;
    float c=turn.x*size,s=turn.y*size;
    vec3 center=placed(u_plants[7].xyz,c,s,size)+at;
    float wide=u_plants[8].x*size+u_plants[6].y*u_plants[6].z*u_plants[6].w*size,scale=u_plants[7].w*size,radius=u_plants[8].z;
    bool view=(seen&1u)!=0u&&sees(18,center,wide);
    bool sun0=(seen&2u)!=0u&&sees(24,center,wide)&&reaches(0,center,wide);
    bool sun1=(seen&4u)!=0u&&sees(30,center,wide)&&reaches(1,center,wide);
    bool sun2=(seen&8u)!=0u&&sees(36,center,wide)&&reaches(2,center,wide);
    if(!view&&!sun0&&!sun1&&!sun2) return;
    float away=max(length(center-eye)-radius*scale,u_plants[1].w)/scale+radius; // For a plant of scale 1.
    vec3 x=placed(u_plants[9].xyz,c,s,size),y=placed(u_plants[10].xyz,c,s,size),z=placed(u_plants[11].xyz,c,s,size),w=placed(u_plants[12].xyz,c,s,size)+at;
    float bend=u_plants[6].y>0.0?u_plants[6].y/(u_plants[6].z*size):0.0;
    if(u_plants[8].w!=0.0){ // Two jobs share these plants: 1 has those with pictures from above, -1 those seen from below. As fromUnder.
        vec3 d=eye-center,a=cross(y,z),b=cross(z,x),e=cross(x,y);
        vec3 from=vec3(dot(a,d),dot(b,d),dot(e,d))*(dot(x,a)<0.0?-1.0:1.0);
        if((from.y< -u_plants[14].w*length(from))!=(u_plants[8].w<0.0)) return;
    }
    vec4 tint=vec4(u_plants[13].xyz*turn.z,u_plants[8].y);
    int pieces=int(u_plants[0].w);
    for(int i=0;i<pieces;i++){
        int p=96+i*11;
        vec4 span=u_plants[p],shown=u_plants[p+1],more=u_plants[p+2];
        if(away<span.x||away>=span.y) continue;
        if(view&&shown.z>=0.0) put(shown.z,vec4(x,shown.x+shown.y/away),vec4(y,bend),vec4(z,at.y),vec4(w,1.0),tint);
        if(view&&shown.w>=0.0) put(shown.w,vec4(x,more.x+more.y/away),vec4(y,bend),vec4(z,at.y),vec4(w,1.0),tint);
        for(int m=0;m<3;m++){
            if(!(m==0?sun0:m==1?sun1:sun2)) continue;
            float texel=u_plants[15+m].x/scale;
            int level=int(span.w);
            while(level+1<int(span.z)&&one(u_plants[p+3+(level+1)/4],(level+1)-((level+1)/4)*4)<=texel) level++;
            float list=one(u_plants[p+5+m*2+level/4],level-(level/4)*4);
            if(list>=0.0) put(list,vec4(x,0.0),vec4(y,bend),vec4(z,at.y),vec4(w,1.0),tint);
        }
    }
}
