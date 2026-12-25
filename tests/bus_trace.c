#include "cpu_internal.h"
#include <stdio.h>
#include <stdlib.h>
#define CHECK(x) do {if(!(x)){fprintf(stderr,"line %d: %s\n",__LINE__,#x);exit(1);}}while(0)
typedef struct {uint64_t cycle;in_bus_owner owner;uint16_t address;uint8_t value;int valid;} event;
static event events[600];static unsigned n;
static void record(void *ctx,const in_system *s,uint64_t c,in_bus_owner o,uint16_t a,uint8_t v,int valid){(void)ctx;(void)s;CHECK(n<600);events[n++]=(event){c,o,a,v,valid};}
static void step(in_system *s,unsigned count){uint32_t cycles;uint64_t start=s->master_cpu_cycles;n=0;CHECK(in_step_cpu(s,&cycles)==IN_OK);CHECK(cycles==count);CHECK(n==count);for(unsigned i=0;i<n;i++)CHECK(events[i].cycle==start+i);}
static void expect(unsigned i,in_bus_owner o,uint16_t a,uint8_t v){CHECK(i<n);CHECK(events[i].valid);CHECK(events[i].owner==o);CHECK(events[i].address==a);CHECK(events[i].value==v);}
#define R(i,a,v) expect(i,IN_BUS_CPU_READ,a,v)
#define W(i,a,v) expect(i,IN_BUS_CPU_WRITE,a,v)
static in_system *fixture(void){in_system *s=in_create();CHECK(s);s->has_rom=1;s->cpu.p=0x24;s->cpu.pc=0x300;s->ram[0x300]=0xea;s->prg_size=32768;return s;}
static void dma_tests(void){
 for(unsigned parity=0;parity<2;parity++){
  in_system *s=fixture();s->master_cpu_cycles=parity;s->dma_pending=1;s->dma_page=2;s->ppu_oam_addr=0xf0;
  for(unsigned i=0;i<256;i++)s->ram[0x200+i]=(uint8_t)(i^0xa5);
  step(s,515+parity);unsigned first=3+parity;
  for(unsigned i=2;i<first;i++)expect(i,IN_BUS_OAM_HALT,0x301,0);
  for(unsigned i=0;i<256;i++){uint8_t v=(uint8_t)(i^0xa5);expect(first+2*i,IN_BUS_OAM_READ,0x200+i,v);expect(first+2*i+1,IN_BUS_OAM_WRITE,0x2004,v);CHECK(s->ppu_oam[(uint8_t)(0xf0+i)]==v);}
  CHECK(s->ppu_oam_addr==0xf0);CHECK(!s->dma_pending);in_destroy(s);
 }
 in_system *s=fixture();s->dmc_dma_pending=1;s->apu_dmc_bytes=1;s->apu_dmc_address=0xffff;s->prg[0x7fff]=0x5a;s->apu_dmc_timer=100;
 step(s,6);for(unsigned i=0;i<3;i++)expect(i,IN_BUS_DMC_HALT,0x300,0xea);expect(3,IN_BUS_DMC_FETCH,0xffff,0x5a);R(4,0x300,0xea);CHECK(s->apu_dmc_address==0x8000);CHECK(!s->apu_dmc_bytes);CHECK(s->apu_dmc_sample==0x5a);in_destroy(s);
}
static void rmw_oam_test(void){
 for(unsigned parity=0;parity<2;parity++){
  in_system *s=fixture();s->master_cpu_cycles=parity;
  s->ram[0x300]=0xee;s->ram[0x301]=0x14;s->ram[0x302]=0x40;
  step(s,519+parity);
  R(3,0x4014,0x40);W(4,0x4014,0x40);W(5,0x4014,0x41);
  unsigned reads=0,writes=0;
  for(unsigned i=6;i<n;i++){
   if(events[i].owner==IN_BUS_OAM_READ){CHECK(events[i].address==0x4100+reads);reads++;}
   if(events[i].owner==IN_BUS_OAM_WRITE)writes++;
  }
  CHECK(reads==256&&writes==256);CHECK(s->dma_page==0x41);in_destroy(s);
 }
}
/* Inject a pending DMC request immediately before either RMW write. */
static void rmw_dmc_overlap_test(void){
 for(unsigned parity=0;parity<2;parity++)for(unsigned injection=4;injection<=5;injection++){
  in_system *s=fixture();s->master_cpu_cycles=parity;
  s->ram[0x300]=0xee;s->ram[0x301]=0x14;s->ram[0x302]=0x40;
  uint32_t c;n=0;for(unsigned i=0;i<injection;i++)CHECK(!in_scheduler_cpu_request(s,&c));
  s->dmc_dma_pending=1;s->apu_dmc_bytes=1;s->apu_dmc_address=0xc000;s->prg[0x4000]=0x5a;s->apu_dmc_timer=100;
  CHECK(in_step_cpu(s,&c)==IN_OK);
  R(3,0x4014,0x40);W(4,0x4014,0x40);W(5,0x4014,0x41);
  unsigned reads=0,writes=0,fetches=0;
  for(unsigned i=6;i<n;i++){
   if(events[i].owner==IN_BUS_OAM_READ){CHECK(events[i].address==0x4100+reads);reads++;}
   if(events[i].owner==IN_BUS_OAM_WRITE)writes++;
   if(events[i].owner==IN_BUS_DMC_FETCH){expect(i,IN_BUS_DMC_FETCH,0xc000,0x5a);fetches++;}
  }
  CHECK(reads==256&&writes==256&&fetches==1);CHECK(s->dma_page==0x41);in_destroy(s);
 }
}
static void repeated_read_test(void){
 in_system *s=fixture();s->ram[0x300]=0xad;s->ram[0x301]=0x16;s->ram[0x302]=0x40;s->controller_shift[0]=0x0d;
 uint32_t c;for(unsigned i=0;i<3;i++)CHECK(!in_scheduler_cpu_request(s,&c));
 s->dmc_dma_pending=1;s->apu_dmc_bytes=1;s->apu_dmc_address=0xffff;s->apu_dmc_timer=100;
 n=0;CHECK(!in_scheduler_cpu_request(s,&c));CHECK(!in_scheduler_cpu_request(s,&c));
 CHECK(n==2);CHECK(events[0].valid&&events[0].address==0x4016);CHECK(events[1].valid&&events[1].address==0x4016);
 CHECK(s->controller_shift[0]==0xc3);CHECK(s->cpu.pc==0x303);CHECK(in_step_cpu(s,&c)==IN_OK);in_destroy(s);
}
/* Exercise the internal I/O decode independently of the full ROM suite. */
static void alias_tests(void){
 for(unsigned parity=0;parity<2;parity++)for(unsigned internal=0;internal<2;internal++)for(unsigned port=0;port<2;port++){
  in_system *s=fixture();s->master_cpu_cycles=parity;
  s->ram[0x300]=0xad;s->ram[0x301]=0x00;s->ram[0x302]=internal?0x40:0x50;
  uint32_t c;for(unsigned i=0;i<3;i++)CHECK(!in_scheduler_cpu_request(s,&c));
  s->controller_shift[0]=s->controller_shift[1]=0x05;
  s->dmc_dma_pending=1;s->apu_dmc_bytes=1;s->apu_dmc_address=0xc016+port;
  s->prg[0x4016+port]=0xa6;s->apu_dmc_timer=100;n=0;
  while(s->dmc_dma_pending||s->dmc_dma_busy){CHECK(n<5);CHECK(!in_scheduler_cpu_request(s,&c));}
  expect(n-1,IN_BUS_DMC_FETCH,0xc016+port,internal?0xa1:0xa6);
  CHECK(s->apu_dmc_sample==(internal?0xa1:0xa6));
  CHECK(s->controller_shift[port]==(internal?0x82:0x05));
  CHECK(s->controller_shift[port^1]==0x05);in_destroy(s);
 }
}
static void interrupt_tests(void){
 for(unsigned nmi=0;nmi<2;nmi++){
  in_system *s=fixture();s->cpu.p=0x21;s->cpu.sp=0xfd;s->irq_line=1;s->nmi_pending=nmi;
  uint16_t vector=nmi?0xfffa:0xfffe;s->prg[vector-0x8000]=0x34;s->prg[vector-0x8000+1]=0x12;
  step(s,7);R(0,0x300,0xea);R(1,0x300,0xea);W(2,0x1fd,3);W(3,0x1fc,0);W(4,0x1fb,0x21);R(5,vector,0x34);R(6,vector+1,0x12);CHECK(s->cpu.pc==0x1234);CHECK(s->cpu.sp==0xfa);CHECK(s->cpu.p&4);CHECK(!s->nmi_pending);in_destroy(s);
 }
}
int main(void){in_system *s=in_create();CHECK(s);s->has_rom=1;s->cpu.p=0x24;in_set_bus_trace(record,NULL);
s->cpu.pc=0x1fc;s->ram[0x1fc]=0xd0;s->ram[0x1fd]=4;step(s,4);R(0,0x1fc,0xd0);R(1,0x1fd,4);R(2,0x1fe,0);R(3,0x102,0);
s->cpu.pc=0x300;s->cpu.x=1;s->ram[0x300]=0xbd;s->ram[0x301]=0xff;s->ram[0x302]=4;s->ram[0x500]=0x81;step(s,5);R(0,0x300,0xbd);R(1,0x301,0xff);R(2,0x302,4);R(3,0x400,0);R(4,0x500,0x81);
s->cpu.pc=0x300;s->ram[0x300]=0x9d;s->cpu.a=0x55;step(s,5);R(3,0x400,0);W(4,0x500,0x55);
s->cpu.pc=0x300;s->ram[0x300]=0xe6;s->ram[0x301]=0x80;s->ram[0x80]=0xff;step(s,5);R(2,0x80,0xff);W(3,0x80,0xff);W(4,0x80,0);
dma_tests();rmw_oam_test();rmw_dmc_overlap_test();repeated_read_test();alias_tests();interrupt_tests();in_set_bus_trace(NULL,NULL);in_destroy(s);puts("Exact bus trace regressions passed");return 0;}
