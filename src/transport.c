/* Diagnostic session over HSFZ, Tester Assistant, or attached raw UDS. */
#include "n57/diag.h"
#include <string.h>
#include <errno.h>
#ifdef _WIN32
#include <winsock2.h>
#include <windows.h>
typedef SOCKET N57Socket;
#define BAD_SOCKET INVALID_SOCKET
#define close_socket closesocket
static uint32_t clock_ms(void){return GetTickCount();}
static int socket_error(void){return WSAGetLastError();}
static int retry_error(int e){return e==WSAEWOULDBLOCK || e==WSAEINTR;}
static int connecting(int e){return e==WSAEWOULDBLOCK || e==WSAEINPROGRESS;}
static int nonblocking(N57Socket s){u_long one=1;return ioctlsocket(s,FIONBIO,&one);}
#else
#include <unistd.h>
#include <fcntl.h>
#include <time.h>
#include <sys/socket.h>
#include <sys/select.h>
#include <netinet/in.h>
#include <arpa/inet.h>
typedef int N57Socket;
#define BAD_SOCKET (-1)
#define close_socket close
static uint32_t clock_ms(void){struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return (uint32_t)t.tv_sec*1000u+(uint32_t)t.tv_nsec/1000000u;}
static int socket_error(void){return errno;}
static int retry_error(int e){return e==EAGAIN || e==EWOULDBLOCK || e==EINTR;}
static int connecting(int e){return e==EINPROGRESS || e==EWOULDBLOCK;}
static int nonblocking(N57Socket s){int f=fcntl(s,F_GETFL,0);return f<0?-1:fcntl(s,F_SETFL,f|O_NONBLOCK);}
#endif
static int wait_socket(N57Socket s,int writing,uint32_t deadline)
{
 for(;;){
  fd_set fds;struct timeval tv;int r;int32_t left=(int32_t)(deadline-clock_ms());
  if(left<=0)return 0;
  FD_ZERO(&fds);FD_SET(s,&fds);tv.tv_sec=left/1000;tv.tv_usec=(left%1000)*1000;
  r=select((int)s+1,writing?NULL:&fds,writing?&fds:NULL,NULL,&tv);
  if(r>=0)return r>0;
  if(!retry_error(socket_error()))return -1;
 }
}
static int transfer(N57Socket s,unsigned char *b,unsigned n,int writing,uint32_t deadline)
{
 unsigned pos=0;
 while(pos<n){
  int r;if(wait_socket(s,writing,deadline)<=0)return 0;
  r=writing?send(s,(const char*)b+pos,(int)(n-pos),0):recv(s,(char*)b+pos,(int)(n-pos),0);
  if(r>0)pos+=(unsigned)r;
  else if(r==0 || !retry_error(socket_error()))return 0;
 }
 return 1;
}
void n57_session_init(N57Session *s)
{
 memset(s,0,sizeof *s);s->response_ms=2000;s->pending_ms=5000;s->total_ms=15000;
}
void n57_session_close(N57Session *s)
{
 if(s->opened){
  const N57TransportOps *ops=s->ops;void *ctx=s->context;
  s->opened=0;s->ops=NULL;s->context=NULL;s->assistant=0;
  if(ops){ops->close(ctx);return;}
  close_socket((N57Socket)s->socket);
#ifdef _WIN32
 WSACleanup();
#endif
 }
}
int n57_session_attach(N57Session *s,const N57TransportOps *ops,void *context,unsigned target,unsigned tester)
{
 if(!s || !ops || !ops->send || !ops->receive || !ops->close ||
    !target || target>255 || !tester || tester>255 || target==tester)return -1;
 n57_session_close(s);s->ops=ops;s->context=context;
 s->target=target;s->tester=tester;s->assistant=0;s->opened=1;return 0;
}
int n57_session_open(N57Session *s,unsigned port,unsigned target,unsigned tester)
{
 N57Socket sock;struct sockaddr_in a;int err=0;
#ifdef _WIN32
 WSADATA ws;int optlen=sizeof err;
#else
 socklen_t optlen=sizeof err;
#endif
 n57_session_close(s);
 if(!port || port>65535 || !target || target>255 || !tester || tester>255 || target==tester)return -1;
#ifdef _WIN32
 if(WSAStartup(MAKEWORD(2,2),&ws))return -1;
#endif
 sock=socket(AF_INET,SOCK_STREAM,0);
 if(sock==BAD_SOCKET){
#ifdef _WIN32
 WSACleanup();
#endif
  return -1;
 }
 s->socket=(uintptr_t)sock;s->opened=1;s->target=target;s->tester=tester;s->assistant=0;
 if(nonblocking(sock))goto fail;
 memset(&a,0,sizeof a);a.sin_family=AF_INET;a.sin_port=htons((unsigned short)port);
 a.sin_addr.s_addr=htonl(0x7f000001UL);
 if(connect(sock,(struct sockaddr*)&a,sizeof a)!=0){
  if(!connecting(socket_error()) || wait_socket(sock,1,clock_ms()+s->response_ms)<=0)goto fail;
  if(getsockopt(sock,SOL_SOCKET,SO_ERROR,(char*)&err,&optlen)!=0 || err)goto fail;
 }
 return 0;
fail:n57_session_close(s);return -1;
}
int n57_session_open_tas(N57Session *s,unsigned port,unsigned target,unsigned tester)
{
 if(!target || target>255 || target==N57_TAS_ADDRESS || target==tester){
  n57_session_close(s);return -1;
 }
 if(n57_session_open(s,port,N57_TAS_ADDRESS,tester))return -1;
 s->target=target;s->assistant=N57_TAS_ADDRESS;return 0;
}
/* Common raw UDS acceptance for HSFZ and attached transports.
 * 3 means another ECU/tester, 5 means response pending; other results public. */
