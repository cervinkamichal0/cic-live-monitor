#include "n57/diag.h"
#include "n57/ipc.h"
#include "n57/storage.h"
#include "n57/control.h"
#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include "engine.h"
static volatile sig_atomic_t stopped;
/* CFW captures this process in the plugin log. Write each trace as one line. */
static void trace(const char *what,const unsigned char *b,unsigned n)
{
 char line[320];
 unsigned i;size_t used=(size_t)snprintf(line,sizeof line,"[collector %lu] %.48s",(unsigned long)n57_now(),what);
 for(i=0;i<n && i<64;i++)used+=(size_t)snprintf(line+used,sizeof line-used," %02X",b[i]);
 used+=(size_t)snprintf(line+used,sizeof line-used,"%s\n",n>64?" ...":"");
 write(STDERR_FILENO,line,used);
}
static void stop(int s){(void)s;stopped=1;}
static void diag_result(const char *operation,int rc,const N57Response *r)
{
 fprintf(stderr,"[collector %lu] %s rc=%d ack=%u dde_nrc=%02X tas_nrc=%02X bytes=%u\n",
         (unsigned long)n57_now(),operation,rc,r->ack,r->nrc,r->gateway_nrc,r->size);
}
/* Log the diagnosis instances the CIC offers, once per change. */
static void log_models(void)
{
 static unsigned char last[32];static int logged;char line[200];unsigned i,at=0;
 if(logged && !memcmp(last,n57_moip_models,sizeof last))return;
 memcpy(last,n57_moip_models,sizeof last);logged=1;line[0]=0;
 for(i=0;i<256u && at+4u<sizeof line;i++)if(last[i>>3]&(1u<<(i&7u))){sprintf(line+at," %02X",i);at+=3u;}
 fprintf(stderr,"[collector %lu] MOIP registry 06:%s\n",(unsigned long)n57_now(),line);
}
static int open_moip(N57Session *s,unsigned target,unsigned tester)
{
 int rc=n57_session_open_moip(s,target,tester);log_models();
 if(rc)fprintf(stderr,"[collector %lu] MOIP 06/%02X open failed\n",(unsigned long)n57_now(),tester);
 return rc;
}
static int offers(unsigned tester){return n57_moip_models[tester>>3]>>(tester&7u)&1;}
/* Testers in the order to try: the last one that answered, then F7, FA, F4 and any
   other instance the CIC offers, and last those of F7, FA, F4 it does not offer. */
