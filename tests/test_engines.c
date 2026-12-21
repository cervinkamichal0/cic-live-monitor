#include "n57/diag.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../src/engine.h"

static N57Model m;
static N57Profile p;

int main(void)
{
 N57Response r;
 const EngineDef *e;
 memset(&r,0,sizeof r);
 memcpy(r.bytes,"\x5a\x80",2);
 r.size=14;r.bytes[12]=0x33;r.bytes[13]=0x34;
 e=engine_lookup(&r,0x12);
 assert(e && !e->diesel && !strcmp(e->name,"MSV70"));
 p.count=3;p.reads[0].signal=N57_RPM;p.reads[1].signal=N57_IAT;p.reads[2].signal=N57_SOOT;
 n57_init(&m,0);
 n57_available(&m,engine_signals(&p,e));
 assert(!n57_visible(&m,N57_DPF));
 n57_key(&m,12,2,1);assert(m.page==N57_CHARTS);
 n57_key(&m,11,1,1);assert(m.page==N57_ENGINE);
 assert(n57_needed(&m)==(1u<<N57_IAT));
 assert(!engine_select(&p,&r,e,".","."));
 assert(!n57_setting_visible(&m,6));
 m.page=N57_SETTINGS;m.selected=1;n57_key(&m,9,1,1);assert(m.selected==8);n57_key(&m,9,1,1);assert(m.selected==7);n57_key(&m,8,1,1);assert(m.secondary);
 m.page=N57_ENGINE;
 r.bytes[11]=0x10;r.bytes[12]=0x57;r.bytes[13]=0x44;
 e=engine_lookup(&r,0x12);assert(e && e->diesel);
 p.verified=1;p.match_size=r.size;memcpy(p.match,r.bytes,r.size);
 assert(engine_select(&p,&r,e,".","."));
 r.bytes[3]++;assert(!engine_select(&p,&r,e,".","."));
 n57_available(&m,engine_signals(&p,e));assert(n57_visible(&m,N57_DPF));
 n57_key(&m,12,1,1);assert(m.page==N57_DPF);
 p.no_dpf=1;n57_available(&m,engine_signals(&p,e));
 assert(!n57_visible(&m,N57_DPF) && m.page==N57_DIAG_PAGE);
 p.no_dpf=0;p.count=2;n57_available(&m,engine_signals(&p,e));
 assert(!n57_visible(&m,N57_DPF));
 r.size=6;memcpy(r.bytes,"\x62\xf1\x50\x0f\x10\xa0",6);
 e=engine_lookup(&r,0x12);assert(e && e->diesel && !strcmp(e->name,"D73N57A0"));
 r.size--;assert(!engine_lookup(&r,0x12));
 /* MSD81 (N54) with a diagnosis index newer than the 0000 in the group table */
 memset(&r,0,sizeof r);r.size=16;r.bytes[0]=0x5a;r.bytes[1]=0x80;r.bytes[10]=0x00;r.bytes[11]=0x12;
 r.bytes[12]=0x41;r.bytes[13]=0x31;
 e=engine_lookup(&r,0x12);assert(e && !e->diesel && !strcmp(e->name,"MSD80"));
 r.bytes[12]=0x5a;r.bytes[13]=0x5a;assert(!engine_lookup(&r,0x12)); /* unknown variant stays unknown */
 {
  unsigned i,j,unique=0;
  for(i=0;i<sizeof engines/sizeof engines[0];i++){
   const EngineDef *def=engines+i;
   memset(&r,0,sizeof r);
   if(def->kwp){
    int bytes=strcmp(def->variant,"*")?n57_hex(def->variant,r.bytes+12,4):2;
    assert(bytes==2 || bytes==4);
    r.size=12+bytes;r.bytes[0]=0x5a;r.bytes[1]=0x80;
    r.bytes[10]=def->diag>>8;r.bytes[11]=def->diag;
   }else{
    memcpy(r.bytes,"\x62\xf1\x50",3);r.size=6;
    r.bytes[3]=def->diag>>16;r.bytes[4]=def->diag>>8;r.bytes[5]=def->diag;
   }
   e=engine_lookup(&r,def->address);assert(e && !strcmp(e->name,def->name));
   engine_ident_profile(&p,def->address,def->kwp);
   assert(engine_select(&p,&r,e,"out/host","out/host"));
   assert(p.count && p.verified && !p.match_size && !p.dtc.size && !strcmp(p.name,def->name));
   assert(engine_signals(&p,e));
   if(!e->diesel)assert(!(engine_signals(&p,e)&N57_FILTER_MASK));
   for(j=0;j<i;j++)if(!strcmp(engines[j].name,e->name))break;
   if(j==i)unique++;
  }
  assert(unique==85);
  m.page=N57_DIAG_PAGE;m.live_only=1;assert(n57_key(&m,8,1,1)==N57_CMD_NONE);
  m.live_only=0;assert(n57_key(&m,8,1,1)==N57_CMD_DTC);
  printf("catalog: %u profiles, %u selectors OK\n",unique,i);
 }
 return 0;
}
