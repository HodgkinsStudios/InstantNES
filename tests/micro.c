#include "cpu_internal.h"
#include <assert.h>
#include <stdio.h>
int main(void){
 in_system *s=in_create();assert(s);s->has_rom=1;s->cpu.pc=0x300;s->ram[0x300]=0xa9;s->ram[0x301]=0x80;s->cpu_bus_clock_active=1;
 in_cpu_micro m={0};assert(in_cpu_micro_resume(s,&m)==0);assert(s->cpu.pc==0x301);assert(s->master_cpu_cycles==1);assert(s->cpu.a==0);
 assert(in_cpu_micro_resume(s,&m)==1);assert(s->cpu.pc==0x302);assert(s->master_cpu_cycles==2);assert(s->cpu.a==0x80);assert(s->cpu.p&0x80);assert(s->cpu.cycles==2);
 assert(in_cpu_micro_resume(s,&m)==-1);assert(s->master_cpu_cycles==2);
 s->cpu.pc=0x3fd;s->ram[0x3fd]=0xd0;s->ram[0x3fe]=2;s->cpu.p=0;
 m=(in_cpu_micro){0};assert(in_cpu_micro_resume(s,&m)==0);assert(in_cpu_micro_resume(s,&m)==0);assert(in_cpu_micro_resume(s,&m)==0);assert(in_cpu_micro_resume(s,&m)==1);assert(m.cycles==4&&s->cpu.pc==0x401);
 s->cpu.pc=0x300;s->ram[0x300]=0xbd;s->ram[0x301]=0xff;s->ram[0x302]=0x04;s->cpu.x=1;s->ram[0x500]=0x42;
 m=(in_cpu_micro){0};for(int i=0;i<4;i++)assert(in_cpu_micro_resume(s,&m)==0);assert(in_cpu_micro_resume(s,&m)==1);assert(m.cycles==5&&s->cpu.a==0x42);
 s->cpu.pc=0x300;s->ram[0x300]=0x9d;s->ram[0x301]=0xff;s->ram[0x302]=4;s->cpu.x=1;s->cpu.a=0x77;s->ram[0x500]=0;
 m=(in_cpu_micro){0};for(int i=0;i<4;i++){assert(in_cpu_micro_resume(s,&m)==0);assert(s->ram[0x500]==0);}assert(in_cpu_micro_resume(s,&m)==1);assert(m.cycles==5&&s->ram[0x500]==0x77);
 s->cpu.pc=0x300;s->ram[0x300]=0x96;s->ram[0x301]=0xff;s->cpu.y=2;s->cpu.x=0x55;
 m=(in_cpu_micro){0};for(int i=0;i<3;i++)assert(in_cpu_micro_resume(s,&m)==0);assert(in_cpu_micro_resume(s,&m)==1);assert(m.cycles==4&&s->ram[1]==0x55);
 s->cpu.pc=0x300;s->ram[0x300]=0xfe;s->ram[0x301]=0xff;s->ram[0x302]=4;s->cpu.x=1;s->ram[0x500]=0xff;
 m=(in_cpu_micro){0};for(int i=0;i<6;i++){assert(in_cpu_micro_resume(s,&m)==0);assert(s->ram[0x500]==0xff);}assert(in_cpu_micro_resume(s,&m)==1);assert(m.cycles==7&&s->ram[0x500]==0&&(s->cpu.p&2));
 s->cpu.pc=0x300;s->ram[0x300]=0xa1;s->ram[0x301]=0xfe;s->cpu.x=1;s->ram[255]=0x34;s->ram[0]=0x05;s->ram[0x534]=0x67;
 m=(in_cpu_micro){0};for(int i=0;i<5;i++)assert(in_cpu_micro_resume(s,&m)==0);assert(in_cpu_micro_resume(s,&m)==1);assert(m.cycles==6&&s->cpu.a==0x67);
 s->cpu.pc=0x300;s->ram[0x300]=0x91;s->ram[0x301]=0xff;s->ram[255]=0xff;s->ram[0]=4;s->cpu.y=1;s->ram[0x500]=0;
 m=(in_cpu_micro){0};for(int i=0;i<5;i++){assert(in_cpu_micro_resume(s,&m)==0);assert(s->ram[0x500]==0);}assert(in_cpu_micro_resume(s,&m)==1);assert(m.cycles==6&&s->ram[0x500]==0x67);
 /* Every direct read opcode must complete one bus cycle per resume. */
 const uint8_t extra[]={0xa0,0xa2,0xc0,0xe0,0xa4,0xa6,0xc4,0xe4,0x24,0xb4,0xb6,0xac,0xae,0xcc,0xec,0x2c,0xbc,0xbe};
 for(unsigned op=0;op<256;op++){
  unsigned low=op&31;int mode=0;
  if((op>>5)!=4){if(low==9)mode=2;else if(low==5)mode=3;else if(low==21||low==13||low==29||low==25)mode=4;}
  for(unsigned j=0;j<sizeof extra;j++)if(op==extra[j])mode=j<4?2:j<9?3:4;
  if(!mode)continue;
  s->cpu.pc=0x300;s->cpu.x=s->cpu.y=1;s->cpu.p=0x24;s->cpu.a=0x40;
  s->ram[0x300]=(uint8_t)op;s->ram[0x301]=0x20;s->ram[0x302]=4;
  m=(in_cpu_micro){0};
  for(int j=0;j<mode;j++){uint64_t before=s->master_cpu_cycles;assert(in_cpu_micro_resume(s,&m)==(j==mode-1?1:0));assert(s->master_cpu_cycles==before+1);}
  assert(m.cycles==(unsigned)mode);
 }
 s->cpu.pc=0x300;s->ram[0x300]=0x79;s->ram[0x301]=0xff;s->ram[0x302]=4;s->cpu.y=1;s->cpu.a=0x7f;s->cpu.p=0x24;s->ram[0x500]=1;
 m=(in_cpu_micro){0};for(int i=0;i<4;i++){assert(in_cpu_micro_resume(s,&m)==0);assert(s->cpu.a==0x7f);}assert(in_cpu_micro_resume(s,&m)==1);assert(m.cycles==5&&s->cpu.a==0x80&&(s->cpu.p&0xc0)==0xc0);
 /* All six direct stores defer memory mutation until the final request. */
 const uint8_t stores[]={0x85,0x86,0x84,0x8d,0x8e,0x8c};
 for(unsigned i=0;i<sizeof stores;i++){
  unsigned n=i<3?3:4,addr=i<3?0x20:0x420;
  s->cpu.pc=0x300;s->cpu.a=0x11;s->cpu.x=0x22;s->cpu.y=0x33;
  s->ram[0x300]=stores[i];s->ram[0x301]=0x20;s->ram[0x302]=4;s->ram[addr]=0;
  m=(in_cpu_micro){0};
  for(unsigned j=0;j<n;j++){uint64_t before=s->master_cpu_cycles;assert(in_cpu_micro_resume(s,&m)==(j==n-1?1:0));assert(s->master_cpu_cycles==before+1);assert(s->ram[addr]==(j==n-1?0x11*(1+i%3):0));}
 }
 /* Every newly migrated implied/accumulator opcode uses two requests. */
 const uint8_t implied[]={0x0a,0x2a,0x4a,0x6a,0xe8,0xc8,0xca,0x88,0xaa,0xa8,0x8a,0x98,0xba,0x9a,0x18,0x38,0x58,0x78,0xb8,0xd8,0xf8};
 for(unsigned i=0;i<sizeof implied;i++){
  s->cpu.pc=0x300;s->cpu.a=0x81;s->cpu.x=0x7f;s->cpu.y=0xff;s->cpu.sp=0x42;s->cpu.p=0x65;s->ram[0x300]=implied[i];
  m=(in_cpu_micro){0};uint64_t before=s->master_cpu_cycles;
  assert(in_cpu_micro_resume(s,&m)==0);assert(s->cpu.a==0x81&&s->cpu.x==0x7f&&s->cpu.y==0xff&&s->cpu.sp==0x42&&s->cpu.p==0x65);
  assert(in_cpu_micro_resume(s,&m)==1);assert(s->master_cpu_cycles==before+2&&m.cycles==2&&s->cpu.pc==0x301);
  if(i<4){const uint8_t expected[]={2,3,0x40,0xc0};assert(s->cpu.a==expected[i]&&(s->cpu.p&1));}
 }
 /* Stack/control flow requests, including indirect JMP page wrap. */
 const uint8_t ctl[]={0x48,0x08,0x68,0x28,0x4c,0x6c,0x20,0x60,0x40,0x00};
 const unsigned counts[]={3,3,4,4,3,5,6,6,6,7};
 for(unsigned i=0;i<sizeof ctl;i++){
  s->cpu.pc=0x300;s->cpu.sp=0xfc;s->cpu.p=0x21;s->cpu.a=0x80;
  s->ram[0x300]=ctl[i];s->ram[0x301]=0xff;s->ram[0x302]=4;
  s->ram[0x4ff]=0x34;s->ram[0x400]=0x05;s->ram[0x500]=0x99;
  s->ram[0x1fd]=0x80;s->ram[0x1fe]=0x34;s->ram[0x1ff]=5;
  m=(in_cpu_micro){0};
  for(unsigned j=0;j<counts[i];j++){uint64_t before=s->master_cpu_cycles;assert(in_cpu_micro_resume(s,&m)==(j+1==counts[i]?1:0));assert(s->master_cpu_cycles==before+1);}
  assert(m.cycles==counts[i]);
  switch(i){case 0:assert(s->ram[0x1fc]==0x80&&s->cpu.sp==0xfb);break;case 1:assert(s->ram[0x1fc]==0x31);break;case 2:assert(s->cpu.a==0x80&&(s->cpu.p&0x80));break;case 3:assert(s->cpu.p==0xa0);break;case 4:assert(s->cpu.pc==0x4ff);break;case 5:assert(s->cpu.pc==0x534);break;case 6:assert(s->cpu.pc==0x4ff&&s->ram[0x1fc]==3&&s->ram[0x1fb]==2);break;case 7:assert(s->cpu.pc==0x3481);break;case 8:assert(s->cpu.pc==0x534&&s->cpu.p==0xa0);break;case 9:assert(s->ram[0x1fc]==3&&s->ram[0x1fb]==2&&s->ram[0x1fa]==0x31&&(s->cpu.p&4));break;}
 }
 /* All 42 combined RMW opcodes, including pointer wrapping and crossing. */
 const unsigned modes[]={3,7,15,19,23,27,31}, cycles[]={8,5,6,8,6,7,7};
 for(unsigned g=0;g<8;g++){if(g==4||g==5)continue;for(unsigned k=0;k<7;k++){
 s->cpu.pc=0x300;s->cpu.a=0x55;s->cpu.x=1;s->cpu.y=1;s->cpu.p=0x21;
 s->ram[0x300]=(uint8_t)(g*32+modes[k]);s->ram[0x301]=0xfe;s->ram[0x302]=4;
 s->ram[0xff]=0xff;s->ram[0]=4;s->ram[0xfe]=0xff;if(k==3)s->ram[0xff]=4;
 unsigned a=k==0?0x4ff:k==1?0xfe:k==2?0x4fe:k==3?0x500:k==4?0xff:0x4ff;
 s->ram[a]=0x81;m=(in_cpu_micro){0};
 for(unsigned j=0;j<cycles[k];j++){uint64_t before=s->master_cpu_cycles;assert(in_cpu_micro_resume(s,&m)==(j+1==cycles[k]?1:0));assert(s->master_cpu_cycles==before+1);if(j+1<cycles[k])assert(s->ram[a]==0x81);}
 const uint8_t expected[]={2,3,0x40,0xc0,0,0,0x80,0x82};assert(s->ram[a]==expected[g]);
 }}
 /* All newly migrated read/store/NOP/immediate opcodes, no crossing. */
 const uint8_t ops[]={0xa3,0xa7,0xaf,0xb3,0xb7,0xbf,0x83,0x87,0x8f,0x97,0x04,0x44,0x64,0x14,0x34,0x54,0x74,0xd4,0xf4,0x0c,0x1c,0x3c,0x5c,0x7c,0xdc,0xfc,0x0b,0x2b,0x4b,0x6b,0x8b,0xab,0xcb,0xeb};
 const unsigned ticks[]={6,3,4,5,4,4,6,3,4,4,3,3,3,4,4,4,4,4,4,4,4,4,4,4,4,4,2,2,2,2,2,2,2,2};
 for(unsigned k=0;k<sizeof ops;k++){
 s->cpu.pc=0x300;s->cpu.a=0x55;s->cpu.x=1;s->cpu.y=1;s->cpu.p=0x21;
 s->ram[0x300]=ops[k];s->ram[0x301]=0x40;s->ram[0x302]=4;s->ram[0x40]=0x40;s->ram[0x41]=4;s->ram[0x42]=4;s->ram[0x404]=0x77;s->ram[0x441]=0x77;s->ram[0x440]=0x77;s->ram[0x405]=0x77;
 m=(in_cpu_micro){0};for(unsigned j=0;j<ticks[k];j++){uint64_t before=s->master_cpu_cycles;assert(in_cpu_micro_resume(s,&m)==(j+1==ticks[k]?1:0));assert(s->master_cpu_cycles==before+1);}
 if(k<6)assert(s->cpu.a==s->cpu.x);if(k==7)assert(s->ram[0x40]==1);if(k==8)assert(s->ram[0x440]==1);if(k==9)assert(s->ram[0x41]==1);
 }
 in_destroy(s);puts("Micro resume passed");return 0;
}
