#include "cpu_internal.h"
#include <stdio.h>
#include <stdlib.h>
#define CHECK(x) do { if(!(x)){fprintf(stderr,"line %d: %s\n",__LINE__,#x);return 1;} } while(0)
int main(void){
 in_system *s=in_create(); uint32_t cycles=0; CHECK(s);
 s->has_rom=1; s->cpu.pc=0; s->cpu.p=0x24;
 s->ram[0]=0xea; s->ram[1]=0xa9; s->ram[2]=0x42; s->ram[3]=0x02;
 CHECK(in_step_cpu(s,&cycles)==IN_OK); CHECK(cycles==2); CHECK(s->cpu.pc==1); CHECK(s->bus_owner_cycles[IN_BUS_CPU_READ]==2);
 CHECK(in_step_cpu(s,&cycles)==IN_OK); CHECK(cycles==2); CHECK(s->cpu.a==0x42); CHECK(s->cpu.pc==3);
 CHECK(in_step_cpu(s,&cycles)==IN_ERR_UNSUPPORTED); CHECK(cycles==1); CHECK(s->cpu.pc==4); CHECK(s->cpu.cycles==5); CHECK(s->master_cpu_cycles==5); CHECK(s->bus_owner_cycles[IN_BUS_CPU_READ]==5); CHECK(!s->cpu_bus_clock_active);
 /* Independent instruction fixtures; check elapsed and owned bus cycles. */
 #define STEP(n,r,w) do { uint64_t m=s->master_cpu_cycles, rd=s->bus_owner_cycles[IN_BUS_CPU_READ], wr=s->bus_owner_cycles[IN_BUS_CPU_WRITE]; CHECK(in_step_cpu(s,&cycles)==IN_OK); CHECK(cycles==(n)); CHECK(s->master_cpu_cycles-m==(n)); CHECK(s->bus_owner_cycles[IN_BUS_CPU_READ]-rd==(r)); CHECK(s->bus_owner_cycles[IN_BUS_CPU_WRITE]-wr==(w)); } while(0)
 s->cpu.pc=0x100; s->cpu.p=0x26; s->ram[0x100]=0xd0; s->ram[0x101]=0x20; STEP(2,2,0); CHECK(s->cpu.pc==0x102);
 s->cpu.pc=0x100; s->cpu.p=0x24; STEP(3,3,0); CHECK(s->cpu.pc==0x122);
 s->cpu.pc=0x1fc; s->ram[0x1fc]=0xd0; s->ram[0x1fd]=4; STEP(4,4,0); CHECK(s->cpu.pc==0x202);
 s->cpu.pc=0x300; s->cpu.x=1; s->ram[0x300]=0xbd; s->ram[0x301]=0x10; s->ram[0x302]=4; s->ram[0x411]=0x77; STEP(4,4,0); CHECK(s->cpu.a==0x77);
 s->cpu.pc=0x300; s->ram[0x301]=0xff; s->ram[0x500]=0x81; STEP(5,5,0); CHECK(s->cpu.a==0x81);
 s->cpu.pc=0x300; s->ram[0x300]=0x9d; s->cpu.a=0x55; STEP(5,4,1); CHECK(s->ram[0x500]==0x55);
 s->cpu.pc=0x300; s->ram[0x300]=0xe6; s->ram[0x301]=0x80; s->ram[0x80]=0xff; STEP(5,3,2); CHECK(s->ram[0x80]==0); CHECK(s->cpu.p&2);
 s->cpu.pc=0x300; s->ram[0x300]=0xb1; s->ram[0x301]=0xff; s->ram[0xff]=0xff; s->ram[0]=4; s->cpu.y=1; STEP(6,6,0); CHECK(s->cpu.a==0x55);
 in_destroy(s); puts("CPU bus regressions passed"); return 0;
}
