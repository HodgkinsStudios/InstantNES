#include "cpu_internal.h"
#include <assert.h>
#include <stdio.h>
/* Isolate pixel composition from fetch and sprite evaluation timing. */
static void check(unsigned x,unsigned mask,unsigned bg,unsigned sprite,unsigned index,unsigned attr,int hit){
 in_system *s=in_create();assert(s);
 s->ppu_scanline=10;s->ppu_dot=x+1;s->ppu_mask=mask;
 s->ppu_bg_pattern_low=bg?0x8000:0;s->active_sprite_count=1;
 s->sprite_indices[0]=index;s->sprite_x[0]=x;s->sprite_attr[0]=attr;
 s->sprite_low[0]=sprite?((attr&0x40)?1:0x80):0;
 in_ppu_tick(s,1);
 assert(!!(s->ppu_status&0x40)==hit);in_destroy(s);
}
int main(void){
 check(20,0x1e,1,1,0,0,1);check(20,0x1e,0,1,0,0,0);
 check(20,0x1e,1,0,0,0,0);check(20,0x1e,1,1,1,0,0);
 check(20,0x1e,1,1,0,0x20,1);check(20,0x1e,1,1,0,0x40,1);
 check(3,0x1e,1,1,0,0,1);check(3,0x1c,1,1,0,0,0);
 check(3,0x1a,1,1,0,0,0);check(255,0x1e,1,1,0,0,0);
 check(20,0x0e,1,1,0,0,0);check(20,0x16,1,1,0,0,0);
 puts("Sprite hit composition passed");return 0;
}
