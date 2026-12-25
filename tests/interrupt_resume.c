#include "cpu_internal.h"
#include <assert.h>
#include <stdio.h>
int main(void){
 for(unsigned nmi=0;nmi<2;nmi++){
 in_system *s=in_create();assert(s);s->has_rom=1;s->prg_size=32768;s->cpu.pc=0x345;s->cpu.sp=0xfd;s->cpu.p=0x21;s->cpu_bus_clock_active=1;s->irq_line=1;s->nmi_pending=nmi;
 unsigned v=nmi?0x7ffa:0x7ffe;s->prg[v]=0x78;s->prg[v+1]=0x56;
 for(unsigned i=0;i<4;i++){assert(in_cpu_resume_request(s)==0);assert(s->master_cpu_cycles==i+1);}
 assert(s->cpu.sp==0xfb);assert(s->ram[0x1fd]==3&&s->ram[0x1fc]==0x45);
 assert(in_save_state(s,"/tmp/in_irq.state")==IN_OK);
 for(unsigned j=0;j<2;j++){
 assert(in_cpu_resume_request(s)==0);assert(s->ram[0x1fb]==0x21);assert(in_cpu_resume_request(s)==0);assert(in_cpu_resume_request(s)==1);
 assert(s->cpu.pc==0x5678&&s->cpu.sp==0xfa&&s->cpu.cycles==7&&s->master_cpu_cycles==7);
 if(!j)assert(in_load_state(s,"/tmp/in_irq.state")==IN_OK);
 }
 in_destroy(s);}
 remove("/tmp/in_irq.state");puts("interrupt resume passed");
}
