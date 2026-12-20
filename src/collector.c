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
#ifdef __QNXNTO__
#include <spawn.h>
#include <fcntl.h>
#include <sys/wait.h>
#include "n57/link_check.h"
extern char **environ;
#include "n57/tda_check.h"
static int observe(N57Tda *tda)
{
 char *slog_args[]={"sloginfo",NULL};
 size_t total=0;
 char *args[]={"pidin","-p","CicHighEceUsaRoot","fds",NULL};
 int fds[2],map[3],status=0,done=0,eof=0;
 pid_t pid;
 uint32_t start;
 static char buf[32768];
 size_t used=0;
 if(pipe(fds)<0){perror("[ioc-link] pipe");return -1;}
 if(fcntl(fds[0],F_SETFL,O_NONBLOCK)<0){perror("[ioc-link] fcntl");close(fds[0]);close(fds[1]);return -1;}
 map[0]=0;map[1]=fds[1];map[2]=2;
 pid=spawn(tda?"/bin/sloginfo":"/usr/bin/pidin",3,map,NULL,tda?slog_args:args,environ);
 if(pid<0)perror(tda?"[tda] sloginfo spawn":"[ioc-link] pidin spawn");
 close(fds[1]);
 if(pid<0){close(fds[0]);return -1;}
 start=n57_now();
 while(!stopped && (uint32_t)(n57_now()-start)<1200u && used<sizeof buf-1){
  ssize_t n=read(fds[0],buf+used,sizeof buf-1-used);
  if(n>0){
   total+=(size_t)n;
   if(tda){tda_feed(tda,buf,(size_t)n);if(total>=2097152u)break;}
   else used+=(size_t)n;
   continue;
  }
  if(n==0)eof=1;
  else if(errno!=EAGAIN && errno!=EINTR)break;
  if(!done){
   pid_t r=waitpid(pid,&status,WNOHANG);
   if(r<0 && errno!=EINTR){perror("[ioc-link] waitpid");close(fds[0]);return -1;}
   done=r==pid;
  }
  if(done && eof)break;
  n57_sleep(15);
 }
 close(fds[0]);
 fprintf(stderr,"[ioc-link] %s done=%d eof=%d wait=%d bytes=%lu elapsed_ms=%lu stopped=%d\n",
         tda?"sloginfo":"pidin",done,eof,status,(unsigned long)total,(unsigned long)(n57_now()-start),(int)stopped);
 if(!done){kill(pid,SIGKILL);while(waitpid(pid,&status,0)<0 && errno==EINTR){}return -1;}
 if(tda){
  if(eof && (tda->used || tda->overflow))tda_feed(tda,"\n",1);
  return eof && total && WIFEXITED(status) && WEXITSTATUS(status)==0?0:-1;
 }
 buf[used]=0;
 if(!eof || !WIFEXITED(status) || WEXITSTATUS(status)!=0 || !strstr(buf,"CicHighEceUsaRoot"))return -1;
 return (int)n57_link_paths(buf);
}
static int root_channels(void){return observe(NULL);}
static void tda_check(char *identity,size_t capacity)
{
 unsigned char coding[80];
 N57Tda t;
 int fd,rc;
 ssize_t n=-1;
 const char *group;
 memset(&t,0,sizeof t);
 fd=open("/dev/eeprom/Coding/Cod_Master/Telefon_Telematik_Online",O_RDONLY|O_NONBLOCK);
 if(fd>=0){n=read(fd,coding,sizeof coding);if(n<0)perror("[tda] read");close(fd);}
 else perror("[tda] open");
 group=tda_group(coding,n==80?80:0);
 fprintf(stderr,"[tda] bytes=%ld group=%d functional=%s physical=registry-dependent\n",
         (long)n,n==80?(int)(coding[0x22]&15):-1,group);
 rc=observe(&t);
 tda_report(&t,stderr);
 if(t.skipped)rc=-1;
 fprintf(stderr,"[tda] historical scan=%s F0(up/down)=%u/%u F2(up/down)=%u/%u F0(plain/tas)=%u/%u F2(plain/tas)=%u/%u target12=%u\n",
         rc?"partial-or-unavailable":"complete",t.connected[0],t.disconnected[0],t.connected[1],t.disconnected[1],
         t.selected[0][0],t.selected[0][1],t.selected[1][0],t.selected[1][1],t.response12);
 snprintf(identity,capacity,"TDA %s / historial F0:%u F2:%u MOIP trazas:%u%s",group,t.connected[0],t.connected[1],
          t.moip[MOIP_LISTEN]+t.moip[MOIP_SOCKET],rc?" (parcial)":"");
}
#else
static void tda_check(char *s,size_t n){(void)s;(void)n;}
static int root_channels(void){return -1;}
#endif
static const char *link_node(const char *path)
{
 struct stat st;
 int err=stat(path,&st)==0?0:errno;
 fprintf(stderr,"[ioc-link] stat %s errno=%d\n",path,err);
 return !err?"visible":err==ENOENT?"ausente":"error";
}
static void check_link(char *identity,char *status)
{
 const char *a=link_node("/dev/ipc/ioc/ch3");
 const char *b=link_node("/dev/ipc/ioc/ch4");
 int mask=root_channels();
 snprintf(identity,96,"CH3 %s / CH4 %s",a,b);
 strcpy(status,mask==3?"Root: ambos canales abiertos":mask==1?"Root: solo CH3 observado":
        mask==2?"Root: solo CH4 observado":mask==0?"Root: sin rutas CH3/CH4 en pidin":"Root: no se pudo verificar la apertura");
 fprintf(stderr,"[ioc-link] %s | %s | mask=%d CAN=untested DDE=untested\n",identity,status,mask);
}
static void check_ioc(char *status,size_t capacity)
{
 static const unsigned channels[]={3,2,5,6};
 unsigned index;
 for(index=0;index<sizeof channels/sizeof channels[0];++index){
  char node[32];
  struct stat info;
  snprintf(node,sizeof node,"/dev/ipc/ioc/ch%u",channels[index]);
  if(stat(node,&info)==0){
   fprintf(stderr,"[collector %lu] IOC IPC stat %s: OK mode=%lo inode=%lu device=%lu\n",
           (unsigned long)n57_now(),node,(unsigned long)info.st_mode,
           (unsigned long)info.st_ino,(unsigned long)info.st_rdev);
   if(index==0)snprintf(status,capacity,"Canal 3 visible / entrega a DDE pendiente");
  }else{
   int error=errno;
   fprintf(stderr,"[collector %lu] IOC IPC stat %s: errno=%d (%s)\n",
           (unsigned long)n57_now(),node,error,strerror(error));
   if(index==0){
    if(error==ENOENT)snprintf(status,capacity,"Canal 3 ausente en QNX");
    else snprintf(status,capacity,"Canal 3: consulta del nodo fallo (errno=%d)",error);
   }
  }
 }
}
static void diag_result(const char *operation,int rc,const N57Response *r)
{
 fprintf(stderr,"[collector %lu] %s rc=%d ack=%u dde_nrc=%02X tas_nrc=%02X bytes=%u\n",
         (unsigned long)n57_now(),operation,rc,r->ack,r->nrc,r->gateway_nrc,r->size);
}
static int identify(N57Session *s,const N57Profile *p,N57Response *r)
{
 static const unsigned char req[]={0x22,0xf1,0x50},pre[]={0x62,0xf1,0x50};
 static const unsigned char kreq[]={0x1a,0x80},kpre[]={0x5a,0x80};
 if(p->version==3){ /* KWP DDE over MOIP 06/<tester> (F7 reaches PT-CAN). */
  fprintf(stderr,"[collector %lu] identify via MOIP 06/%02X KWP 1A80 DDE=%02X\n",
          (unsigned long)n57_now(),p->tester,p->target);
  memset(r,0,sizeof *r);
  if(!s->opened && n57_session_open_moip(s,p->target,p->tester))return -1;
  return n57_session_query(s,kreq,2,kpre,2,r);
 }
 fprintf(stderr,"[collector %lu] identify via HSFZ localhost:6801 TAS=F0 DDE=%02X tester=%02X\n",
         (unsigned long)n57_now(),p->target,p->tester);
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
 if(m->demo){trace("DTC skipped: demo",0,0);strcpy(m->dtc[0],"DEMO: ningun codigo real leido");return;}
 if(!n57_dtc_allowed(probe,verified,ready) || !s->opened || !p->dtc.size){
  fprintf(stderr,"[collector %lu] DTC blocked identify_only=%d verified=%d ready=%d session=%u configured=%u\n",
          (unsigned long)n57_now(),probe,verified,ready,s->opened,(unsigned)(p->dtc.size!=0u));
  strcpy(m->dtc[0],"Se requiere perfil e identidad DDE verificados");return;
 }
 {
  int r=n57_session_query(s,p->dtc.request,p->dtc.size,p->dtc.prefix,p->dtc.prefix_size,&response);
  diag_result("DTC",r,&response);
  if(p->version==3){ /* KWP 58 NN {code16 status}*NN */
   unsigned n=response.size>=2?response.bytes[1]:0;
   if(r || response.size<2 || response.size!=2u+3u*n){strcpy(m->dtc[0],"Lectura no disponible / respuesta rechazada");return;}
   m->dtc_count=0;
   for(pos=2;pos+2<response.size && m->dtc_count<8;pos+=3)
    snprintf(m->dtc[m->dtc_count++],64,"DTC %02X%02X / estado %02X",response.bytes[pos],response.bytes[pos+1],response.bytes[pos+2]);
   fprintf(stderr,"[collector %lu] DTC records=%u\n",(unsigned long)n57_now(),n);
   if(!m->dtc_count){strcpy(m->dtc[0],"Sin codigos devueltos por la DDE");m->dtc_count=1;}
   return;
  }
  if(!r && (response.size<3 || (response.size-3u)%4u))trace("DTC payload has invalid record length",0,0);
  if(r || response.size<3 || (response.size-3u)%4u){strcpy(m->dtc[0],"Lectura no disponible / respuesta rechazada");return;}
 }
 m->dtc_count=0;
 for(pos=3;pos+3<response.size && m->dtc_count<8;pos+=4)
  snprintf(m->dtc[m->dtc_count++],64,"DTC %02X%02X%02X / estado %02X",response.bytes[pos],response.bytes[pos+1],response.bytes[pos+2],response.bytes[pos+3]);
 fprintf(stderr,"[collector %lu] DTC records=%u\n",(unsigned long)n57_now(),(response.size-3u)/4u);
 if(!m->dtc_count){strcpy(m->dtc[0],"Sin codigos devueltos por la DDE");m->dtc_count=1;}
}
int main(int argc,char **argv)
{
 N57Model m;N57Profile profile;N57Log log;N57Response response;N57Control control;
 N57Session diag;
 char path[448],ui[96],ctl[96],logdir[448],packet[N57_WIRE_MAX],status[96],identity[96];
 uint32_t now,last_log=0,last_id=0,due[N57_PROFILE_READS],dtc_generation=0;
 unsigned page=0,ready=0,valid_profile=0,next=0,cursor=0,failures=0;
 int fd,probe_only,demo,ioc_check,attempted=0;
 unsigned long parent;char *end;
 if(argc!=6 || strlen(argv[1])>N57_SESSION_MAX || strlen(argv[2])>380 || strlen(argv[3])>380 ||
   (strcmp(argv[4],"--demo") && strcmp(argv[4],"--real") && strcmp(argv[4],"--identify") &&
    strcmp(argv[4],"--ioc-check") && strcmp(argv[4],"--ioc-link") && strcmp(argv[4],"--moip-check")))return 64;
 parent=strtoul(argv[5],&end,10);if(!*argv[5] || *end || !parent || parent>0x7fffffffUL)return 64;
 demo=!strcmp(argv[4],"--demo");probe_only=!strcmp(argv[4],"--identify");
 ioc_check=!strcmp(argv[4],"--moip-check")?3:!strcmp(argv[4],"--ioc-link")?2:!strcmp(argv[4],"--ioc-check");
 n57_init(&m,demo);memset(&log,0,sizeof log);memset(due,0,sizeof due);memset(&profile,0,sizeof profile);memset(&control,0,sizeof control);
 n57_session_init(&diag);
 strcpy(status,demo?"DEMO - sin conexion al vehiculo":"Falta perfil DDE verificado");
 strcpy(identity,demo?"N57 3.0 / datos simulados":"Sin identificacion verificada");
 signal(SIGTERM,stop);signal(SIGINT,stop);signal(SIGHUP,stop);signal(SIGPIPE,SIG_IGN);
 snprintf(ui,sizeof ui,"%s/ui",argv[1]);snprintf(ctl,sizeof ctl,"%s/ctl",argv[1]);
 snprintf(logdir,sizeof logdir,"%s/logs",argv[2]);fd=n57_ipc_open(ctl);
 if(fd<0){perror("collector: abrir IPC");return 1;}
 if(ioc_check==3){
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
 }else if(ioc_check==2){
  check_link(identity,status);
 }else if(ioc_check){
  strcpy(identity,"/dev/ipc/ioc/ch3");
  check_ioc(status,sizeof status);
  tda_check(identity,sizeof identity);
 }else if(!demo){
  int loaded;
  snprintf(path,sizeof path,"%s/%s",probe_only?argv[3]:argv[2],probe_only?"n57-d73-ident.profile":"dde.profile");
  loaded=n57_profile_load(path,&profile,status,sizeof status)==0;
  if(!loaded && !probe_only){ /* also accept the private profile shipped in the app folder */
   snprintf(path,sizeof path,"%s/dde.profile",argv[3]);
   loaded=n57_profile_load(path,&profile,status,sizeof status)==0;
  }
  valid_profile=loaded && (probe_only || profile.verified);
  fprintf(stderr,"[collector %lu] profile gate: %s\n",(unsigned long)n57_now(),
          !loaded?status:(valid_profile?"accepted":"loaded but unverified"));
  if(!valid_profile)strcpy(status,"Falta perfil DDE verificado / no se consulta el motor");
 }
 if(!demo && !ioc_check)n57_diag_trace=trace;
 fprintf(stderr,"collector %s profile=%s valid=%u status=%s\n",argv[4],demo || ioc_check?"-":path,valid_profile,status);
 while(!stopped && (unsigned long)getppid()==parent){
  int n;now=n57_now();
  while((n=n57_ipc_recv(fd,packet,sizeof packet))>0 && !stopped && (unsigned long)getppid()==parent){
   unsigned v,op,arg;int used=0;uint32_t id;
   if(sscanf(packet,"N57/1 PAGE %u %n",&v,&used)==1 && used && !packet[used] && v<N57_PAGES){page=v;continue;}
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
  else if(valid_profile && !ready && (probe_only?!attempted:(uint32_t)(now-last_id)>=5000u)){
   int r=identify(&diag,&profile,&response);last_id=n57_now();attempted=1;
   diag_result("identify",r,&response);
   if(probe_only)n57_session_close(&diag);
   if(!r){
    unsigned j;size_t at=0;
    fputs("ECU_IDENTIFICATION_OK ",stdout);for(j=0;j<response.size;j++)fprintf(stdout,"%02X",response.bytes[j]);fputs("\n",stdout);fflush(stdout);
    for(j=0;j<response.size && j<32;j++)at+=(size_t)snprintf(identity+at,sizeof identity-at,"%02X",response.bytes[j]);
    if(response.size>32)strcat(identity,"...");
    if(probe_only){ready=1;strcpy(status,"Identificacion recibida / perfil aun sin verificar");}
    else if(response.size==profile.match_size && !memcmp(response.bytes,profile.match,response.size)){
     ready=1;strcpy(status,"DDE identificada / valores de solo lectura");
    }else {valid_profile=0;n57_session_close(&diag);strcpy(status,"Identidad DDE distinta: perfil rechazado");}
   }else if(r==1)snprintf(status,sizeof status,"DDE rechazo la peticion (NRC=%02X)",response.nrc);
   else if(r==4 && response.gateway_nrc)
    snprintf(status,sizeof status,"TAS rechazo la peticion (NRC=%02X)",response.gateway_nrc);
   else if(r==4)strcpy(status,"HSFZ rechazo la peticion (NACK)");
   else if(r==2)strcpy(status,response.ack?"HSFZ ACK recibido / sin respuesta DDE":"Sin ACK ni respuesta valida");
   else strcpy(status,"Error de conexion o respuesta invalida / ver log CFW");
  }else if(ready && !probe_only){
   unsigned checked;
   for(checked=0;checked<profile.job_count;checked++){
    unsigned at=(next+checked)%profile.job_count,i,interval=0xffffffffu;
    for(i=0;i<profile.count;i++)if(profile.reads[i].job==at){
     unsigned ms=n57_interval(profile.reads[i].signal,page);if(ms<interval)interval=ms;
    }
    if((uint32_t)(now-due[at])>=interval){
     double values[N57_PROFILE_READS];int r;
     memset(&response,0,sizeof response);
     r=n57_job_read(&diag,&profile,at,values,&response);
     due[at]=n57_now();next=(at+1u)%profile.job_count;
     for(i=0;i<profile.count;i++)if(profile.reads[i].job==at && !r)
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
      strcpy(status,"Trabajo DDE rechazado / reintentando identificacion");
     }
     break;
    }
   }
  }
  {static char shown[96];if(strcmp(shown,status)){strcpy(shown,status);fprintf(stderr,"[%lu] status: %s\n",(unsigned long)n57_now(),status);}}
  now=n57_now();n57_tick(&m,now);publish(fd,ui,&m,status,identity,dtc_generation,&cursor);
  if(m.logging && (uint32_t)(now-last_log)>=1000u){
   if(n57_log_write(&log,&m,now)){m.logging=0;m.log_error=1;strcpy(status,"Registro detenido: almacenamiento no disponible");}
   last_log=now;
  }
  n57_sleep(20);
 }
 n57_session_close(&diag);n57_log_close(&log);n57_ipc_close(fd,ctl);return 0;
}
