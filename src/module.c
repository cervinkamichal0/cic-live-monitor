/* CFW adapter only: no BMW classes, addresses, rendering or diagnostic I/O. */
#include "cicfw/module.h"
#include "n57/core.h"
#include <pthread.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#ifndef N57_MODULE_TEST
#include "n57/ipc.h"
#include <process.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>
#include <signal.h>
#include <errno.h>
#endif
typedef struct {
 const CicFwHostV1 *host;
 N57Model nav;
 unsigned active,desired,visible,running,serial,head,count;
 char dir[384],gfx[384],status[96],queue[32][96];
} Module;
static Module g;
static pthread_mutex_t mutex=PTHREAD_MUTEX_INITIALIZER;
#ifndef N57_MODULE_TEST
static int worker_live;
static void stop_child(int pid)
{
 unsigned i;int status;
 if(pid<=0)return;
 if(waitpid(pid,&status,WNOHANG)!=0)return;
 kill(pid,SIGTERM);
 for(i=0;i<20;i++){if(waitpid(pid,&status,WNOHANG)==pid)return;n57_sleep(50);}
 kill(pid,SIGKILL);waitpid(pid,&status,0);
}
static void *worker(void *unused)
{
 unsigned serial=0,mode=0;int render=0,collect=0,fd=-1,status;
 char base[64]="",super[80]="",ui[80]="",ctl[80]="",exe[448],packet[N57_WIRE_MAX];
 uint32_t heartbeat=0;int ready=0,owned=0;
 (void)unused;
 for(;;){
  unsigned desired,active,visible;char dir[384],gfx[384];
  pthread_mutex_lock(&mutex);active=g.active;desired=g.desired;visible=g.visible;
  strcpy(dir,g.dir);strcpy(gfx,g.gfx);pthread_mutex_unlock(&mutex);
  if(!active || !visible)desired=0;
  if((mode && (mode!=desired || !render)) || (render && waitpid(render,&status,WNOHANG)==render)){
   int unexpected=mode && mode==desired;
   stop_child(render);stop_child(collect);render=collect=0;
   /* Only the CFW provider may reclaim a dead renderer's overlay. */
   snprintf(exe,sizeof exe,"%s/n57-render",dir);
   {int rescue=spawnl(P_NOWAIT,exe,exe,"--restore",gfx,(char*)0);if(rescue>0){
     unsigned i;for(i=0;i<40;i++){if(waitpid(rescue,&status,WNOHANG)==rescue)break;n57_sleep(50);}
     if(i==40)stop_child(rescue);
   }}
   n57_ipc_close(fd,super);fd=-1;
   if(owned){unlink(ui);unlink(ctl);rmdir(base);owned=0;}
   mode=0;ready=0;
   pthread_mutex_lock(&mutex);g.running=0;
   if(unexpected){g.desired=0;strcpy(g.status,"Render detenido; volver a abrir");}
   pthread_mutex_unlock(&mutex);
   if(unexpected && active)g.host->request_leave_fullscreen(g.host->ctx);
  }
  if(!active)break;
  if(!mode && desired){
   const char *arg=desired==1?"--demo":(desired==3?"--identify":"--real");
   unsigned attempt;
   for(attempt=0;attempt<1000;attempt++){
    snprintf(base,sizeof base,"/tmp/n57-%ld-%u",(long)getpid(),++serial);
    if(!mkdir(base,0700)){owned=1;break;}
    if(errno!=EEXIST)break;
   }
   if(owned){
    snprintf(super,sizeof super,"%s/super",base);snprintf(ui,sizeof ui,"%s/ui",base);snprintf(ctl,sizeof ctl,"%s/ctl",base);
    fd=n57_ipc_open(super);
   }
   if(fd>=0){
    snprintf(exe,sizeof exe,"%s/n57-collect",dir);collect=spawnl(P_NOWAIT,exe,exe,base,dir,arg,(char*)0);
    snprintf(exe,sizeof exe,"%s/n57-render",dir);render=spawnl(P_NOWAIT,exe,exe,base,dir,gfx,arg,(char*)0);
   }
   mode=desired;heartbeat=n57_now();ready=0;
   pthread_mutex_lock(&mutex);g.running=1;g.head=g.count=0;pthread_mutex_unlock(&mutex);
   if(fd<0 || render<=0 || collect<=0){
    pthread_mutex_lock(&mutex);g.desired=0;strcpy(g.status,"No se pudieron iniciar los procesos");pthread_mutex_unlock(&mutex);
    g.host->request_leave_fullscreen(g.host->ctx);
   }
  }
  if(mode && fd>=0){
   int n;
   while((n=n57_ipc_recv(fd,packet,sizeof packet))>0){
    if(!strcmp(packet,"N57/1 READY") || !strcmp(packet,"N57/1 ALIVE")){heartbeat=n57_now();ready=1;}
    else if(!strcmp(packet,"N57/1 EXIT")){
     pthread_mutex_lock(&mutex);g.desired=0;pthread_mutex_unlock(&mutex);
     g.host->request_leave_fullscreen(g.host->ctx);
    }
   }
   if((uint32_t)(n57_now()-heartbeat)>(ready?3000u:10000u) ||
      (collect>0 && waitpid(collect,&status,WNOHANG)==collect)){
    pthread_mutex_lock(&mutex);g.desired=0;strcpy(g.status,"Servicio sin respuesta; volver a abrir");pthread_mutex_unlock(&mutex);
    g.host->request_leave_fullscreen(g.host->ctx);
   }
   pthread_mutex_lock(&mutex);
   while(g.count && ready){
    if(n57_ipc_send(fd,ui,g.queue[g.head]))break;
    g.head=(g.head+1u)%32u;--g.count;
   }
   pthread_mutex_unlock(&mutex);
  }
  n57_sleep(30);
 }
 pthread_mutex_lock(&mutex);worker_live=0;pthread_mutex_unlock(&mutex);return NULL;
}
#endif
static int available(const CicFwHostV1 *h)
{
 return h->struct_size>=sizeof(CicFwHostV1) &&
  (h->capabilities&(CICFW_HOST_CAP_KEY|CICFW_HOST_CAP_VISIBILITY))==(CICFW_HOST_CAP_KEY|CICFW_HOST_CAP_VISIBILITY) &&
  h->gfx_library && h->gfx_library[0]=='/' && strlen(h->gfx_library)<sizeof g.gfx
#ifndef N57_MODULE_TEST
  && h->request_leave_fullscreen
#endif
 ;
}
static int init(const CicFwHostV1 *host,void **self)
{
 if(!host || host->abi_major!=CICFW_MODULE_ABI_MAJOR ||
    host->struct_size<offsetof(CicFwHostV1,native_app)+sizeof(host->native_app) ||
    !host->dir || strlen(host->dir)>=sizeof g.dir || !host->enter_fullscreen ||
    !host->leave_fullscreen || !host->set_message || !host->log)return -1;
 pthread_mutex_lock(&mutex);
#ifndef N57_MODULE_TEST
 if(worker_live){pthread_mutex_unlock(&mutex);return -1;}
#endif
 memset(&g,0,sizeof g);g.host=host;g.active=1;strcpy(g.dir,host->dir);
 if(available(host) && strlen(host->gfx_library)<sizeof g.gfx)strcpy(g.gfx,host->gfx_library);
 strcpy(g.status,available(host)?"Listo / DDE pendiente de verificar":"Requiere capacidades de CFW 3");
 n57_init(&g.nav,0);*self=&g;
#ifndef N57_MODULE_TEST
 if(available(host)){
  pthread_t thread;pthread_attr_t attr;pthread_attr_init(&attr);pthread_attr_setdetachstate(&attr,PTHREAD_CREATE_DETACHED);
  if(pthread_create(&thread,&attr,worker,NULL)){pthread_attr_destroy(&attr);g.active=0;pthread_mutex_unlock(&mutex);return -1;}
  pthread_attr_destroy(&attr);worker_live=1;
 }
#endif
 pthread_mutex_unlock(&mutex);return 0;
}
static void shutdown_module(void *self)
{
 (void)self;pthread_mutex_lock(&mutex);g.active=0;g.desired=0;g.visible=0;pthread_mutex_unlock(&mutex);
}
static int rows(void *self,char out[][CICFW_ROW_MAX],int max)
{
 (void)self;if(max<4)return 0;
 strcpy(out[0],"Abrir instrumentos (perfil DDE verificado)");
 strcpy(out[1],"Demostracion (sin diagnosis)");strcpy(out[2],"Identificar DDE (solo lectura)");
 pthread_mutex_lock(&mutex);snprintf(out[3],CICFW_ROW_MAX,"%.63s",g.status);pthread_mutex_unlock(&mutex);return 4;
}
static int select_row(void *self,int row)
{
 (void)self;if(row<0 || row>2)return CICFW_SEL_STAY;
 if(!available(g.host)){g.host->set_message(g.host->ctx,"Actualizar CFW: faltan graficos, teclas o foco");return CICFW_SEL_STAY;}
 pthread_mutex_lock(&mutex);g.desired=row==1?1u:(row==2?3u:2u);g.visible=1;
 n57_init(&g.nav,row==1);if(row==2)g.nav.page=N57_DIAG_PAGE;
 pthread_mutex_unlock(&mutex);g.host->enter_fullscreen(g.host->ctx);return CICFW_SEL_STAY;
}
static int32_t event(void *self,uint32_t kind,uint32_t id,const void *parcel)
{
 int leave=0;(void)self;
 if(kind==CICFW_MOD_EV_VISIBILITY || kind==CICFW_MOD_EV_FOCUS){
  pthread_mutex_lock(&mutex);g.visible=kind==CICFW_MOD_EV_VISIBILITY?id!=0:0;
  if(!g.visible){n57_init(&g.nav,g.desired==1);if(g.desired==3)g.nav.page=N57_DIAG_PAGE;}
  pthread_mutex_unlock(&mutex);return 1;
 }
 if(kind==CICFW_MOD_EV_KEY && parcel){
  const CicFwKeyEventV1 *key=parcel;
  if(key->struct_size<sizeof *key || key->key!=id || key->pressed>1)return 0;
  pthread_mutex_lock(&mutex);
  if(g.desired){
   unsigned at=(g.head+g.count)%32u;
   leave=n57_key(&g.nav,key->key,key->steps,key->pressed)==N57_CMD_EXIT;
   if(leave){g.desired=0;g.visible=0;}
   else if(g.count<32){snprintf(g.queue[at],sizeof g.queue[at],"N57/1 K %u %u %u",key->key,key->steps,key->pressed);++g.count;}
  }
  pthread_mutex_unlock(&mutex);
  if(leave)g.host->leave_fullscreen(g.host->ctx);
  return 1;
 }
 return 0;
}
static const CicFwModuleV1 descriptor={CICFW_MODULE_ABI_MAJOR,sizeof(CicFwModuleV1),init,shutdown_module,rows,select_row,event};
const CicFwModuleV1 *cicfw_module_query(void){return &descriptor;}
