#include "cpu_internal.h"
#include <assert.h>
#include <stdio.h>
int main(void){
 in_system *s=in_create();assert(s);s->has_rom=1;s->cpu.pc=0x300;s->cpu.p=0x24;
 s->ram[0x300]=0xad;s->ram[0x301]=0x80;s->ram[0x302]=0;s->ram[0x80]=0x42;
 uint32_t cycles=99;
 assert(in_scheduler_cpu_request(s,&cycles)==0&&cycles==0);
 assert(in_scheduler_cpu_request(s,&cycles)==0&&cycles==0);
 assert(s->master_cpu_cycles==2&&s->cpu_bus_clock_count==2);
 assert(in_save_state(s,"/tmp/in_sched.state")==IN_OK);
 for(unsigned i=0;i<2;i++){
 assert(in_step_cpu(s,&cycles)==IN_OK&&cycles==4);
 assert(s->cpu.a==0x42&&s->master_cpu_cycles==4&&s->cpu.cycles==4);
 assert(!s->cpu_bus_clock_active&&!s->cpu_cursor.phase);
 if(!i)assert(in_load_state(s,"/tmp/in_sched.state")==IN_OK);
 }
 s->ram[0x303]=0xea;assert(in_step_cpu(s,&cycles)==IN_OK&&cycles==2);
 assert(s->master_cpu_cycles==6&&s->cpu.cycles==6);
 remove("/tmp/in_sched.state");in_destroy(s);puts("scheduler lifecycle passed");
}
