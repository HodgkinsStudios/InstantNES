#include "cpu_internal.h"
#include <assert.h>
#include <stdio.h>
static void arm(in_system*s){s->dmc_dma_pending=1;s->apu_dmc_bytes=1;s->apu_dmc_address=0xffff;s->apu_dmc_timer=100;s->prg[0x7fff]=0x5a;}
int main(void){
 in_system*s=in_create();assert(s);s->has_rom=1;s->prg_size=32768;s->cpu.pc=0x300;s->cpu.p=0x24;s->ram[0x300]=0x85;s->ram[0x301]=0x80;s->ram[0x302]=0xea;s->cpu.a=0x42;
 uint32_t c;assert(!in_scheduler_cpu_request(s,&c));assert(!in_scheduler_cpu_request(s,&c));arm(s);
 assert(in_scheduler_cpu_request(s,&c)==1&&c==3&&s->ram[0x80]==0x42&&!s->dmc_dma_busy);
 for(unsigned i=0;i<2;i++){uint64_t before=s->master_cpu_cycles;assert(!in_scheduler_cpu_request(s,&c));assert(s->master_cpu_cycles==before+1&&s->cpu.pc==0x302);}
 assert(s->dmc_dma_busy==3);assert(in_save_state(s,"/tmp/in_dmc.state")==IN_OK);
 for(unsigned replay=0;replay<2;replay++){
 assert(in_step_cpu(s,&c)==IN_OK&&c==5);assert(s->master_cpu_cycles==8&&s->cpu.cycles==8&&s->apu_dmc_sample==0x5a&&s->apu_dmc_address==0x8000);
 if(!replay)assert(in_load_state(s,"/tmp/in_dmc.state")==IN_OK);
 }
 s->master_cpu_cycles++;s->oam_dma_phase=3;s->oam_dma_index=0;s->dma_page=2;s->ram[0x200]=0x77;arm(s);
 assert(!in_scheduler_cpu_request(s,&c)&&s->oam_dma_phase==4&&s->oam_dma_latch==0x77);
 assert(!in_scheduler_cpu_request(s,&c)&&s->oam_dma_phase==3&&s->oam_dma_index==1&&s->ppu_oam[0]==0x77);
 assert(!in_scheduler_cpu_request(s,&c)&&s->oam_dma_phase==2&&s->apu_dmc_sample==0x5a);
 assert(!in_scheduler_cpu_request(s,&c)&&s->oam_dma_phase==3);
 assert(!in_scheduler_cpu_request(s,&c)&&s->oam_dma_phase==4&&s->oam_dma_index==1);
 for(unsigned parity=0;parity<2;parity++){in_system*t=in_create();t->has_rom=1;t->prg_size=32768;t->cpu.pc=0x300;t->cpu.p=0x24;t->ram[0x300]=0xea;t->master_cpu_cycles=parity;arm(t);assert(in_step_cpu(t,&c)==IN_OK&&c==6-parity);assert(t->master_cpu_cycles==6&&t->apu_dmc_sample==0x5a);in_destroy(t);}
 /* A granted GET on the disable edge retires before cancellation.
    Replay must not resurrect a looping sample after the disable. */
 {in_system*t=in_create();t->has_rom=1;t->prg_size=32768;t->master_cpu_cycles=1;
  arm(t);t->dmc_dma_busy=3;t->apu_regs[0x10]=0x40;t->apu_dmc_disable_delay=1;
  assert(in_save_state(t,"/tmp/in_dmc.state")==IN_OK);
  for(unsigned replay=0;replay<2;replay++){
   assert(!in_scheduler_cpu_request(t,&c));
   assert(t->apu_dmc_sample==0x5a&&t->apu_dmc_sample_full);
   assert(!t->apu_dmc_bytes&&!t->dmc_dma_busy&&!t->dmc_dma_pending);
   if(!replay)assert(in_load_state(t,"/tmp/in_dmc.state")==IN_OK);
  }in_destroy(t);}
 /* Initial load waits for two PUTs, independent of output silence. */
 for(unsigned phase=0;phase<2;phase++){
  in_system*t=in_create();t->has_rom=1;t->prg_size=32768;t->master_cpu_cycles=phase;t->apu_dmc_timer=100;
  in_apu_write(t,0x4015,0x10);assert(t->apu_dmc_load_puts==2&&!t->dmc_dma_pending);
  for(unsigned i=0;i<3+phase;i++){
   assert(!t->dmc_dma_pending);in_clock_cpu_cycle(t);
  }
  assert(t->dmc_dma_pending&&!t->apu_dmc_load_puts);
  in_apu_write(t,0x4015,0);assert(t->dmc_dma_pending&&!t->apu_dmc_load_puts);
  unsigned delay=t->apu_dmc_disable_delay;assert(delay==4||delay==5);assert(!(in_apu_read(t,0x4015)&16));
  assert(in_save_state(t,"/tmp/in_dmc.state")==IN_OK);
  for(unsigned replay=0;replay<2;replay++){
   for(unsigned j=0;j<delay-1;j++){in_clock_cpu_cycle(t);assert(t->dmc_dma_pending);}
   in_clock_cpu_cycle(t);assert(!t->dmc_dma_pending&&!t->apu_dmc_bytes);
   if(!replay)assert(in_load_state(t,"/tmp/in_dmc.state")==IN_OK);
  }
  in_apu_write(t,0x4015,0x10);in_clock_cpu_cycle(t);
  assert(in_save_state(t,"/tmp/in_dmc.state")==IN_OK);
  unsigned countdown=t->apu_dmc_load_puts;assert(countdown);
  in_apu_write(t,0x4015,0);assert(in_load_state(t,"/tmp/in_dmc.state")==IN_OK&&t->apu_dmc_load_puts==countdown);
  in_destroy(t);
 }
 /* Disable latency changes around the output timer boundary. */
 for(unsigned phase=0;phase<2;phase++){
  in_system*t=in_create();t->master_cpu_cycles=phase;t->apu_cycle_parity=phase;
  unsigned base=4+!phase;
  t->apu_dmc_timer=213;in_apu_write(t,0x4015,0);
  assert(t->apu_dmc_disable_delay==base+(phase?0:2));
  t->apu_dmc_timer=0;in_apu_write(t,0x4015,0);
  assert(t->apu_dmc_disable_delay==(phase?base+2:base-1));
  t->apu_dmc_timer=1;in_apu_write(t,0x4015,0);
  assert(t->apu_dmc_disable_delay==(phase?base-1:base));
  in_destroy(t);
 }
 /* The eighth output bit promotes the buffered byte on that same tick. */
 {in_system*t=in_create();t->apu_cycle_parity=1;t->apu_dmc_bits=1;t->apu_dmc_timer=0;
  t->apu_dmc_sample_full=1;t->apu_dmc_sample=0xa5;t->apu_dmc_bytes=1;
  t->apu_dmc_silence=0;t->apu_dmc_shift=1;t->apu_dmc_output=20;
  in_clock_cpu_cycle(t);
  assert(t->apu_dmc_output==22&&t->apu_dmc_bits==8&&t->apu_dmc_shift==0xa5);
  assert(!t->apu_dmc_sample_full&&t->dmc_dma_pending);in_destroy(t);}
 /* Rate writes on the reload cycle use the new period; writes after reload do not shorten the running timer. */
 for(unsigned coincident=0;coincident<2;coincident++){
  in_system*t=in_create();t->cpu_bus_clock_active=1;t->apu_cycle_parity=1;t->apu_regs[0x10]=15;
  if(!coincident){in_clock_cpu_cycle(t);in_clock_cpu_cycle(t);}
  in_bus_write(t,0x4010,0);
  assert(t->apu_dmc_timer==(coincident?213:25));
  in_destroy(t);
 }
 remove("/tmp/in_dmc.state");in_destroy(s);puts("DMC resume passed");
}
