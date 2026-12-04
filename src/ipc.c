#include "n57/ipc.h"
#include <string.h>
#include <errno.h>
#include <time.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <sys/stat.h>
#include <stdarg.h>
#ifdef __QNXNTO__
#include <process.h>
#else
#include <spawn.h>
extern char **environ;
#endif
int n57_spawn(const char *path,...)
{
 char *args[12];unsigned count=1;va_list ap;
 args[0]=(char*)path;va_start(ap,path);
 while(count<12 && (args[count]=va_arg(ap,char*))!=NULL)++count;
 va_end(ap);if(count==12)return -1;
#ifdef __QNXNTO__
 return spawnv(P_NOWAIT,path,args);
#else
 {pid_t pid;return posix_spawn(&pid,path,NULL,NULL,args,environ)?-1:(int)pid;}
#endif
}
uint32_t n57_now(void)
{
 struct timespec t;if(clock_gettime(CLOCK_MONOTONIC,&t))return 0;
 return (uint32_t)t.tv_sec*1000u+(uint32_t)t.tv_nsec/1000000u;
}
void n57_sleep(unsigned ms){struct timespec t;t.tv_sec=ms/1000;t.tv_nsec=(long)(ms%1000)*1000000L;while(nanosleep(&t,&t) && errno==EINTR){}}
int n57_ipc_open(const char *path)
{
 int fd,flags;struct sockaddr_un a;
 if(!path || strlen(path)>=sizeof a.sun_path)return -1;
 fd=socket(AF_UNIX,SOCK_DGRAM,0);if(fd<0)return -1;
 memset(&a,0,sizeof a);a.sun_family=AF_UNIX;strcpy(a.sun_path,path);
 /* Paths live in a per-session private directory. Never unlink an existing endpoint. */
 if(bind(fd,(struct sockaddr*)&a,sizeof a) || chmod(path,0600)) {close(fd);return -1;}
 flags=fcntl(fd,F_GETFL,0);
 if(flags<0 || fcntl(fd,F_SETFL,flags|O_NONBLOCK)<0 || fcntl(fd,F_SETFD,FD_CLOEXEC)<0){close(fd);unlink(path);return -1;}
 return fd;
}
void n57_ipc_close(int fd,const char *path){if(fd>=0){close(fd);unlink(path);}}
int n57_ipc_send(int fd,const char *path,const char *text)
{
 struct sockaddr_un a;size_t n=strlen(text);
 if(fd<0 || n>=N57_WIRE_MAX || strlen(path)>=sizeof a.sun_path)return -1;
 memset(&a,0,sizeof a);a.sun_family=AF_UNIX;strcpy(a.sun_path,path);
 return sendto(fd,text,n,0,(struct sockaddr*)&a,sizeof a)==(int)n?0:-1;
}
int n57_ipc_recv(int fd,char *out,unsigned cap)
{
 int n;if(fd<0 || cap<2)return -1;
 n=recv(fd,out,cap,0);if(n<0)return errno==EAGAIN || errno==EWOULDBLOCK?0:-1;
 if(!n || (unsigned)n>=cap || memchr(out,0,(size_t)n))return -1;
 out[n]=0;return n;
}
