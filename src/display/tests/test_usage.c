#include <assert.h>
#include <stdio.h>
#include "../common/usage.h"
int main(void){
 unsigned n[2]={0};
 for(unsigned i=0;i<61;i++) {
    unsigned side=velvet_position_side(i);
    assert(us_key(i,side)==(int)n[side]++);
    assert(us_key(i,side^1)==-1);
 }
 assert(n[0]==32&&n[1]==29);
 for(unsigned i=61;i<77;i++)assert(us_key(i,0)<0&&us_key(i,1)<0);
 struct us_log log={.magic=US_MAGIC};
 log.pending[0]=23;
 assert(us_merge(&log,20999,true));assert(!us_merge(&log,20999,true));
 us_bucket(&log,21000)->count[3]=42;
 uint16_t m,e;us_mask(&log,21000,&m,&e);
 assert(m==3&&e==2&&us_index(m,0)==0&&us_index(m,1)==1&&us_index(m,2)==-1);
 assert(us_index(0x2000,0)==13);
 assert(us_add(UINT32_MAX-1,2)==UINT32_MAX);
 assert(us_clock_ok(21000,86399)&&!us_clock_ok(21000,86400));
 log.crc=velvet_crc32((uint8_t *)&log,offsetof(struct us_log,crc));
 assert(us_valid(&log));log.days[1].count[3]^=1;assert(!us_valid(&log));
 us_bucket(&log,21013)->count[4]=12;
 us_mask(&log,21013,&m,&e);assert(m==0x2001&&e==0);
 assert(us_bucket(&log,21013)->count[0]==0);
 printf("Usage journal %zu bytes, position map, time, wrap, masks, corruption OK\n",sizeof(log));
}
