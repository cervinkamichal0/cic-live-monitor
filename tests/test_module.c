#include <stddef.h>
#include "cicfw/module.h"
#include <assert.h>
#include "n57/link_check.h"
#include <stdio.h>
#include <string.h>
const CicFwModuleV1 *cicfw_module_query(void);
unsigned n57_test_queued(void);
unsigned n57_test_generation(void);
unsigned n57_test_mode(void);
void n57_test_failure(void);
static unsigned enters,leaves;static char message[128];
static void refresh(void *p){(void)p;}
static void enter(void *p){(void)p;++enters;}
static void leave(void *p){(void)p;++leaves;}
static void msg(void *p,const char *s){(void)p;snprintf(message,sizeof message,"%s",s?s:"");}
static void logmsg(void *p,const char *s){(void)p;(void)s;}
static int bytes(void *p,const void *parcel,unsigned char *b,unsigned cap){
 (void)p;assert(cap>=6);memcpy(b,parcel,6);return 6;
}
int main(void){
 CicFwHostV1 h;void *self;char rows[8][CICFW_ROW_MAX];const CicFwModuleV1 *m=cicfw_module_query();
 CicFwKeyEventV1 key;
 assert(n57_link_paths("/dev/ipc/ioc/ch3")==1);
 assert(n57_link_paths("fd 9 /dev/ipc/ioc/ch4\n")==2);
 assert(n57_link_paths("fd 3 /dev/ipc/ioc/ch3\nfd 4 /dev/ipc/ioc/ch4\n")==3);
 assert(!n57_link_paths("/dev/ipc/ioc/ch30 /dev/ipc/ioc/ch4x /backup/dev/ipc/ioc/ch3"));
 assert(!n57_link_paths("/dev/ipc/ioc/ch"));
 memset(&h,0,sizeof h);h.abi_major=1;h.struct_size=sizeof h;
 h.refresh=refresh;h.enter_fullscreen=enter;h.leave_fullscreen=leave;h.set_message=msg;h.log=logmsg;
 h.parcel_bytes=bytes;h.dir="/tmp/n57-fixture";h.gfx_library="/mnt/hbdebug/cicfw/libcicfw-gfx.so";
 assert(m->init(&h,&self)==0);assert(m->rows(self,rows,8)==2);
 assert(!strcmp(rows[0],"Open BMW CIC Live Monitor"));
 assert(m->event(self,CICFW_MOD_EV_DATA_UPDATE,238,"\0\1\0\0\0\4"));
 assert(m->rows(self,rows,8)==2);
 assert(!strcmp(rows[0],"Abrir BMW CIC Live Monitor"));assert(m->rows(self,rows,1)==0);
 assert(m->event(self,CICFW_MOD_EV_DATA_UPDATE,238,"\0\1\0\0\0\2"));
 assert(m->rows(self,rows,8)==2 && !strcmp(rows[0],"Open BMW CIC Live Monitor"));
 m->select(self,1);assert(!enters && !n57_test_mode());
 m->select(self,0);assert(!enters && strstr(message,"CFW"));m->shutdown(self);
 h.capabilities=CICFW_HOST_CAP_KEY|CICFW_HOST_CAP_VISIBILITY;
 /* CFW older than the SDK: host ends at spawn_logged, without the later fields. */
 h.struct_size=offsetof(CicFwHostV1,spawn_logged)+sizeof h.spawn_logged;
 assert(m->init(&h,&self)==0);m->select(self,0);assert(enters==1 && n57_test_mode()==2);
 memset(&key,0,sizeof key);key.struct_size=sizeof key;key.key=8;key.pressed=1;key.steps=1;
 m->event(self,CICFW_MOD_EV_KEY,8,&key);
 key.key=2;m->event(self,CICFW_MOD_EV_KEY,2,&key);assert(leaves==0);
 m->event(self,CICFW_MOD_EV_KEY,2,&key);assert(leaves==1);
 key.struct_size=0;m->event(self,CICFW_MOD_EV_KEY,2,&key);assert(leaves==1);
 m->shutdown(self);
 assert(m->init(&h,&self)==0);m->select(self,0);
 key.struct_size=sizeof key;key.key=13;
 {unsigned i;for(i=0;i<32;i++)m->event(self,CICFW_MOD_EV_KEY,13,&key);}
 assert(n57_test_queued()==32);
 key.key=8;m->event(self,CICFW_MOD_EV_KEY,8,&key); /* full queue: PUSH must not change nav */
 key.key=2;m->event(self,CICFW_MOD_EV_KEY,2,&key);assert(leaves==2);
 m->select(self,0);
 {unsigned before=n57_test_generation();m->event(self,CICFW_MOD_EV_VISIBILITY,0,NULL);
  m->event(self,CICFW_MOD_EV_VISIBILITY,1,NULL);assert(n57_test_generation()>before);}
 n57_test_failure();key.key=2;m->event(self,CICFW_MOD_EV_KEY,2,&key);assert(leaves==2);
 m->shutdown(self);
 puts("module: single Abrir row, detail/back, queue saturation, focus epoch, failed session OK");return 0;
}
