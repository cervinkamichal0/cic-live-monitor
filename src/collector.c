#include "n57/diag.h"
#include "n57/ipc.h"
#include "n57/storage.h"
#include "n57/control.h"
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
static volatile sig_atomic_t stopped;
static void stop(int s){(void)s;stopped=1;}
static int identify(N57Session *s,const N57Profile *p,N57Response *r)
{
 static const unsigned char req[]={0x22,0xf1,0x50},pre[]={0x62,0xf1,0x50};
 memset(r,0,sizeof *r);
 if(!s->opened && n57_session_open_tas(s,6801,p->target,p->tester))return -1;
 return n57_session_query(s,req,3,pre,3,r);
}
/* Resume after EAGAIN. Snapshots repair dropped values/status/results. */
static void publish(int fd,const char *to,const N57Model *m,const char *status,
                    const char *identity,uint32_t generation,unsigned *cursor)
{
 unsigned burst;
 for(burst=0;burst<8;burst++){
  char b[N57_WIRE_MAX];unsigned slot=*cursor;
  const N57Sample *rpm=&m->sample[N57_RPM],*torque=&m->sample[N57_TORQUE];
  int pair=rpm->quality==N57_VALID && torque->quality==N57_VALID &&
           rpm->stamp==torque->stamp && rpm->source==torque->source;
  if(slot==N57_TORQUE && pair){*cursor=(*cursor+1u)%(N57_BOOST+3u+8u);continue;}
  if(slot==N57_RPM && pair)snprintf(b,sizeof b,"N57/1 P %.9g %.9g %lu %u",rpm->value,torque->value,(unsigned long)rpm->stamp,rpm->source);
  else if(slot<N57_BOOST)n57_wire_sample(b,sizeof b,slot,&m->sample[slot]);
  else if(slot==N57_BOOST)snprintf(b,sizeof b,"N57/1 T %.95s",status);
  else if(slot==N57_BOOST+1)snprintf(b,sizeof b,"N57/1 I %.95s",identity);
  else if(slot==N57_BOOST+2)snprintf(b,sizeof b,"N57/1 LOGSTATE %u %u",m->logging,m->log_error);
  else {
   unsigned at=slot-N57_BOOST-3;
   snprintf(b,sizeof b,"N57/1 D %lu %u %u %.63s",(unsigned long)generation,at,m->dtc_count,
            at<m->dtc_count?m->dtc[at]:"");
  }
  if(n57_ipc_send(fd,to,b))break;
  *cursor=(*cursor+1u)%(N57_BOOST+3u+8u);
 }
}
static void read_dtc(N57Session *s,N57Model *m,int probe,int verified,int ready,const N57Profile *p)
{
 N57Response response;unsigned pos;m->dtc_count=1;
 if(m->demo){strcpy(m->dtc[0],"DEMO: ningun codigo real leido");return;}
 if(!n57_dtc_allowed(probe,verified,ready) || !s->opened || !p->dtc.size){
  strcpy(m->dtc[0],"Se requiere perfil e identidad DDE verificados");return;
 }
 {
  int r=n57_session_query(s,p->dtc.request,p->dtc.size,p->dtc.prefix,p->dtc.prefix_size,&response);
  if(r || response.size<3 || (response.size-3u)%4u){strcpy(m->dtc[0],"Lectura no disponible / respuesta rechazada");return;}
 }
 m->dtc_count=0;
 for(pos=3;pos+3<response.size && m->dtc_count<8;pos+=4)
  snprintf(m->dtc[m->dtc_count++],64,"DTC %02X%02X%02X / estado %02X",response.bytes[pos],response.bytes[pos+1],response.bytes[pos+2],response.bytes[pos+3]);
 if(!m->dtc_count){strcpy(m->dtc[0],"Sin codigos devueltos por la DDE");m->dtc_count=1;}
}
int main(int argc,char **argv)
{
 N57Model m;N57Profile profile;N57Log log;N57Response response;N57Control control;
 N57Session diag;
 char path[448],ui[96],ctl[96],logdir[448],packet[N57_WIRE_MAX],status[96],identity[96];
 uint32_t now,last_log=0,last_id=0,due[N57_PROFILE_READS],dtc_generation=0;
 unsigned page=0,ready=0,valid_profile=0,next=0,cursor=0;int fd,probe_only,demo;
 unsigned long parent;char *end;
 if(argc!=6 || strlen(argv[1])>N57_SESSION_MAX || strlen(argv[2])>380 || strlen(argv[3])>380 ||
   (strcmp(argv[4],"--demo") && strcmp(argv[4],"--real") && strcmp(argv[4],"--identify")))return 64;
 parent=strtoul(argv[5],&end,10);if(!*argv[5] || *end || !parent || parent>0x7fffffffUL)return 64;
 demo=!strcmp(argv[4],"--demo");probe_only=!strcmp(argv[4],"--identify");
 n57_init(&m,demo);memset(&log,0,sizeof log);memset(due,0,sizeof due);memset(&profile,0,sizeof profile);memset(&control,0,sizeof control);
 n57_session_init(&diag);
 strcpy(status,demo?"DEMO - sin conexion al vehiculo":"Falta perfil DDE verificado");
 strcpy(identity,demo?"N57 3.0 / datos simulados":"Sin identificacion verificada");
 signal(SIGTERM,stop);signal(SIGINT,stop);signal(SIGHUP,stop);signal(SIGPIPE,SIG_IGN);
 snprintf(ui,sizeof ui,"%s/ui",argv[1]);snprintf(ctl,sizeof ctl,"%s/ctl",argv[1]);
 snprintf(logdir,sizeof logdir,"%s/logs",argv[2]);fd=n57_ipc_open(ctl);if(fd<0)return 1;
 if(!demo){
  snprintf(path,sizeof path,"%s/%s",probe_only?argv[3]:argv[2],probe_only?"n57-d73-ident.profile":"dde.profile");
  if(!n57_profile_load(path,&profile,status,sizeof status) && (probe_only || profile.verified))valid_profile=1;
  if(!valid_profile)strcpy(status,"Falta perfil DDE verificado / no se consulta el motor");
 }
 while(!stopped && (unsigned long)getppid()==parent){
  int n;now=n57_now();
  while((n=n57_ipc_recv(fd,packet,sizeof packet))>0 && !stopped && (unsigned long)getppid()==parent){
   unsigned v,op,arg;int used=0;uint32_t id;
   if(sscanf(packet,"N57/1 PAGE %u %n",&v,&used)==1 && used && !packet[used] && v<N57_PAGES){page=v;continue;}
   n=n57_command_accept(&control,packet,&id,&op,&arg);if(n<0)continue;
   if(n==1){
    if(op==N57_OP_LOG){
     if(!arg){n57_log_close(&log);m.logging=0;}
     else if(!log.file && !n57_log_open(&log,logdir,10000000u,100000000u))m.logging=1;
     else if(!log.file){m.log_error=1;strcpy(status,"Registro desactivado: error de escritura");}
    }else if(op==N57_OP_EXPORT){
     int r=-1;if(log.file)fflush(log.file);
     if(access("/fs/usb0",W_OK)==0)r=n57_log_export(logdir,"/fs/usb0");
     else if(access("/fs/usb1",W_OK)==0)r=n57_log_export(logdir,"/fs/usb1");
     strcpy(status,r?"No se pudieron exportar registros":"Registros exportados a USB / N57_EXPORT");
    }else {read_dtc(&diag,&m,probe_only,(int)(valid_profile && profile.verified),(int)ready,&profile);dtc_generation=id;}
   }
   snprintf(packet,sizeof packet,"N57/1 A %lu",(unsigned long)id);n57_ipc_send(fd,ui,packet);
  }
  if(stopped || (unsigned long)getppid()!=parent)break;
  if(ready && !probe_only && !diag.opened){
   unsigned i;ready=0;last_id=n57_now();
   for(i=0;i<N57_BOOST;i++)m.sample[i].quality=N57_REJECTED;
   strcpy(status,"Conexion DDE perdida / reintentando identificacion");
  }
  if(demo)n57_demo(&m,now);
  else if(valid_profile && !ready && (uint32_t)(now-last_id)>=5000u){
   int r=identify(&diag,&profile,&response);last_id=n57_now();
   if(!r){
    unsigned j;size_t at=0;
    fputs("ECU_IDENTIFICATION_OK ",stdout);for(j=0;j<response.size;j++)fprintf(stdout,"%02X",response.bytes[j]);fputs("\n",stdout);fflush(stdout);
    for(j=0;j<response.size && j<32;j++)at+=(size_t)snprintf(identity+at,sizeof identity-at,"%02X",response.bytes[j]);
    if(response.size>32)strcat(identity,"...");
    if(probe_only){ready=1;n57_session_close(&diag);strcpy(status,"Identificacion recibida / perfil aun sin verificar");}
    else if(response.size==profile.match_size && !memcmp(response.bytes,profile.match,response.size)){
     ready=1;strcpy(status,"DDE identificada / valores de solo lectura");
    }else {valid_profile=0;n57_session_close(&diag);strcpy(status,"Identidad DDE distinta: perfil rechazado");}
   }else snprintf(status,sizeof status,"TAS/DDE sin respuesta (rc=%d NRC=%02X TAS=%02X)",r,response.nrc,response.gateway_nrc);
  }else if(ready && !probe_only){
   unsigned checked;
   for(checked=0;checked<profile.job_count;checked++){
    unsigned at=(next+checked)%profile.job_count,i,interval=0xffffffffu;
    for(i=0;i<profile.count;i++)if(profile.reads[i].job==at){
     unsigned ms=n57_interval(profile.reads[i].signal,page);if(ms<interval)interval=ms;
    }
    if((uint32_t)(now-due[at])>=interval){
     double values[N57_PROFILE_READS];int r=n57_job_read(&diag,&profile,at,values,&response);
     due[at]=n57_now();next=(at+1u)%profile.job_count;
     for(i=0;i<profile.count;i++)if(profile.reads[i].job==at){
      if(!r)n57_sample(&m,profile.reads[i].signal,values[i],due[at],N57_DIAG);
      else m.sample[profile.reads[i].signal].quality=N57_REJECTED;
     }
     if(r){
      n57_session_close(&diag);ready=0;last_id=n57_now();
      for(i=0;i<N57_BOOST;i++)m.sample[i].quality=N57_REJECTED;
      strcpy(status,"Trabajo DDE rechazado / reintentando identificacion");
     }
     break;
    }
   }
  }
  now=n57_now();n57_tick(&m,now);publish(fd,ui,&m,status,identity,dtc_generation,&cursor);
  if(m.logging && (uint32_t)(now-last_log)>=1000u){
   if(n57_log_write(&log,&m,now)){m.logging=0;m.log_error=1;strcpy(status,"Registro detenido: almacenamiento no disponible");}
   last_log=now;
  }
  n57_sleep(20);
 }
 n57_session_close(&diag);n57_log_close(&log);n57_ipc_close(fd,ctl);return 0;
}
