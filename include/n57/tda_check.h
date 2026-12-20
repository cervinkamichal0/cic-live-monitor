#ifndef N57_TDA_CHECK_H
#define N57_TDA_CHECK_H
#include <string.h>
#include <stdio.h>
/* Historical observations only. Never correlate two arbitrary slog entries. */
#define TDA_KEEP 32u
/* The loader prints "loaded" even on failure. Keep all evidence independent. */
enum { MOIP_START, MOIP_LOAD, MOIP_UNAVAILABLE, MOIP_LISTEN, MOIP_SOCKET, MOIP_COUNT };
typedef struct {
 unsigned moip[MOIP_COUNT];
 unsigned lines,hits,skipped;
 struct { unsigned line;const char *tag; } events[TDA_KEEP];
 unsigned connected[2],disconnected[2],selected[2][2],response12;
 char line[1024]; unsigned used,overflow;
} N57Tda;
static const char *tda_group(const unsigned char *p,size_t n)
{
 unsigned g;
 if(n!=80)return "unknown";
 g=p[0x22]&15;
 if(g==0 || g==2)return "F3/F2";
 return g<=6?"F0/F0":"unknown";
}
static void tda_mark(N57Tda *t,const char *tag)
{
 unsigned slot=t->hits++%TDA_KEEP;
 t->events[slot].line=t->lines;
 t->events[slot].tag=tag;
}
static void tda_report(const N57Tda *t,FILE *out)
{
 unsigned j=t->hits>TDA_KEEP?t->hits-TDA_KEEP:0;
 fprintf(out,"[tda] MOIP historical start=%u load_trace=%u unavailable=%u listen_trace=%u socket_trace=%u\n",
         t->moip[MOIP_START],t->moip[MOIP_LOAD],t->moip[MOIP_UNAVAILABLE],
         t->moip[MOIP_LISTEN],t->moip[MOIP_SOCKET]);
 fprintf(out,"[tda] historical lines=%u skipped=%u events=%u omitted=%u\n",t->lines,t->skipped,t->hits,j);
 for(;j<t->hits;j++)
  fprintf(out,"[tda] line=%u %s\n",t->events[j%TDA_KEEP].line,t->events[j%TDA_KEEP].tag);
}
static void tda_line(N57Tda *t)
{
 static const char *const moip[MOIP_COUNT][2]={
  {"StartMoipServer()","moip_start"},
  {"HBDaemonInterface component: MoipServer loaded","moip_load_trace"},
  {"component MoipServer not available","moip_unavailable"},
  {"MostOverIPService service: listening on TCP Port ","moip_listen_trace"},
  {"CHBMostOverIPServerSocket::Connect() OK on TCP port ","moip_socket_trace"}
 };
 static const char *const rules[][2]={
  {"TDA: receive message, tdsState=","dumm_message"},
  {"TDA: downloaded file was stored in path ","dumm_file"},
  {"TDA: received diag_request","session_diag_request"},
  {"TDA: DiagnosisChannel received","channel_activity"},
  {"TDA: neg./unkn. response","negative_or_unknown"},
  {"TDA: no response from control unit","timeout"},
  {"TDA: message execution denied","denied"},
  {"TDA: got an answer from ECU","ecu_answer_trace"}
 };
 unsigned i;
 const char *p;
 for(i=0;i<MOIP_COUNT;i++){
  p=strstr(t->line,moip[i][0]);
  if(!p)continue;
  if(i==MOIP_LISTEN || i==MOIP_SOCKET){
   p+=strlen(moip[i][0]);
   while(*p==' ')p++;
   if(*p<'0'||*p>'9')continue;
  }
  t->moip[i]++;
  tda_mark(t,moip[i][1]);
 }
 for(i=0;i<2;i++){
  const char *key=i?"LogDev 06F2 ":"LogDev 06F0 ";
  const char *lower=i?"LogDev 06f2 ":"LogDev 06f0 ";
  p=strstr(t->line,key);if(!p)p=strstr(t->line,lower);
  if(p){
   p+=strlen(key);
   if(!strncmp(p,"CONNECTED",9)){t->connected[i]++;if(i)tda_mark(t,"f2_connected");}
   if(!strncmp(p,"DISCONNECTED",12)){t->disconnected[i]++;if(i)tda_mark(t,"f2_disconnected");}
  }
  p=strstr(t->line,i?"TDA: InstId: 0xF2, use TAS: ":"TDA: InstId: 0xF0, use TAS: ");
  if(!p)p=strstr(t->line,i?"TDA: InstId: 0xf2, use TAS: ":"TDA: InstId: 0xf0, use TAS: ");
  if(p){
   p+=strlen("TDA: InstId: 0xF0, use TAS: ");
   if((*p=='0'||*p=='1') && (p[1]<'0'||p[1]>'9')){
    t->selected[i][*p-'0']++;
    tda_mark(t,i?(*p=='0'?"f2_selected_tas0":"f2_selected_tas1"):
                 (*p=='0'?"f0_selected_tas0":"f0_selected_tas1"));
   }
  }
 }
 p=strstr(t->line,"TDA: diagResponse from TGT 0x12");
 if(p)p+=strlen("TDA: diagResponse from TGT 0x12");
 if(p && (!*p || !strchr("0123456789abcdefABCDEF",*p))) {
  t->response12++;tda_mark(t,"request_target_12");
 }
 p=strstr(t->line,"TDA: diagReqPhysical:");
 if(p && strstr(p,"send OK"))tda_mark(t,"physical_local_send_ok");
 for(i=0;i<sizeof rules/sizeof rules[0];i++)
  if(strstr(t->line,rules[i][0])){tda_mark(t,rules[i][1]);break;}
}
static void tda_feed(N57Tda *t,const char *s,size_t n)
{
 while(n--){
  char c=*s++;
  if(c=='\n'){
   t->line[t->used]=0;
   t->lines++;
   if(!t->overflow)tda_line(t);else t->skipped++;
   t->used=t->overflow=0;
  }else if(!c || t->used>=sizeof t->line-1)t->overflow=1;
  else t->line[t->used++]=c;
 }
}
#endif
