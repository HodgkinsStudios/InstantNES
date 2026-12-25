#include "cpu_internal.h"
#include <assert.h>
#include <stdio.h>
int main(void){
 in_system *s=in_create();assert(s);s->has_rom=1;s->cpu.pc=0x300;s->cpu.p=0x24;s->cpu_bus_clock_active=1;
 s->ram[0x300]=0xad;s->ram[0x301]=0x80;s->ram[0x302]=0;s->ram[0x80]=0x42;
 assert(in_cpu_resume_request(s)==0);assert(in_cpu_resume_request(s)==0);assert(s->cpu_cursor.phase==2);
 assert(in_save_state(s,"/tmp/in_persistent.state")==IN_OK);
 assert(in_cpu_resume_request(s)==0);assert(in_cpu_resume_request(s)==1);assert(s->cpu.a==0x42);
 assert(in_load_state(s,"/tmp/in_persistent.state")==IN_OK);assert(s->cpu_cursor.phase==2);assert(s->cpu.a==0);
 assert(in_cpu_resume_request(s)==0);assert(in_cpu_resume_request(s)==1);assert(s->cpu.a==0x42);assert(s->master_cpu_cycles==4);
 remove("/tmp/in_persistent.state");in_destroy(s);puts("persistent cursor roundtrip passed");
}
