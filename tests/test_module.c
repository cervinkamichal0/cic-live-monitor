#include "cicfw/module.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
const CicFwModuleV1 *cicfw_module_query(void);
unsigned n57_test_queued(void);
unsigned n57_test_generation(void);
void n57_test_failure(void);
static unsigned enters,leaves;static char message[128];
static void refresh(void *p){(void)p;}
static void enter(void *p){(void)p;++enters;}
static void leave(void *p){(void)p;++leaves;}
static void msg(void *p,const char *s){(void)p;snprintf(message,sizeof message,"%s",s?s:"");}
static void logmsg(void *p,const char *s){(void)p;(void)s;}
int main(void){
 CicFwHostV1 h;void *self;char rows[8][CICFW_ROW_MAX];const CicFwModuleV1 *m=cicfw_module_query();
 CicFwKeyEventV1 key;memset(&h,0,sizeof h);h.abi_major=1;h.struct_size=sizeof h;
 h.refresh=refresh;h.enter_fullscreen=enter;h.leave_fullscreen=leave;h.set_message=msg;h.log=logmsg;
 h.dir="/tmp/n57-fixture";h.gfx_library="/mnt/hbdebug/cicfw/libcicfw-gfx.so";
 assert(m->init(&h,&self)==0);assert(m->rows(self,rows,8)>=3);
 m->select(self,1);assert(!enters && strstr(message,"CFW"));m->shutdown(self);
 h.capabilities=CICFW_HOST_CAP_KEY|CICFW_HOST_CAP_VISIBILITY;
 assert(m->init(&h,&self)==0);m->select(self,1);assert(enters==1);
 memset(&key,0,sizeof key);key.struct_size=sizeof key;key.key=8;key.pressed=1;key.steps=1;
 m->event(self,CICFW_MOD_EV_KEY,8,&key);
 key.key=2;m->event(self,CICFW_MOD_EV_KEY,2,&key);assert(leaves==0);
 m->event(self,CICFW_MOD_EV_KEY,2,&key);assert(leaves==1);
 key.struct_size=0;m->event(self,CICFW_MOD_EV_KEY,2,&key);assert(leaves==1);
 m->shutdown(self);
 assert(m->init(&h,&self)==0);m->select(self,1);
 key.struct_size=sizeof key;key.key=13;
 {unsigned i;for(i=0;i<32;i++)m->event(self,CICFW_MOD_EV_KEY,13,&key);}
 assert(n57_test_queued()==32);
 key.key=8;m->event(self,CICFW_MOD_EV_KEY,8,&key); /* full queue: PUSH must not change nav */
 key.key=2;m->event(self,CICFW_MOD_EV_KEY,2,&key);assert(leaves==2);
 m->select(self,1);
 {unsigned before=n57_test_generation();m->event(self,CICFW_MOD_EV_VISIBILITY,0,NULL);
  m->event(self,CICFW_MOD_EV_VISIBILITY,1,NULL);assert(n57_test_generation()>before);}
 n57_test_failure();key.key=2;m->event(self,CICFW_MOD_EV_KEY,2,&key);assert(leaves==2);
 m->shutdown(self);n57_test_failure();
 puts("module: dependency, detail/back, queue saturation, focus epoch, failed session OK");return 0;
}
