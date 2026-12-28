#include <assert.h>
#include "../../src/wiiu/home_network.h"
int main(void) {
    // Block 0 completed, expecting block 1. Its absence is visible only
    // when a later block or the next frame arrives.
    assert(home_network_incomplete(0,20,7,7,1,2));
    assert(home_network_incomplete(0,20,7,8,1,0));
    assert(!home_network_incomplete(0,20,7,7,1,1));
    assert(!home_network_incomplete(1,20,7,7,1,2));
    assert(!home_network_incomplete(0,0,7,8,0,0));
    HomeNetwork start={0};
    home_network_frame(&start,4,0,0);
    home_network_frame(&start,4,0,1);
    assert(start.gaps==3 && !start.intervals);
    HomeNetwork n={0};
    unsigned char b[40];
    home_network_frame(&n,UINT32_MAX,UINT32_MAX-899,UINT32_MAX-9);
    home_network_frame(&n,0,900,11);
    home_network_frame(&n,0,900,19);
    home_network_frame(&n,UINT32_MAX,0,20);
    home_network_frame(&n,3,6300,71);
    home_network_block(&n,20,19,true);
    home_network_block(&n,30,26,false);
    home_network_block(&n,2,4,true);
    home_network_pack(&n,0x44332211,2,b);
    assert(b[0]==1 && b[4]==0x11 && b[7]==0x44 && b[8]==2);
    assert(b[12]==50 && b[16]==1 && b[20]==4 && b[24]==2);
    assert(b[32]==232 && b[33]==3 && b[36]==1);
    home_network_frame(&n,4,8100,91);
    assert(!n.expected && !n.repaired && !n.gaps && !n.residual && n.intervals==1 && !n.jitterSum);
}
