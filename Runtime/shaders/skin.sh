// The matrix of a vertex that follows up to four bones: three rows for each bone, as Lighting::poseMesh sets them.
uniform vec4 u_bones[384];
uniform vec4 u_shapes[32]; // How much of each shape, as of a face.
SAMPLER2D(s_shapes,11);    // Two texels for each move of a corner: how far and by which shape, and the change of its normal.
// moves: the first one of this corner, and how many.
void shapeCorner(vec2 moves,inout vec3 at,inout vec3 normal){
    int first=int(moves.x),count=int(moves.y);
    for(int i=first;i<first+count;i++){
        vec4 move=texelFetch(s_shapes,ivec2((i*2)%2048,i/1024),0);
        int shape=int(move.w);
        float much=u_shapes[shape/4][shape%4];
        if(much!=0.0){
            at+=move.xyz*much;
            normal+=texelFetch(s_shapes,ivec2((i*2)%2048+1,i/1024),0).xyz*much;
        }
    }
}
vec4 boneRow(vec4 joints,vec4 weights,int row){
    return u_bones[int(joints.x)*3+row]*weights.x+u_bones[int(joints.y)*3+row]*weights.y
          +u_bones[int(joints.z)*3+row]*weights.z+u_bones[int(joints.w)*3+row]*weights.w;
}