static unsigned route;
static unsigned routes(unsigned char *out,unsigned max)
{
 static const unsigned char known[]={0xf7,0xfa,0xf4};unsigned i,n=0;
#define ROUTE(t) do{if(n<max && !memchr(out,(int)(t),n))out[n++]=(unsigned char)(t);}while(0)
 if(route)ROUTE(route);
 for(i=0;i<sizeof known;i++)if(offers(known[i]))ROUTE(known[i]);
 for(i=0xe0;i<0xff;i++)if(offers(i))ROUTE(i);
 for(i=0;i<sizeof known;i++)ROUTE(known[i]);
#undef ROUTE
 return n;
}
static int identify(N57Session *s,const N57Profile *p,N57Response *r)
{
 static const unsigned char req[]={0x22,0xf1,0x50},pre[]={0x62,0xf1,0x50};
 static const unsigned char kreq[]={0x1a,0x80},kpre[]={0x5a,0x80};
 int rc;
 if(p->version==3){ /* KWP DDE over MOIP 06/<tester> (F7 reaches PT-CAN). */
  /* One tester per attempt; a silent one gives way to the next offered. */
  static unsigned turn;unsigned char t[12];unsigned n=routes(t,sizeof t),offered=0,tester;
  while(offered<n && (offers(t[offered]) || t[offered]==route))offered++;
  tester=offered?t[turn%offered]:p->tester;
  if(s->opened && s->tester!=tester)n57_session_close(s);
  fprintf(stderr,"[collector %lu] identify via MOIP 06/%02X KWP 1A80 DDE=%02X\n",
          (unsigned long)n57_now(),tester,p->target);
  memset(r,0,sizeof *r);
  if(!s->opened && open_moip(s,p->target,tester)){turn++;return -1;}
  rc=n57_session_query(s,kreq,2,kpre,2,r);
  if(rc)turn++;else {route=tester;turn=0;}
  return rc;
 }
 /* UDS DDE (F-series): HSFZ 6801 never reaches CAN, so use MOIP and try each
    tester route. 22 F150 binds the profile; 22 F18C (serial) only proves the
    route when F150 stays silent and leaves the identity unverified. */
 {
  unsigned char testers[12];unsigned count=routes(testers,sizeof testers);
  static const unsigned char sreq[]={0x22,0xf1,0x8c},spre[]={0x62,0xf1,0x8c};
  unsigned t;rc=-1;
  for(t=0;t<count;t++){
   N57Response serial;int src;
   if(s->opened && s->tester!=testers[t])n57_session_close(s);
   fprintf(stderr,"[collector %lu] identify via MOIP 06/%02X UDS 22F150 DDE=%02X\n",
           (unsigned long)n57_now(),testers[t],p->target);
   memset(r,0,sizeof *r);
   if(!s->opened && open_moip(s,p->target,testers[t])){rc=-1;continue;}
   rc=n57_session_query(s,req,3,pre,3,r);
   diag_result("identify UDS 22F150",rc,r);
   if(!rc){route=testers[t];return 0;}
   if(!s->opened && open_moip(s,p->target,testers[t]))continue;
   memset(&serial,0,sizeof serial);
   src=n57_session_query(s,sreq,3,spre,3,&serial);
   diag_result("identify UDS 22F18C",src,&serial);
   if(!src)trace("UDS F18C serial",serial.bytes,serial.size);
  }
  return rc;
 }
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
  if(slot==N57_TORQUE && pair){*cursor=(*cursor+1u)%(N57_BOOST+3u+m->dtc_count);continue;}
  if(slot==N57_RPM && pair)snprintf(b,sizeof b,"N57/1 P %.9g %.9g %lu %u",rpm->value,torque->value,(unsigned long)rpm->stamp,rpm->source);
  else if(slot<N57_BOOST)n57_wire_sample(b,sizeof b,slot,&m->sample[slot]);
  else if(slot==N57_BOOST)snprintf(b,sizeof b,"N57/1 T %.95s",status);
  else if(slot==N57_BOOST+1 && !m->available)snprintf(b,sizeof b,"N57/1 I %.95s",identity);
  else if(slot==N57_BOOST+1)snprintf(b,sizeof b,"N57/1 CAP %llx %u %u %.95s",(unsigned long long)m->available,m->secondary,m->live_only,identity);
  else if(slot==N57_BOOST+2)snprintf(b,sizeof b,"N57/1 LOGSTATE %u %u",m->logging,m->log_error);
  else {
   unsigned at=slot-N57_BOOST-3;
   snprintf(b,sizeof b,"N57/1 D %lu %u %u %.63s",(unsigned long)generation,at,m->dtc_count,
            at<m->dtc_count?m->dtc[at]:"");
  }
  if(n57_ipc_send(fd,to,b))break;
  *cursor=(*cursor+1u)%(N57_BOOST+3u+m->dtc_count);
 }
}
#include "freeze.h"
static void read_dtc(N57Session *s,N57Model *m,int probe,int verified,int ready,const N57Profile *p)
{
 N57Response response;unsigned pos;listed_count=0;m->dtc_count=1;
#ifndef N57_PRODUCTION
 if(m->demo){strcpy(m->dtc[0],"DEMO: ningun codigo real leido");return;}
#endif
 if(!n57_dtc_allowed(probe,verified,ready) || !s->opened || !p->dtc.size){
  fprintf(stderr,"[collector %lu] DTC blocked identify_only=%d verified=%d ready=%d session=%u configured=%u\n",
          (unsigned long)n57_now(),probe,verified,ready,s->opened,(unsigned)(p->dtc.size!=0u));
  strcpy(m->dtc[0],"Se requiere perfil e identidad ECU verificados");return;
 }
 {
  int r=n57_session_query(s,p->dtc.request,p->dtc.size,p->dtc.prefix,p->dtc.prefix_size,&response);
  diag_result("DTC",r,&response);
  if(p->version==3){ /* KWP 58 NN {code16 status}*NN */
   unsigned n=response.size>=2?response.bytes[1]:0;
   if(r || response.size<2 || response.size!=2u+3u*n){strcpy(m->dtc[0],"Lectura no disponible / respuesta rechazada");return;}
   m->dtc_count=0;
   for(pos=2;pos+2<response.size && m->dtc_count<170;pos+=3)
    if(matching_dde(p)){
     unsigned code=response.bytes[pos]*256u+response.bytes[pos+1];
     listed[listed_count++]=code;fault_title(m->dtc[m->dtc_count++],code,response.bytes[pos+2]);
    }else
    snprintf(m->dtc[m->dtc_count++],64,"DTC %02X%02X / estado %02X",response.bytes[pos],response.bytes[pos+1],response.bytes[pos+2]);
   fprintf(stderr,"[collector %lu] DTC records=%u\n",(unsigned long)n57_now(),n);
   if(!m->dtc_count){strcpy(m->dtc[0],"Sin codigos devueltos por la ECU");m->dtc_count=1;}
   return;
  }
  if(!r && (response.size<3 || (response.size-3u)%4u))trace("DTC payload has invalid record length",0,0);
  if(r || response.size<3 || (response.size-3u)%4u){strcpy(m->dtc[0],"Lectura no disponible / respuesta rechazada");return;}
 }
 m->dtc_count=0;
 for(pos=3;pos+3<response.size && m->dtc_count<8;pos+=4)
  snprintf(m->dtc[m->dtc_count++],64,"DTC %02X%02X%02X / estado %02X",response.bytes[pos],response.bytes[pos+1],response.bytes[pos+2],response.bytes[pos+3]);
 fprintf(stderr,"[collector %lu] DTC records=%u\n",(unsigned long)n57_now(),(response.size-3u)/4u);
 if(!m->dtc_count){strcpy(m->dtc[0],"Sin codigos devueltos por la ECU");m->dtc_count=1;}
}
int main(int argc,char **argv)
{
 static N57Model m;N57Profile profile;N57Log log;N57Response response;N57Control control;
 N57Session diag;
 char path[448],ui[96],ctl[96],logdir[448],packet[N57_WIRE_MAX],status[96],identity[96];
 uint32_t now,last_log=0,last_id=0,due[N57_PROFILE_READS],dtc_generation=0;
 N57Mask need=~(N57Mask)0;unsigned page=0,ready=0,valid_profile=0,next=0,cursor=0,failures=0;
 int fd,probe_only,demo,ioc_check,attempted=0,automatic=0;
 unsigned long parent;char *end;
#ifdef N57_PRODUCTION
 if(argc!=6 || strlen(argv[1])>N57_SESSION_MAX || strlen(argv[2])>380 ||
    strlen(argv[3])>380 || strcmp(argv[4],"--real"))return 64;
#else
 if(argc!=6 || strlen(argv[1])>N57_SESSION_MAX || strlen(argv[2])>380 || strlen(argv[3])>380 ||
   (strcmp(argv[4],"--demo") && strcmp(argv[4],"--real") && strcmp(argv[4],"--identify") &&
    strcmp(argv[4],"--moip-check")))return 64;
#endif
 parent=strtoul(argv[5],&end,10);if(!*argv[5] || *end || !parent || parent>0x7fffffffUL)return 64;
#ifdef N57_PRODUCTION
 demo=probe_only=ioc_check=0;
#else
 demo=!strcmp(argv[4],"--demo");probe_only=!strcmp(argv[4],"--identify");
 ioc_check=!strcmp(argv[4],"--moip-check");
#endif
 n57_init(&m,demo);if(!demo)m.available=0;memset(&log,0,sizeof log);memset(due,0,sizeof due);memset(&profile,0,sizeof profile);memset(&control,0,sizeof control);
 n57_session_init(&diag);
 strcpy(status,demo?"DEMO - sin conexion al vehiculo":"Falta perfil ECU verificado");
 strcpy(identity,demo?"N57 3.0 / datos simulados":"Sin identificacion verificada");
 signal(SIGTERM,stop);signal(SIGINT,stop);signal(SIGHUP,stop);signal(SIGPIPE,SIG_IGN);
 snprintf(ui,sizeof ui,"%s/ui",argv[1]);snprintf(ctl,sizeof ctl,"%s/ctl",argv[1]);
 snprintf(logdir,sizeof logdir,"%s/logs",argv[2]);fd=n57_ipc_open(ctl);
 if(fd<0){perror("collector: abrir IPC");return 1;}
#ifndef N57_PRODUCTION
 if(ioc_check){
  int result;
  uint32_t started=n57_now();
  n57_diag_trace=trace;
  result=n57_moip_check();
  n57_diag_trace=NULL;
  strcpy(identity,result==N57_MOIP_FAILED?"Sin conexion TCP local":"TCP local conectado y cerrado");
  strcpy(status,result==N57_MOIP_FAILED?"Servicio local sin confirmar":
                result==N57_MOIP_DATA?"Datos recibidos / protocolo sin confirmar":
                result==N57_MOIP_EOF?"El servidor cerro la conexion":
                result==N57_MOIP_QUIET?"Sin datos espontaneos en 400 ms":"Error de lectura tras conectar");
  fprintf(stderr,"[moip] tcp_connected=%u result=%d elapsed_ms=%lu app_tx=0 protocol_unverified=1\n",
          (unsigned)(result!=N57_MOIP_FAILED),result,(unsigned long)(n57_now()-started));
 }else
#endif
 if(!demo){
  int loaded;
  snprintf(path,sizeof path,"%s/%s",probe_only?argv[3]:argv[2],probe_only?"n57-d73-ident.profile":"dde.profile");
  loaded=n57_profile_load(path,&profile,status,sizeof status)==0;
  if(!loaded && !probe_only){ /* also accept the private profile shipped in the app folder */
   snprintf(path,sizeof path,"%s/dde.profile",argv[3]);
   loaded=n57_profile_load(path,&profile,status,sizeof status)==0;
  }
  valid_profile=loaded && (probe_only || profile.verified);
  automatic=!probe_only && valid_profile && profile.target==0x12;
  m.secondary=profile.target==0x13;
  if(!loaded && !probe_only){
   engine_ident_profile(&profile,0x12,1);
   automatic=valid_profile=1;
   strcpy(status,"Identificando ECU");
  }
  fprintf(stderr,"[collector %lu] profile gate: %s\n",(unsigned long)n57_now(),
          !loaded?status:(valid_profile?"accepted":"loaded but unverified"));
  if(!valid_profile)strcpy(status,"Falta perfil ECU verificado / no se consulta el motor");
 }
#ifndef N57_PRODUCTION
 if(!demo && !ioc_check)n57_diag_trace=trace;
#endif
 fprintf(stderr,"collector %s profile=%s valid=%u status=%s\n",argv[4],demo || ioc_check?"-":path,valid_profile,status);
 while(!stopped && (unsigned long)getppid()==parent){
  int n,worked=0;now=n57_now();
  while((n=n57_ipc_recv(fd,packet,sizeof packet))>0 && !stopped && (unsigned long)getppid()==parent){
   unsigned v,op,arg;unsigned long long wide;int used=0;uint32_t id;
   unsigned bank;
   if(sscanf(packet,"N57/1 PAGE %u %llx %u %n",&v,&wide,&bank,&used)==3 &&
      used && !packet[used] && v<N57_PAGES && bank<=1){
    page=v;need=wide;
    if(!demo && !ioc_check && !probe_only && bank!=m.secondary){
     unsigned kwp=profile.version==3;
     n57_session_close(&diag);
     m.secondary=bank;m.available=0;ready=0;valid_profile=1;automatic=1;
     next=failures=cursor=0;last_id=now-5000u;
     memset(m.sample,0,sizeof m.sample);memset(due,0,sizeof due);
     m.dtc_count=0;listed_count=0;
     strcpy(identity,"ECU");strcpy(status,"Identificando ECU");
     engine_ident_profile(&profile,0x12u+bank,kwp);
    }
    continue;
   }
   if(sscanf(packet,"N57/1 PAGE %u %llx %n",&v,&wide,&used)==2 && used && !packet[used] && v<N57_PAGES){page=v;need=wide;continue;}
   n=n57_command_accept(&control,packet,&id,&op,&arg);if(n<0)continue;
   if(n==1 && !ioc_check){
    if(op==N57_OP_LOG){
     if(!arg){n57_log_close(&log);m.logging=0;}
     else if(!log.file && !n57_log_open(&log,logdir,10000000u,100000000u))m.logging=1;
     else if(!log.file){m.log_error=1;strcpy(status,"Registro desactivado: error de escritura");}
    }else if(op==N57_OP_EXPORT){
     int r=-1;if(log.file)fflush(log.file);
     if(access("/fs/usb0",W_OK)==0)r=n57_log_export(logdir,"/fs/usb0");
     else if(access("/fs/usb1",W_OK)==0)r=n57_log_export(logdir,"/fs/usb1");
     strcpy(status,r?"No se pudieron exportar registros":"Registros exportados a USB / N57_EXPORT");
    }else if(arg){read_freeze(&diag,&m,&profile,arg,!m.demo && n57_dtc_allowed(probe_only,valid_profile && profile.verified && profile.match_size && profile.dtc.size,ready));dtc_generation=id;cursor=N57_BOOST+3;
    }else {cursor=N57_BOOST+3;read_dtc(&diag,&m,probe_only,(int)(valid_profile && profile.verified && profile.match_size && profile.dtc.size),(int)ready,&profile);dtc_generation=id;}
   }
   snprintf(packet,sizeof packet,"N57/1 A %lu",(unsigned long)id);n57_ipc_send(fd,ui,packet);
  }
  if(stopped || (unsigned long)getppid()!=parent)break;
  if(ready && !probe_only && !diag.opened){
   unsigned i;ready=0;last_id=n57_now();
   for(i=0;i<N57_BOOST;i++)m.sample[i].quality=N57_REJECTED;
   strcpy(status,"Conexion ECU perdida / reintentando identificacion");
  }
#ifndef N57_PRODUCTION
  if(demo)n57_demo(&m,now);
  else
#endif
  if(valid_profile && !ready && (probe_only?!attempted:(uint32_t)(now-last_id)>=5000u)){
   int r=identify(&diag,&profile,&response);last_id=n57_now();attempted=1;
   diag_result("identify",r,&response);
   if(probe_only)n57_session_close(&diag);
   if(r && !probe_only && automatic){
    unsigned address=profile.target;int kwp=profile.version!=3;
    n57_session_close(&diag);engine_ident_profile(&profile,address,kwp);
    last_id=n57_now()-(kwp?0u:4500u);
    strcpy(status,"Identificando ECU");
    continue;
   }
   if(!r){
    const EngineDef *engine=engine_lookup(&response,profile.target);
#ifdef N57_PRODUCTION
    strcpy(identity,"ECU");
#else
    unsigned j;size_t at=0;
    fputs("ECU_IDENTIFICATION_OK ",stdout);for(j=0;j<response.size;j++)fprintf(stdout,"%02X",response.bytes[j]);fputs("\n",stdout);fflush(stdout);
    for(j=0;j<response.size && j<32;j++)at+=(size_t)snprintf(identity+at,sizeof identity-at,"%02X",response.bytes[j]);
    if(response.size>32)strcat(identity,"...");
#endif
    if(engine)snprintf(identity,sizeof identity,"%s / %s %s",engine->diesel?"DDE":"DME",engine->name,engine->family);
    if(probe_only){ready=1;strcpy(status,"Identificacion recibida / perfil aun sin verificar");}
    else if(engine_select(&profile,&response,engine,argv[2],argv[3])){
     if(!engine)snprintf(identity,sizeof identity,"ECU / %.63s",profile.name);
     m.available=engine_signals(&profile,engine);
     m.live_only=!profile.verified || !profile.dtc.size;
     automatic=0;ready=1;strcpy(status,"ECU identificada / valores de solo lectura");
    }else {m.available=0;valid_profile=0;n57_session_close(&diag);strcpy(status,"ECU sin perfil de lectura compatible");}
   }else if(r==1)snprintf(status,sizeof status,"ECU rechazo la peticion (NRC=%02X)",response.nrc);
   else if(r==4 && response.gateway_nrc)
    snprintf(status,sizeof status,"TAS rechazo la peticion (NRC=%02X)",response.gateway_nrc);
   else if(r==4)strcpy(status,"HSFZ rechazo la peticion (NACK)");
   else if(r==2)strcpy(status,response.ack?"HSFZ ACK recibido / sin respuesta ECU":"Sin ACK ni respuesta valida");
   else strcpy(status,"Error de conexion o respuesta invalida / ver log CFW");
  }else if(ready && !probe_only){
   unsigned checked;
   /* Export-only channels are read just while the CSV log runs. */
   N57Mask readable=m.available|(m.logging?N57_EXPORT_MASK:0);
   for(checked=0;checked<profile.job_count;checked++){
    unsigned at=(next+checked)%profile.job_count,i,interval=0xffffffffu;
    /* Read only what is on screen; with the CSV log on every signal is recorded. */
    for(i=0;i<profile.count;i++)if(profile.reads[i].job==at &&
       (readable & N57_BIT(profile.reads[i].signal)) && (m.logging || (need & N57_BIT(profile.reads[i].signal)))){
     unsigned ms=n57_interval(profile.reads[i].signal,page);if(ms<interval)interval=ms;
    }
    if(interval!=0xffffffffu && (uint32_t)(now-due[at])>=interval){
     double values[N57_PROFILE_READS];int r;
     memset(&response,0,sizeof response);
     r=n57_job_read(&diag,&profile,at,values,&response);
     due[at]=n57_now();next=(at+1u)%profile.job_count;
     for(i=0;i<profile.count;i++)if(profile.reads[i].job==at && !r && (readable>>profile.reads[i].signal&1u))
      n57_sample(&m,profile.reads[i].signal,values[i],due[at],N57_DIAG);
     failures=r?failures+1u:0u;
     if(r && failures<3u){
      char operation[40];snprintf(operation,sizeof operation,"diagnostic job %u (retry)",at);
      diag_result(operation,r,&response);
     }else if(r){failures=0;
      char operation[32];snprintf(operation,sizeof operation,"diagnostic job %u",at);
      diag_result(operation,r,&response);
      n57_session_close(&diag);ready=0;last_id=n57_now();
      for(i=0;i<N57_BOOST;i++)m.sample[i].quality=N57_REJECTED;
      strcpy(status,"Trabajo ECU rechazado / reintentando identificacion");
     }
     worked=1;break;
    }
   }
  }
  {static char shown[96];if(strcmp(shown,status)){strcpy(shown,status);fprintf(stderr,"[%lu] status: %s\n",(unsigned long)n57_now(),status);}}
  now=n57_now();n57_tick(&m,now);publish(fd,ui,&m,status,identity,dtc_generation,&cursor);
  if(m.logging && (uint32_t)(now-last_log)>=1000u){
   if(n57_log_write(&log,&m,now)){m.logging=0;m.log_error=1;strcpy(status,"Registro detenido: almacenamiento no disponible");}
   last_log=now;
  }
  /* Back-to-back jobs while any is due; idle polling otherwise. */
  n57_sleep(worked?2u:20u);
 }
 n57_session_close(&diag);n57_log_close(&log);n57_ipc_close(fd,ctl);return 0;
}
