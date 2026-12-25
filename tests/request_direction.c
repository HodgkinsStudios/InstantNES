#include "cpu_internal.h"
#include <assert.h>
#include <stdio.h>
static int seen,write; static uint16_t address;
static void trace(void*ctx,const in_system*s,uint64_t c,in_bus_owner o,uint16_t a,uint8_t v,int valid){(void)ctx;(void)s;(void)c;(void)a;(void)v;(void)valid;if(o==IN_BUS_CPU_READ||o==IN_BUS_CPU_WRITE){seen++;address=a;write=o==IN_BUS_CPU_WRITE;}}
int main(void){
 in_set_bus_trace(trace,0);
 for(unsigned op=0;op<256;op++)for(unsigned cross=0;cross<8;cross++){
 in_system*s=in_create();assert(s);s->has_rom=1;s->cpu.pc=0x300;s->cpu.p=0x24;s->cpu.x=(uint8_t[]){0,1,0x80,0xff}[cross/2];s->cpu.y=(uint8_t[]){0,1,0xff,0x80}[cross/2];s->ram[0x300]=op;s->ram[0x301]=(cross&1)?0xff:0x80;s->ram[0x302]=4;s->ram[0xff]=0xff;s->ram[0]=4;for(unsigned z=1;z<255;z++)s->ram[z]=(uint8_t)(z*17+cross);
 for(unsigned i=0;i<10;i++){uint16_t predicted_address=in_cpu_request_address(s);int predicted=in_cpu_request_is_write(s);seen=0;uint32_t c;int status=in_scheduler_cpu_request(s,&c);if(seen){assert(seen==1);if(predicted!=write||predicted_address!=address){fprintf(stderr,"address mismatch %02x step %u predicted %04x actual %04x\n",op,i,predicted_address,address);return 1;}}if(status)break;}
 in_destroy(s);
 }
 for(unsigned nmi=0;nmi<2;nmi++){in_system*s=in_create();s->has_rom=1;s->prg_size=32768;s->cpu.pc=0x345;s->cpu.sp=0xfd;s->cpu.p=0x21;s->irq_line=1;s->nmi_pending=nmi;for(unsigned i=0;i<7;i++){in_cpu_prepare_request(s);uint16_t a=in_cpu_request_address(s);int w=in_cpu_request_is_write(s);seen=0;uint32_t c;int r=in_scheduler_cpu_request(s,&c);assert(seen==1&&a==address&&w==write);assert(r==(i==6));}in_destroy(s);}
 puts("request direction audit passed");
}
