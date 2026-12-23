// The matrix of a vertex that follows up to four bones: three rows for each bone, as Lighting::poseMesh sets them.
uniform vec4 u_bones[384];
vec4 boneRow(vec4 joints,vec4 weights,int row){
    return u_bones[int(joints.x)*3+row]*weights.x+u_bones[int(joints.y)*3+row]*weights.y
          +u_bones[int(joints.z)*3+row]*weights.z+u_bones[int(joints.w)*3+row]*weights.w;
}
