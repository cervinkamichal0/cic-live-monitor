#include "n57/diag.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifndef _WIN32
#include <signal.h>
#endif
static void trace(const char *event,const unsigned char *data,unsigned size)
{
 unsigned i;fprintf(stderr,"%s",event);
 for(i=0;i<size && i<24;i++)fprintf(stderr," %02X",data[i]);
 fputc('\n',stderr);
}
int main(int argc,char **argv)
{
 N57Session s;N57Response r;int rc,i,count;
 static const unsigned char req[]={0x22,0xf1,0x50},pre[]={0x62,0xf1,0x50};
 static const unsigned char write[]={0x2e,0xf1,0x50,1},write_pre[]={0x6e,0xf1,0x50};
 static const unsigned char routine[]={0x31,1,0xff,0},routine_pre[]={0x71,1,0xff,0};
 if(argc!=3)return 64;
#ifndef _WIN32
 signal(SIGPIPE,SIG_IGN);
#endif
 n57_session_init(&s);memset(&r,0,sizeof r);
 n57_diag_trace=trace;
 rc=n57_session_open_tas(&s,(unsigned)atoi(argv[1]),0x12,0xf4);
 if(rc)return 3;
 if(!strcmp(argv[2],"denied")){
  if(n57_session_query(&s,write,sizeof write,write_pre,sizeof write_pre,&r)!=-1 || !s.opened)return 5;
  if(n57_session_query(&s,routine,sizeof routine,routine_pre,sizeof routine_pre,&r)!=-1 || !s.opened)return 5;
 }
 if(!strcmp(argv[2],"expired"))s.total_ms=0;
 if(!strcmp(argv[2],"pending-deadline")){s.response_ms=100;s.pending_ms=100;s.total_ms=150;}
 count=!strcmp(argv[2],"twice")?2:1;
 for(i=0;!rc && i<count;i++)rc=n57_session_query(&s,req,sizeof req,pre,sizeof pre,&r);
 printf("result=%d opened=%u nrc=%02X gateway_nrc=%02X\n",rc,s.opened,r.nrc,r.gateway_nrc);
 n57_session_close(&s);n57_session_close(&s);
 return rc<0?3:rc;
}
