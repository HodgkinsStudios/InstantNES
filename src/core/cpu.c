/* Portable 2A03 CPU: official instructions and selected NMOS bus-cycle behavior.
   Unsupported unofficial opcodes remain explicit rather than silently misexecuted. */
#include "cpu_internal.h"
#if defined(IN_AC_TRACE) || defined(IN_DMA_TRACE)
#include <stdio.h>
#endif
#define C 0x01
#define Z 0x02
#define I 0x04
#define D 0x08
#define V 0x40
#define N 0x80
static void flag(in_system *s,unsigned f,int on){if(on)s->cpu.p|=(uint8_t)f;else s->cpu.p&=(uint8_t)~f;}
static void nz(in_system *s,uint8_t v){flag(s,Z,v==0);flag(s,N,v&128);}
static uint8_t fetch(in_system *s){return in_bus_read(s,s->cpu.pc++);}
static void push(in_system *s,uint8_t v){in_bus_write(s,(uint16_t)(0x100|s->cpu.sp--),v);}
static uint8_t pull(in_system *s){return in_bus_read(s,(uint16_t)(0x100|++s->cpu.sp));}
static void adc(in_system *s,uint8_t v){unsigned a=s->cpu.a,sum=a+v+(!!(s->cpu.p&C));flag(s,C,sum>255);flag(s,V,(~(a^v)&(a^sum)&128)!=0);s->cpu.a=(uint8_t)sum;nz(s,s->cpu.a);}
static void cmp(in_system *s,uint8_t a,uint8_t b){flag(s,C,a>=b);nz(s,(uint8_t)(a-b));}
/* Transitional micro-operation cursor: one CPU bus request per call.
   DMA arbitration is handled by the scheduler before execution. */
