/* One known identification read, target 0x12 from local D73N57A0 IDENT.
   The route and PRG match still require vehicle verification. */
#include "n57/diag.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifndef _WIN32
#include <signal.h>
#endif
int main(int argc,char **argv)
{
 static const unsigned char req[]={0x22,0xf1,0x50},pre[]={0x62,0xf1,0x50};
 unsigned port=6801,i;int r,direct=0,arg=1;N57Response response;N57Session session;
 if(arg<argc && !strcmp(argv[arg],"--direct-hsfz")){direct=1;++arg;}
 if(argc-arg==2 && !strcmp(argv[arg],"--port")){
  char *end;unsigned long n=strtoul(argv[arg+1],&end,10);if(!*argv[arg+1] || *end || !n || n>65535)return 64;port=(unsigned)n;
 }else if(argc!=arg){fprintf(stderr,"usage: n57-probe [--direct-hsfz] [--port 1..65535]\n");return 64;}
#ifndef _WIN32
 signal(SIGPIPE,SIG_IGN);
#endif
 memset(&response,0,sizeof response);n57_session_init(&session);
 r=direct?n57_session_open(&session,port,0x12,0xf4):n57_session_open_tas(&session,port,0x12,0xf4);
 if(!r)r=n57_session_query(&session,req,3,pre,3,&response);
 n57_session_close(&session);
 printf("result=%d ack=%u nrc=%02X gateway_nrc=%02X target=12 tester=F4 transport=%s\n",r,response.ack,response.nrc,response.gateway_nrc,direct?"HSFZ_DIRECT_TEST_ONLY":"TAS_F0");
 if(!r){printf("ECU_IDENTIFICATION_OK ");for(i=0;i<response.size;i++)printf("%02X",response.bytes[i]);puts("");}
 else if(r==1)puts("ECU_NEGATIVE_RESPONSE (identification not confirmed)");
 else if(r==2)puts("TIMEOUT_OR_EOF (ACK is not ECU identification)");
 else puts("TRANSPORT_OR_PROTOCOL_ERROR");
 return r<0?3:r;
}
