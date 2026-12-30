#include "bgfx_compute.sh"
// Before cs_plants.sc: empties its lists. After it: makes a draw of each list.
BUFFER_RW(b_counts, uint, 0);
BUFFER_WO(b_orders, uvec4, 1);
uniform vec4 u_orders[385]; // x of the first: 1 to empty. Then for each list: corners, the first index or -1 without indices, room.
NUM_THREADS(64,1,1)
void main(){
    uint k=gl_GlobalInvocationID.x;
    if(k>=uint(u_orders[0].y)) return;
    if(u_orders[0].x>0.0){
        b_counts[k]=0u;
        return;
    }
    vec4 order=u_orders[k+1u];
    uint copies=min(b_counts[k],uint(order.z));
    if(order.y>=0.0){
        drawIndexedIndirect(b_orders,k,uint(order.x),copies,uint(order.y),0u,0u);
    }else{
        drawIndirect(b_orders,k,uint(order.x),copies,0u,0u);
    }
}