int in_cpu_micro_resume(in_system *s,in_cpu_micro *m){
 uint8_t v;
 if(m->phase==255)return -1;
 if(m->phase==0){m->opcode=fetch(s);m->phase=1;m->cycles=1;return 0;}
 if((m->opcode&0x1f)==0x10){
  if(m->phase==1){
   int8_t rel=(int8_t)fetch(s);unsigned mask;
   switch(m->opcode>>6){case 0:mask=N;break;case 1:mask=V;break;case 2:mask=C;break;default:mask=Z;break;}
   ++m->cycles;
   if(!!(s->cpu.p&mask)!=!!(m->opcode&0x20))goto complete;
   m->base=s->cpu.pc;m->address=(uint16_t)(m->base+rel);s->cpu.pc=m->address;m->phase=2;return 0;
  }
  if(m->phase==2){in_bus_read(s,m->base);++m->cycles;if(!((m->base^m->address)&0xff00))goto complete;m->phase=3;return 0;}
  if(m->phase==3){in_bus_read(s,(uint16_t)((m->base&0xff00)|(m->address&0xff)));++m->cycles;goto complete;}
  return -1;
 }
 /* Unstable stores and LAS: preserve existing mask/address policy.
    LAS retains the legacy extra read on non-crossing accesses for now. */
 if(m->opcode==0x93||m->opcode==0x9b||m->opcode==0x9c||m->opcode==0x9e||m->opcode==0x9f||m->opcode==0xbb){
  uint8_t op=m->opcode;unsigned indirect=op==0x93, dummy=3+indirect;
  if(m->phase==1){m->value=fetch(s);if(!indirect)m->base=m->value;}
  else if(m->phase==2){if(indirect)m->base=in_bus_read(s,m->value);else m->base|=(uint16_t)fetch(s)<<8;}
  else if(indirect&&m->phase==3)m->base|=(uint16_t)in_bus_read(s,(uint8_t)(m->value+1))<<8;
  else if(m->phase==dummy){m->address=(uint16_t)(m->base+(op==0x9c?s->cpu.x:s->cpu.y));in_bus_read(s,(uint16_t)((m->base&0xff00)|(m->address&255)));}
  else if(m->phase==dummy+1){
   if(op==0xbb){v=in_bus_read(s,m->address)&s->cpu.sp;s->cpu.a=s->cpu.x=s->cpu.sp=v;nz(s,v);if(!((m->base^m->address)&0xff00))--m->cycles;}
   else {uint8_t mask=(uint8_t)((m->base>>8)+1);
    if(op==0x9c)v=s->cpu.y&mask;else if(op==0x9e)v=s->cpu.x&mask;
    else if(op==0x9b){s->cpu.sp=s->cpu.a&s->cpu.x;v=s->cpu.sp&mask;}
    else v=s->cpu.a&(s->cpu.x|0xf5)&mask;
    if((m->base^m->address)&0xff00){uint8_t index=op==0x9c?s->cpu.y:s->cpu.x;m->address=(uint16_t)((((m->address>>8)&index)<<8)|(m->address&255));}
    in_bus_write(s,m->address,v);
   }
   ++m->cycles;goto complete;
  }else return -1;
  ++m->cycles;++m->phase;return 0;
 }
 /* Stack and control flow: retain intermediate bytes across bus requests. */
 switch(m->opcode){
 case 0x48:case 0x08:
  if(m->phase==1)in_bus_read(s,s->cpu.pc);
  else if(m->phase==2){push(s,m->opcode==0x48?s->cpu.a:s->cpu.p|0x30);++m->cycles;goto complete;}
  else return -1;
  break;
 case 0x68:case 0x28:case 0x60:case 0x40:
  if(m->phase==1)in_bus_read(s,s->cpu.pc);
  else if(m->phase==2)in_bus_read(s,(uint16_t)(0x100|s->cpu.sp));
  else if(m->phase==3){v=pull(s);switch(m->opcode){
   case 0x68:s->cpu.a=v;nz(s,v);++m->cycles;goto complete;
   case 0x28:s->cpu.p=(v&0xef)|0x20;++m->cycles;goto complete;
   case 0x40:s->cpu.p=(v&0xef)|0x20;break;
   default:m->value=v;break;}}
  else if(m->phase==4){v=pull(s);if(m->opcode==0x40)m->value=v;else s->cpu.pc=(uint16_t)(m->value|((uint16_t)v<<8));}
  else if(m->phase==5){if(m->opcode==0x40)s->cpu.pc=(uint16_t)(m->value|((uint16_t)pull(s)<<8));else{in_bus_read(s,s->cpu.pc);++s->cpu.pc;}++m->cycles;goto complete;}
  else return -1;
  break;
 case 0x4c:case 0x6c:
  if(m->phase==1)m->value=fetch(s);
  else if(m->phase==2){m->address=(uint16_t)(m->value|((uint16_t)fetch(s)<<8));if(m->opcode==0x4c){s->cpu.pc=m->address;++m->cycles;goto complete;}}
  else if(m->phase==3)m->value=in_bus_read(s,m->address);
  else if(m->phase==4){s->cpu.pc=(uint16_t)(m->value|((uint16_t)in_bus_read(s,(uint16_t)((m->address&0xff00)|((m->address+1)&255)))<<8));++m->cycles;goto complete;}
  else return -1;
  break;
 case 0x20:
  if(m->phase==1){m->value=fetch(s);m->base=s->cpu.pc;}
  else if(m->phase==2)in_bus_read(s,(uint16_t)(0x100|s->cpu.sp));
  else if(m->phase==3)push(s,(uint8_t)(m->base>>8));
  else if(m->phase==4)push(s,(uint8_t)m->base);
  else if(m->phase==5){s->cpu.pc=(uint16_t)(m->value|((uint16_t)fetch(s)<<8));++m->cycles;goto complete;}
  else return -1;
  break;
 case 0x00:
  if(m->phase==1){in_bus_read(s,s->cpu.pc);m->base=(uint16_t)(s->cpu.pc+1);}
  else if(m->phase==2)push(s,(uint8_t)(m->base>>8));
  else if(m->phase==3)push(s,(uint8_t)m->base);
  else if(m->phase==4){push(s,s->cpu.p|0x30);flag(s,I,1);}
  else if(m->phase==5)m->value=in_bus_read(s,0xfffe);
  else if(m->phase==6){s->cpu.pc=(uint16_t)(m->value|((uint16_t)in_bus_read(s,0xffff)<<8));++m->cycles;goto complete;}
  else return -1;
  break;
 default:goto not_control;
 }
 ++m->phase;++m->cycles;return 0;
not_control:
 /* Unofficial combined RMW operations: separate every bus request. */
 {
 unsigned op=m->opcode, mode=op&31, group=op&0xe0;
 if(group!=0x80&&group!=0xa0&&(mode==3||mode==7||mode==15||mode==19||mode==23||mode==27||mode==31)){
 unsigned r=mode==3||mode==19?5:mode==7?2:mode==15||mode==23?3:4;
 if(m->phase==1){m->carry=!!(s->cpu.p&C);m->base=fetch(s);m->address=m->base;}
 else if(m->phase<r){
  if(mode==3){if(m->phase==2){in_bus_read(s,m->base);m->base=(uint8_t)(m->base+s->cpu.x);}else if(m->phase==3)m->address=in_bus_read(s,m->base);else m->address|=(uint16_t)in_bus_read(s,(uint8_t)(m->base+1))<<8;}
  else if(mode==19){if(m->phase==2)m->address=in_bus_read(s,m->base);else if(m->phase==3){m->address|=(uint16_t)in_bus_read(s,(uint8_t)(m->base+1))<<8;m->base=m->address;m->address+=s->cpu.y;}else in_bus_read(s,(m->base&0xff00)|(m->address&255));}
  else if(mode==23){in_bus_read(s,m->base);m->address=(uint8_t)(m->base+s->cpu.x);}
  else if(m->phase==2){m->base|=(uint16_t)fetch(s)<<8;m->address=m->base;if(mode!=15)m->address+=(mode==27?s->cpu.y:s->cpu.x);}
  else in_bus_read(s,(m->base&0xff00)|(m->address&255));
 }
 else if(m->phase==r)m->value=in_bus_read(s,m->address);
 else if(m->phase==r+1)in_bus_write(s,m->address,m->value);
 else if(m->phase==r+2){
 v=m->value;
 if(group==0xc0)v--;else if(group==0xe0)v++;
 else {flag(s,C,(group==0x40||group==0x60)?(v&1):(v&128));
 if(group==0)v=(uint8_t)(v<<1);else if(group==0x20)v=(uint8_t)((v<<1)|m->carry);else if(group==0x40)v>>=1;else v=(uint8_t)((v>>1)|(m->carry<<7));}
 in_bus_write(s,m->address,v);
 if(group==0){s->cpu.a|=v;nz(s,s->cpu.a);}else if(group==0x20){s->cpu.a&=v;nz(s,s->cpu.a);}else if(group==0x40){s->cpu.a^=v;nz(s,s->cpu.a);}else if(group==0x60)adc(s,v);else if(group==0xc0)cmp(s,s->cpu.a,v);else adc(s,(uint8_t)~v);
 ++m->cycles;goto complete;
 }else return -1;
 ++m->phase;++m->cycles;return 0;
 }
 }
 /* Unofficial LAX/SAX and operand-reading NOPs. */
 {
 unsigned op=m->opcode, mode=op&31;int lax=op==0xa3||op==0xa7||op==0xaf||op==0xb3||op==0xb7||op==0xbf;
 int sax=op==0x83||op==0x87||op==0x8f||op==0x97;
 int nop=op==0x04||op==0x44||op==0x64||op==0x14||op==0x34||op==0x54||op==0x74||op==0xd4||op==0xf4||op==0x0c||op==0x1c||op==0x3c||op==0x5c||op==0x7c||op==0xdc||op==0xfc;
 if(lax||sax||nop){
 unsigned kind=nop?(mode==4?1:mode==20?2:mode==12?3:4):(mode==3?5:mode==19?6:mode==7?1:mode==23?2:mode==15?3:4);
 unsigned r=kind==1?2:kind==2||kind==3||kind==4?3:kind==5?5:4;
 if(m->phase==1){m->base=fetch(s);m->address=m->base;}
 else if(m->phase<r){
 if(kind==2){in_bus_read(s,m->base);m->address=(uint8_t)(m->base+(nop?s->cpu.x:s->cpu.y));}
 else if(kind==3||kind==4){m->base|=(uint16_t)fetch(s)<<8;m->address=m->base;if(kind==4)m->address+=nop?s->cpu.x:s->cpu.y;}
 else if(kind==5){if(m->phase==2){in_bus_read(s,m->base);m->base=(uint8_t)(m->base+s->cpu.x);}else if(m->phase==3)m->address=in_bus_read(s,m->base);else m->address|=(uint16_t)in_bus_read(s,(uint8_t)(m->base+1))<<8;}
 else if(kind==6){if(m->phase==2)m->address=in_bus_read(s,m->base);else{m->address|=(uint16_t)in_bus_read(s,(uint8_t)(m->base+1))<<8;m->base=m->address;m->address+=s->cpu.y;}}
 }else if(m->phase==r&&(kind==4||kind==6)&&((m->base^m->address)&0xff00)){in_bus_read(s,(m->base&0xff00)|(m->address&255));}
 else {if(sax)in_bus_write(s,m->address,s->cpu.a&s->cpu.x);else{v=in_bus_read(s,m->address);if(lax){s->cpu.a=s->cpu.x=v;nz(s,v);}}++m->cycles;goto complete;}
 ++m->cycles;++m->phase;return 0;
 }
 }
 /* Official direct read/ALU modes, including BIT and index compares. */
 {
  unsigned op=m->opcode, low=op&31, group=op>>5;
  int mode=0; /* 1 immediate, 2 zp, 3 zp indexed, 4 absolute, 5 absolute indexed */
  if(group!=4){switch(low){case 9:mode=1;break;case 5:mode=2;break;case 21:mode=3;break;case 13:mode=4;break;case 29:case 25:mode=5;break;}}
  switch(op){
   case 0xa0:case 0xa2:case 0xc0:case 0xe0:mode=1;break;
   case 0xa4:case 0xa6:case 0xc4:case 0xe4:case 0x24:mode=2;break;
   case 0xb4:case 0xb6:mode=3;break;
   case 0xac:case 0xae:case 0xcc:case 0xec:case 0x2c:mode=4;break;
   case 0xbc:case 0xbe:mode=5;break;
  }
  if(mode){
   uint8_t index=(low==25||op==0xb6||op==0xbe)?s->cpu.y:s->cpu.x;
   if(mode==1){if(m->phase!=1)return -1;v=fetch(s);}
   else {
    if(m->phase==1){m->base=fetch(s);m->address=m->base;goto direct_next;}
    if(mode>=4&&m->phase==2){m->base|=(uint16_t)fetch(s)<<8;m->address=mode==5?(uint16_t)(m->base+index):m->base;goto direct_next;}
    if(mode==3&&m->phase==2){in_bus_read(s,m->base);m->address=(uint8_t)(m->base+index);goto direct_next;}
    if(mode==5&&m->phase==3&&((m->base^m->address)&0xff00)){in_bus_read(s,(uint16_t)((m->base&0xff00)|(m->address&0xff)));goto direct_next;}
    if(m->phase!=(unsigned)(mode==2?2:mode==5&&((m->base^m->address)&0xff00)?4:3))return -1;
    v=in_bus_read(s,m->address);
   }
   switch(op){
    case 0xa2:case 0xa6:case 0xb6:case 0xae:case 0xbe:s->cpu.x=v;nz(s,v);break;
    case 0xa0:case 0xa4:case 0xb4:case 0xac:case 0xbc:s->cpu.y=v;nz(s,v);break;
    case 0xe0:case 0xe4:case 0xec:cmp(s,s->cpu.x,v);break;
    case 0xc0:case 0xc4:case 0xcc:cmp(s,s->cpu.y,v);break;
    case 0x24:case 0x2c:flag(s,Z,(s->cpu.a&v)==0);flag(s,N,v&128);flag(s,V,v&64);break;
    default:switch(group){
     case 0:s->cpu.a|=v;nz(s,s->cpu.a);break;
     case 1:s->cpu.a&=v;nz(s,s->cpu.a);break;
     case 2:s->cpu.a^=v;nz(s,s->cpu.a);break;
     case 3:adc(s,v);break;
     case 5:s->cpu.a=v;nz(s,v);break;
     case 6:cmp(s,s->cpu.a,v);break;
     case 7:adc(s,(uint8_t)~v);break;
    }break;
   }
   ++m->cycles;goto complete;
  direct_next: ++m->cycles;++m->phase;return 0;
  }
 }
 /* Official (zp,X) and (zp),Y operations. */
 if((m->opcode&0x1f)==1||(m->opcode&0x1f)==0x11){
  unsigned group=m->opcode>>5;int indexed_y=!!(m->opcode&0x10),store=group==4;
  if(m->phase==1){m->value=fetch(s);goto indirect_next;}
  if(!indexed_y){
   if(m->phase==2){in_bus_read(s,m->value);m->value=(uint8_t)(m->value+s->cpu.x);goto indirect_next;}
   if(m->phase==3){m->base=in_bus_read(s,m->value);goto indirect_next;}
   if(m->phase==4){m->base|=(uint16_t)in_bus_read(s,(uint8_t)(m->value+1))<<8;m->address=m->base;goto indirect_next;}
   if(m->phase!=5)return -1;
  }else{
   if(m->phase==2){m->base=in_bus_read(s,m->value);goto indirect_next;}
   if(m->phase==3){m->base|=(uint16_t)in_bus_read(s,(uint8_t)(m->value+1))<<8;m->address=(uint16_t)(m->base+s->cpu.y);goto indirect_next;}
   if(m->phase==4&&(store||((m->base^m->address)&0xff00))){in_bus_read(s,(uint16_t)((m->base&0xff00)|(m->address&0xff)));goto indirect_next;}
   if(m->phase!=4&&m->phase!=5)return -1;
  }
  if(store)in_bus_write(s,m->address,s->cpu.a);
  else {v=in_bus_read(s,m->address);switch(group){
   case 0:s->cpu.a|=v;nz(s,s->cpu.a);break;
   case 1:s->cpu.a&=v;nz(s,s->cpu.a);break;
   case 2:s->cpu.a^=v;nz(s,s->cpu.a);break;
   case 3:adc(s,v);break;
   case 5:s->cpu.a=v;nz(s,v);break;
   case 6:cmp(s,s->cpu.a,v);break;
   case 7:adc(s,(uint8_t)~v);break;
  }}
  ++m->cycles;goto complete;
 indirect_next: ++m->cycles;++m->phase;return 0;
 }
 /* Direct stores: operand bytes and final write are separate requests. */
 if(m->opcode==0x85||m->opcode==0x86||m->opcode==0x84||m->opcode==0x8d||m->opcode==0x8e||m->opcode==0x8c){
  int absolute=!!(m->opcode&8);
  if(m->phase==1)m->address=fetch(s);
  else if(absolute&&m->phase==2)m->address|=(uint16_t)fetch(s)<<8;
  else if(m->phase==(unsigned)(2+absolute)){
   v=(m->opcode&3)==1?s->cpu.a:(m->opcode&3)==2?s->cpu.x:s->cpu.y;
   in_bus_write(s,m->address,v);++m->cycles;goto complete;
  }else return -1;
  ++m->cycles;++m->phase;return 0;
 }
 /* Indexed stores always perform the dummy read, even without crossing. */
 if(m->opcode==0x9d||m->opcode==0x99||m->opcode==0x95||m->opcode==0x94||m->opcode==0x96){
  int absolute=m->opcode==0x9d||m->opcode==0x99;
  uint8_t index=(m->opcode==0x99||m->opcode==0x96)?s->cpu.y:s->cpu.x;
  if(m->phase==1){m->base=fetch(s);++m->cycles;m->phase=2;return 0;}
  if(m->phase==2){
   if(absolute){m->base|=(uint16_t)fetch(s)<<8;m->address=(uint16_t)(m->base+index);}
   else {m->address=(uint8_t)(m->base+index);in_bus_read(s,m->base);}
   ++m->cycles;m->phase=3;return 0;
  }
  if(absolute&&m->phase==3){in_bus_read(s,(uint16_t)((m->base&0xff00)|(m->address&0xff)));++m->cycles;m->phase=4;return 0;}
  if(m->phase!=(absolute?4:3))return -1;
  v=m->opcode==0x94?s->cpu.y:m->opcode==0x96?s->cpu.x:s->cpu.a;
  in_bus_write(s,m->address,v);++m->cycles;goto complete;
 }
 /* Official memory RMW: address, read, old write, new write. */
 unsigned mode=m->opcode&0x1f, family=m->opcode&0xe0;
 if((mode==6||mode==0x16||mode==0x0e||mode==0x1e)&&family!=0x80&&family!=0xa0){
  int absolute=!!(mode&8), indexed=!!(mode&0x10);
  unsigned read_phase=2+absolute+indexed;
  if(m->phase==1){m->carry=!!(s->cpu.p&C);m->base=fetch(s);m->address=m->base;}
  else if(absolute&&m->phase==2){m->base|=(uint16_t)fetch(s)<<8;m->address=m->base;}
  else if(indexed&&m->phase==2+absolute){m->address=absolute?(uint16_t)(m->base+s->cpu.x):(uint8_t)(m->base+s->cpu.x);in_bus_read(s,(uint16_t)((m->base&0xff00)|(m->address&0xff)));}
  else if(m->phase==read_phase)m->value=in_bus_read(s,m->address);
  else if(m->phase==read_phase+1)in_bus_write(s,m->address,m->value);
  else if(m->phase==read_phase+2){
   v=m->value;
   if(family==0xe0)v++;else if(family==0xc0)v--;
   else {flag(s,C,(family&0x40)?(v&1):(v&128));
    if(family==0)v=(uint8_t)(v<<1);else if(family==0x20)v=(uint8_t)((v<<1)|m->carry);
    else if(family==0x40)v>>=1;else v=(uint8_t)((v>>1)|(m->carry<<7));}
   in_bus_write(s,m->address,v);nz(s,v);++m->cycles;goto complete;
  }else return -1;
  ++m->cycles;++m->phase;return 0;
 }
 if(m->phase!=1)return -1;
 switch(m->opcode){
 case 0xea:case 0x1a:case 0x3a:case 0x5a:case 0x7a:case 0xda:case 0xfa:
  in_bus_read(s,s->cpu.pc);break;
 case 0xa9:case 0xa2:case 0xa0:
  v=fetch(s);
  if(m->opcode==0xa9)s->cpu.a=v;
  else if(m->opcode==0xa2)s->cpu.x=v;
  else s->cpu.y=v;
  nz(s,v);break;
 case 0x0a:case 0x2a:case 0x4a:case 0x6a:{
  unsigned carry=(s->cpu.p&C)!=0;v=s->cpu.a;
  flag(s,C,(m->opcode&0x40)?(v&1):(v&128));
  if(m->opcode==0x0a)v=(uint8_t)(v<<1);
  else if(m->opcode==0x2a)v=(uint8_t)((v<<1)|carry);
  else if(m->opcode==0x4a)v=(uint8_t)(v>>1);
  else v=(uint8_t)((v>>1)|(carry<<7));
  s->cpu.a=v;nz(s,v);in_bus_read(s,s->cpu.pc);break;
 }
 case 0xe8:s->cpu.x++;nz(s,s->cpu.x);in_bus_read(s,s->cpu.pc);break;case 0xc8:s->cpu.y++;nz(s,s->cpu.y);in_bus_read(s,s->cpu.pc);break;
 case 0xca:s->cpu.x--;nz(s,s->cpu.x);in_bus_read(s,s->cpu.pc);break;case 0x88:s->cpu.y--;nz(s,s->cpu.y);in_bus_read(s,s->cpu.pc);break;
 case 0xaa:s->cpu.x=s->cpu.a;nz(s,s->cpu.x);in_bus_read(s,s->cpu.pc);break;case 0xa8:s->cpu.y=s->cpu.a;nz(s,s->cpu.y);in_bus_read(s,s->cpu.pc);break;
 case 0x8a:s->cpu.a=s->cpu.x;nz(s,s->cpu.a);in_bus_read(s,s->cpu.pc);break;case 0x98:s->cpu.a=s->cpu.y;nz(s,s->cpu.a);in_bus_read(s,s->cpu.pc);break;
 case 0xba:s->cpu.x=s->cpu.sp;nz(s,s->cpu.x);in_bus_read(s,s->cpu.pc);break;case 0x9a:s->cpu.sp=s->cpu.x;in_bus_read(s,s->cpu.pc);break;
 case 0x18:flag(s,C,0);in_bus_read(s,s->cpu.pc);break;case 0x38:flag(s,C,1);in_bus_read(s,s->cpu.pc);break;case 0x58:flag(s,I,0);in_bus_read(s,s->cpu.pc);break;case 0x78:flag(s,I,1);in_bus_read(s,s->cpu.pc);break;
 case 0xb8:flag(s,V,0);in_bus_read(s,s->cpu.pc);break;case 0xd8:flag(s,D,0);in_bus_read(s,s->cpu.pc);break;case 0xf8:flag(s,D,1);in_bus_read(s,s->cpu.pc);break;
 case 0x80:case 0x82:case 0x89:case 0xc2:case 0xe2:fetch(s);break;
 case 0x0b:case 0x2b:{v=fetch(s);s->cpu.a&=v;nz(s,s->cpu.a);flag(s,C,s->cpu.a&0x80);break;}
 case 0x4b:{v=fetch(s);s->cpu.a&=v;flag(s,C,s->cpu.a&1);s->cpu.a>>=1;nz(s,s->cpu.a);break;}
 case 0x6b:{uint8_t t;v=fetch(s);t=(uint8_t)((s->cpu.a&v)>>1);if(s->cpu.p&C)t|=0x80;s->cpu.a=t;nz(s,t);flag(s,C,t&0x40);flag(s,V,((t>>6)^(t>>5))&1);break;}
 case 0xcb:{v=fetch(s);{uint8_t t=(uint8_t)(s->cpu.a&s->cpu.x);flag(s,C,t>=v);s->cpu.x=(uint8_t)(t-v);nz(s,s->cpu.x);}break;}
 case 0xeb:{v=fetch(s);adc(s,(uint8_t)~v);break;}
 case 0x8b:{v=fetch(s);s->cpu.a=(uint8_t)(s->cpu.x&v);nz(s,s->cpu.a);break;}
 case 0xab:{v=fetch(s);s->cpu.a=(uint8_t)(s->cpu.a&v);s->cpu.x=s->cpu.a;nz(s,s->cpu.a);break;}
 default:return -1; /* legacy decoder owns the already fetched opcode */
 }
 ++m->cycles;
complete:
 m->phase=255;s->cpu.cycles+=m->cycles;return 1;
}
/* Interrupt entry uses reserved persistent cursor phases. */
void in_cpu_prepare_request(in_system *s){
 in_cpu_micro *m=&s->cpu_cursor;
 if(m->phase==0 && (s->nmi_pending || ((s->irq_line || s->apu_irq) && !(s->cpu.p&I)))){
  m->address=s->nmi_pending?0xfffa:0xfffe;s->nmi_pending=0;m->phase=128;m->cycles=0;
 }
}
int in_cpu_resume_request(in_system *s){
 in_cpu_micro *m=&s->cpu_cursor;
 if(!s->cpu_request_prepared)in_cpu_prepare_request(s);
 switch(m->phase){
 case 128:case 129:in_bus_read(s,s->cpu.pc);break;
 case 130:push(s,(uint8_t)(s->cpu.pc>>8));break;
 case 131:push(s,(uint8_t)s->cpu.pc);break;
 case 132:push(s,(uint8_t)((s->cpu.p|0x20)&~0x10));flag(s,I,1);break;
 case 133:m->base=in_bus_read(s,m->address);break;
 case 134:s->cpu.pc=(uint16_t)(m->base|((uint16_t)in_bus_read(s,(uint16_t)(m->address+1))<<8));
  ++m->cycles;m->phase=255;s->cpu.cycles+=m->cycles;return 1;
 default:return in_cpu_micro_resume(s,m);
 }
 ++m->phase;++m->cycles;return 0;
}