static int accept_uds(N57Session *s,unsigned source,unsigned target,const unsigned char *bytes,unsigned n,
                      const unsigned char *req,const unsigned char *prefix,unsigned pn,N57Response *out)
{
 if(n>N57_DIAG_BYTES || !n)return -1;
 if(source!=s->target || target!=s->tester)return 3;
 if(n==3 && bytes[0]==0x7f && bytes[1]==req[0]){
  if(bytes[2]==0x78)return 5;
  out->nrc=bytes[2];return 1;
 }
 if(n<pn || memcmp(bytes,prefix,pn) || (req[0]==0x22 && n==pn))return -1;
 out->size=n;memcpy(out->bytes,bytes,n);return 0;
}
/* TAS UDS result: 71 01 0F 0B ECU length_BE16 payload. Outer pending/NRC
 * belongs to service31 at the assistant, not to the ECU's inner service. */
static int accept_tas(N57Session *s,unsigned source,unsigned target,const unsigned char *b,unsigned n,
                      const unsigned char *req,const unsigned char *prefix,unsigned pn,N57Response *out)
{
 unsigned size;
 if(source!=s->assistant || target!=s->tester)return 3;
 if(n==3 && b[0]==0x7f && b[1]==0x31){
  if(b[2]==0x78)return 5;
  out->gateway_nrc=b[2];return 4;
 }
 if(n<8 || memcmp(b,"\x71\x01\x0f\x0b",4))return -1;
 size=((unsigned)b[5]<<8)|b[6];
 if(size>N57_DIAG_BYTES || size!=n-7u)return -1;
 return accept_uds(s,b[4],s->tester,b+7,size,req,prefix,pn,out);
}
static int query_raw(N57Session *s,const unsigned char *req,unsigned size,
                     const unsigned char *prefix,unsigned pn,N57Response *out)
{
 unsigned i;uint32_t total=clock_ms()+s->total_ms,deadline=clock_ms()+s->response_ms;
 int result=-1;
 if((int32_t)(deadline-total)>0)deadline=total;
 if((int32_t)(deadline-clock_ms())<=0){result=2;goto done;}
 if(s->ops->send(s->context,s->target,s->tester,req,size,deadline))goto done;
 for(i=0;i<256;i++){
  N57DiagFrame frame;int received;
  if((int32_t)(deadline-total)>0)deadline=total;
  if((int32_t)(deadline-clock_ms())<=0){result=2;goto done;}
  memset(&frame,0,sizeof frame);received=s->ops->receive(s->context,&frame,deadline);
  if(received!=1){result=received==0?2:-1;goto done;}
  if((int32_t)(deadline-clock_ms())<=0){result=2;goto done;}
  result=accept_uds(s,frame.source,frame.target,frame.bytes,frame.size,req,prefix,pn,out);
  if(result==3){result=2;continue;}
  if(result==5){deadline=clock_ms()+s->pending_ms;result=2;continue;}
  if(result==0 || result==1)return result;
  goto done;
 }
 result=-1;
done:n57_session_close(s);return result;
}
int n57_session_query(N57Session *s,const unsigned char *req,unsigned size,
                      const unsigned char *prefix,unsigned pn,N57Response *out)
{
 unsigned char tx[N57_REQUEST_BYTES+15],head[6],body[N57_DIAG_BYTES+9];
 unsigned i,n,type,wire_size=size;int result=2;uint32_t deadline,total;N57Socket sock;
 memset(out,0,sizeof *out);
 if(!s->opened || !n57_request_allowed(req,size,prefix,pn))return -1;
 if(s->ops)return query_raw(s,req,size,prefix,pn,out);
 sock=(N57Socket)s->socket;total=clock_ms()+s->total_ms;deadline=clock_ms()+s->response_ms;
 memset(tx,0,8);tx[5]=1;
 tx[6]=(unsigned char)s->tester;tx[7]=(unsigned char)(s->assistant?s->assistant:s->target);
 if(s->assistant){
  memcpy(tx+8,"\x31\x01\x0f\x0b",4);tx[12]=(unsigned char)s->target;
  tx[13]=(unsigned char)(size>>8);tx[14]=(unsigned char)size;
  memcpy(tx+15,req,size);wire_size+=7;
 }else memcpy(tx+8,req,size);
 tx[2]=(unsigned char)((wire_size+2u)>>8);tx[3]=(unsigned char)(wire_size+2u);
 if((int32_t)(deadline-total)>0)deadline=total;
 if(!transfer(sock,tx,wire_size+8u,1,deadline))goto done;
 for(i=0;i<256;i++){
  if((int32_t)(deadline-total)>0)deadline=total;
  if(!transfer(sock,head,6,0,deadline))goto done;
  if(head[0] || head[1]){result=-1;goto done;}
  n=((unsigned)head[2]<<8)|head[3];type=((unsigned)head[4]<<8)|head[5];
  if(n>(s->assistant?sizeof body:N57_DIAG_BYTES)){result=-1;goto done;}
  if(n && !transfer(sock,body,n,0,deadline))goto done;
  if(type==0x12){
   unsigned char alive[]={0,0,0,2,0,0x13,0,0};alive[7]=(unsigned char)s->tester;
   if(!transfer(sock,alive,sizeof alive,1,deadline))goto done;
   continue;
  }
  if(type==0xff){result=4;goto done;}
  if(type==2){
   if(!n || n>wire_size+2u || memcmp(body,tx+6,n)){result=-1;goto done;}
   out->ack=1;continue;
  }
  if(type!=1)continue;
  if(n<3){result=-1;goto done;}
  result=s->assistant?accept_tas(s,body[0],body[1],body+2,n-2u,req,prefix,pn,out):
                      accept_uds(s,body[0],body[1],body+2,n-2u,req,prefix,pn,out);
  if(result==3){result=2;continue;}
  if(result==5){deadline=clock_ms()+s->pending_ms;result=2;continue;}
  if(result==0 || result==1)return result;
  goto done;
 }
 result=-1;
done:n57_session_close(s);return result;
}
int n57_query(unsigned port,unsigned target,unsigned tester,const unsigned char *req,
              unsigned size,const unsigned char *prefix,unsigned pn,N57Response *out)
{
 N57Session s;int rc;n57_session_init(&s);memset(out,0,sizeof *out);
 if(!n57_request_allowed(req,size,prefix,pn))return -1;
 rc=n57_session_open(&s,port,target,tester);
 if(!rc)rc=n57_session_query(&s,req,size,prefix,pn,out);
 n57_session_close(&s);return rc;
}
int n57_job_read(N57Session *s,const N57Profile *p,unsigned job,
                 double values[N57_PROFILE_READS],N57Response *r)
{
 const N57Job *j;unsigned i;int rc;double temp[N57_PROFILE_READS];
 if(job>=p->job_count)return -1;
 j=&p->jobs[job];
 /* Do not mutate a dynamic DID until the whole job has passed validation. */
 if(j->step_count>N57_JOB_STEPS ||
    !n57_request_allowed(j->read.request,j->read.size,j->read.prefix,j->read.prefix_size))return -1;
 for(i=0;i<j->step_count;i++){
  const N57Step *a=&j->steps[i];
  if(!n57_request_allowed(a->request,a->size,a->prefix,a->prefix_size))return -1;
 }
 for(i=0;i<j->step_count;i++){
  const N57Step *a=&j->steps[i];
  rc=n57_session_query(s,a->request,a->size,a->prefix,a->prefix_size,r);
  if(rc)return rc;
 }
 rc=n57_session_query(s,j->read.request,j->read.size,j->read.prefix,j->read.prefix_size,r);
 if(rc)return rc;
 for(i=0;i<p->count;i++)if(p->reads[i].job==job && n57_decode(&p->reads[i],r->bytes,r->size,&temp[i]))return -1;
 for(i=0;i<p->count;i++)if(p->reads[i].job==job)values[i]=temp[i];
 return 0;
}
