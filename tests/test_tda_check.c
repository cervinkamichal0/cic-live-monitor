#include <assert.h>
#include "n57/tda_check.h"
int main(void){
 unsigned char p[80]={0};
 N57Tda t={0};
 const char *s="42 LogDev 06F2 CONNECTED\n42 LogDev 06f0 DISCONNECTED\nTDA: InstId: 0xF2, use TAS: 0\nTDA: InstId: 0xF0, use TAS: 1\nTDA: diagResponse from TGT 0x12\nLogDev 06F0 CONNEC";
 size_t i;
 for(i=0;i<strlen(s);i++)tda_feed(&t,s+i,1);
 assert(t.connected[1]==1 && !t.connected[0] && t.disconnected[0]==1);
 assert(t.selected[0][1]==1 && t.selected[1][0]==1 && t.response12==1);
 for(i=0;i<1100;i++)tda_feed(&t,"x",1);
 s="LogDev 06F0 CONNECTED\n";tda_feed(&t,s,strlen(s));assert(t.connected[0]==0);
 assert(!strcmp(tda_group(p,79),"unknown"));
 for(i=0;i<16;i++){
  p[34]=(unsigned char)(0xf0+i);
  assert(!strcmp(tda_group(p,80),i==0||i==2?"F3/F2":i<7?"F0/F0":"unknown"));
 }
 assert(t.skipped==1);
 memset(&t,0,sizeof t);
 s="TDA: receive message, tdsState=2\nTDA: downloaded file was stored in path PRIVATE\nTDA: received diag_request\nTDA: InstId: 0xf2, use TAS: 0\nTDA: diagReqPhysical: send OK\nTDA: DiagnosisChannel received\nTDA: diagResponse from TGT 0x120\nHSFZ ACK\n";
 tda_feed(&t,s,strlen(s));
 assert(t.hits==6 && t.lines==8 && !t.response12 && t.selected[1][0]==1);
 assert(!strcmp(t.events[2].tag,"session_diag_request"));
 {
  FILE *out=tmpfile();char buf[4096];size_t n;
  assert(out);tda_report(&t,out);rewind(out);
  n=fread(buf,1,sizeof buf-1,out);buf[n]=0;fclose(out);
  assert(!strstr(buf,"PRIVATE") && strstr(buf,"line=5 physical_local_send_ok"));
 }
 s="TDA: no response from control unit\n";
 for(i=0;i<40;i++)tda_feed(&t,s,strlen(s));
 assert(t.hits==46 && t.events[t.hits%TDA_KEEP].line==17);
 memset(&t,0,sizeof t);
 s="StartMoipServer()\nHBDaemonInterface component: MoipServer loaded\ncomponent MoipServer not available\nMostOverIPService service: listening on TCP Port invalid\n";
 tda_feed(&t,s,strlen(s));
 assert(t.hits==3 && t.moip[MOIP_LOAD]==1 && t.moip[MOIP_UNAVAILABLE]==1);
 assert(!t.moip[MOIP_LISTEN] && !t.moip[MOIP_SOCKET]);
 s="MostOverIPService service: listening on TCP Port    42 PRIVATE\nCHBMostOverIPServerSocket::Connect() OK on TCP port    42\n";
 for(i=0;i<strlen(s);i++)tda_feed(&t,s+i,1);
 assert(t.moip[MOIP_LISTEN]==1 && t.moip[MOIP_SOCKET]==1 && t.hits==5);
 assert(!t.connected[1] && !t.response12);
 {
  FILE *out=tmpfile();char buf[4096];size_t n;
  assert(out);tda_report(&t,out);rewind(out);
  n=fread(buf,1,sizeof buf-1,out);buf[n]=0;fclose(out);
  assert(!strstr(buf,"PRIVATE") && !strstr(buf,"42") && strstr(buf,"moip_socket_trace"));
 }
 puts("TDA parser OK");return 0;
}
