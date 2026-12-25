#include "cpu_internal.h"
#include <stdio.h>
#include <assert.h>
int main(void){unsigned count=0;for(unsigned op=0;op<256;op++){in_system*s=in_create();s->has_rom=1;s->cpu_bus_clock_active=1;s->cpu.pc=0x300;s->cpu.sp=0xfc;s->cpu.x=s->cpu.y=1;s->cpu.p=0x24;s->ram[0x300]=op;s->ram[0x301]=0x40;s->ram[0x302]=4;in_cpu_micro m={0};int r=0;unsigned n=0;while(!r&&n++<10){uint64_t t=s->master_cpu_cycles;r=in_cpu_micro_resume(s,&m);if(r>=0)assert(s->master_cpu_cycles==t+1);}if(r==1)count++;else {assert((op&15)==2 && op!=0x82 && op!=0xa2 && op!=0xc2 && op!=0xe2);printf("%02x ",op); }in_destroy(s);}assert(count==244);printf("\n%u migrated\n",count);}
