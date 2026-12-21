#include "cicfw/module.h"
#include "n57/ipc.h"
#include <assert.h>
#include <stdlib.h>
#include <spawn.h>
#include <stdio.h>
#include <string.h>
const CicFwModuleV1 *cicfw_module_query(void);
static volatile unsigned returned,async_returned;
static void noop(void *p){(void)p;}
static void leave(void *p){(void)p;++returned;}
static void leave_async(void *p){(void)p;__sync_fetch_and_add(&async_returned,1);}
static void message(void *p,const char *s){(void)p;(void)s;}
static int spawn_logged(void *ctx,const char *path,char *const argv[]){
 pid_t pid;extern char **environ;(void)ctx;
 return posix_spawn(&pid,path,NULL,NULL,argv,environ)?-1:(int)pid;
}
int main(int argc,char **argv){
 CicFwHostV1 *h;const CicFwModuleV1 *m=cicfw_module_query();void *self;
 CicFwKeyEventV1 key;unsigned before;
 if(argc!=4)return 64;h=calloc(1,sizeof *h);assert(h);
 h->abi_major=1;h->struct_size=sizeof *h;h->capabilities=CICFW_HOST_CAP_KEY|CICFW_HOST_CAP_VISIBILITY;
 h->dir=argv[1];h->data_dir=argv[2];h->gfx_library="/test/fake-gfx.so";
 h->refresh=noop;h->enter_fullscreen=noop;h->leave_fullscreen=leave;h->set_message=message;h->log=message;h->request_leave_fullscreen=leave_async;
 h->spawn_logged=spawn_logged;
 assert(m->init(h,&self)==0);m->select(self,0);
 memset(&key,0,sizeof key);key.struct_size=sizeof key;key.key=8;key.steps=1;key.pressed=1;
 if(!strcmp(argv[3],"queue"))m->event(self,CICFW_MOD_EV_KEY,8,&key);
 n57_sleep(350);
 if(!strcmp(argv[3],"focus")){
  /* The pre-existing startup grace ignores a hidden notification during the
     HMI page switch; genuine focus loss after that grace must still restart. */
  m->event(self,CICFW_MOD_EV_VISIBILITY,0,NULL);m->event(self,CICFW_MOD_EV_VISIBILITY,1,NULL);n57_sleep(800);
  m->event(self,CICFW_MOD_EV_VISIBILITY,0,NULL);m->event(self,CICFW_MOD_EV_VISIBILITY,1,NULL);n57_sleep(500);
 }else if(!strcmp(argv[3],"shmem")){
  n57_sleep(350);assert(async_returned==0);
 }else if(!strcmp(argv[3],"queue")){
  key.key=2;m->event(self,CICFW_MOD_EV_KEY,2,&key);assert(!returned);
  m->event(self,CICFW_MOD_EV_KEY,2,&key);assert(returned==1);
 }else {n57_sleep(200);assert(async_returned==1);
  {
   char rows[2][CICFW_ROW_MAX];assert(m->rows(self,rows,2)==2);
   assert(!strcmp(rows[0],"Open BMW CIC Live Monitor"));
   assert(strstr(rows[1],"Renderer stopped"));
  }
 }
 m->shutdown(self);before=async_returned;free(h);n57_sleep(1200);assert(before==async_returned);
 puts("supervisor lifecycle OK");return 0;
}