/* Classify the upcoming bus direction without executing CPU side effects. */
int in_cpu_request_is_write(const in_system *s){
 const in_cpu_micro *m=&s->cpu_cursor;
 unsigned op=m->opcode,p=m->phase,mode=op&31,group=op&0xe0;
 if(!p)return 0;
 if(p>=128)return p>=130&&p<=132;
 switch(op){
 case 0x48:case 0x08:return p==2;
 case 0x20:return p==3||p==4;
 case 0x00:return p>=2&&p<=4;
 case 0x93:return p==5;
 case 0x9b:case 0x9c:case 0x9e:case 0x9f:return p==4;
 case 0x83:case 0x81:case 0x91:return p==5;
 case 0x84:case 0x85:case 0x86:case 0x87:return p==2;
 case 0x8c:case 0x8d:case 0x8e:case 0x8f:case 0x94:case 0x95:case 0x96:case 0x97:return p==3;
 case 0x99:case 0x9d:return p==4;
 }
 if(group!=0x80&&group!=0xa0){
  unsigned r=0;
  if(mode==3||mode==19)r=5;
  else if(mode==7)r=2;
  else if(mode==15||mode==23)r=3;
  else if(mode==27||mode==31)r=4;
  else if(mode==6||mode==22||mode==14||mode==30)r=2+!!(mode&8)+!!(mode&16);
  if(r)return p==r+1||p==r+2;
 }
 return 0;
}

