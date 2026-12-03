#include "n57/diag.h"
#include "n57/ipc.h"
#include "n57/storage.h"
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
static volatile sig_atomic_t stopped;
static void stop(int s){(void)s;stopped=1;}
static void text(int fd,const char *to,const char *kind,const char *value)
{
 char b[N57_WIRE_MAX];snprintf(b,sizeof b,"N57/1 %s %.150s",kind,value);n57_ipc_send(fd,to,b);
}
static void samples(int fd,const char *to,const N57Model *m)
{
 char b[N57_WIRE_MAX];unsigned i;
 for(i=0;i<N57_BOOST;i++)if(n57_wire_sample(b,sizeof b,i,&m->sample[i])>0)n57_ipc_send(fd,to,b);
}
static int identify(const N57Profile *p,N57Response *r)
{
 static const unsigned char req[]={0x22,0xf1,0x50},pre[]={0x62,0xf1,0x50};
 return n57_query(6801,p->target,p->tester,req,3,pre,3,r);
}
int main(int argc,char **argv)
{
 N57Model m;N57Profile profile;N57Log log;N57Response response;
 char path[448],ui[96],ctl[96],logdir[448],packet[N57_WIRE_MAX],status[96],identity[96];
 uint32_t now,last_send=0,last_log=0,last_id=0,due[N57_PROFILE_READS];
 unsigned page=0,ready=0,valid_profile=0,next=0,errors=0;int fd,probe_only,demo;
 if(argc!=4 || strlen(argv[1])>60 || strlen(argv[2])>380 ||
   (strcmp(argv[3],"--demo") && strcmp(argv[3],"--real") && strcmp(argv[3],"--identify")))return 64;
 demo=!strcmp(argv[3],"--demo");probe_only=!strcmp(argv[3],"--identify");
 n57_init(&m,demo);memset(&log,0,sizeof log);memset(due,0,sizeof due);memset(&profile,0,sizeof profile);
 strcpy(status,demo?"DEMO - sin conexion al vehiculo":"Falta perfil DDE verificado");identity[0]=0;
 signal(SIGTERM,stop);signal(SIGINT,stop);signal(SIGHUP,stop);signal(SIGPIPE,SIG_IGN);
 snprintf(ui,sizeof ui,"%s/ui",argv[1]);snprintf(ctl,sizeof ctl,"%s/ctl",argv[1]);
 snprintf(logdir,sizeof logdir,"%s/logs",argv[2]);fd=n57_ipc_open(ctl);if(fd<0)return 1;
 if(!demo){
  snprintf(path,sizeof path,"%s/%s",argv[2],probe_only?"n57-d73-ident.profile":"dde.profile");
  if(!n57_profile_load(path,&profile,status,sizeof status) && (probe_only || profile.verified))valid_profile=1;
  if(!valid_profile)strcpy(status,"Falta perfil DDE verificado / no se consulta el motor");
 }
 while(!stopped){
  int n;now=n57_now();
  while((n=n57_ipc_recv(fd,packet,sizeof packet))>0){
   unsigned v;int used=0;
   if(sscanf(packet,"N57/1 PAGE %u %n",&v,&used)==1 && used && !packet[used] && v<N57_PAGES)page=v;
   else if(!strcmp(packet,"N57/1 LOG 1")){
    if(!log.file && !n57_log_open(&log,logdir,10000000u,100000000u))m.logging=1;
    else if(!log.file){m.log_error=1;strcpy(status,"Registro desactivado: error de escritura");}
   }else if(!strcmp(packet,"N57/1 LOG 0")){n57_log_close(&log);m.logging=0;}
   else if(!strcmp(packet,"N57/1 EXPORT")){
    int r=-1;if(log.file)fflush(log.file);
    if(access("/fs/usb0",W_OK)==0)r=n57_log_export(logdir,"/fs/usb0");
    else if(access("/fs/usb1",W_OK)==0)r=n57_log_export(logdir,"/fs/usb1");
    strcpy(status,r?"No se pudieron exportar registros":"Registros exportados a USB / N57_EXPORT");
   }else if(!strcmp(packet,"N57/1 DTC")){
    text(fd,ui,"D","CLEAR");
    if(demo)text(fd,ui,"D","DEMO: ningun codigo real leido");
    else if(!ready)text(fd,ui,"D","DDE no identificada: lectura no iniciada");
    else {
     static const unsigned char req[]={0x19,0x02,0xff},pre[]={0x59,0x02};
     int r=n57_query(6801,profile.target,profile.tester,req,3,pre,2,&response);
     unsigned pos;
     if(!r && response.size>=3 && (response.size-3u)%4u==0){
      if(response.size==3)text(fd,ui,"D","Sin codigos devueltos por la DDE");
      for(pos=3;pos+3<response.size;pos+=4){char code[64];
       snprintf(code,sizeof code,"DTC %02X%02X%02X / estado %02X",response.bytes[pos],response.bytes[pos+1],response.bytes[pos+2],response.bytes[pos+3]);text(fd,ui,"D",code);
      }
     }else text(fd,ui,"D","Lectura no disponible / respuesta rechazada");
    }
   }
  }
  if(demo)n57_demo(&m,now);
  else if(valid_profile && !ready && (uint32_t)(now-last_id)>=5000u){
   int r=identify(&profile,&response);last_id=n57_now();
   if(!r){
    unsigned j;size_t at=0;
    for(j=0;j<response.size && j<32;j++)at+=(size_t)snprintf(identity+at,sizeof identity-at,"%02X",response.bytes[j]);
    fprintf(stdout,"ECU_IDENTIFICATION_OK %s\n",identity);fflush(stdout);
    if(probe_only){ready=1;strcpy(status,"Identificacion recibida / perfil aun sin verificar");}
    else if(response.size==profile.match_size && !memcmp(response.bytes,profile.match,response.size)){
     ready=1;strcpy(status,"DDE identificada / valores de solo lectura");
    }else {valid_profile=0;strcpy(status,"Identidad DDE distinta: perfil rechazado");}
   }else snprintf(status,sizeof status,"DDE sin respuesta valida (rc=%d NRC=%02X)",r,response.nrc);
  }else if(ready && !probe_only){
   unsigned checked;
   for(checked=0;checked<profile.count;checked++){
    unsigned at=(next+checked)%profile.count;N57Read *read=&profile.reads[at];
    if((uint32_t)(now-due[at])>=n57_interval(read->signal,page)){
     double value;int r=n57_query(6801,profile.target,profile.tester,read->request,read->size,read->prefix,read->prefix_size,&response);
     due[at]=n57_now();next=(at+1u)%profile.count;
     if(!r && !n57_decode(read,response.bytes,response.size,&value)){
      n57_sample(&m,read->signal,value,due[at],N57_DIAG);errors=0;
     }else {m.sample[read->signal].quality=N57_REJECTED;if(++errors>=3){ready=0;last_id=n57_now();strcpy(status,"Conexion DDE perdida / reintentando identificacion");}}
     break;
    }
   }
  }
  now=n57_now();n57_tick(&m,now);
  if((uint32_t)(now-last_send)>=100u){
   samples(fd,ui,&m);text(fd,ui,"T",status);if(*identity)text(fd,ui,"I",identity);
   snprintf(packet,sizeof packet,"N57/1 LOGSTATE %u %u",m.logging,m.log_error);n57_ipc_send(fd,ui,packet);last_send=now;
  }
  if(m.logging && (uint32_t)(now-last_log)>=1000u){
   if(n57_log_write(&log,&m,now)){m.logging=0;m.log_error=1;strcpy(status,"Registro detenido: almacenamiento no disponible");}
   last_log=now;
  }
  n57_sleep(20);
 }
 n57_log_close(&log);n57_ipc_close(fd,ctl);return 0;
}
