#include "cpu_internal.h"
#include <assert.h>
#include <stdio.h>
int main(void){
 for(unsigned parity=0;parity<2;parity++){
  in_system *s=in_create();assert(s);s->has_rom=1;s->cpu.pc=0x300;s->cpu.p=0x24;s->cpu.a=2;s->master_cpu_cycles=parity;
  s->ram[0x300]=0x8d;s->ram[0x301]=0x14;s->ram[0x302]=0x40;s->ppu_oam_addr=0xf0;
  for(unsigned i=0;i<256;i++)s->ram[0x200+i]=(uint8_t)(i^0xa5);
  uint32_t cycles;for(unsigned i=0;i<4;i++)assert(in_scheduler_cpu_request(s,&cycles)==0);
  assert(s->oam_dma_phase==1);while(s->oam_dma_phase!=4){uint64_t before=s->master_cpu_cycles;assert(in_scheduler_cpu_request(s,&cycles)==0);assert(s->master_cpu_cycles==before+1);}
  assert(s->ppu_oam_addr==0xf0&&s->oam_dma_latch==0xa5);
  assert(in_save_state(s,"/tmp/in_oam.state")==IN_OK);
  for(unsigned replay=0;replay<2;replay++){
   assert(in_step_cpu(s,&cycles)==IN_OK&&cycles==517+parity);
   assert(s->master_cpu_cycles==517+2*parity&&s->cpu.cycles==517+parity);
   assert(!s->oam_dma_phase&&s->ppu_oam_addr==0xf0);
   assert(s->ppu_open_bus==(uint8_t)(255^0xa5));assert(s->cpu_open_bus==(uint8_t)(255^0xa5));
   for(unsigned i=0;i<256;i++)assert(s->ppu_oam[(uint8_t)(0xf0+i)]==(uint8_t)(i^0xa5));
   if(!replay)assert(in_load_state(s,"/tmp/in_oam.state")==IN_OK);
  }
  in_destroy(s);
 }remove("/tmp/in_oam.state");puts("OAM resume passed");
}