/* Predict the address of the next request without touching the bus. */
uint16_t in_cpu_request_address(const in_system *s){
 const in_cpu_micro *m=&s->cpu_cursor;
 unsigned op=m->opcode,p=m->phase,mode=op&31,g=op&0xe0;
 uint16_t pc=s->cpu.pc, stack=0x100|s->cpu.sp;
 uint16_t dummy=(m->base&0xff00)|(m->address&255);
 if(!p)return pc;
 if(p>=128){if(p<=129)return pc;if(p<=132)return stack;return m->address+(p==134);}
 if(p==1)return pc;
 if(mode==16)return p==2?m->base:dummy;
 switch(op){
 case 0x48:case 0x08:return stack;
 case 0x68:case 0x28:case 0x60:case 0x40:return p==2?stack:(op==0x60&&p==5?pc:0x100|(uint8_t)(s->cpu.sp+1));
 case 0x20:return p==5?pc:stack;
 case 0x00:return p<=4?stack:p==5?0xfffe:0xffff;
 case 0x4c:return pc;
 case 0x6c:return p==2?pc:p==3?m->address:(m->address&0xff00)|((m->address+1)&255);
 case 0x93:case 0x9b:case 0x9c:case 0x9e:case 0x9f:case 0xbb:{
 unsigned d=3+(op==0x93);
 if(p<d)return op==0x93?(uint8_t)(m->value+p-2):pc;
 if(p==d)return (m->base&0xff00)|((m->base+(op==0x9c?s->cpu.x:s->cpu.y))&255);
 if(op!=0xbb&&((m->base^m->address)&0xff00))return (((m->address>>8)&(op==0x9c?s->cpu.y:s->cpu.x))<<8)|(m->address&255);
 return m->address;}
 }
 if(mode==1||mode==17){if(p==2)return m->value;if(mode==1&&p==3)return m->value;if((mode==1&&p==4)||(mode==17&&p==3))return (uint8_t)(m->value+1);if(mode==17&&p==4&&(g==0x80||((m->base^m->address)&0xff00)))return dummy;return m->address;}
 if(mode==3||mode==19){if(p==2)return m->base;if(mode==3&&p==3)return m->base;if((mode==3&&p==4)||(mode==19&&p==3))return (uint8_t)(m->base+1);if(mode==19&&p==4&&(g!=0xa0||((m->base^m->address)&0xff00)))return dummy;return m->address;}
 if(mode==23||mode==20||mode==21||mode==22||op==0xb4||op==0xb6||op==0x94||op==0x96){if(p==2)return mode==22&&op!=0x96&&op!=0xb6?((m->base+s->cpu.x)&255):m->base;return m->address;}
 if(mode==7||mode==6||mode==5||mode==4)return m->address;
 if(p==2)return pc;
 if(p==3){if(mode==30&&op!=0xbe)return (m->base&0xff00)|((m->base+s->cpu.x)&255);if(mode==27||mode==31||op==0x99||op==0x9d)return dummy;if((mode==25||mode==29||mode==28||op==0xbe||op==0xbc||op==0xbf)&&((m->base^m->address)&0xff00))return dummy;}
 return m->address;
}
