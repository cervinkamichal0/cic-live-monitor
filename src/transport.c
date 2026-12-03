/* Local HSFZ reader. No discovery, session changes or writes to ECUs. */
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
int n57_query(unsigned port,unsigned target,unsigned tester,const unsigned char *req,
              unsigned size,const unsigned char *prefix,unsigned prefix_size,N57Response *out)
{
 N57Socket s=BAD_SOCKET;struct sockaddr_in a;
 unsigned char tx[24],head[6],body[N57_DIAG_BYTES];unsigned i,n,type;
 uint32_t deadline;int result=-1,err=0;
#ifdef _WIN32
 WSADATA ws;int optlen=sizeof err;
#else
 socklen_t optlen=sizeof err;
#endif
 memset(out,0,sizeof *out);
 if(!port || port>65535 || !target || target>255 || !tester || tester>255 ||
    size!=3 || !((req[0]==0x22) || (req[0]==0x19 && req[1]==2)) ||
    prefix_size<1 || prefix_size>16 || prefix[0]!=(unsigned char)(req[0]+0x40))return -1;
 if(req[0]==0x22 && (prefix_size!=3 || memcmp(req+1,prefix+1,2)))return -1;
#ifdef _WIN32
 if(WSAStartup(MAKEWORD(2,2),&ws))return -1;
#endif
 deadline=clock_ms()+2000u;
 s=socket(AF_INET,SOCK_STREAM,0);if(s==BAD_SOCKET || nonblocking(s))goto finish;
 memset(&a,0,sizeof a);a.sin_family=AF_INET;a.sin_port=htons((unsigned short)port);
 a.sin_addr.s_addr=htonl(0x7f000001UL);
 if(connect(s,(struct sockaddr*)&a,sizeof a)!=0){
  if(!connecting(socket_error()) || wait_socket(s,1,deadline)<=0)goto finish;
  if(getsockopt(s,SOL_SOCKET,SO_ERROR,(char*)&err,&optlen)!=0 || err)goto finish;
 }
 memset(tx,0,sizeof tx);tx[3]=(unsigned char)(size+2u);tx[5]=1;
 tx[6]=(unsigned char)tester;tx[7]=(unsigned char)target;memcpy(tx+8,req,size);
 if(!transfer(s,tx,size+8u,1,deadline))goto finish;
 result=2;
 for(i=0;i<32;i++){
  if(!transfer(s,head,6,0,deadline))goto finish;
  if(head[0] || head[1]){result=-1;goto finish;}
  n=((unsigned)head[2]<<8)|head[3];type=((unsigned)head[4]<<8)|head[5];
  if(n>sizeof body){result=-1;goto finish;}
  if(n && !transfer(s,body,n,0,deadline))goto finish;
  if(type==2){
   if(!n || n>size+2u || memcmp(body,tx+6,n)){result=-1;goto finish;}
   out->ack=1;continue;
  }
  if(type!=1 || n<3){result=-1;goto finish;}
  if(body[0]!=target || body[1]!=tester)continue;
  if(n==5 && body[2]==0x7f && body[3]==req[0]){
   if(body[4]==0x78)continue;
   out->nrc=body[4];result=1;goto finish;
  }
  if(n<2+prefix_size || memcmp(body+2,prefix,prefix_size)){result=-1;goto finish;}
  if(req[0]==0x22 && n==2+prefix_size){result=-1;goto finish;}
  out->size=n-2u;memcpy(out->bytes,body+2,out->size);result=0;goto finish;
 }
 result=-1;
finish:
 if(s!=BAD_SOCKET)close_socket(s);
#ifdef _WIN32
 WSACleanup();
#endif
 return result;
}
